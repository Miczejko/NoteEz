#pragma once

// ---- usypianie (deep sleep) po bezczynnosci - OBECNIE WYLACZONE w loop(), patrz SleepMode.h ----
// T_IRQ (linia przerwania dotyku z XPT2046, aktywna stanem niskim) - musi byc podpieta pod
// pin z domeny LP-IO, bo tylko takie piny moga wybudzic ESP32-C6 z deep sleep. Na tej plytce
// GPIO0/2/6/7 sa zajete przez magistrale SPI, a GPIO4/5 to piny strappingowe (nie ruszac) -
// GPIO3 to najbezpieczniejszy wolny pin w zakresie 0-7.
#define TIRQ_PIN 3
#define IDLE_SLEEP_MS 60000 // 1 minuta bezczynnosci -> deep sleep

// CS dotyku XPT2046 (musi sie zgadzac z cfg.pin_cs w konfiguracji Touch_XPT2046 w Display.h) -
// trzeba go jawnie trzymac na HIGH w deep sleep, inaczej PENIRQ/T_IRQ przestaje dzialac.
#define TOUCH_CS_PIN 21

// Brzeczyk pasywny (tone()/PWM) - ostatni wolny pin na tej plytce.
#define BUZZER_PIN 23

// Podswietlenie (BLK/LED modulu) przepiete z 3.3V na GPIO10, zeby dalo sie je zgasic
// programowo przed usypianiem. GPIO10 nie koliduje z SPI (0/2/6/7) ani ze strappingiem (4/5),
// wiec jest bezpiecznym wyborem do zwyklego sterowania cyfrowego (nie musi byc pinem LP-IO,
// bo tylko GO/wylaczamy je - nie budzimy sie przez niego).
#define BACKLIGHT_PIN 10

// Ograniczenie poboru pradu przy starcie WiFi (pik pradu radia powodowal brownout/restarty).
// Podswietlenie jest sciemnione (PWM 0-255) na czas laczenia z WiFi, potem wraca na pelna jasnosc.
// Moc nadawania WiFi jest obnizona na stale - jesli zasieg bedzie za maly, wybierz WIFI_POWER_15dBm
// albo wieksza (domyslnie ESP32 ma ok. 20 dBm).
#define BACKLIGHT_DIM_DURING_WIFI 40
#define WIFI_TX_POWER WIFI_POWER_11dBm

// Czujnik temperatury/wilgotnosci SHT40 (I2C bitbangowane, SoftI2C - patrz ClimateSensor.h).
// Biblioteka Wire psula dzielona magistrale SPI dotyku/wyswietlacza (nawet nieuzywana!),
// dlatego I2C jest tu zaimplementowane recznie na zwyklych GPIO, bez Wire.h.
// SCL przeniesiony z GPIO1 na GPIO22 (dawny pin diody, ktora zostala usunieta), zeby zwolnic
// GPIO1 pod pomiar baterii - to jedyny "ADC-owy" wolny pin na tej plytce (ADC1 dziala tylko
// na GPIO0-6, a wszystkie inne z tego zakresu sa juz zajete przez SPI/dotyk/strapping).
#define SHT40_SDA_PIN 11
#define SHT40_SCL_PIN 22

// Pomiar napiecia baterii przez dzielnik rezystorowy (2x rezystor, np. 100k+100k = dzielenie
// przez 2) na GPIO1 (jedyny wolny pin z ADC1 na tej plytce). Patrz Battery.h.
#define BATTERY_ADC_PIN 1
// Odwrotnosc dzielnika napiecia - dla 100k+100k (dzielenie przez 2) to 2.0. Jesli dobierzesz
// inne rezystory, przelicz: BATTERY_DIVIDER_RATIO = (R1+R2) / R2 (R2 to ten od strony GND/ADC).
#define BATTERY_DIVIDER_RATIO 2.0f
// Typowa krzywa rozladowania LiPo 1S - napiecia dla 0% i 100% (przyblizenie liniowe,
// wystarczajace bez dedykowanego "fuel gauge")
#define BATTERY_VOLTAGE_EMPTY 3.0f
#define BATTERY_VOLTAGE_FULL  4.2f

