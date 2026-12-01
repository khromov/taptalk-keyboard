// ui_shape.h — the big button's shape: a wave of 10 lobes, a circle or a pill, and the ring around it, drawn straight
// into the band with antialiased edges.
//
// This is the rasteriser of HaloWatch's music player (third_party/HaloWatch/HaloWatch/player.h, there ported from
// WearKit's wear_player.cpp), taken as it stands but for one colour-mixing helper this file has no use for:
// Copyright (c) 2026 PopaSpinka, MIT License — see NOTICE. It is sketch code rather than part of the Halo library,
// which is why it is here and not built from the submodule.
//
// What the caller sets up once a frame: sh_c10 / sh_s10 (the wave's rotation), a ShapeK for the button and one for the
// ring's middle line, and a RingK (two sectors and their round ends). shape_draw() is called from draw().

// ---------- The wave button: a wave of 10 lobes, a circle or a pill (straight from wear_player.cpp) ----------
static float sh_c10 = 1, sh_s10;  // cos, sin 10φ — once a frame
struct ShapeK {
  float a, b;   // b = 0 — a circle of radius a
  float ia;     // 1/a
  float pw, ph; // the pill's halves
  float m;      // 0 — wave or circle, 1 — pill
};

static inline float pl_rsqrt(float x) {
  union {
    float f;
    uint32_t i;
  } u = {x};
  u.i = 0x5f3759df - (u.i >> 1);
  float y = u.f;
  y = y * (1.5f - 0.5f * x * y * y);
  return y * (1.5f - 0.5f * x * y * y);
}

// The wave's radius toward (dx, dy) and the slope correction (cos 10θ as the 10th power of the unit vector)
static inline void wave_r(const ShapeK &k, float dx, float dy, float *r, float *c) {
  const float ir = pl_rsqrt(fmaxf(dx * dx + dy * dy, 1e-4f)), ux = dx * ir, uy = dy * ir;
  const float x2 = ux * ux - uy * uy, y2 = 2 * ux * uy, x4 = x2 * x2 - y2 * y2, y4 = 2 * x2 * y2;
  const float x8 = x4 * x4 - y4 * y4, y8 = 2 * x4 * y4, x10 = x8 * x2 - y8 * y2, y10 = x8 * y2 + y8 * x2;
  const float C = x10 * sh_c10 + y10 * sh_s10, S = y10 * sh_c10 - x10 * sh_s10, g = 10 * k.b * S * k.ia;
  *r = k.a + k.b * C, *c = 1 - 0.5f * g * g;
}

static inline float pill_dist(const ShapeK &k, float dx, float dy) {
  const float r = fminf(k.pw, k.ph), qx = fabsf(dx) - (k.pw - r), qy = fabsf(dy) - (k.ph - r);
  const float ox = fmaxf(qx, 0), oy = fmaxf(qy, 0);
  return halo_sqrt(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0) - r;
}

static float shape_dist(const ShapeK &k, float dx, float dy) {
  const float d = halo_sqrt(dx * dx + dy * dy);
  float db = d - k.a;
  if (k.b != 0) {
    float r, c;
    wave_r(k, dx, dy, &r, &c);
    db = (d - r) * c;
  }
  return k.m <= 0.001f ? db : db + (pill_dist(k, dx, dy) - db) * k.m;
}

struct Sector {
  float s0x, s0y, s1x, s1y;
  bool big, on;
};
static inline bool in_sector(const Sector &q, float dx, float dy) {
  const float cs = q.s0x * dy - q.s0y * dx, ce = dx * q.s1y - dy * q.s1x;
  return q.big ? (cs >= 0 || ce >= 0) : (cs >= 0 && ce >= 0);
}
static Sector sector_make(float a0, float a1) {
  Sector q;
  q.on = a1 > a0;
  q.s0x = sinf(a0), q.s0y = -cosf(a0), q.s1x = sinf(a1), q.s1y = -cosf(a1), q.big = a1 - a0 > HALO_PI;
  return q;
}
struct RingK {
  Sector fill, track;
  float cap[4][2];  // the round ends' centers (on screen)
  uint32_t c_fill, c_track;
  float hw;         // half the ring's thickness
};
struct SectorI {
  int32_t s0x, s0y, s1x, s1y;
  bool big, on;
};
static inline SectorI sector_i(const Sector &q) {
  return {(int32_t)(q.s0x * 1024), (int32_t)(q.s0y * 1024), (int32_t)(q.s1x * 1024), (int32_t)(q.s1y * 1024), q.big, q.on};
}
static inline bool in_sector_i(const SectorI &q, int32_t dx, int32_t dy) {
  const int32_t cs = q.s0x * dy - q.s0y * dx, ce = dx * q.s1y - dy * q.s1x;
  return q.big ? (cs >= 0 || ce >= 0) : (cs >= 0 && ce >= 0);
}
static inline void pl_blend(uint16_t *p, uint32_t c, int a) {
  halo_blend(p, (c >> 19) & 31, (c >> 10) & 63, (c >> 3) & 31, a);
}

