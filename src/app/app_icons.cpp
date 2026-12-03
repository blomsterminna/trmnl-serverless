// SPEC-0005 icon drawing: circles, rectangles, lines and triangles on a 64 x 64 box, black on white.
#ifdef ARDUINO
#include "app/app_icons.h"

namespace {
const uint16_t B = TFT_BLACK, W = TFT_WHITE;

void thick_line(EPaper& e, int x0, int y0, int x1, int y1) {
  e.drawLine(x0, y0, x1, y1, B);
  e.drawLine(x0 + 1, y0, x1 + 1, y1, B);
  e.drawLine(x0, y0 + 1, x1, y1 + 1, B);
}

void sun(EPaper& e, int cx, int cy, int r) {
  static const int8_t ux[8] = {100, 71, 0, -71, -100, -71, 0, 71};
  static const int8_t uy[8] = {0, 71, 100, 71, 0, -71, -100, -71};
  e.fillCircle(cx, cy, r, B);
  for (int i = 0; i < 8; i++) {
    thick_line(e, cx + ux[i] * (r + 4) / 100, cy + uy[i] * (r + 4) / 100, cx + ux[i] * (r + 9) / 100,
               cy + uy[i] * (r + 9) / 100);
  }
}

// Cloud body in the upper part of the box; grow > 0 draws a slightly larger shape (white halo).
void cloud(EPaper& e, int x, int y, int grow, uint16_t c) {
  e.fillCircle(x + 18, y + 32, 11 + grow, c);
  e.fillCircle(x + 32, y + 24, 14 + grow, c);
  e.fillCircle(x + 46, y + 32, 10 + grow, c);
  e.fillRect(x + 18 - grow, y + 32 - grow, 29 + 2 * grow, 11 + 2 * grow, c);
}

void cloud_halo(EPaper& e, int x, int y) {
  cloud(e, x, y, 3, W);
  cloud(e, x, y, 0, B);
}

void rain_lines(EPaper& e, int x, int y, int n) {
  for (int i = 0; i < n; i++) thick_line(e, x + 18 + i * 12, y + 50, x + 14 + i * 12, y + 61);
}

void flake(EPaper& e, int cx, int cy) {
  e.drawLine(cx - 5, cy, cx + 5, cy, B);
  e.drawLine(cx, cy - 5, cx, cy + 5, B);
  e.drawLine(cx - 4, cy - 4, cx + 4, cy + 4, B);
  e.drawLine(cx - 4, cy + 4, cx + 4, cy - 4, B);
}
}  // namespace

void app_draw_icon(EPaper& e, AppIcon icon, int x, int y) {
  switch (icon) {
    case IC_CLEAR:
      sun(e, x + 32, y + 32, 14);
      break;
    case IC_PARTLY:
      sun(e, x + 20, y + 22, 10);
      cloud_halo(e, x + 6, y + 14);
      break;
    case IC_CLOUDY:
      cloud(e, x, y + 8, 0, B);
      break;
    case IC_RAIN:
      cloud(e, x, y, 0, B);
      rain_lines(e, x, y, 3);
      break;
    case IC_SHOWERS:
      sun(e, x + 20, y + 20, 8);
      cloud_halo(e, x + 6, y + 10);
      thick_line(e, x + 26, y + 52, x + 22, y + 62);
      thick_line(e, x + 40, y + 52, x + 36, y + 62);
      break;
    case IC_THUNDER:
      cloud(e, x, y, 0, B);
      e.fillTriangle(x + 34, y + 44, x + 22, y + 56, x + 31, y + 56, B);  // bolt: two triangles
      e.fillTriangle(x + 29, y + 52, x + 38, y + 52, x + 28, y + 63, B);
      break;
    case IC_SNOW:
      cloud(e, x, y, 0, B);
      flake(e, x + 18, y + 55);
      flake(e, x + 32, y + 58);
      flake(e, x + 46, y + 55);
      break;
    case IC_SLEET:
      cloud(e, x, y, 0, B);
      thick_line(e, x + 20, y + 50, x + 16, y + 61);
      flake(e, x + 32, y + 56);
      thick_line(e, x + 46, y + 50, x + 42, y + 61);
      break;
    case IC_FOG:
      for (int i = 0; i < 5; i++) e.fillRect(x + 6 + (i % 2) * 8, y + 10 + i * 10, 46, 4, B);
      break;
    default:
      cloud(e, x, y + 8, 0, B);
      break;
  }
}