// domyślny host - produkcyjna wersja hostowana (Cloudflare Worker + Azure backend za nim).
// Nadal mozna go nadpisac w portalu WiFiManager (np. na lokalny adres IP:port do testow dev),
// ale po fabrycznym resecie/pierwszej konfiguracji urzadzenie od razu laczy sie z produkcja.
#define DEFAULT_API_HOST "noteez.online"

// przycisk "Odśwież" w prawym górnym rogu (ekran listy; po lewej jest "Wstecz" do panelu)
#define REFRESH_BTN_X 260
#define REFRESH_BTN_Y 0
#define REFRESH_BTN_W 60
#define REFRESH_BTN_H 32

// przycisk "Wstecz" w lewym górnym rogu (ekran szczegółów notatki / timera)
#define BACK_BTN_X 0
#define BACK_BTN_Y 0
#define BACK_BTN_W 70
#define BACK_BTN_H 32

// przyciski przewijania tresci notatki (dol ekranu)
#define SCROLL_UP_BTN_X 200
#define SCROLL_DOWN_BTN_X 260
#define SCROLL_BTN_Y 206
#define SCROLL_BTN_W 55
#define SCROLL_BTN_H 30

// przycisk "Reset WiFi" w lewym dolnym rogu (ekran listy) - celowo maly, bo uzywany bardzo
// rzadko (tylko przy zmianie sieci/sparowania). Przytrzymanie go kasuje zapisane dane WiFi +
// parowanie i wraca do portalu konfiguracyjnego. Wyrownany do rzedu przyciskow scrolla.
#define RESET_BTN_X 4
#define RESET_BTN_Y SCROLL_BTN_Y
#define RESET_BTN_W 46
#define RESET_BTN_H SCROLL_BTN_H
#define RESET_HOLD_MS 2000

// przycisk "Rys." w prawym gornym rogu ekranu szczegolow (zawsze widoczny - otwiera liste rysunkow
// notatki albo napis "Brak rysunkow")
#define DRAWING_BTN_X 270
#define DRAWING_BTN_Y 0
#define DRAWING_BTN_W 50
#define DRAWING_BTN_H 32

// przycisk "Nowy rysunek" w gornym pasku ekranu rysunkow (po prawej, obok "Wstecz"). Pasek ma 32 px
// wysokosci, a przelaczanie rysunkow dotykiem lewej/prawej polowy dziala tylko ponizej paska.
#define DRAW_NEW_BTN_X 224
#define DRAW_NEW_BTN_Y 0
#define DRAW_NEW_BTN_W 92
#define DRAW_NEW_BTN_H 32

// ---- edytor nowego rysunku (SCREEN_DRAW_EDIT, patrz DrawingEditScreen.h) ----
// Limity pamieci (ESP32-C6, ~181 KB wolnej sterty): punkty to int16 x/y (4 B), wiec bufor punktow to
// 800 * 4 = 3.2 KB, a bufor linii 40 * 6 B = 240 B - oba statyczne, bez alokacji w trakcie rysowania.
// Najwiekszy JSON (800 punktow, 40 linii) to ok. 20 KB wysylane jednym POST-em - miesci sie w limicie
// serwera (64 KB) i w jednym String z reserve() obok bufora TLS.
#define DRAW_MAX_STROKES 40
#define DRAW_MAX_POINTS 800
#define DRAW_MIN_POINT_DIST 4   // [px] punkt blizszy niz to od poprzedniego jest odrzucany (probkowanie)
#define DRAW_PEN_UP_MS 80       // brak dotyku krocej niz to nie konczy linii (chwilowe zaniki XPT2046)
#define DRAW_PEN_WIDTH 3        // grubosc kreski [px] - taka sama trafia do strokesJson ("width")
#define DRAW_BTN_DEBOUNCE_MS 250
#define DRAW_POST_TIMEOUT_MS 7000 // timeout polaczenia i odpowiedzi POST rysunku (body wieksze niz w checkboxach)

// pasek narzedzi: wiersz 1 = Anuluj | 5 kolorow | Zapisz, wiersz 2 = Cofnij | Przywroc | Wyczysc
#define DRAW_TOOLBAR_H 56
#define DRAW_ROW_H 28
#define DRAW_COLOR_COUNT 5
#define DRAW_COLOR_X0 74
#define DRAW_COLOR_PITCH 36
#define DRAW_COLOR_W 32
#define DRAW_CANCEL_BTN_W 64
#define DRAW_SAVE_BTN_X 256
#define DRAW_SAVE_BTN_W 64
#define DRAW_UNDO_BTN_X 0
#define DRAW_REDO_BTN_X 108
#define DRAW_CLEAR_BTN_X 216
#define DRAW_ROW2_BTN_W 104

