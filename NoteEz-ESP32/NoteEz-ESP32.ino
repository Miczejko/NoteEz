#include <WiFiManager.h>   // https://github.com/tzapu/WiFiManager
#include <Preferences.h>
#include <esp_sleep.h>
#include <driver/gpio.h>

#include "Config.h"
#include "src/Colors.h"
#include "src/display/Display.h"
#include "src/State.h"
#include "src/UiHelpers.h"
#include "src/network/WifiPairing.h"
#include "src/network/ClimateUpload.h"
#include "src/SleepMode.h"
#include "src/screens/HomeScreen.h"
#include "src/screens/ClimateScreen.h"
#include "src/screens/NotesScreen.h"
#include "src/screens/NoteDetailScreen.h"
#include "src/screens/DrawingScreen.h"
#include "src/screens/DrawingEditScreen.h"
#include "src/sensors/ClimateSensor.h"
#include "src/screens/WeatherScreen.h"
#include "src/screens/TimerScreen.h"
#include "src/buzzer/Buzzer.h"

void setup() {
  climateClockInit(); // przed czymkolwiek innym - czas RTC z poczatku pobudki (ClimateUpload.h)
  Serial.begin(115200);
  delay(200); // czas dla monitora Serial, zeby zdazyl sie podlaczyc po restarcie z deep sleep

  // Diagnostyka: pokazuje czy ten start to powrot z deep sleep (i przez co), czy zwykly reset/wgranie.
  // ESP_SLEEP_WAKEUP_GPIO (touch zadzialal) / ESP_SLEEP_WAKEUP_UNDEFINED (zwykly reset/power-on).
  esp_sleep_wakeup_cause_t wakeupCause = esp_sleep_get_wakeup_cause();
  Serial.printf("[boot] przyczyna wybudzenia: %d\n", (int)wakeupCause);
  // Diagnostyka restartow: 15 (ESP_RST_BROWNOUT) = spadek napiecia zasilania
  Serial.printf("[boot] przyczyna resetu: %d (1=power-on, 3=SW, 4=panic, 15=brownout)\n", (int)esp_reset_reason());

  // Pobudka z timera = tylko pomiar temperatury (+ ewentualna wysylka) w tle i z powrotem spac.
  // Celowo PRZED zwolnieniem gpio_hold podswietlenia i inicjalizacja ekranu - ekran zostaje zgaszony.
  if (wakeupCause == ESP_SLEEP_WAKEUP_TIMER) {
    climateTimerWake(); // nie wraca
  }

  initBuzzer();
  if (wakeupCause == ESP_SLEEP_WAKEUP_GPIO) {
    buzzWake(); // wybudzenie dotykiem z deep sleep
  }

  // Zwalnia "zatrzask" (gpio_hold) z ewentualnego poprzedniego deep sleep i wlacza
  // podswietlenie na nowo - bez tego pin zostalby zablokowany na stanie niskim z ostatniego snu.
  gpio_hold_dis((gpio_num_t)BACKLIGHT_PIN);
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);

  // To samo dla CS dotyku - inaczej pozostalby "zatrzasniety" na HIGH i LovyanGFX nie moglby
  // nim sterowac (pin_cs w konfiguracji Touch_XPT2046 w Display.h musi miec pelna kontrole).
  gpio_hold_dis((gpio_num_t)TOUCH_CS_PIN);


  // TYMCZASOWA DIAGNOSTYKA: konfigurujemy T_IRQ od razu przy starcie (nie dopiero przed
  // usnieciem), zeby test w loop() mial wiarygodny, zdefiniowany odczyt od pierwszej sekundy.
  pinMode(TIRQ_PIN, INPUT_PULLUP);

  display.init();
  display.setRotation(1);
  display.fillScreen(COLOR_BG);

  // kalibracja dotyku (jak w oryginalnym szkicu)
  uint16_t calData[8] = {3826, 308, 3886, 3793, 361, 252, 359, 3741};
  display.setTouchCalibrate(calData);

  // Bitbangowane I2C (SoftI2C) - celowo bez biblioteki Wire, ktora psula dotyk na tej plytce.
  initClimateSensor();

  prefs.begin("noteez", false);
  apiKey = prefs.getString("apiKey", "");
  apiHost = normalizeHost(prefs.getString("apiHost", DEFAULT_API_HOST));

  showMessage("Laczenie z WiFi...", "");

  // --- WiFiManager: pola dodatkowe w portalu konfiguracyjnym ---
  // kod parowania wygenerowany w apce Vue (zakladka Urzadzenia -> Sparuj urzadzenie)
  pairingCodeParam = new WiFiManagerParameter("code", "Kod parowania z apki Vue", "", 8);
  // domyslnie produkcja (noteez.online, https); mozna nadpisac lokalnym adresem IP:port (http) do testow dev
  apiHostParam = new WiFiManagerParameter("host", "Adres serwera (domena lub IP:port)", apiHost.c_str(), 40);

  wm.addParameter(pairingCodeParam);
  wm.addParameter(apiHostParam);
  wm.setAPCallback(configModeCallback);
  wm.setConfigPortalTimeout(180); // po 3 min bez konfiguracji restart i kolejna proba

  // Mniejszy pobor pradu przy starcie radia: sciemnione podswietlenie + nizsza moc nadawania.
  analogWrite(BACKLIGHT_PIN, BACKLIGHT_DIM_DURING_WIFI);
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_TX_POWER);
  delay(100); // chwila na ustabilizowanie zasilania po wlaczeniu radia

  bool connected = wm.autoConnect("Notatnik-ESP32");

  // przywrocenie pelnego podswietlenia (pinMode odlacza PWM, dalej zwykle sterowanie cyfrowe)
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);

  if (!connected) {
    buzzError();
    showMessage("Brak polaczenia", "Restart za 3s...", COLOR_DANGER);
    delay(3000);
    ESP.restart();
  }

  // WiFiManager po konfiguracji przez portal (AP) czasem zostawia urzadzenie w trybie
  // WIFI_AP_STA (softAP + stacja jednoczesnie), co potrafi psuc wychodzace polaczenia
  // HTTPClient (blad -1 "connection refused") mimo ze sieć jest ok. Wymuszamy czysty tryb STA.
  WiFi.mode(WIFI_STA);
  delay(200);

  // host mogl zostac zmieniony w portalu konfiguracyjnym
  String hostFromPortal = normalizeHost(String(apiHostParam->getValue()));
  if (hostFromPortal.length() > 0) {
    apiHost = hostFromPortal;
  }
  Serial.println("apiHost: " + apiHost);

  showMessage("Polaczono!", WiFi.localIP().toString().c_str(), COLOR_ACCENT_MINT);
  delay(300);

  // jesli w portalu wpisano kod parowania - sparuj urzadzenie zanim wejdziemy do glownego ekranu
  String enteredCode = String(pairingCodeParam->getValue());
  if (enteredCode.length() > 0) {
    claimDevice(enteredCode);
  } else if (apiKey.length() == 0) {
    buzzError();
    showMessage("Brak parowania", "Uzyj portalu WiFi, by wpisac kod", COLOR_DANGER);
    delay(3000);
  }

  // start na panelu glownym - notatki pobierane dopiero po wejsciu w kafelek "Notatki"
  renderHome();

  lastActivityMillis = millis(); // liczy sie tez czas od ostatniego uzycia przed usypianiem
}