namespace {
// Heart of radius r at top-left (x, y): two circles and a triangle; width 4r, height 4r + 1.
void heart(EPaper& e, int x, int y, int r) {
  e.fillCircle(x + r, y + r, r, B);
  e.fillCircle(x + 3 * r, y + r, r, B);
  e.fillTriangle(x, y + r + 1, x + 4 * r, y + r + 1, x + 2 * r, y + 4 * r + 1, B);
}

void balloon(EPaper& e, int cx, int cy, int ox, int oy) {
  e.fillEllipse(cx, cy, 6, 8, W);  // white halo so overlapping balloons stay readable
  e.fillEllipse(cx, cy, 5, 7, B);
  e.fillTriangle(cx - 2, cy + 9, cx + 2, cy + 9, cx, cy + 7, B);                // knot
  e.drawLine(cx, cy + 9, ox + 14, oy + 27, B);                                   // string
}
}  // namespace

void app_draw_celebration(EPaper& e, AppCeleb c, int ox, int oy) {
  switch (c) {
    case CE_CAKE:
      e.fillRect(ox + 1, oy + 25, 26, 3, B);          // plate
      e.fillRect(ox + 3, oy + 17, 22, 8, B);          // bottom tier
      e.fillRect(ox + 3, oy + 20, 22, 2, W);          // frosting stripe
      e.fillRect(ox + 7, oy + 11, 14, 6, B);          // top tier
      for (int i = 0; i < 3; i++) {
        const int cx = ox + 9 + i * 5;
        e.fillRect(cx, oy + 6, 2, 5, B);              // candle
        e.fillCircle(cx + 1, oy + 3, 2, B);           // flame
      }
      break;
    case CE_HEARTS:
      heart(e, ox + 0, oy + 10, 4);                   // 16 x 17
      heart(e, ox + 16, oy + 2, 3);                   // 12 x 13
      break;
    case CE_BALLOONS:
      balloon(e, ox + 7, oy + 10, ox, oy);
      balloon(e, ox + 21, oy + 10, ox, oy);
      balloon(e, ox + 14, oy + 7, ox, oy);
      break;
    case CE_TREE:
      e.fillTriangle(ox + 14, oy + 1, ox + 8, oy + 11, ox + 20, oy + 11, B);
      e.fillTriangle(ox + 14, oy + 8, ox + 5, oy + 19, ox + 23, oy + 19, B);
      e.fillTriangle(ox + 14, oy + 14, ox + 2, oy + 26, ox + 26, oy + 26, B);
      e.fillRect(ox + 12, oy + 26, 4, 2, B);          // trunk
      e.fillCircle(ox + 12, oy + 12, 1, W);           // ornaments
      e.fillCircle(ox + 17, oy + 18, 1, W);
      e.fillCircle(ox + 9, oy + 21, 1, W);
      e.fillCircle(ox + 19, oy + 23, 1, W);
      break;
    default:
      break;
  }
}

