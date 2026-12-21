#include "ClimateScreen.h"
#include "../display/Display.h"
#include "../Colors.h"
#include "../../Config.h"
#include "../State.h"
#include "../UiHelpers.h"
#include "../sensors/ClimateSensor.h"
#include "../battery/Battery.h"
#include "../network/ClimateUpload.h"

// uklad: dwie karty obok siebie (temperatura | wilgotnosc), pod nimi pasek z min/max
static const int CARD_Y = 44;
static const int CARD_H = 112;
static const int CARD_GAP = 8;
static const int CARD_MARGIN = 8;
static const int VALUE_Y = CARD_Y + 40;  // gorna krawedz duzych cyfr (rozmiar 4 = 32 px)
static const int HINT_Y = CARD_Y + 92;   // opis pod liczba ("komfortowo" itp.)
static const int STATS_Y = CARD_Y + CARD_H + 12;
static const int DIAG_Y = 206;    // diagnostyka ostatniej wysylki do API
static const int FOOTER_Y = 222;

static unsigned long lastClimateRefresh = 0;
static float minTemp = NAN, maxTemp = NAN, minHum = NAN, maxHum = NAN;

static int cardW() { return (display.width() - 2 * CARD_MARGIN - CARD_GAP) / 2; }
static int cardX(int i) { return CARD_MARGIN + i * (cardW() + CARD_GAP); }

static const char* tempHint(float t) {
  if (t < 18.0f) return "  zimno   ";
  if (t < 20.0f) return " chlodno  ";
  if (t <= 24.0f) return "komfortowo";
  if (t <= 26.0f) return "  cieplo  ";
  return "  goraco  ";
}

static const char* humHint(float h) {
  if (h < 30.0f) return "  sucho   ";
  if (h <= 60.0f) return "komfortowo";
  return " wilgotno ";
}

static uint16_t tempColor(float t) {
  if (t < 20.0f) return COLOR_PRIMARY;
  if (t <= 24.0f) return COLOR_ACCENT_MINT;
  return COLOR_DANGER;
}

static uint16_t humColor(float h) {
  if (h < 30.0f || h > 60.0f) return COLOR_DANGER;
  return COLOR_ACCENT_MINT;
}

// wyposrodkowany tekst o stalej dlugosci z tlem karty - nadpisuje poprzednia wartosc w miejscu
static void printCentered(int cx, int y, int size, uint16_t fg, uint16_t bg, const char* s) {
  display.setTextSize(size);
  display.setTextColor(fg, bg);
  display.setCursor(cx - (int)strlen(s) * 6 * size / 2, y);
  display.print(s);
}

