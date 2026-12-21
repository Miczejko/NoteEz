#pragma once

// UWAGA: usypianie jest OBECNIE WYLACZONE (nigdy nie wywolywane w loop()) - nie dzialalo
// poprawnie na tym rdzeniu (bialy/zamarzniety ekran po wybudzeniu, patrz historia w git log).
// Funkcje zostaly zeby bylo od czego zaczac, jesli ktos bedzie chcial to naprawic.

// ---- TYMCZASOWY TEST DIAGNOSTYCZNY: light sleep zamiast deep sleep ----
void enterLightSleepTest();

// ---- usypia urzadzenie po minucie bezczynnosci; budzi je dotkniecie ekranu (T_IRQ na GPIO3) ----
// quiet = true: pobudka z timera (pomiar w tle) - bez komunikatu na ekranie, wyswietlacz
// nie byl inicjalizowany, a podswietlenie dalej jest "zatrzasniete" na LOW z poprzedniego snu.
// Oprocz dotyku budzi tez timer na nastepny pomiar temperatury (ClimateUpload).
void enterDeepSleep(bool quiet = false);
