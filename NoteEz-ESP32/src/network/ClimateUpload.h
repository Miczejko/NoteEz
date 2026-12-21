#pragma once
#include <Arduino.h>

// ---- okresowe pomiary SHT40 + wysylka do API (POST /api/device-climate/readings) ----
// Pomiary trzymane sa w buforze w pamieci RTC (przetrwa deep sleep, ginie przy resecie/odlaczeniu
// zasilania). Co CLIMATE_SAMPLE_INTERVAL_S robimy pomiar, a gdy w buforze jest
// CLIMATE_SAMPLES_PER_UPLOAD pomiarow - wysylamy cala paczke. ESP nie zna aktualnej godziny,
// wiec kazdy pomiar idzie jako "ageSeconds" (ile sekund temu), serwer sam liczy z tego czas.
//
// Zegar: gettimeofday() na ESP32 liczy dalej w deep sleepie (timer RTC), wiec roznice czasu
// miedzy pobudkami sa poprawne. Po resecie zegar startuje od 0 razem z wyczyszczonym buforem.

// Wywolac jako pierwsza rzecz w setup() - zapamietuje czas RTC z poczatku pobudki
// (patrz komentarz przy nowS() w .cpp).
void climateClockInit();

// Wywolac w setup() zaraz po starcie, gdy przyczyna pobudki to timer: robi pomiar, w razie
// potrzeby laczy sie z WiFi i wysyla paczke, po czym od razu usypia - bez ekranu i podswietlenia.
// Nie wraca.
void climateTimerWake();

// Wywolywane w loop() gdy urzadzenie jest wybudzone: robi pomiar gdy przyszla pora i wysyla
// paczke, jesli WiFi jest polaczone (blokuje na czas requestu, ~1 s).
void climateUploadTick();

// ---- diagnostyka ostatniej wysylki (napis na ekranie klimatu) ----
enum WifiDiagMode : uint8_t {
  WIFI_DIAG_NONE,
  WIFI_DIAG_ALREADY,  // wysylka z loop() - WiFi juz bylo polaczone
  WIFI_DIAG_FAST,     // pobudka z timera, szybkie laczenie (kanal+BSSID) sie udalo
  WIFI_DIAG_FALLBACK, // szybkie laczenie nieudane -> pelne laczenie
  WIFI_DIAG_FULL,     // pelne laczenie (brak zapamietanego kanalu, np. pierwsza pobudka po resecie)
};

struct ClimateUploadDiag {
  int httpStatus;     // kod HTTP albo ujemny blad HTTPClient (np. -1 = brak polaczenia)
  uint16_t wifiMs;    // czas laczenia z WiFi w tej pobudce (0 dla WIFI_DIAG_ALREADY)
  uint8_t wifiMode;   // WifiDiagMode
  uint32_t secondsAgo;
};

// false = od resetu nie bylo jeszcze zadnej proby wysylki
bool climateLastUploadInfo(ClimateUploadDiag& out);

// Ile sekund do nastepnego pomiaru - do ustawienia timera wybudzenia przed deep sleepem.
uint32_t climateSecondsUntilNextSample();