// obszar rysowania (biale tlo, pod paskiem) i pasek statusu pod nim; wspolrzedne kresek zapisujemy
// wzgledem lewego-gornego rogu obszaru, a canvasWidth/canvasHeight w JSON to jego rozmiar
#define DRAW_AREA_X 0
#define DRAW_AREA_Y DRAW_TOOLBAR_H
#define DRAW_AREA_W 320
#define DRAW_AREA_H 172
#define DRAW_STATUS_Y (DRAW_AREA_Y + DRAW_AREA_H)
#define DRAW_STATUS_H 12

// ---- panel glowny (HomeScreen): siatka kafelkow 3x2 ----
#define HOME_GRID_TOP 40
#define HOME_GRID_MARGIN 8
#define HOME_TILE_GAP 8
#define HOME_TILE_H 74
#define HOME_COLS 3
#define HOME_ROWS 2

// ---- ekran temperatury (ClimateScreen) ----
#define CLIMATE_REFRESH_MS 1000 // co ile odczytujemy SHT40 i przerysowujemy wartosci
#define CLIMATE_IDLE_SLEEP_MS 300000

// ---- wysylka pomiarow do API (ClimateUpload) ----
// pomiar co 10 min (bez WiFi, ulamek sekundy), wysylka paczki 6 pomiarow = co godzine
#define CLIMATE_SAMPLE_INTERVAL_S 600
#define CLIMATE_SAMPLES_PER_UPLOAD 6
#define CLIMATE_BUFFER_MAX 48                 // bufor w pamieci RTC; gdy pelny - wypada najstarszy pomiar
#define CLIMATE_WIFI_CONNECT_TIMEOUT_MS 8000  // pobudka z timera: dluzej nie czekamy na WiFi (lacznie)
#define CLIMATE_WIFI_FAST_TIMEOUT_MS 2500     // limit szybkiego laczenia (kanal+BSSID), potem pelne laczenie
#define CLIMATE_UPLOAD_TIMEOUT_MS 6000 // na ekranie klimatu usypiamy dopiero po 5 min (zamiast IDLE_SLEEP_MS)

#define MAX_NOTES 20

#define LIST_START_Y 54
#define LIST_ROW_HEIGHT 44
#define LIST_CONTENT_BOTTOM 200 // ponizej tego zaczynaja sie przyciski scrolla listy

#define DETAIL_CONTENT_TOP 40
#define DETAIL_CONTENT_BOTTOM 200 // ponizej tego zaczynaja sie przyciski scrolla

// Tekst notatki: font wbudowany 6x8 skalowany x1.5 -> znak 9x12 px (dawniej 6x8 przy skali 1).
// Wiersz 16 px = 10 linii na strone (dawniej 11 linii po 14 px).
#define DETAIL_TEXT_SCALE 1.5f
#define DETAIL_CHAR_W 9
#define DETAIL_LINE_HEIGHT 16
#define DETAIL_MARGIN_X 10

// Checkbox (task) w tresci notatki: kwadrat 14 px + odstep, tekst zawiniety z wcieciem.
// Cala "kolumna" taska (min. DETAIL_TASK_MIN_LINES wierszy = 32 px) jest obszarem dotyku,
// wiec jednoliniowy task dostaje dodatkowy pusty wiersz - kompromis: 5 jednoliniowych taskow
// albo 10 linii zwyklego tekstu na strone.
#define DETAIL_TASK_BOX 14
#define DETAIL_TASK_INDENT 20
#define DETAIL_TASK_MIN_LINES 2
#define TASK_PUT_TIMEOUT_MS 4500 // timeout polaczenia i odpowiedzi PUT zmiany checkboxa

// ---- ekran pogody (Open-Meteo, https://open-meteo.com - bez klucza API) ----
// Na sztywno Bialystok - docelowo do wyboru w portalu konfiguracyjnym WiFi
#define WEATHER_LAT "53.1325"
#define WEATHER_LON "23.1688"
#define WEATHER_FORECAST_DAYS 4 // dzisiaj + 3 dni w przod
#define WEATHER_HOURS_PER_DAY 24
#define MAX_WEATHER_ENTRIES (WEATHER_FORECAST_DAYS * WEATHER_HOURS_PER_DAY)