// ---- SPEC-0005 Amendment 2: advent icons (20 x 20) and the Dagens lucka door ----
namespace {
void star20(EPaper& e, int ox, int oy) {
  // 5-point star, centre (10, 10): outer radius 9, inner radius 4.
  static const int8_t px[10] = {0, 2, 9, 4, 5, 0, -5, -4, -9, -2};
  static const int8_t py[10] = {-9, -3, -3, 1, 7, 4, 7, 1, -3, -3};
  for (int i = 0; i < 10; i++) {
    const int j = (i + 1) % 10;
    e.fillTriangle(ox + 10, oy + 10, ox + 10 + px[i], oy + 10 + py[i], ox + 10 + px[j], oy + 10 + py[j], B);
  }
}

void snowflake20(EPaper& e, int ox, int oy) {
  const int cx = ox + 10, cy = oy + 10;
  e.drawLine(cx - 9, cy, cx + 9, cy, B);
  e.drawLine(cx, cy - 9, cx, cy + 9, B);
  e.drawLine(cx - 6, cy - 6, cx + 6, cy + 6, B);
  e.drawLine(cx - 6, cy + 6, cx + 6, cy - 6, B);
  e.fillCircle(cx, cy, 2, B);
  e.drawLine(cx - 9, cy, cx - 7, cy - 2, B);   // little arrow heads on the horizontal arms
  e.drawLine(cx - 9, cy, cx - 7, cy + 2, B);
  e.drawLine(cx + 9, cy, cx + 7, cy - 2, B);
  e.drawLine(cx + 9, cy, cx + 7, cy + 2, B);
}

void candle20(EPaper& e, int ox, int oy) {
  e.fillRect(ox + 7, oy + 8, 6, 10, B);          // body
  e.fillRect(ox + 4, oy + 18, 12, 2, B);         // holder
  e.drawFastVLine(ox + 10, oy + 5, 3, B);        // wick
  e.fillEllipse(ox + 10, oy + 3, 2, 3, B);       // flame
}

void heart20(EPaper& e, int ox, int oy) {
  e.fillCircle(ox + 5, oy + 6, 5, B);
  e.fillCircle(ox + 15, oy + 6, 5, B);
  e.fillTriangle(ox + 0, oy + 8, ox + 20, oy + 8, ox + 10, oy + 19, B);
}

void mitten20(EPaper& e, int ox, int oy) {
  e.fillRoundRect(ox + 5, oy + 2, 11, 15, 5, B);   // hand
  e.fillRoundRect(ox + 1, oy + 8, 6, 7, 3, B);     // thumb
  e.fillRect(ox + 5, oy + 16, 11, 4, B);           // cuff
  e.drawFastHLine(ox + 5, oy + 15, 11, W);
  e.drawFastVLine(ox + 12, oy + 5, 4, W);          // a little stitch
}

void gingerbread20(EPaper& e, int ox, int oy) {
  e.fillCircle(ox + 10, oy + 4, 3, B);             // head
  e.fillRect(ox + 7, oy + 7, 6, 7, B);             // body
  e.fillRect(ox + 2, oy + 7, 16, 3, B);            // arms
  e.fillRect(ox + 7, oy + 13, 3, 7, B);            // legs
  e.fillRect(ox + 11, oy + 13, 3, 7, B);
  e.drawPixel(ox + 9, oy + 3, W);                  // eyes
  e.drawPixel(ox + 11, oy + 3, W);
  e.drawPixel(ox + 10, oy + 11, W);                // buttons
}

void tomte20(EPaper& e, int ox, int oy, bool pompom) {
  if (pompom) {                                    // julgubbe: cap with a pompom and a brim
    e.fillTriangle(ox + 4, oy + 8, ox + 16, oy + 8, ox + 15, oy + 2, B);
    e.fillCircle(ox + 15, oy + 2, 2, B);
    e.fillRect(ox + 3, oy + 7, 14, 3, B);
  } else {                                         // tomte: pointed cap
    e.fillTriangle(ox + 10, oy + 0, ox + 4, oy + 9, ox + 16, oy + 9, B);
  }
  e.drawCircle(ox + 10, oy + 12, 3, B);            // round face
  e.drawPixel(ox + 9, oy + 11, B);
  e.drawPixel(ox + 11, oy + 11, B);
  e.fillTriangle(ox + 5, oy + 13, ox + 15, oy + 13, ox + 10, oy + 20, B);  // beard
  e.fillCircle(ox + 10, oy + 12, 2, W);            // face stays white above the beard
  e.drawPixel(ox + 9, oy + 11, B);
  e.drawPixel(ox + 11, oy + 11, B);
}

void tree20(EPaper& e, int ox, int oy) {
  e.fillTriangle(ox + 10, oy + 0, ox + 5, oy + 8, ox + 15, oy + 8, B);
  e.fillTriangle(ox + 10, oy + 5, ox + 3, oy + 13, ox + 17, oy + 13, B);
  e.fillTriangle(ox + 10, oy + 9, ox + 1, oy + 18, ox + 19, oy + 18, B);
  e.fillRect(ox + 8, oy + 18, 4, 2, B);
  e.fillCircle(ox + 9, oy + 9, 1, W);
  e.fillCircle(ox + 12, oy + 13, 1, W);
}

// Pointed leaf from the base (bx, by) to the tip (tx, ty): two triangles.
void leaf(EPaper& e, int bx, int by, int tx, int ty) {
  const int mx = (bx + tx) / 2, my = (by + ty) / 2;
  const int wx = -(ty - by) / 4, wy = (tx - bx) / 4;
  e.fillTriangle(bx, by, tx, ty, mx + wx, my + wy, B);
  e.fillTriangle(bx, by, tx, ty, mx - wx, my - wy, B);
}
}  // namespace

