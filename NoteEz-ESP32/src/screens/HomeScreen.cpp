#include "HomeScreen.h"
#include "../display/Display.h"
#include "../Colors.h"
#include "../../Config.h"
#include "../State.h"
#include "../UiHelpers.h"
#include "../sensors/ClimateSensor.h"
#include "../battery/Battery.h"

struct TileDef {
  const char* label;
  const char* subtitle; // nullptr = kafelek pokazuje dane na zywo (temperatura)
  bool enabled;
};

// kolejnosc = kolejnosc w siatce (wierszami) i wartosci enum HomeTile
static const TileDef TILES[] = {
  { "Pogoda",      "prognoza",  true  },
  { "Temperatura", nullptr,     true  },
  { "Timer",       "minutnik",  true  },
  { "Notatki",     "z serwera", true  },
  { "PC",          "wkrotce",   false },
};
static const int TILE_COUNT = sizeof(TILES) / sizeof(TILES[0]);

static unsigned long lastHomeRefresh = 0;

static int tileW() {
  return (display.width() - 2 * HOME_GRID_MARGIN - (HOME_COLS - 1) * HOME_TILE_GAP) / HOME_COLS;
}

static void tileRect(int i, int& x, int& y, int& w, int& h) {
  w = tileW();
  h = HOME_TILE_H;
  x = HOME_GRID_MARGIN + (i % HOME_COLS) * (w + HOME_TILE_GAP);
  y = HOME_GRID_TOP + (i / HOME_COLS) * (h + HOME_TILE_GAP);
}

static uint16_t tileAccent(int i) {
  switch (i) {
    case HOME_TILE_WEATHER: return COLOR_SECONDARY;
    case HOME_TILE_CLIMATE: return COLOR_ACCENT_MINT;
    case HOME_TILE_TIMER:   return COLOR_PRIMARY;
    case HOME_TILE_NOTES:   return COLOR_BRIGHT_TEXT;
    default:                return COLOR_BORDER;
  }
}

// tekst tylko z tlem (setTextColor(fg, bg)) - nadpisuje stare znaki w miejscu, bez fillRect,
// wiec odswiezenie nie miga. Wartosc ma stala szerokosc (padding spacjami).
static void drawClimateTileValue() {
  int x, y, w, h;
  tileRect(HOME_TILE_CLIMATE, x, y, w, h);
  char buf[12];
  if (sht4Ready && !isnan(currentTempC)) {
    snprintf(buf, sizeof(buf), "%5.1fC", currentTempC);
  } else {
    snprintf(buf, sizeof(buf), "  --  ");
  }
  display.setTextSize(2);
  display.setTextColor(COLOR_ACCENT_MINT, COLOR_CARD_GREY);
  display.setCursor(x + (w - 6 * 12) / 2, y + 44);
  display.print(buf);

  if (sht4Ready && !isnan(currentHumidityPct)) {
    snprintf(buf, sizeof(buf), "wilg. %3.0f%%", currentHumidityPct);
  } else {
    snprintf(buf, sizeof(buf), "           ");
  }
  display.setTextSize(1);
  display.setTextColor(COLOR_TEXT_MUTED, COLOR_CARD_GREY);
  display.setCursor(x + (w - 11 * 6) / 2, y + 62);
  display.print(buf);
}

static void drawBatteryHeader() {
  char buf[12];
  snprintf(buf, sizeof(buf), "Bat %3d%%", batteryPercent);
  display.setTextSize(1);
  display.setTextColor(batteryPercent <= 15 ? COLOR_DANGER : COLOR_TEXT_MUTED, COLOR_BG);
  display.setCursor(display.width() - 8 - 8 * 6, 14);
  display.print(buf);
}

void renderHome() {
  currentScreen = SCREEN_HOME;
  readClimate();
  readBattery();
  lastHomeRefresh = millis();

  display.fillScreen(COLOR_BG);
  display.setTextColor(COLOR_BRIGHT_TEXT);
  display.setTextSize(2);
  display.setCursor(HOME_GRID_MARGIN, 10);
  display.print("NoteEz");
  drawBatteryHeader();

  for (int i = 0; i < TILE_COUNT; i++) {
    int x, y, w, h;
    tileRect(i, x, y, w, h);
    const TileDef& t = TILES[i];
    uint16_t bg = t.enabled ? COLOR_CARD_GREY : COLOR_SURFACE;

    display.fillRoundRect(x, y, w, h, 8, bg);
    display.drawRoundRect(x, y, w, h, 8, COLOR_BORDER);
    display.fillRoundRect(x + 10, y + 8, w - 20, 4, 2, tileAccent(i)); // pasek akcentu

    // tytul: rozmiar 2 jesli sie miesci, inaczej 1 ("Temperatura" ma 11 znakow)
    int len = strlen(t.label);
    int size = (len * 12 <= w - 8) ? 2 : 1;
    display.setTextSize(size);
    display.setTextColor(t.enabled ? COLOR_BRIGHT_TEXT : COLOR_TEXT_MUTED);
    display.setCursor(x + (w - len * 6 * size) / 2, y + (size == 2 ? 22 : 26));
    display.print(t.label);

    if (t.subtitle) {
      display.setTextSize(1);
      display.setTextColor(COLOR_TEXT_MUTED);
      display.setCursor(x + (w - (int)strlen(t.subtitle) * 6) / 2, y + 52);
      display.print(t.subtitle);
    }
  }
  drawClimateTileValue();

  if (apiKey.length() == 0) {
    display.setTextSize(1);
    display.setTextColor(COLOR_TEXT_MUTED);
    display.setCursor(60, RESET_BTN_Y + RESET_BTN_H / 2 - 4);
    display.print("Urzadzenie niesparowane");
  }
  drawResetButton(); // przytrzymanie 2 s = reset WiFi i parowania (obsluga w loop())
}

HomeTile homeTileAt(int32_t px, int32_t py) {
  for (int i = 0; i < TILE_COUNT; i++) {
    int x, y, w, h;
    tileRect(i, x, y, w, h);
    if (TILES[i].enabled && pointInRect(px, py, x, y, w, h)) return (HomeTile)i;
  }
  return HOME_TILE_NONE;
}

void homeTick() {
  if (currentScreen != SCREEN_HOME) return;
  if (millis() - lastHomeRefresh < CLIMATE_REFRESH_MS) return;
  lastHomeRefresh = millis();
  readClimate();
  readBattery();
  drawClimateTileValue();
  drawBatteryHeader();
}
