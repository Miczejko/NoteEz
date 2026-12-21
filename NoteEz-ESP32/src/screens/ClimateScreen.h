#pragma once

// ---- ekran temperatury/wilgotnosci z SHT40 na zywo ----
// Tlo, karty i podpisy rysowane raz (renderClimateScreen), potem co CLIMATE_REFRESH_MS
// przerysowywane sa tylko liczby - bez fillScreen, wiec ekran nie miga i nie trzeba
// niczego pobierac z serwera.

void renderClimateScreen();

// wywolywane w kazdej iteracji loop(); no-op poza ekranem SCREEN_CLIMATE
void climateTick();
