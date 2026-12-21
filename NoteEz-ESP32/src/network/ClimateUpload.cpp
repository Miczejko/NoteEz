#include "ClimateUpload.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <sys/time.h>
#include <esp_wifi.h>
#include "../../Config.h"
#include "../State.h"
#include "../UiHelpers.h"
#include "../SleepMode.h"
#include "../sensors/ClimateSensor.h"
#include "../battery/Battery.h"

struct ClimateSample {
  uint32_t takenAtS;   // czas zegara RTC (s od resetu) w chwili pomiaru
  float tempC;
  float humidityPct;
  float batteryV;
  int8_t batteryPct;
};

// RTC_DATA_ATTR: zmienne przetrwaja deep sleep (zwykly RAM jest czyszczony przy kazdej pobudce)
RTC_DATA_ATTR static ClimateSample samples[CLIMATE_BUFFER_MAX];
RTC_DATA_ATTR static uint8_t sampleCount = 0;
RTC_DATA_ATTR static bool hasSampled = false;
RTC_DATA_ATTR static uint32_t lastSampleS = 0;

// szybki reconnect: kanal i BSSID routera z ostatniego udanego polaczenia - z nimi ESP nie
// skanuje wszystkich kanalow, tylko od razu laczy sie z konkretnym punktem dostepu
RTC_DATA_ATTR static bool wifiCacheValid = false;
RTC_DATA_ATTR static int32_t wifiCacheChannel = 0;
RTC_DATA_ATTR static uint8_t wifiCacheBssid[6];

// diagnostyka ostatniej wysylki (pokazywana na ekranie klimatu) - przezyje deep sleep
RTC_DATA_ATTR static bool diagHasUpload = false;
RTC_DATA_ATTR static int16_t diagHttpStatus = 0;
RTC_DATA_ATTR static uint16_t diagWifiMs = 0;
RTC_DATA_ATTR static uint8_t diagWifiMode = WIFI_DIAG_NONE;
RTC_DATA_ATTR static uint32_t diagAtS = 0;
static uint8_t pendingWifiMode = WIFI_DIAG_ALREADY; // tryb laczenia w biezacej pobudce
static uint16_t pendingWifiMs = 0;

// Zegar RTC czytamy RAZ na starcie pobudki, a dalej liczymy od millis(). Po deep sleepie
// czas systemowy potrafi "przeskoczyc" w trakcie pobudki (rekalibracja wolnego zegara RTC
// mnozona przez caly czas od resetu) - zmierzone: wiek pomiaru zawyzony o +1 s na kazda
// minute od resetu. millis() w obrebie jednej pobudki nie skacze.
static bool clockBaseSet = false;
static uint32_t clockBaseS = 0;
static unsigned long clockBaseMs = 0;

void climateClockInit() {
  if (clockBaseSet) return;
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  clockBaseS = (uint32_t)tv.tv_sec;
  clockBaseMs = millis();
  clockBaseSet = true;
}

static uint32_t nowS() {
  climateClockInit();
  return clockBaseS + (uint32_t)((millis() - clockBaseMs) / 1000);
}

static bool sampleDue() {
  return !hasSampled || nowS() - lastSampleS >= CLIMATE_SAMPLE_INTERVAL_S;
}

uint32_t climateSecondsUntilNextSample() {
  if (!hasSampled) return 5;
  uint32_t elapsed = nowS() - lastSampleS;
  if (elapsed >= CLIMATE_SAMPLE_INTERVAL_S) return 5; // zalegly pomiar - obudz sie zaraz
  uint32_t left = CLIMATE_SAMPLE_INTERVAL_S - elapsed;
  return left < 5 ? 5 : left;
}

// odczyt czujnika + baterii i dopisanie do bufora (gdy pelny - wypada najstarszy pomiar)
static void takeSample() {
  lastSampleS = nowS();
  hasSampled = true;

  readClimate();
  readBattery();
  if (!sht4Ready || isnan(currentTempC) || isnan(currentHumidityPct)) {
    Serial.println("[climate] brak odczytu z SHT40 - pomijam pomiar");
    return;
  }

  if (sampleCount >= CLIMATE_BUFFER_MAX) {
    memmove(&samples[0], &samples[1], sizeof(ClimateSample) * (CLIMATE_BUFFER_MAX - 1));
    sampleCount = CLIMATE_BUFFER_MAX - 1;
  }
  samples[sampleCount++] = { lastSampleS, currentTempC, currentHumidityPct, batteryVoltage, (int8_t)batteryPercent };
  Serial.printf("[climate] pomiar %.1f C %.0f %% (w buforze: %d)\n", currentTempC, currentHumidityPct, sampleCount);
}

