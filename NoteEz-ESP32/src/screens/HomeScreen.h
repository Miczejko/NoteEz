#pragma once
#include <Arduino.h>

// ---- panel glowny: ekran startowy z kafelkami (Pogoda / Temperatura / Timer / Notatki / ...) ----
// Notatki nie sa juz pobierane przy starcie - dopiero po wejsciu w kafelek "Notatki".

enum HomeTile { HOME_TILE_WEATHER, HOME_TILE_CLIMATE, HOME_TILE_TIMER, HOME_TILE_NOTES, HOME_TILE_PC, HOME_TILE_NONE };

void renderHome();

// ktory kafelek lezy pod punktem dotyku (HOME_TILE_NONE gdy zaden albo nieaktywny)
HomeTile homeTileAt(int32_t x, int32_t y);

// wywolywane w kazdej iteracji loop() - co CLIMATE_REFRESH_MS odswieza temperature w kafelku
// i baterie w naglowku, rysujac tylko te napisy (bez czyszczenia ekranu, wiec nic nie miga)
void homeTick();