void app_draw_advent_icon(EPaper& e, AdventIcon icon, int x, int y) {
  switch (icon) {
    case AI_STAR: star20(e, x, y); break;
    case AI_SNOWFLAKE: snowflake20(e, x, y); break;
    case AI_CANDLE: candle20(e, x, y); break;
    case AI_HEART: heart20(e, x, y); break;
    case AI_MITTEN: mitten20(e, x, y); break;
    case AI_GINGERBREAD: gingerbread20(e, x, y); break;
    case AI_TOMTE: tomte20(e, x, y, false); break;
    case AI_JULGUBBE: tomte20(e, x, y, true); break;
    case AI_TREE: tree20(e, x, y); break;
  }
}

void app_draw_advent_door(EPaper& e, int x, int y, int w, int h, AdventLevel level, int* cx, int* cy) {
  const int rt = 14, rb = 6;  // top corners give the gentle arch, bottom corners are small
  e.drawFastHLine(x + rt, y, w - 2 * rt, B);
  e.drawFastHLine(x + rb, y + h - 1, w - 2 * rb, B);
  e.drawFastVLine(x, y + rt, h - rt - rb, B);
  e.drawFastVLine(x + w - 1, y + rt, h - rt - rb, B);
  e.drawCircleHelper(x + rt, y + rt, rt, 1, B);
  e.drawCircleHelper(x + w - 1 - rt, y + rt, rt, 2, B);
  e.drawCircleHelper(x + w - 1 - rb, y + h - 1 - rb, rb, 4, B);
  e.drawCircleHelper(x + rb, y + h - 1 - rb, rb, 8, B);

  // Number tag: a string under the top-left of the arch and a circle on it.
  const int tx = x + 21, ty = y + 6 + 17;
  e.drawLine(tx, y, tx, y + 6, B);
  e.drawCircle(tx, ty, 17, B);
  if (cx) *cx = tx;
  if (cy) *cy = ty;

  const int mid = x + w / 2;
  if (level >= ADV_LIGHTS) {  // light dots along the top edge, skipping the bow
    for (int dx = x + rt; dx <= x + w - 1 - rt; dx += 28) {
      if (dx > mid - 14 && dx < mid + 14) continue;
      e.fillCircle(dx, y, 2, B);
    }
  }
  if (level >= ADV_BOW) {  // ribbon bow on the top edge: two triangles and a knot, 16 px wide
    e.fillTriangle(mid - 8, y - 6, mid - 8, y, mid, y - 3, B);
    e.fillTriangle(mid + 8, y - 6, mid + 8, y, mid, y - 3, B);
    e.fillCircle(mid, y - 3, 2, B);
  }
  if (level >= ADV_FULL) {  // holly sprig in the bottom-right corner: two pointed leaves and three berries
    const int bx = x + w - 17, by = y + h - 3;
    leaf(e, bx, by, bx - 10, by - 7);
    leaf(e, bx, by, bx + 10, by - 7);
    const int bxs[3] = {bx - 2, bx + 2, bx};
    const int bys[3] = {by - 2, by - 2, by - 5};
    for (int i = 0; i < 3; i++) {
      e.fillCircle(bxs[i], bys[i], 3, W);  // white ring keeps the berries readable on the leaves
      e.fillCircle(bxs[i], bys[i], 2, B);
    }
  }
}

void app_draw_warning(EPaper& e, int x, int y) {
  e.fillTriangle(x + 10, y, x, y + 19, x + 20, y + 19, B);
  e.fillRect(x + 9, y + 6, 3, 7, W);
  e.fillRect(x + 9, y + 15, 3, 2, W);
}
#endif  // ARDUINO