// A row without the pill: the distance to the center without a root, d ≈ (d² + a²)/2a; the wave's radius exactly at
// every 4th pixel, linearly between; all in 1/16 px. Fully covered — written straight
static void HALO_HOT shape_row_int(uint16_t *row, int pa, int pb, float cx, float dy, const ShapeK &k, bool wave,
                                   const RingK *ring, uint16_t c, uint32_t color, uint16_t cf16, uint16_t ct16, int y) {
  const int32_t aq = (int32_t)(k.a * 16 + 0.5f), A2 = aq * aq, K = (int32_t)(131072.0f * k.ia + 0.5f);
  const int32_t dyq = (int32_t)(dy * 16), dy2 = dyq * dyq, hwq = ring ? (int32_t)(ring->hw * 16) + 8 : 0;
  SectorI sf = {}, st = {};
  if (ring) sf = sector_i(ring->fill), st = sector_i(ring->track);
  int32_t dxq = (int32_t)((pa + 0.5f - cx) * 16);
  int32_t rq = aq << 2, drq = 0, cq = 256, dcq = 0;
  float r1 = 0, c1 = 1;
  const float fy = dyq * (1 / 16.0f);
  if (wave) wave_r(k, dxq * (1 / 16.0f), fy, &r1, &c1);
  const int32_t lim = ring ? hwq + 24 : 24;
  for (int x = pa; x <= pb; x++, dxq += 16) {
    if (((x - pa) & 3) == 0) {
      if (wave) {
        const float r0 = r1, c0 = c1;
        wave_r(k, dxq * (1 / 16.0f) + 4, fy, &r1, &c1);
        rq = (int32_t)(r0 * 64), drq = (int32_t)((r1 - r0) * 16), cq = (int32_t)(c0 * 256), dcq = (int32_t)((c1 - c0) * 64);
      }
      const int32_t xb = dxq + 48, d2a = dxq * dxq + dy2, d2b = xb * xb + dy2;
      const int32_t dda = ((((d2a + A2) >> 6) * K >> 16) - (rq >> 2)) * cq >> 8;
      const int32_t ddb = ((((d2b + A2) >> 6) * K >> 16) - ((rq + 3 * drq) >> 2)) * (cq + 3 * dcq) >> 8;
      const int xe = min(x + 3, pb);
      if (ring ? (dda > lim && ddb > lim) || (dda < -lim && ddb < -lim) : (dda > lim && ddb > lim)) {
        dxq += 16 * (xe - x), x = xe;
        continue;
      }
      if (!ring && dda < -lim && ddb < -lim) {
        halo_span(row, x, xe, c);
        dxq += 16 * (xe - x), x = xe;
        continue;
      }
    }
    const int32_t d2 = dxq * dxq + dy2, dq = ((d2 + A2) >> 6) * K >> 16;
    int32_t dd = (dq - (rq >> 2)) * cq >> 8;
    if (wave) rq += drq, cq += dcq;
    if (!ring) {
      const int32_t cov = 8 - dd;
      if (cov >= 16) row[x] = c;
      else if (cov > 0) pl_blend(&row[x], color, cov << 4);
      continue;
    }
    const int32_t cov = hwq - (dd < 0 ? -dd : dd);
    if (cov <= 0) continue;
    const bool in_f = sf.on && in_sector_i(sf, dxq, dyq), in_t = !in_f && st.on && in_sector_i(st, dxq, dyq);
    if (in_f || in_t) {
      if (cov >= 16) row[x] = in_f ? cf16 : ct16;
      else pl_blend(&row[x], in_f ? ring->c_fill : ring->c_track, cov << 4);
      continue;
    }
    float cf = 0, ct = 0;  // the gap between played and to go: only the round ends
    for (int e = 0; e < 4; e++) {
      const float ux = x + 0.5f - ring->cap[e][0], uy = y + 0.5f - ring->cap[e][1], q = ux * ux + uy * uy;
      if (q < (ring->hw + 1) * (ring->hw + 1)) {
        const float cc = ring->hw + 0.5f - halo_sqrt(q);
        if (e < 2 && ring->fill.on) cf = fmaxf(cf, cc);
        if (e >= 2 && ring->track.on) ct = fmaxf(ct, cc);
      }
    }
    if (cf > 0) pl_blend(&row[x], ring->c_fill, (int)(fminf(cf, 1) * 256));
    else if (ct > 0) pl_blend(&row[x], ring->c_track, (int)(fminf(ct, 1) * 256));
  }
}