// Wysyla caly bufor. Zwraca true, gdy bufor zostal oprozniony.
static bool uploadSamples() {
  if (sampleCount == 0 || apiKey.length() == 0) return false;

  uint32_t now = nowS();
  JsonDocument doc;
  JsonArray arr = doc["readings"].to<JsonArray>();
  for (int i = 0; i < sampleCount; i++) {
    JsonObject r = arr.add<JsonObject>();
    r["ageSeconds"] = now - samples[i].takenAtS;
    r["temperatureC"] = serialized(String(samples[i].tempC, 2));
    r["humidityPct"] = serialized(String(samples[i].humidityPct, 1));
    r["batteryVoltage"] = serialized(String(samples[i].batteryV, 2));
    r["batteryPercent"] = samples[i].batteryPct;
  }
  String body;
  serializeJson(doc, body);

  WiFiClientSecure secureClient;
  secureClient.setInsecure();
  HTTPClient http;
  String path = "/api/device-climate/readings";
  if (isApiHostRawIp(apiHost)) {
    http.begin("http://" + apiHost + path);
  } else {
    http.begin(secureClient, "https://" + apiHost + path);
  }
  http.setTimeout(CLIMATE_UPLOAD_TIMEOUT_MS);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Api-Key", apiKey);
  int status = http.POST(body);
  String response = http.getString();
  http.end();

  Serial.printf("[climate] POST %d pomiarow -> HTTP %d %s\n", sampleCount, status, response.c_str());

  // diagnostyke zapisujemy tylko z pobudek z timera - wysylka z loop() po dotknieciu ekranu
  // nadpisalaby informacje o laczeniu WiFi, ktore chcemy zobaczyc
  if (pendingWifiMode != WIFI_DIAG_ALREADY) {
    diagHasUpload = true;
    diagHttpStatus = (int16_t)status;
    diagWifiMode = pendingWifiMode;
    diagWifiMs = pendingWifiMs;
    diagAtS = nowS();
  }

  // 2xx = zapisane; 400/401/403 = serwer i tak tego nie przyjmie (zle dane / odwolane
  // urzadzenie), wiec nie ma sensu ponawiac w nieskonczonosc. Bledy sieci/5xx -> zostaje
  // w buforze i idzie przy nastepnej probie.
  if ((status >= 200 && status < 300) || status == 400 || status == 401 || status == 403) {
    sampleCount = 0;
    return true;
  }
  return false;
}

bool climateLastUploadInfo(ClimateUploadDiag& out) {
  if (!diagHasUpload) return false;
  out.httpStatus = diagHttpStatus;
  out.wifiMs = diagWifiMs;
  out.wifiMode = diagWifiMode;
  out.secondsAgo = nowS() - diagAtS;
  return true;
}

void climateUploadTick() {
  if (sampleDue()) takeSample();
  if (sampleCount >= CLIMATE_SAMPLES_PER_UPLOAD && WiFi.status() == WL_CONNECTED) {
    uploadSamples();
  }
}

static bool waitForWifi(unsigned long timeoutMs) {
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) delay(20);
  return WiFi.status() == WL_CONNECTED;
}

// Laczy z siecia zapisana przez WiFiManager. Najpierw szybko (zapamietany kanal + BSSID),
// a gdy sie nie uda (np. router zmienil kanal) - zwykle laczenie ze skanowaniem.
static bool connectWifiForUpload() {
  unsigned long start = millis();
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_TX_POWER);

  // dane sieci zapisane w NVS przez WiFiManager (wczytane przy starcie WiFi)
  wifi_config_t conf;
  if (esp_wifi_get_config(WIFI_IF_STA, &conf) != ESP_OK || conf.sta.ssid[0] == 0) {
    Serial.println("[climate] brak zapisanej sieci WiFi");
    return false;
  }
  char ssid[33] = {0};
  char pass[65] = {0};
  memcpy(ssid, conf.sta.ssid, 32);
  memcpy(pass, conf.sta.password, 64);

  // Od tej chwili zmiany konfiguracji (kanal/BSSID) tylko w RAM - bez zapisu do flash przy
  // kazdej pobudce. Celowo NIE WiFi.persistent(false): w tym rdzeniu wylacza tez odczyt z NVS.
  esp_wifi_set_storage(WIFI_STORAGE_RAM);

  bool connected = false;
  bool fastTried = wifiCacheValid;
  if (wifiCacheValid) {
    WiFi.begin(ssid, pass, wifiCacheChannel, wifiCacheBssid);
    connected = waitForWifi(CLIMATE_WIFI_FAST_TIMEOUT_MS);
    if (!connected) {
      Serial.println("[climate] szybkie laczenie nieudane - pelne laczenie");
      wifiCacheValid = false;
      WiFi.disconnect();
    }
  }
  if (!connected) {
    WiFi.begin(ssid, pass); // zwykle laczenie ze skanowaniem kanalow
    unsigned long elapsed = millis() - start;
    connected = elapsed < CLIMATE_WIFI_CONNECT_TIMEOUT_MS && waitForWifi(CLIMATE_WIFI_CONNECT_TIMEOUT_MS - elapsed);
  }

  if (connected) {
    wifiCacheChannel = WiFi.channel();
    memcpy(wifiCacheBssid, WiFi.BSSID(), 6);
    wifiCacheValid = true;
    Serial.printf("[climate] WiFi po %lu ms (kanal %ld)\n", millis() - start, (long)wifiCacheChannel);
  }
  pendingWifiMs = (uint16_t)min(millis() - start, 65535UL);
  pendingWifiMode = !fastTried ? WIFI_DIAG_FULL : (wifiCacheValid ? WIFI_DIAG_FAST : WIFI_DIAG_FALLBACK);
  return connected;
}

void climateTimerWake() {
  initClimateSensor();
  takeSample();

  if (sampleCount >= CLIMATE_SAMPLES_PER_UPLOAD) {
    prefs.begin("noteez", false);
    apiKey = prefs.getString("apiKey", "");
    apiHost = normalizeHost(prefs.getString("apiHost", DEFAULT_API_HOST));

    if (apiKey.length() > 0) {
      if (connectWifiForUpload()) {
        uploadSamples();
      } else {
        Serial.println("[climate] brak WiFi - pomiary zostaja w buforze");
      }
    }
  }

  Serial.printf("[climate] pobudka trwala %lu ms\n", millis());
  enterDeepSleep(true);
}