void loop() {
  int32_t x, y;
  static uint32_t resetTouchStart = 0;
  static uint32_t lastScrollTap = 0;
  static bool touchReleased = true; // true tylko dopoki palec byl uniesiony od ostatniej petli

  bool touched = display.getTouch(&x, &y);

  // odswieza odliczanie minutnika raz na sekunde i wykrywa jego koniec - niezaleznie od dotyku,
  // wiec MM:SS na ekranie faktycznie leci do zera bez interakcji uzytkownika
  timerTick();
  // temperatura na panelu/ekranie klimatu co CLIMATE_REFRESH_MS (rysuje tylko liczby)
  homeTick();
  climateTick();
  // okresowy pomiar + wysylka do API rowniez wtedy, gdy urzadzenie jest wybudzone
  climateUploadTick();

  if (!touched) {
    resetTouchStart = 0;
    touchReleased = true;
    // edytor rysunku: po krotkiej przerwie w dotyku (DRAW_PEN_UP_MS) zatwierdza biezaca linie
    if (currentScreen == SCREEN_DRAW_EDIT) drawEditPenUpTick();
    // Light sleep test wypadl dobrze (patrz historia w git) - docelowy tryb to deep sleep,
    // bo oszczedza duzo wiecej energii (restartuje caly chip zamiast trzymac go w stanie
    // wstrzymania). Po wybudzeniu kod wraca do setup() od zera - display.init() sam zajmuje
    // sie poprawna inicjalizacja/timingiem panelu, wiec nie potrzeba tu dodatkowego delay()
    // jak w tescie light sleep (tam byl display.wakeup(), nie pelna reinicjalizacja).
    // Usypianie zablokowane, gdy minutnik aktywnie odlicza, oraz po alarmie az do kliknięcia
    // "OK" (TIMER_DONE) - inaczej ekran zgaslby zaraz po melodii, zanim ktokolwiek go zobaczy.
    bool timerBlocksSleep = (timerPhase == TIMER_RUNNING || timerPhase == TIMER_DONE);
    // ekran klimatu sluzy do patrzenia bez dotykania, wiec tam usypiamy pozniej
    unsigned long idleLimit = (currentScreen == SCREEN_CLIMATE) ? CLIMATE_IDLE_SLEEP_MS : IDLE_SLEEP_MS;
    if (millis() - lastActivityMillis > idleLimit && !timerBlocksSleep) {
      enterDeepSleep();
    }
    delay(20);
    return;
  }

  lastActivityMillis = millis();

  // "swieze" dotkniecie = pierwsza petla po uniesieniu palca. Przytrzymany palec (albo palec
  // z poprzedniego ekranu, np. po wejsciu do notatki) nie przelacza checkboxow wielokrotnie.
  bool freshTouch = touchReleased;
  touchReleased = false;

  if (currentScreen == SCREEN_HOME) {
    if (pointInRect(x, y, RESET_BTN_X, RESET_BTN_Y, RESET_BTN_W, RESET_BTN_H)) {
      if (resetTouchStart == 0) resetTouchStart = millis();
      if (millis() - resetTouchStart >= RESET_HOLD_MS) {
        resetWifiAndPairing();
      }
      delay(20);
      return;
    }
    resetTouchStart = 0;

    if (!freshTouch) return; // palec przeniesiony z poprzedniego ekranu nie otwiera kafelka

    switch (homeTileAt(x, y)) {
      case HOME_TILE_WEATHER: fetchWeather(); break;
      case HOME_TILE_CLIMATE: renderClimateScreen(); break;
      case HOME_TILE_TIMER:
        // jesli minutnik juz odlicza/jest zapauzowany, wracamy do tego widoku zamiast resetowac
        // go do ekranu wyboru minut
        if (timerPhase == TIMER_RUNNING) renderTimerRunning();
        else if (timerPhase == TIMER_PAUSED) renderTimerPaused();
        else renderTimerSetup();
        break;
      case HOME_TILE_NOTES: fetchNotesLite(); break;
      default: return;
    }
    delay(300); // debounce
    return;
  } else if (currentScreen == SCREEN_CLIMATE) {
    if (pointInRect(x, y, BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H)) {
      renderHome();
      delay(300); // debounce
    }
    return;
  } else if (currentScreen == SCREEN_LIST) {
    if (pointInRect(x, y, BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H)) {
      renderHome();
      delay(300); // debounce
      return;
    }

    if (pointInRect(x, y, REFRESH_BTN_X, REFRESH_BTN_Y, REFRESH_BTN_W, REFRESH_BTN_H)) {
      fetchNotesLite();
      delay(300); // debounce
      return;
    }

    if (millis() - lastScrollTap > 180) { // debounce przewijania, ale pozwala trzymac palec
      if (pointInRect(x, y, SCROLL_UP_BTN_X, SCROLL_BTN_Y, SCROLL_BTN_W, SCROLL_BTN_H)) {
        scrollList(-1);
        lastScrollTap = millis();
        return;
      } else if (pointInRect(x, y, SCROLL_DOWN_BTN_X, SCROLL_BTN_Y, SCROLL_BTN_W, SCROLL_BTN_H)) {
        scrollList(1);
        lastScrollTap = millis();
        return;
      }
    }

    // dotkniecie wiersza notatki (karty z ramka) -> szczegoly
    if (y >= LIST_START_Y && y < LIST_CONTENT_BOTTOM) {
      int rowInPage = (y - LIST_START_Y) / LIST_ROW_HEIGHT;
      int index = listScrollRow + rowInPage;
      if (rowInPage < listRowsPerPage() && index < notesCount) {
        selectNote(index);
        delay(300); // debounce
        return;
      }
    }
  } else if (currentScreen == SCREEN_DETAIL) {
    if (pointInRect(x, y, BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H)) {
      renderNotesList();
      delay(300); // debounce
      return;
    }

    if (pointInRect(x, y, DRAWING_BTN_X, DRAWING_BTN_Y, DRAWING_BTN_W, DRAWING_BTN_H)) {
      detailDrawingIndex = 0;
      renderDrawingScreen(detailDrawingIndex);
      delay(300); // debounce
      return;
    }

    if (millis() - lastScrollTap > 180) { // debounce przewijania, ale pozwala trzymac palec
      if (pointInRect(x, y, SCROLL_UP_BTN_X, SCROLL_BTN_Y, SCROLL_BTN_W, SCROLL_BTN_H)) {
        scrollDetail(-detailLinesPerPage() / 2 - 1);
        lastScrollTap = millis();
      } else if (pointInRect(x, y, SCROLL_DOWN_BTN_X, SCROLL_BTN_Y, SCROLL_BTN_W, SCROLL_BTN_H)) {
        scrollDetail(detailLinesPerPage() / 2 + 1);
        lastScrollTap = millis();
      }
    }

    // obszar tresci (nad przyciskami gora/dol, pod paskiem Wstecz/Rys.) - dotkniecie checkboxa
    if (freshTouch && y >= DETAIL_CONTENT_TOP && y < DETAIL_CONTENT_BOTTOM) {
      tapDetailContent(y);
      delay(200); // debounce
      return;
    }
  } else if (currentScreen == SCREEN_WEATHER) {
    if (pointInRect(x, y, BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H)) {
      renderHome();
      delay(300); // debounce
      return;
    }

    if (pointInRect(x, y, WEATHER_REFRESH_BTN_X, WEATHER_REFRESH_BTN_Y, WEATHER_REFRESH_BTN_W, WEATHER_REFRESH_BTN_H)) {
      fetchWeather();
      delay(300); // debounce
      return;
    }

    if (pointInRect(x, y, WEATHER_DAY_PREV_BTN_X, WEATHER_DAY_NAV_Y, WEATHER_DAY_PREV_BTN_W, WEATHER_DAY_NAV_H)) {
      changeWeatherDay(-1);
      delay(250); // debounce
      return;
    }

    if (pointInRect(x, y, WEATHER_DAY_NEXT_BTN_X, WEATHER_DAY_NAV_Y, WEATHER_DAY_PREV_BTN_W, WEATHER_DAY_NAV_H)) {
      changeWeatherDay(1);
      delay(250); // debounce
      return;
    }

    if (millis() - lastScrollTap > 180) { // debounce przewijania, ale pozwala trzymac palec
      if (pointInRect(x, y, SCROLL_UP_BTN_X, SCROLL_BTN_Y, SCROLL_BTN_W, SCROLL_BTN_H)) {
        shiftWeatherWindow(-WEATHER_WINDOW_STEP);
        lastScrollTap = millis();
      } else if (pointInRect(x, y, SCROLL_DOWN_BTN_X, SCROLL_BTN_Y, SCROLL_BTN_W, SCROLL_BTN_H)) {
        shiftWeatherWindow(WEATHER_WINDOW_STEP);
        lastScrollTap = millis();
      }
    }
  } else if (currentScreen == SCREEN_TIMER) {
    if (timerPhase == TIMER_SETUP) {
      if (pointInRect(x, y, BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H)) {
        renderHome();
        delay(300); // debounce
        return;
      }
      if (pointInRect(x, y, TIMER_SETUP_MINUS_X, TIMER_SETUP_ADJ_Y, TIMER_SETUP_ADJ_W, TIMER_SETUP_ADJ_H)) {
        adjustTimerMinutes(-1);
        delay(200); // debounce
        return;
      }
      if (pointInRect(x, y, TIMER_SETUP_PLUS_X, TIMER_SETUP_ADJ_Y, TIMER_SETUP_ADJ_W, TIMER_SETUP_ADJ_H)) {
        adjustTimerMinutes(1);
        delay(200); // debounce
        return;
      }
      if (pointInRect(x, y, TIMER_START_BTN_X, TIMER_START_BTN_Y, TIMER_START_BTN_W, TIMER_START_BTN_H)) {
        startTimer();
        delay(300); // debounce
        return;
      }
    } else if (timerPhase == TIMER_RUNNING) {
      // celowo brak przycisku "Wstecz" - dopoki minutnik dziala, trzeba go zapauzowac
      // albo zresetowac, zeby wyjsc (patrz odpowiedz w rozmowie o blokadzie usypiania)
      if (pointInRect(x, y, TIMER_PAUSE_BTN_X, TIMER_PAUSE_BTN_Y, TIMER_PAUSE_BTN_W, TIMER_PAUSE_BTN_H)) {
        pauseTimer();
        delay(300); // debounce
        return;
      }
      if (pointInRect(x, y, TIMER_RESET_BTN_X, TIMER_RESET_BTN_Y, TIMER_RESET_BTN_W, TIMER_RESET_BTN_H)) {
        resetTimer();
        delay(300); // debounce
        return;
      }
    } else if (timerPhase == TIMER_PAUSED) {
      if (pointInRect(x, y, TIMER_PAUSE_BTN_X, TIMER_PAUSE_BTN_Y, TIMER_PAUSE_BTN_W, TIMER_PAUSE_BTN_H)) {
        resumeTimer();
        delay(300); // debounce
        return;
      }
      if (pointInRect(x, y, TIMER_RESET_BTN_X, TIMER_RESET_BTN_Y, TIMER_RESET_BTN_W, TIMER_RESET_BTN_H)) {
        resetTimer();
        delay(300); // debounce
        return;
      }
    } else { // TIMER_DONE
      if (pointInRect(x, y, TIMER_START_BTN_X, TIMER_START_BTN_Y, TIMER_START_BTN_W, TIMER_START_BTN_H)) {
        renderTimerSetup();
        delay(300); // debounce
        return;
      }
    }
  } else if (currentScreen == SCREEN_DRAW_EDIT) {
    // celowo bez delay() po dotyku - kreski musza byc probkowane z pelna czestotliwoscia petli;
    // debounce przyciskow jest wewnatrz drawEditTouch (DRAW_BTN_DEBOUNCE_MS)
    drawEditTouch(x, y, freshTouch);
  } else { // SCREEN_DRAWING
    if (pointInRect(x, y, BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H)) {
      renderNoteDetail();
      delay(300); // debounce
      return;
    }

    if (pointInRect(x, y, DRAW_NEW_BTN_X, DRAW_NEW_BTN_Y, DRAW_NEW_BTN_W, DRAW_NEW_BTN_H)) {
      openDrawingEditor();
      delay(300); // debounce
      return;
    }

    int drawingCount = detailDoc["drawings"].as<JsonArray>().size();
    if (drawingCount > 1 && y > BACK_BTN_H && millis() - lastScrollTap > 300) {
      // dotkniecie lewej/prawej polowy ekranu (ponizej gornego paska) przelacza rysunek
      detailDrawingIndex = (x < display.width() / 2)
        ? (detailDrawingIndex - 1 + drawingCount) % drawingCount
        : (detailDrawingIndex + 1) % drawingCount;
      renderDrawingScreen(detailDrawingIndex);
      lastScrollTap = millis();
    }
  }
}