// A row while the button is held (wave or circle flowing into a pill): floats; far from the edge — in jumps
static void HALO_HOT shape_row_float(uint16_t *row, int pa, int pb, float cx, float dy, int y, const ShapeK &k,
                                     const RingK *ring, uint16_t c, uint32_t color, uint16_t cf16, uint16_t ct16) {
  const float hw = ring ? ring->hw : 0, dy2 = dy * dy, a2 = k.a * k.a, inv2a = 0.5f * k.ia;
  const bool wave = k.b != 0;
  int wg = -1;
  float wr0 = k.a, wc0 = 1, wr1 = k.a, wc1 = 1;
  for (int x = pa; x <= pb;) {
    const float dx = x + 0.5f - cx, d = (dx * dx + dy2 + a2) * inv2a;
    float db = d - k.a;
    if (wave) {
      const int g = (x - pa) >> 2;
      if (g != wg) {
        const float gx = pa + 4 * g + 0.5f - cx;
        if (g == wg + 1) wr0 = wr1, wc0 = wc1;
        else wave_r(k, gx, dy, &wr0, &wc0);
        wave_r(k, gx + 4, dy, &wr1, &wc1);
        wg = g;
      }
      const float t = ((x - pa) & 3) * 0.25f;
      db = (d - (wr0 + (wr1 - wr0) * t)) * (wc0 + (wc1 - wc0) * t);
    }
    const float dd = db + (pill_dist(k, dx, dy) - db) * k.m;
    if (!ring) {
      if (dd >= 0.5f) {
        x += max(1, (int)((dd - 0.5f) * 0.75f));
        continue;
      }
      if (dd <= -0.5f) {
        const int n = max(1, (int)((-dd - 0.5f) * 0.9f));
        halo_span(row, x, min(pb, x + n - 1), c);
        x += n;
        continue;
      }
      pl_blend(&row[x], color, (int)((0.5f - dd) * 256));
      x++;
      continue;
    }
    const float cov = hw + 0.5f - fabsf(dd);
    if (cov <= 0) {
      x += max(1, (int)(-cov * 0.75f));
      continue;
    }
    const bool in_f = ring->fill.on && in_sector(ring->fill, dx, dy);
    const bool in_t = !in_f && ring->track.on && in_sector(ring->track, dx, dy);
    if ((in_f || in_t) && cov >= 2) {
      const int n = min(pb - x, (int)((cov - 1) * 0.75f));
      if (n >= 1 && in_sector(in_f ? ring->fill : ring->track, dx + n, dy)) {
        halo_span(row, x, x + n, in_f ? cf16 : ct16);
        x += n + 1;
        continue;
      }
    }
    float cf = in_f ? cov : 0, ct = in_t ? cov : 0;
    if (!in_f && !in_t)
      for (int e = 0; e < 4; e++) {
        const float ux = x + 0.5f - ring->cap[e][0], uy = y + 0.5f - ring->cap[e][1], q = ux * ux + uy * uy;
        if (q < (hw + 1) * (hw + 1)) {
          const float cc = hw + 0.5f - halo_sqrt(q);
          if (e < 2 && ring->fill.on) cf = fmaxf(cf, cc);
          if (e >= 2 && ring->track.on) ct = fmaxf(ct, cc);
        }
      }
    if (cf >= 1) row[x] = cf16;
    else if (ct >= 1) row[x] = ct16;
    else if (cf > 0) pl_blend(&row[x], ring->c_fill, (int)(cf * 256));
    else if (ct > 0) pl_blend(&row[x], ring->c_track, (int)(ct * 256));
    x++;
  }
}

static void shape_draw(float cx, float cy, const ShapeK &k, float rin, float rout, uint32_t color, const RingK *ring) {
  if (!halo_hits(cx - rout - 2, cy - rout - 2, cx + rout + 2, cy + rout + 2)) return;
  const uint16_t c = halo_565(color);
  const float out2 = (rout + 1) * (rout + 1), in2 = rin > 1 ? (rin - 1) * (rin - 1) : 0;
  const bool wave = k.b != 0, pill = k.m > 0.001f;
  const uint16_t cf16 = ring ? halo_565(ring->c_fill) : 0, ct16 = ring ? halo_565(ring->c_track) : 0;
  const int ya = max(hb.y, halo_floor(cy - rout - 1)), yb = min(hb.y + hb.rows - 1, (int)(cy + rout + 2));
  for (int y = ya; y <= yb; y++) {
    const float dy = y + 0.5f - cy, dy2 = dy * dy;
    if (dy2 >= out2) continue;
    uint16_t *row = halo_row(y);
    const float xo = halo_sqrt(out2 - dy2), xi = dy2 < in2 ? halo_sqrt(in2 - dy2) : -1;
    const int xa = max(hb.x0, halo_floor(cx - xo)), xb = min(hb.x1, (int)(cx + xo) + 1);
    int sa = xi < 0 ? xb + 1 : max(xa, (int)(cx - xi) + 1), sb = xi < 0 ? xb : min(xb, halo_floor(cx + xi) - 1);
    if (sa > sb) sa = xb + 1, sb = xb;
    if (!ring && sa <= sb) halo_span(row, sa, sb, c);  // the middle of the button — filled
    for (int part = 0; part < 2; part++) {
      const int pa = part ? sb + 1 : xa, pb = part ? xb : sa - 1;
      if (pa > pb) continue;
      if (!pill) shape_row_int(row, pa, pb, cx, dy, k, wave, ring, c, color, cf16, ct16, y);
      else shape_row_float(row, pa, pb, cx, dy, y, k, ring, c, color, cf16, ct16);
    }
  }
}
