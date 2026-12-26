// Testy trybow:  c++ -std=c++17 -Iinclude test/host/test_modes.cpp -o /tmp/x && /tmp/x
#include <cstdio>
#include "modes.h"

static int bad = 0;
#define CHECK(c) do { if (!(c)) { printf("BLAD linia %d: %s\n", __LINE__, #c); bad++; } } while (0)

int main() {
  // numery z v04/v05 bez zmian, lista 1..5 zamknieta w petli
  CHECK(MODE_LEVEL == 0 && MODE_TIMER == 1);
  CHECK(modeNumber(MODE_SOLID) == 1 && modeNumber(MODE_LEVEL) == 2 && modeNumber(MODE_CLOCK) == 3);
  CHECK(modeNumber(MODE_TIMER) == 4 && modeNumber(MODE_BARS_TIMER) == 5);
  uint8_t m = MODE_LEVEL; unsigned seen = 0;
  for (int i = 0; i < MODE_COUNT; i++) { seen |= 1u << m; m = nextMode(m); }
  CHECK(seen == 0x1F && m == MODE_LEVEL);
  // timer tylko w trybach 3, 4, 5
  for (uint8_t x = 0; x < MODE_COUNT; x++) CHECK(hasTimer(x) == (modeNumber(x) >= 3));
  // zapis i odczyt; wspolny klucz zawsze zrozumialy dla v05
  for (uint8_t x = 0; x < MODE_COUNT; x++) {
    CHECK(compatMode(x) == MODE_LEVEL || compatMode(x) == MODE_TIMER);
    CHECK(restoreMode(compatMode(x), x) == x);
  }
  CHECK(compatMode(MODE_UNSET) == MODE_UNSET && restoreMode(MODE_UNSET, MODE_UNSET) == MODE_UNSET);
  // aktualizacja z v05: brak dokladnego trybu, zostaje dotychczasowy
  CHECK(restoreMode(MODE_LEVEL, 0xFF) == MODE_LEVEL && restoreMode(MODE_TIMER, 0xFF) == MODE_TIMER);
  // po powrocie do v05 i zmianie trybu tam: wygrywa wybor z v05
  CHECK(restoreMode(MODE_LEVEL, MODE_CLOCK) == MODE_LEVEL && restoreMode(MODE_TIMER, MODE_SOLID) == MODE_TIMER);
  CHECK(restoreMode(MODE_LEVEL, 77) == MODE_LEVEL);
  puts(bad ? "NIEZALICZONE" : "tryby OK");
  return bad != 0;
}
