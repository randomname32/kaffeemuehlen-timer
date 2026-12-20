#include <stdio.h>
#include "u8g2.h"
static u8g2_t u;
// 128 × 128 Pixel Puffer (seitenweise wie SSD1306), Zeichen werden bei (OX, OY) gezeichnet
#define OX 24
#define OY 100
static void font(const char* name, const uint8_t* f, int first) {
  u8g2_SetFont(&u, f); u8g2_SetFontMode(&u, 1); u8g2_SetDrawColor(&u, 1);
  printf("%s\"%s\":{\"ascent\":%d,\"descent\":%d,\"g\":{", first ? "" : ",", name, u8g2_GetAscent(&u), u8g2_GetDescent(&u));
  int firstg = 1;
  int codes[300], n = 0;
  for (int c = 32; c < 256; c++) codes[n++] = c;
  codes[n++] = 0x2013; codes[n++] = 0x2026; codes[n++] = 0x2192; codes[n++] = 0x2022;
  for (int i = 0; i < n; i++) {
    int c = codes[i];
    if (!u8g2_IsGlyph(&u, c)) continue;
    u8g2_ClearBuffer(&u);
    int dx = u8g2_GetGlyphWidth(&u, c);
    int gw = u.font_decode.glyph_width, xo = u.glyph_x_offset;
    u8g2_DrawGlyph(&u, OX, OY, c);
    uint8_t* b = u8g2_GetBufferPtr(&u);
    printf("%s\"%d\":[%d,%d,%d,[", firstg ? "" : ",", c, dx, gw, xo);
    firstg = 0;
    int fp = 1;
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++)
      if (b[(y/8)*128 + x] & (1 << (y%8))) { printf("%s%d,%d", fp ? "" : ",", x - OX, y - OY); fp = 0; }
    printf("]]");
  }
  printf("}}");
}
#define F(n, first) font(#n, u8g2_font_##n, first)
int main() {
  u8g2_Setup_sh1107_128x128_f(&u, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb);
  printf("{");
  F(helvR08_tf,1); F(helvB08_tf,0); F(helvR10_tf,0); F(helvB10_tf,0); F(helvB12_tf,0);
  F(logisoso16_tf,0); F(logisoso20_tf,0); F(logisoso24_tf,0); F(logisoso28_tf,0); F(logisoso32_tf,0);
  F(6x10_tf,0); F(7x13B_tf,0); F(profont12_tf,0); F(ncenB08_tf,0); F(t0_11b_tf,0); F(open_iconic_embedded_1x_t,0);
  // Farbdisplay 240 × 280 (vorschau.src.html)
  F(fur11_tf,0); F(fub11_tf,0); F(fur14_tf,0); F(fub14_tf,0); F(fur17_tf,0); F(fub17_tf,0); F(fub20_tf,0); F(fub25_tf,0); F(fub30_tf,0);
  F(logisoso38_tf,0); F(logisoso46_tf,0); F(logisoso58_tf,0);
  printf("}\n");
}
