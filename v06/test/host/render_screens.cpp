// Rysuje ekrany kodem firmware (include/screens.h) do plikow PPM. Uruchamia: docs/render/render_v06.sh
#include <cstdio>
#include <string>
#include "screens.h"
#undef main          // SDL podmienia main, tu niepotrzebne

static std::string dir;
static void save(M5Canvas &cv, const char *name) {
  FILE *f = fopen((dir + "/" + name + ".ppm").c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
  for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) {
    auto c = cv.readPixelRGB(x, y);
    uint8_t p[3] = {c.R8(), c.G8(), c.B8()};
    fwrite(p, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : ".";
  M5Canvas cv;
  cv.setColorDepth(16);
  if (!cv.createSprite(SCR_W, SCR_H)) return 1;
  auto shot = [&](const char *name, const ScreenView &v) { drawScreen(cv, v); drawStatus(cv, v); save(cv, name); };
  ScreenView v;
  v.totalMs = 120000; v.remainMs = 74000; v.running = true;
  const float cants[] = {-2.4f, 0.3f, 1.6f, -1.4f, 2.4f};
  for (int i = 0; i < MODE_COUNT; i++) {
    v.mode = MODE_ORDER[i]; v.cant = cants[i];
    shot(("tryb" + std::to_string(i + 1)).c_str(), v);
    ScreenView e = v;                               // koncowka, telefon, duzy licznik, slaba bateria
    e.remainMs = 8000; e.link = true; e.shots = 128; e.battery = 12; e.hit = i % 2;
    shot(("stan" + std::to_string(i + 1)).c_str(), e);
    ScreenView d = v;
    d.remainMs = 0; d.running = false; d.done = true; d.alarm = i % 2 == 0; d.bars5 = false;
    shot(("koniec" + std::to_string(i + 1)).c_str(), d);
  }
  drawModeList(cv, MODE_LEVEL);
  save(cv, "wybor");
  return 0;
}