static void drawValues() {
  bool ok = sht4Ready && !isnan(currentTempC) && !isnan(currentHumidityPct);
  int w = cardW();
  char buf[16];

  if (ok) {
    if (isnan(minTemp) || currentTempC < minTemp) minTemp = currentTempC;
    if (isnan(maxTemp) || currentTempC > maxTemp) maxTemp = currentTempC;
    if (isnan(minHum) || currentHumidityPct < minHum) minHum = currentHumidityPct;
    if (isnan(maxHum) || currentHumidityPct > maxHum) maxHum = currentHumidityPct;
  }

  // temperatura: "22.4" (4 znaki, rozmiar 4) - %4.1f trzyma stala szerokosc dla 0.0..99.9
  snprintf(buf, sizeof(buf), ok ? "%4.1f" : " -- ", currentTempC);
  printCentered(cardX(0) + w / 2 - 6, VALUE_Y, 4, ok ? tempColor(currentTempC) : COLOR_TEXT_MUTED, COLOR_CARD_GREY, buf);
  printCentered(cardX(0) + w / 2, HINT_Y, 1, COLOR_TEXT_MUTED, COLOR_CARD_GREY, ok ? tempHint(currentTempC) : "          ");

  snprintf(buf, sizeof(buf), ok ? "%3.0f" : " --", currentHumidityPct);
  printCentered(cardX(1) + w / 2 - 6, VALUE_Y, 4, ok ? humColor(currentHumidityPct) : COLOR_TEXT_MUTED, COLOR_CARD_GREY, buf);
  printCentered(cardX(1) + w / 2, HINT_Y, 1, COLOR_TEXT_MUTED, COLOR_CARD_GREY, ok ? humHint(currentHumidityPct) : "          ");

  // min/max od wejscia na ekran
  if (!isnan(minTemp)) {
    snprintf(buf, sizeof(buf), "%4.1f / %4.1f C", minTemp, maxTemp);
    printCentered(cardX(0) + w / 2, STATS_Y + 14, 1, COLOR_TEXT, COLOR_BG, buf);
    snprintf(buf, sizeof(buf), "%3.0f / %3.0f %%", minHum, maxHum);
    printCentered(cardX(1) + w / 2, STATS_Y + 14, 1, COLOR_TEXT, COLOR_BG, buf);
  }

  // diagnostyka ostatniej wysylki: kod HTTP, jak dlugo i jak laczylo WiFi, ile minut temu.
  // Stala szerokosc (padding do 52 znakow = 312 px), zeby nadpisac poprzedni napis bez czyszczenia.
  // "fallback" = szybkie laczenie (kanal+BSSID) nieudane, potem pelne; "z UI" = WiFi juz bylo polaczone.
  char diag[64];
  ClimateUploadDiag d;
  if (climateLastUploadInfo(d)) {
    const char* mode = d.wifiMode == WIFI_DIAG_FAST ? "szybko"
                     : d.wifiMode == WIFI_DIAG_FALLBACK ? "fallback"
                     : d.wifiMode == WIFI_DIAG_FULL ? "pelne"
                     : "z UI";
    if (d.wifiMode == WIFI_DIAG_ALREADY) {
      snprintf(diag, sizeof(diag), "API: HTTP %d, %s, %lu min temu", d.httpStatus, mode, (unsigned long)(d.secondsAgo / 60));
    } else {
      snprintf(diag, sizeof(diag), "API: HTTP %d, WiFi %.1fs %s, %lu min temu", d.httpStatus, d.wifiMs / 1000.0f, mode, (unsigned long)(d.secondsAgo / 60));
    }
  } else {
    snprintf(diag, sizeof(diag), "API: brak wysylki z timera od resetu");
  }
  display.setTextSize(1);
  display.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
  display.setCursor(8, DIAG_Y);
  display.printf("%-52s", diag);

  snprintf(buf, sizeof(buf), "Bateria %3d%%", batteryPercent);
  display.setTextSize(1);
  display.setTextColor(batteryPercent <= 15 ? COLOR_DANGER : COLOR_TEXT_MUTED, COLOR_BG);
  display.setCursor(display.width() - 8 - 12 * 6, FOOTER_Y);
  display.print(buf);
}

void renderClimateScreen() {
  currentScreen = SCREEN_CLIMATE;
  minTemp = maxTemp = minHum = maxHum = NAN;
  readClimate();
  readBattery();
  lastClimateRefresh = millis();

  display.fillScreen(COLOR_BG);
  display.setTextColor(COLOR_BRIGHT_TEXT);
  display.setTextSize(2);
  display.setCursor(110, 9);
  display.print("KLIMAT");

  display.fillRoundRect(BACK_BTN_X + 4, BACK_BTN_Y + 2, BACK_BTN_W - 8, BACK_BTN_H - 4, 6, COLOR_PRIMARY);
  display.setTextColor(COLOR_ON_ACCENT);
  display.setTextSize(1);
  display.setCursor(BACK_BTN_X + 10, BACK_BTN_Y + 12);
  display.print("< Wstecz");

  const char* titles[2] = { "Temperatura", "Wilgotnosc" };
  const char* units[2] = { "C", "%" };
  int w = cardW();
  for (int i = 0; i < 2; i++) {
    int x = cardX(i);
    display.fillRoundRect(x, CARD_Y, w, CARD_H, 10, COLOR_CARD_GREY);
    display.drawRoundRect(x, CARD_Y, w, CARD_H, 10, COLOR_BORDER);
    printCentered(x + w / 2, CARD_Y + 12, 1, COLOR_TEXT_MUTED, COLOR_CARD_GREY, titles[i]);
    // jednostka stala, mala, w prawym gornym rogu liczby - rysowana raz
    display.setTextSize(2);
    display.setTextColor(COLOR_TEXT_MUTED, COLOR_CARD_GREY);
    display.setCursor(x + w - 22, VALUE_Y);
    display.print(units[i]);
  }

  printCentered(cardX(0) + w / 2, STATS_Y, 1, COLOR_TEXT_MUTED, COLOR_BG, "min / max");
  printCentered(cardX(1) + w / 2, STATS_Y, 1, COLOR_TEXT_MUTED, COLOR_BG, "min / max");

  display.setTextSize(1);
  display.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
  display.setCursor(8, FOOTER_Y);
  display.printf("odswiezanie co %d s", CLIMATE_REFRESH_MS / 1000);

  drawValues();
}

void climateTick() {
  if (currentScreen != SCREEN_CLIMATE) return;
  if (millis() - lastClimateRefresh < CLIMATE_REFRESH_MS) return;
  lastClimateRefresh = millis();
  readClimate();
  readBattery();
  drawValues();
}
