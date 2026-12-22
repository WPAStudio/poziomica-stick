// Wektory i liczenie katow z grawitacji. Bez zaleznosci od Arduino - testowane na komputerze (test/host).
#pragma once
#include <math.h>
#include <stdint.h>

struct V3 { float x, y, z; };
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3    sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline V3    add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline V3    mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
static inline V3    cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static inline float norm(V3 a) { return sqrtf(dot(a, a)); }
static inline float comp(V3 a, int i) { return i == 0 ? a.x : (i == 1 ? a.y : a.z); }
static inline int   axisComp(uint8_t ax) { return ax == 0 ? 2 : (ax == 1 ? 1 : 0); }
static inline V3    unitAxis(int c, float s) { V3 r = {0, 0, 0}; if (c == 0) r.x = s; else if (c == 1) r.y = s; else r.z = s; return r; }
static inline V3 vmin(V3 a, V3 b) { return {fminf(a.x, b.x), fminf(a.y, b.y), fminf(a.z, b.z)}; }
static inline V3 vmax(V3 a, V3 b) { return {fmaxf(a.x, b.x), fmaxf(a.y, b.y), fmaxf(a.z, b.z)}; }

struct Attitude {
  bool  valid = false;
  float cant  = 0;    // [st] + = przechyl w prawo, - = w lewo
  float pitch = 0;    // [st] + = lufa w gore,      - = lufa w dol
};

// g      - wskazanie akcelerometru w spoczynku (wektor "do gory")
// axis   - os lufy z menu, invert - "Kierunek" z menu, ref - ZERO przechylu (nullptr = brak)
//
// "Kierunek" to w istocie zwrot osi lufy: gdy os czujnika wskazuje strzelca (norm), przechyl w prawo
// jest dodatni. Dlatego jedno ustawienie poprawia znak OBU katow: jesli czerwony = lewo, to + = lufa w gore.
static inline Attitude computeAttitude(V3 g, uint8_t axis, bool invert, const float *ref) {
  Attitude o;
  int bc = axisComp(axis);
  V3 b = unitAxis(bc, 1);
  V3 p = sub(g, mul(b, dot(g, b)));
  float gn = norm(g), pn = norm(p);
  if (gn < 0.2f || pn < 0.5f * gn) return o;      // lufa za bardzo pionowo
  V3 r;
  if (ref) r = {ref[0], ref[1], ref[2]};
  else {
    int best = -1; float bv = 0;
    for (int i = 0; i < 3; i++) {
      if (i == bc) continue;
      float c = comp(p, i);
      if (fabsf(c) > fabsf(bv)) { bv = c; best = i; }
    }
    r = unitAxis(best, bv >= 0 ? 1 : -1);
  }
  const float DEG = 57.29578f;
  float a  = atan2f(dot(cross(r, p), b), dot(r, p)) * DEG;
  float up = atan2f(-dot(g, b), pn) * DEG;
  o.cant  = invert ? -a : a;
  o.pitch = invert ? -up : up;
  o.valid = true;
  return o;
}