// przycisk "Odswiez" na ekranie pogody (ta sama pozycja co przycisk "Rysunek" na ekranie
// szczegolow notatki - ekrany sie nie nakladaja, wiec bezpiecznie recyklingujemy geometrie)
#define WEATHER_REFRESH_BTN_X DRAWING_BTN_X
#define WEATHER_REFRESH_BTN_Y DRAWING_BTN_Y
#define WEATHER_REFRESH_BTN_W DRAWING_BTN_W
#define WEATHER_REFRESH_BTN_H DRAWING_BTN_H

// nawigacja dnia (strzalki < / > wokol etykiety "Dzis" / "Jutro" / daty)
#define WEATHER_DAY_NAV_Y 34
#define WEATHER_DAY_NAV_H 22
#define WEATHER_DAY_PREV_BTN_X 4
#define WEATHER_DAY_PREV_BTN_W 34
#define WEATHER_DAY_NEXT_BTN_X 282
#define WEATHER_DAY_NEXT_BTN_W 34

#define WEATHER_CLIMATE_Y 62

// okno godzinowe wykresow: 13 punktow (np. 06:00-18:00), przesuwane o 3 h w zakresie 0-23
#define WEATHER_WINDOW_HOURS 12          // rozpietosc okna (13 punktow: start..start+12)
#define WEATHER_WINDOW_DEFAULT_START 6   // domyslnie 06:00-18:00 (dzien aktywny + szczyt temp.)
#define WEATHER_WINDOW_STEP 3
#define WEATHER_WINDOW_MAX_START (23 - WEATHER_WINDOW_HOURS)

// geometria wykresow (320x240, rysowane prymitywami, bez sprite'a)
#define WEATHER_CHART_X0 34              // lewa krawedz pola wykresu (miejsce na podpisy osi Y)
#define WEATHER_CHART_X1 306             // prawa krawedz pola wykresu
#define WEATHER_TEMP_TITLE_Y 74
#define WEATHER_TEMP_TOP 84
#define WEATHER_TEMP_BOTTOM 128
#define WEATHER_PRECIP_TITLE_Y 134
#define WEATHER_PRECIP_TOP 144
#define WEATHER_PRECIP_BOTTOM 182
#define WEATHER_XLABEL_Y 186
#define WEATHER_TEMP_MIN_SPAN 4          // minimalny zakres osi temperatury [C]
#define WEATHER_PRECIP_MIN_AXIS 2        // minimalny zakres osi opadow [mm]

// ---- ekran timera (minutnik, patrz TimerScreen.h) ----
#define TIMER_MIN_MINUTES 1
#define TIMER_MAX_MINUTES 90
#define TIMER_DEFAULT_MINUTES 5

// przyciski -/+ do wyboru liczby minut (ekran ustawiania timera)
// "NN min" w rozmiarze 4 ma do 144 px (x 88..232) - przyciski odsuniete, zeby zostal odstep ~18 px
#define TIMER_SETUP_MINUS_X 20
#define TIMER_SETUP_PLUS_X 250
#define TIMER_SETUP_ADJ_Y 90
#define TIMER_SETUP_ADJ_W 50
#define TIMER_SETUP_ADJ_H 50

// przycisk "Start" (ustawianie) / "OK" (po zakonczeniu odliczania) - ta sama geometria,
// bo oba ekrany sie nie nakladaja w czasie
#define TIMER_START_BTN_X 100
#define TIMER_START_BTN_Y 180
#define TIMER_START_BTN_W 120
#define TIMER_START_BTN_H 42

// przyciski "Pauza"/"Wznow" i "Reset" (ekran odliczania)
#define TIMER_PAUSE_BTN_X 50
#define TIMER_PAUSE_BTN_Y 180
#define TIMER_PAUSE_BTN_W 100
#define TIMER_PAUSE_BTN_H 42

#define TIMER_RESET_BTN_X 170
#define TIMER_RESET_BTN_Y 180
#define TIMER_RESET_BTN_W 100
#define TIMER_RESET_BTN_H 42
