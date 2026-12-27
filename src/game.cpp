// RELIQUIAS DO AMANHECER — Saga completa, Capitulos 1 a 5:
// Selva, Templo, Tumba, Pico e a Cidade Submersa (capitulo final).
// Nucleo do jogo 100% em C++ puro, compilado para WebAssembly com
// clang + wasm-ld direto, sem Emscripten e sem biblioteca padrao.
// Logica, fisica, renderizacao, textos, HUD, avisos de comando, mapa
// da saga e botoes de toque vivem aqui. O JavaScript da pagina so
// carrega o wasm, copia o quadro para a tela, entrega teclado/toque
// e guarda o recorde/progresso no aparelho.

typedef unsigned int u32;
typedef unsigned char u8;
typedef int i32;

extern "C" void *memset(void *p, int v, unsigned long n) {
  volatile u8 *d = (volatile u8 *)p;
  for (unsigned long i = 0; i < n; i++) d[i] = (u8)v;
  return p;
}
extern "C" void *memcpy(void *dst, const void *src, unsigned long n) {
  volatile u8 *d = (volatile u8 *)dst;
  const volatile u8 *s = (const volatile u8 *)src;
  for (unsigned long i = 0; i < n; i++) d[i] = s[i];
  return dst;
}
extern "C" unsigned long strlen(const char *s) {
  const volatile char *p = (const volatile char *)s;
  unsigned long n = 0;
  while (p[n]) n++;
  return n;
}
extern "C" void *memmove(void *dst, const void *src, unsigned long n) {
  volatile u8 *d = (volatile u8 *)dst;
  const volatile u8 *s = (const volatile u8 *)src;
  if ((const u8 *)dst < (const u8 *)src) { for (unsigned long i = 0; i < n; i++) d[i] = s[i]; }
  else { for (unsigned long i = n; i > 0; i--) d[i - 1] = s[i - 1]; }
  return dst;
}

static const int W = 640;
static const int H = 360;
static const int TILE = 20;
static u32 fb[W * H];

static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float sqrtf2(float x) { return __builtin_sqrtf(x); }
static float fabsf2(float x) { return x < 0 ? -x : x; }
static float sinf2(float x) {
  const float PI = 3.14159265f;
  while (x > PI) x -= 2 * PI;
  while (x < -PI) x += 2 * PI;
  float x2 = x * x;
  return x * (1 - x2 / 6 + x2 * x2 / 120 - x2 * x2 * x2 / 5040 + x2 * x2 * x2 * x2 / 362880);
}
static float cosf2(float x) { return sinf2(x + 1.5707963f); }
static float atan2f2(float y, float x) {
  if (x == 0) return y > 0 ? 1.5707963f : -1.5707963f;
  float a = y / x;
  float r = a * (1 - a * a / 3 + a * a * a * a / 5 - a * a * a * a * a * a / 7);
  if (x < 0) r += (y >= 0 ? 3.14159265f : -3.14159265f);
  return r;
}

static u32 rngState = 123456789u;
static void rngSeed(u32 s) { rngState = s ? s : 987654321u; }
static u32 rngNext() {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return rngState;
}
static float rngF() { return (rngNext() >> 8) * (1.0f / 16777216.0f); }
static float rngRange(float a, float b) { return a + rngF() * (b - a); }

static u32 rgba(int r, int g, int b, int a) {
  return ((u32)(a & 255) << 24) | ((u32)(b & 255) << 16) | ((u32)(g & 255) << 8) | (u32)(r & 255);
}
static u32 mixc(u32 c1, u32 c2, float t) {
  int r1 = c1 & 255, g1 = (c1 >> 8) & 255, b1 = (c1 >> 16) & 255;
  int r2 = c2 & 255, g2 = (c2 >> 8) & 255, b2 = (c2 >> 16) & 255;
  return rgba((int)lerpf(r1, r2, t), (int)lerpf(g1, g2, t), (int)lerpf(b1, b2, t), 255);
}
static void px(int x, int y, u32 c) {
  if (x >= 0 && x < W && y >= 0 && y < H) fb[y * W + x] = c;
}
static void pxa(int x, int y, u32 c, float alpha) {
  if (x < 0 || x >= W || y < 0 || y >= H || alpha <= 0) return;
  if (alpha >= 1) { fb[y * W + x] = c; return; }
  u32 d = fb[y * W + x];
  int r = (int)lerpf((float)(d & 255), (float)(c & 255), alpha);
  int g = (int)lerpf((float)((d >> 8) & 255), (float)((c >> 8) & 255), alpha);
  int b = (int)lerpf((float)((d >> 16) & 255), (float)((c >> 16) & 255), alpha);
  fb[y * W + x] = rgba(r, g, b, 255);
}
static void rect(int x, int y, int w, int h, u32 c) {
  int x0 = clampi(x, 0, W), x1 = clampi(x + w, 0, W);
  int y0 = clampi(y, 0, H), y1 = clampi(y + h, 0, H);
  for (int j = y0; j < y1; j++)
    for (int i = x0; i < x1; i++) fb[j * W + i] = c;
}
static void recta(int x, int y, int w, int h, u32 c, float a) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) pxa(i, j, c, a);
}
static void rectGrad(int x, int y, int w, int h, u32 top, u32 bot) {
  for (int j = 0; j < h; j++) {
    u32 c = mixc(top, bot, h <= 1 ? 0 : (float)j / (h - 1));
    int yy = y + j;
    if (yy < 0 || yy >= H) continue;
    for (int i = x; i < x + w; i++) px(i, yy, c);
  }
}
static void disc(float cx, float cy, float r, u32 c) {
  int x0 = (int)(cx - r), x1 = (int)(cx + r), y0 = (int)(cy - r), y1 = (int)(cy + r);
  for (int j = y0; j <= y1; j++)
    for (int i = x0; i <= x1; i++) {
      float dx = i - cx, dy = j - cy;
      if (dx * dx + dy * dy <= r * r) px(i, j, c);
    }
}
static void ellipse(int cx, int cy, int rx, int ry, u32 cor) {
  if (rx <= 0 || ry <= 0) return;
  for (int y = cy - ry; y <= cy + ry; y++)
    for (int x = cx - rx; x <= cx + rx; x++) {
      float dx = (float)(x - cx) / rx, dy = (float)(y - cy) / ry;
      if (dx * dx + dy * dy <= 1.0f) px(x, y, cor);
    }
}
static void disca(float cx, float cy, float r, u32 c, float a) {
  int x0 = (int)(cx - r), x1 = (int)(cx + r), y0 = (int)(cy - r), y1 = (int)(cy + r);
  for (int j = y0; j <= y1; j++)
    for (int i = x0; i <= x1; i++) {
      float dx = i - cx, dy = j - cy;
      if (dx * dx + dy * dy <= r * r) pxa(i, j, c, a);
    }
}
static void line(int x0, int y0, int x1, int y1, u32 c) {
  int dx = x1 - x0, dy = y1 - y0;
  int steps = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
  if (steps == 0) { px(x0, y0, c); return; }
  for (int i = 0; i <= steps; i++) {
    float t = (float)i / steps;
    px((int)(x0 + dx * t), (int)(y0 + dy * t), c);
  }
}
static void lineThick(int x0, int y0, int x1, int y1, int th, u32 c) {
  for (int o = -th / 2; o <= th / 2; o++) {
    line(x0 + o, y0, x1 + o, y1, c);
    line(x0, y0 + o, x1, y1 + o, c);
  }
}

// ---------------- Fonte 8x8 (maiusculas + acentos) ----------------
// Cada glifo: 8 linhas de 8 bits, bit 7 = pixel da esquerda.
// Os acentos sao desenhados a parte, 2 linhas acima da letra, por isso
// a celula de texto tem 11 px de altura na escala 1.
struct GlyphDef { int cp; u8 rows[8]; };
static const GlyphDef FONT[] = {
  { 'A', { 0x3C,0x66,0x66,0x7E,0x66,0x66,0x66,0x00 } },
  { 'B', { 0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00 } },
  { 'C', { 0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00 } },
  { 'D', { 0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00 } },
  { 'E', { 0x7E,0x60,0x60,0x7C,0x60,0x60,0x7E,0x00 } },
  { 'F', { 0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x00 } },
  { 'G', { 0x3C,0x66,0x60,0x6E,0x66,0x66,0x3C,0x00 } },
  { 'H', { 0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00 } },
  { 'I', { 0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00 } },
  { 'J', { 0x1E,0x0C,0x0C,0x0C,0x0C,0x6C,0x38,0x00 } },
  { 'K', { 0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00 } },
  { 'L', { 0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00 } },
  { 'M', { 0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00 } },
  { 'N', { 0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00 } },
  { 'O', { 0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00 } },
  { 'P', { 0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00 } },
  { 'Q', { 0x3C,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00 } },
  { 'R', { 0x7C,0x66,0x66,0x7C,0x78,0x6C,0x66,0x00 } },
  { 'S', { 0x3E,0x60,0x60,0x3C,0x06,0x06,0x7C,0x00 } },
  { 'T', { 0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00 } },
  { 'U', { 0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00 } },
  { 'V', { 0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00 } },
  { 'W', { 0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00 } },
  { 'X', { 0x66,0x3C,0x18,0x18,0x3C,0x66,0x66,0x00 } },
  { 'Y', { 0x66,0x66,0x3C,0x18,0x18,0x18,0x18,0x00 } },
  { 'Z', { 0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00 } },
  { '0', { 0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00 } },
  { '1', { 0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00 } },
  { '2', { 0x3C,0x66,0x06,0x3C,0x60,0x60,0x7E,0x00 } },
  { '3', { 0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00 } },
  { '4', { 0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00 } },
  { '5', { 0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00 } },
  { '6', { 0x3C,0x60,0x60,0x7C,0x66,0x66,0x3C,0x00 } },
  { '7', { 0x7E,0x06,0x0C,0x18,0x30,0x30,0x30,0x00 } },
  { '8', { 0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00 } },
  { '9', { 0x3C,0x66,0x66,0x3E,0x06,0x06,0x3C,0x00 } },
  { '.', { 0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00 } },
  { ',', { 0x00,0x00,0x00,0x00,0x18,0x18,0x30,0x00 } },
  { ':', { 0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00 } },
  { '!', { 0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00 } },
  { '?', { 0x3C,0x66,0x06,0x1C,0x18,0x00,0x18,0x00 } },
  { '\'', { 0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00 } },
  { '-', { 0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00 } },
  { '+', { 0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00 } },
  { '/', { 0x06,0x06,0x0C,0x18,0x30,0x60,0x60,0x00 } },
  { '(', { 0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00 } },
  { ')', { 0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00 } },
  { '%', { 0x62,0x66,0x0C,0x18,0x30,0x66,0x46,0x00 } },
  { '*', { 0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00 } },
  { '=', { 0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00 } },
  { '>', { 0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00 } },
  { '<', { 0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00 } },
};
static const int FONT_N = sizeof(FONT) / sizeof(FONT[0]);

// Decodifica UTF-8 e devolve o codepoint; avanca o ponteiro.
static int utf8Next(const char *&s) {
  u8 c = (u8)*s;
  if (c < 0x80) { s++; return c; }
  if ((c & 0xE0) == 0xC0) {
    int cp = ((c & 0x1F) << 6) | ((u8)s[1] & 0x3F);
    s += 2; return cp;
  }
  if ((c & 0xF0) == 0xE0) {
    int cp = ((c & 0x0F) << 12) | (((u8)s[1] & 0x3F) << 6) | ((u8)s[2] & 0x3F);
    s += 3; return cp;
  }
  s++; return '?';
}
// Mapeia codepoint para (letra base, acento): 1 agudo, 2 grave, 3 circunflexo, 4 til, 5 cedilha.
static void mapGlyph(int cp, int &base, int &accent) {
  accent = 0; base = cp;
  if (cp >= 'a' && cp <= 'z') base = cp - 'a' + 'A';
  switch (cp) {
    case 0xC1: case 0xE1: base = 'A'; accent = 1; break;
    case 0xC0: case 0xE0: base = 'A'; accent = 2; break;
    case 0xC2: case 0xE2: base = 'A'; accent = 3; break;
    case 0xC3: case 0xE3: base = 'A'; accent = 4; break;
    case 0xC9: case 0xE9: base = 'E'; accent = 1; break;
    case 0xCA: case 0xEA: base = 'E'; accent = 3; break;
    case 0xCD: case 0xED: base = 'I'; accent = 1; break;
    case 0xD3: case 0xF3: base = 'O'; accent = 1; break;
    case 0xD4: case 0xF4: base = 'O'; accent = 3; break;
    case 0xD5: case 0xF5: base = 'O'; accent = 4; break;
    case 0xDA: case 0xFA: base = 'U'; accent = 1; break;
    case 0xC7: case 0xE7: base = 'C'; accent = 5; break;
    default: break;
  }
}
static const u8 *glyphRows(int base) {
  for (int i = 0; i < FONT_N; i++) if (FONT[i].cp == base) return FONT[i].rows;
  return 0;
}
static void drawAccent(int x, int y, int accent, int sc, u32 c) {
  // padroes 2 linhas, 8 colunas
  static const u8 ACC[6][2] = {
    { 0x00, 0x00 }, { 0x18, 0x30 }, { 0x30, 0x18 }, { 0x18, 0x3C }, { 0x54, 0x28 }, { 0x00, 0x00 }
  };
  if (accent == 5) { // cedilha: desenhada abaixo da letra
    static const u8 CED[2] = { 0x18, 0x30 };
    for (int r = 0; r < 2; r++)
      for (int i = 0; i < 8; i++)
        if (CED[r] & (0x80 >> i)) rect(x + i * sc, y + (8 + r) * sc, sc, sc, c);
    return;
  }
  if (accent < 1 || accent > 4) return;
  for (int r = 0; r < 2; r++)
    for (int i = 0; i < 8; i++)
      if (ACC[accent][r] & (0x80 >> i)) rect(x + i * sc, y + r * sc, sc, sc, c);
}
static void drawChar(int x, int y, int cp, int sc, u32 c) {
  int base, accent;
  mapGlyph(cp, base, accent);
  if (base == ' ') return;
  const u8 *rows = glyphRows(base);
  drawAccent(x, y, accent, sc, c);
  if (!rows) rows = glyphRows('?');
  int gy = y + 2 * sc;
  for (int r = 0; r < 8; r++)
    for (int i = 0; i < 8; i++)
      if (rows[r] & (0x80 >> i)) rect(x + i * sc, gy + r * sc, sc, sc, c);
}
static int textWidth(const char *s, int sc) {
  int n = 0;
  const char *p = s;
  while (*p) { utf8Next(p); n++; }
  return n * 9 * sc - (n ? sc : 0);
}
static void drawText(int x, int y, const char *s, int sc, u32 c) {
  const char *p = s;
  int cx = x;
  while (*p) {
    int cp = utf8Next(p);
    drawChar(cx, y, cp, sc, c);
    cx += 9 * sc;
  }
}
static void drawTextC(int cx, int y, const char *s, int sc, u32 c) {
  drawText(cx - textWidth(s, sc) / 2, y, s, sc, c);
}
static void drawTextShadow(int x, int y, const char *s, int sc, u32 c) {
  drawText(x + sc, y + sc, s, sc, rgba(0, 0, 0, 255));
  drawText(x, y, s, sc, c);
}
static void drawTextCShadow(int cx, int y, const char *s, int sc, u32 c) {
  drawTextShadow(cx - textWidth(s, sc) / 2, y, s, sc, c);
}
static void intToStr(int v, char *out) {
  char tmp[16]; int n = 0;
  if (v == 0) { out[0] = '0'; out[1] = 0; return; }
  bool neg = v < 0; if (neg) v = -v;
  while (v) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
  int j = 0;
  if (neg) out[j++] = '-';
  while (n) out[j++] = tmp[--n];
  out[j] = 0;
}
// ---------------- Dados dos niveis (gerados) ----------------
// Legenda: # pedra  H cipo  B barra de balanco  ^ espinhos
// F jato de fogo  L alavanca  G portao de pedra  D porta de saida
// K chave de pedra  R fragmento de reliquia  C coracao  E fera
// J guardiao de barro  M plataforma movel horizontal
// N plataforma movel vertical  T tocha  A altar  P inicio
// Acrescentados no Capitulo 2: W engrenagem viva (perigo giratorio)
// l segunda alavanca  g segundo portao  V alavanca de inversao
// m/n plataformas moveis rapidas  U/u plataforma de contrapeso
// (U desce/sobe 60 px, u 40 px: com o peso da jogadora ela vai para
// um extremo, vazia vai para o outro; a inversao troca os sentidos)
// Acrescentados no Capitulo 3 (fogo): Z lava  y/f bocal de chama
// horizontal (y atira para a esquerda, f para a direita, em ritmo)
// Q pedra que aquece e esfria em ciclo (quente machuca quem pisa)
// S portao de chamas  o alavanca de chama (apaga o portao S)
// e bocal de brasas no teto (derruba brasas em ritmo)
// X fera de brasas (mais rapida e resistente que a fera comum)
// Acrescentados no Capitulo 4 (altitude/vento/neve): { } rajada de
// vento (empurra no sentido da seta, em ciclo com aviso)  i gelo
// escorregadio (solido, pouca friccao)  v neve que desaba (solida,
// racha sob o peso e cai, depois se refaz)  a corrente ascendente
// (coluna de ar que levanta quem pula dentro dela)  t estalactite
// (treme quando Marina passa embaixo e cai)  Y fera alada (voa,
// mergulha na jogadora e aguenta 3 tiros)
// Acrescentados no Capitulo 5 (agua/mergulho): ~ agua para nadar
// (folego limitado, bolhas e superficie refazem o ar)  b bolha de ar
// < > corrente submarina horizontal  + corrente submarina que sobe
// w alavanca de comporta  d comporta (solida, abre na alavanca w;
// a mesma alavanca enche a camara j e esvazia a camara q)
// j camara que enche de agua  q camara que esvazia
// s peixe guardiao  x enguia guardia (criaturas aquaticas)
// z cristal de luz (ilumina a profundidade escura das fases 13 e 14)
struct LevelDef { const char *name; int fase; int w; const char *rows[18]; };
static const LevelDef LEVELS[45] = {
  { "O DESPERTAR DA SELVA", 1, 52, {
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                                                    ",
    "                     RRR                            ",
    "                    #####           RR              ",
    "      RRR                                           ",
    "                                   ####             ",
    "  P                            ###########      D   ",
    "##############   ###################################",
    "##############   ###################################",
    "##############   ###################################",
  } },
  { "CIPOS DO ABISMO", 1, 60, {
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "              H   R  R  R                                   ",
    "              H                                   R         ",
    "              H############           H  R  R     ###       ",
    "              H############           H                     ",
    "              H############           H##########           ",
    "              H############   R  R    H##########           ",
    "  P           H############           H##########        D  ",
    "###########    ##################################   ########",
    "###########    ##################################   ########",
    "###########    ##################################   ########",
  } },
  { "O BALANCO DA QUEDA", 1, 60, {
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                          C                 ",
    "               BBBBBB                                       ",
    "                                         ####               ",
    "                                         ####               ",
    "                          R R        ######## RR    RR      ",
    "  P                           E      ########     E      D  ",
    "#############      #########################################",
    "#############      #########################################",
    "#############      #########################################",
  } },
  { "A ALAVANCA ANTIGA", 2, 58, {
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                      #                                   ",
    "                     ###   RR                             ",
    "                      G   ####                            ",
    "                      G                                   ",
    "                      G R           R  R    R  R          ",
    "  P              L    G          E                     D  ",
    "##########################################################",
    "##########################################################",
    "##########################################################",
  } },
  { "PLATAFORMAS DO MOINHO", 2, 62, {
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                               R  R           ",
    "                                                              ",
    "                                             ########         ",
    "                                             ########         ",
    "                                             ########         ",
    "             R          M                   N########         ",
    "                                   R R       ########         ",
    "  P           ^^^                            ########   E  D  ",
    "#####################          ############# #################",
    "#####################          ############# #################",
    "#####################          ############# #################",
  } },
  { "A CHAVE DE PEDRA", 2, 60, {
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                  H  R R                                    ",
    "                  H       K                                 ",
    "                  H##########                               ",
    "                  H##########                               ",
    "                  H##########                               ",
    "                  H##########  R R      R R                 ",
    "  P         E     H##########       E               E    D  ",
    "############################################################",
    "############################################################",
    "############################################################",
  } },
  { "TOCHAS DO UMBRAL", 3, 58, {
    "##########################################################",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                    T     ",
    "                    T              T                      ",
    "     T                       RR                           ",
    "                            ####                   R      ",
    "                                                       D  ",
    "          R                        R         #############",
    "  P              F     F              F  E   #############",
    "###########################      #########################",
    "###########################      #########################",
    "###########################      #########################",
  } },
  { "GUARDIOES DE BARRO", 3, 62, {
    "##############################################################",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                         H                    ",
    "                                         H  C R               ",
    "                                         H######              ",
    "                            T            H               T    ",
    "      T                                  H                    ",
    "                                         H                    ",
    "                    M                    H                    ",
    "                          RR             H                    ",
    "  P          J                J   ^^                   E   D  ",
    "###################    #######################################",
    "###################    #######################################",
    "###################    #######################################",
  } },
  { "O ALTAR DO AMANHECER", 3, 56, {
    "########################################################",
    "                                                        ",
    "                                                        ",
    "                                                        ",
    "                                                        ",
    "                                                        ",
    "                  R                                     ",
    "                R   R                                   ",
    "                                                 T      ",
    "                              T                         ",
    "     T         BBBBBB                                A  ",
    "                                                   #####",
    "                                                   #####",
    "                        C                  R   #########",
    "  P                         F         J        #########",
    "#############      #####################################",
    "#############      #####################################",
    "#############      #####################################",
  } },
{ "O PORTAO DO TEMPLO", 4, 58, {
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                          RR                              ",
    "                         ####                             ",
    "        R         R                         R             ",
    "                                                    R     ",
    "  P               WW              W   #      E         D  ",
    "##########################################################",
    "##########################################################",
    "##########################################################",
  } },
  { "DENTES E TRILHOS", 4, 62, {
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                R   R   R D   ",
    "                    R  R                    ##################",
    "                   M                        ##################",
    "      R                      C            N ##################",
    "  P                              W #  E     ##################",
    "################          ####################################",
    "################   W  W   ####################################",
    "################          ####################################",
  } },
  { "A PRIMEIRA INVERSAO", 4, 60, {
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                        RR                                  ",
    "     R      R           m               R                   ",
    "                                                            ",
    "  P     V                           F        W  #  E     D  ",
    "####################           #############################",
    "####################           #############################",
    "####################           #############################",
  } },
  { "SALA DOS CONTRAPESOS", 5, 58, {
    "##########################################################",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "  P                                                       ",
    "###########                                               ",
    "########### R       R CR                                  ",
    "###########u        ####                        R         ",
    "###########                   W     #   E              D  ",
    "##########################################################",
    "##########################################################",
    "##########################################################",
  } },
  { "A ORDEM DAS ENGRENAGENS", 5, 60, {
    "############################################################",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                G             g             ",
    "                R           R   G       R     g     R       ",
    "                                G             g     C       ",
    "  P       l           L         G     E       g          D  ",
    "############################################################",
    "############################################################",
    "############################################################",
  } },
  { "O PESO E O RUMO", 5, 58, {
    "##########################################################",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "  P                                         R     R   D   ",
    "###########      ##################   ####################",
    "########### R    ##################   ####################",
    "########### R    ##################   ####################",
    "###########U                       U  ####################",
    "###########         R     R           ####################",
    "###########                   V  C    ####################",
    "##########################################################",
    "##########################################################",
  } },
  { "O CORACAO DE COBRE", 5, 62, {
    "##############################################################",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                              R                               ",
    "        R       R            m            R            R      ",
    "                        C                                     ",
    "  P         W       W                 F     J    #  E      D  ",
    "###########################        ###########################",
    "###########################        ###########################",
    "###########################        ###########################",
  } },
  { "GUARDIOES DO TEMPLO", 5, 62, {
    "##############################################################",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                  K           ",
    "                                               #######        ",
    "              R                  R                      R     ",
    "        C                                    N                ",
    "  P               J       #   W     #   J                  D  ",
    "##############################################################",
    "##############################################################",
    "##############################################################",
  } },
  { "O ALTAR DAS ENGRENAGENS", 5, 58, {
    "##########################################################",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                BBBBB  BBBBB               R              ",
    "                                        #######           ",
    "                R         R           #########           ",
    "                                  C   #########u    R     ",
    "  P                ##          J W  ###########       A   ",
    "#############      ##      ###############################",
    "#############    W ##    W ###############################",
    "#############      ##      ###############################",
  } },
  { "A BOCA DA TUMBA", 6, 58, {
    "##########################################################",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "        T           R                       T             ",
    "            R R R              R R                 R R    ",
    "  P                ZZZ     F        E     ZZ     F     D  ",
    "##########################################################",
    "##########################################################",
    "##########################################################",
  } },
  { "CHAMAS DA PAREDE", 6, 60, {
    "############################################################",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "       T            #                 #   C       T         ",
    "           R R      y   R R R         y             R R     ",
    "  P                 #         E       #       F          D  ",
    "############################################################",
    "############################################################",
    "############################################################",
  } },
  { "PEDRAS QUE ESQUENTAM", 6, 62, {
    "##############################################################",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "       T            R R          T          R R               ",
    "           R R R                                     R R      ",
    "  P               QQQQQQQQ    F    E      QQQQQQQQ         D  ",
    "##################ZZZZZZZZ################ZZZZZZZZ############",
    "##################        ################        ############",
    "##################        ################        ############",
  } },
  { "O PORTAO DE CHAMAS", 7, 60, {
    "############################################################",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                 S                          ",
    "       T                         S              T           ",
    "                     R R R       S   R R             R R    ",
    "  P        ZZZ   o         E     S        F    X         D  ",
    "############################################################",
    "############################################################",
    "############################################################",
  } },
  { "CHUVA DE BRASAS", 7, 62, {
    "##############################################################",
    "                e          e          e          e            ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "        T                                               T     ",
    "           R R       R R                             C        ",
    "  P                             F          E               D  ",
    "##############################################################",
    "##############################################################",
    "##############################################################",
  } },
  { "O RIO DE LAVA", 7, 64, {
    "################################################################",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                       R R R                                    ",
    "                                                                ",
    "       T                 M                   R R          T     ",
    "           R R R                                        R R     ",
    "  P                                  X      QQQQ    F        D  ",
    "#####################ZZZZZZZZZZZZ###############################",
    "#####################            ###############################",
    "#####################            ###############################",
  } },
  { "GUARDIOES DE BRASA", 8, 64, {
    "################################################################",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                       K        ",
    "                                                    #######     ",
    "        T                     T                                 ",
    "             R R                        C   R  N                ",
    "  P                X      ZZZ    J                          D   ",
    "################################################################",
    "################################################################",
    "################################################################",
  } },
  { "A FORNALHA", 8, 68, {
    "####################################################################",
    "            e                                                       ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                                    ",
    "                                                S                   ",
    "       T            #         R R               S             T     ",
    "               R R  y                       C   S              R R  ",
    "  P                 #       QQQQQQQQ    o       S    X    F      D  ",
    "############################ZZZZZZZZ################################",
    "############################        ################################",
    "############################        ################################",
  } },
  { "O ALTAR DO FOGO ETERNO", 8, 62, {
    "##############################################################",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                BBBBBB                                        ",
    "                                                          A   ",
    "                              T                     T ########",
    "       R R R       R R                     C   R      ########",
    "  P                              F    X           ############",
    "###############ZZZZZZZZZ######################################",
    "###############         ######################################",
    "###############         ######################################",
  } },
  { "A SUBIDA DO VENTO", 9, 58, {
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                    }}}}}}}}}}}}}}                        ",
    "                    }}}}}}}}}}}}}}                        ",
    "          T         }}}R  R  R}}}}                T       ",
    "        R R R       }}}}}}}}}}}}}}        R R             ",
    "  P                 }}}}}}}}}}}}}}    ^^^     E       D   ",
    "##########################################################",
    "##########################################################",
    "##########################################################",
  } },
  { "GELO DA ENCOSTA", 9, 60, {
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                            {{{{{{{{{{      ",
    "                                            {{{{{{{{{{      ",
    "                                   T        {{{{{{R R{      ",
    "        R R R         R  R  R               {{{{{{{{{{      ",
    "  P                                     E   {{{{{{{{{{  D   ",
    "####################iiiiiiiiiiii############################",
    "####################            ############################",
    "####################            ############################",
  } },
  { "NEVE QUE DESABA", 9, 62, {
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "          }}}}}}}}                          BBBBBB            ",
    "          }}}}}}}}                                            ",
    "          }}}}}}}}           T                       T        ",
    "      R R }}}}}}}}  R  R              R R                     ",
    "  P       }}}}}}}}                E                       D   ",
    "##################vvvvvvvv##################      ############",
    "##################        ##################      ############",
    "##################        ##################      ############",
  } },
  { "CORRENTES DO PICO", 10, 60, {
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                                                            ",
    "                         aaaaaaaaa                          ",
    "                         aaaaaaaaa                          ",
    "                         aaaaRaaaa                          ",
    "                         aaaaaaaaa                          ",
    "                         aaaaaaaaa      T                   ",
    "                         aaaaRaaaa         R R  C           ",
    "                         aaaaaaaaa                      D   ",
    "                         aaaaaaaaa##########################",
    "                         aaaaRaaaa##########################",
    "        R R R            aaaaaaaaa##########################",
    "  P             E        aaaaaaaaa##########################",
    "######################## aaaaaaaaa##########################",
    "########################          ##########################",
    "########################          ##########################",
  } },
  { "ESTALACTITES", 10, 62, {
    "                ####################################          ",
    "                    t       t       t       t                 ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "                                                              ",
    "          T                                                   ",
    "      R R R             R R             R R       R R         ",
    "  P           E                                           D   ",
    "################################################iiiiiiii######",
    "##############################################################",
    "##############################################################",
  } },
  { "FERA ALADA", 10, 64, {
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                            {{{{{{{{{{          ",
    "                              G             {{{{{{{{{{          ",
    "            T                 G             {{{{R R{{{  T       ",
    "        R R R           C     G  R R        {{{{{{{{{{          ",
    "  P               L           G       Y     {{{{{{{{{{      D   ",
    "################################################################",
    "################################################################",
    "################################################################",
  } },
  { "PONTE NO VENTO", 11, 66, {
    "                          ################                        ",
    "                              t      t                            ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                 BBBBBB }}}}}}}                                   ",
    "                        }}}}}}}                                   ",
    "                        }}}}}}}                    T              ",
    "      R R               }}}R R}           R  R      C             ",
    "  P                     }}}}}}}                         Y     D   ",
    "##################      ################vvvvvvvv##################",
    "##################      ################        ##################",
    "##################      ################        ##################",
  } },
  { "GUARDIOES DO CUME", 11, 66, {
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                      {{{{{{      ",
    "                                                      {{{{{{      ",
    "                                               T      {{{R R      ",
    "       R R R    C             R  R                    {{{{{{      ",
    "  P                   Y                   J         K {{{{{{ D    ",
    "############################iiiiiiii##############################",
    "##################################################################",
    "##################################################################",
  } },
  { "ALTAR DAS NUVENS", 11, 64, {
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                    aaaaaaaaa                   ",
    "                                    aaaaaaaaa                   ",
    "                                    aaaaRaaaa                   ",
    "                                    aaaaaaaaa                   ",
    "                                    aaaaaaaaa       T           ",
    "                                    aaaaRaaaa    C              ",
    "        }}}}}}}}}                   aaaaaaaaa            A      ",
    "        }}}}}}}}}                   aaaaaaaaa###################",
    "        }}}}}}}}}                   aaaaRaaaa###################",
    "        }}}}}}}}}     R  R          aaaaaaaaa###################",
    "  P     }}}}}}}}}               Y   aaaaaaaaa###################",
    "####################vvvvvvvv########aaaaaaaaa###################",
    "####################        ########         ###################",
    "####################        ########         ###################",
  } },
  { "O MERGULHO", 12, 58, {
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "                                                          ",
    "            ~~~~~~~~~~~~~~~~~~~~~~~~                      ",
    "            ~~~~~~~~~~~~~~~~~~~~~~~~                      ",
    "            ~~~~~R~~~~~~s~~~~R~~~~~~                      ",
    "      R R   ~~~~~~~~~~R~~~~~~~~~~R~~      R R   C         ",
    "  P         ~~~~~~~~~~~~~~~~~~~~~~~~          E       D   ",
    "##########################################################",
    "##########################################################",
    "##########################################################",
  } },
  { "BOLHAS DA CIDADE", 12, 64, {
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "              ###################################               ",
    "              ###################################               ",
    "          ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~          ",
    "          ~~~~~~~~~~~~~~~~>>>>>>>>>>>>>~~~~~~~~~~~~~~~          ",
    "          ~~~~~~R~~~~~~~R~>>>>>>>>>>R>>~s~~~~~~~R~~~~~          ",
    "      R   ~~~~~~~~~~b~~~~~>>>>>>b>>>>>>~~~~~b~~~~~~~~~  R       ",
    "  P       ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~      D   ",
    "################################################################",
    "################################################################",
    "################################################################",
  } },
  { "CORRENTE DO FUNDO", 12, 66, {
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "          ~~~~~~~~<<<<<<<<<<<<~~~~~~~~>>>>>>>>>>>>~~~~~~          ",
    "          ~~~~~~~~<<<R<<<<<<<<~~~~~R~~>>>>>>>>>>>>~~~R~~          ",
    "          ~~~~~~~~<<<<<<s<<<<<~~~~~~~~>>>>>>x>>>>>~~~~~~          ",
    "      R   ~~~~~b~~<<<<<<<<<R<<~~~b~~~~>>>>R>>>>>>>~~b~~~  C       ",
    "  P       ~~~~~~~~<<<<<<<<<<<<~~~~~~~~>>>>>>>>>>>>~~~~~~      D   ",
    "##################################################################",
    "##################################################################",
    "##################################################################",
  } },
  { "A COMPORTA ANTIGA", 13, 62, {
    "                              #                               ",
    "                              #                               ",
    "                              #                               ",
    "                              #                               ",
    "                              #                               ",
    "                              #                               ",
    "                              #jjjjjjjjjjjjjjj                ",
    "                              #jjjjjjjjjjjjjjj    R   R       ",
    "                              #jjjjzjjjjjjjjjj            D   ",
    "                              #jjjjjjjjjjjRjjj################",
    "            qqqqqqqqqqqqqqqqqqdjjjjjjjbjjjjjjj################",
    "            qqqqqqqqqqqqqqqqqqdjjjjjjjjjjjjjjj################",
    "            qqqqRqqqqqqqqqqqqqdjjjRjjjjjsjjjjj################",
    "      R     qqqqqqbqqqqqqqqqqqdjjjjjjjjjjjjjjj################",
    "  P         qqqqqqqqqqqqwqqqqqdjjjjjjjjjjjjjjj################",
    "##############################################################",
    "##############################################################",
    "##############################################################",
  } },
  { "RUAS DE CORAL", 13, 66, {
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                +++               ",
    "                                                +++     R C       ",
    "                                                +++          D    ",
    "                                                +R+###############",
    "                                            z   +++###############",
    "                              z                 +++###############",
    "         ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~s~~~+++###############",
    "         ~~~~~R~~~~~~~~~R~~s~~~~R~~~~~~~~~R~~~~~+++###############",
    "     R   ~~~~~~~~b~~~~~~~~~~~~~~~~~~~~~~b~~~~~~~+++###############",
    "  P      ~~~~~~~~~~~^^^~~~~~~~~~~~^^^~~~~~~~~~~~+++###############",
    "##################################################################",
    "##################################################################",
    "##################################################################",
  } },
  { "GUARDIOES DO LAGO", 13, 66, {
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "          ~~~~~~~~~~~~~~~~~~~~z~~~~~~~~~~~~~z~~~~~~~~~~~          ",
    "          ~~~>>>>>>>>>~~~~~~~~~~~~~~~~~~~~~~~~<<<<<<<~~~          ",
    "          ~~~>>>R>>>>>~~~~~~~~~~~~~~~~x~~~~~~~<<<<<<R~~~          ",
    "          ~~~>>>>>>>>>~~~~s~~~R~~~~~~~~~~~~~~~<<<x<<<~~~          ",
    "      R   ~~~>>>>>b>>>~~~~~~~~~~~~K~~~~~R~b~~~<<<<<<<~~~ C        ",
    "  P       ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~     D    ",
    "##################################################################",
    "##################################################################",
    "##################################################################",
  } },
  { "A PROFUNDIDADE ESCURA", 14, 64, {
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "                                                                ",
    "          ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~          ",
    "          ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~          ",
    "          ~~~~~~~~z~~~~~~~~~~~~~~~~~~~~~~~~~~~z~~~~~~~          ",
    "          ~~~~R~~~~~~~~~~~~~~s~~~~~~R~~~~~~~~~~~~~~~~~          ",
    "      z   ~~~~~~~~~~~~~~~~R~~~~~~z~~~~~~~~~~~~~~s~R~~~          ",
    "          ~~~~~~~~~~~~~~b~~~~~~~~~~~~~~~~~b~~~~~~~~~~~  C       ",
    "  P       ~~~~~~~~~~~~^^^~~~~~~~~~~~~~^^^~~~~~~~~~~~~~     D    ",
    "################################################################",
    "################################################################",
    "################################################################",
  } },
  { "CAMARA DAS COMPORTAS", 14, 68, {
    "                            #                                       ",
    "                            #                                       ",
    "                            #                                       ",
    "                            #                                       ",
    "                            #                                       ",
    "                            #                                       ",
    "                            #                     z                 ",
    "                            #jjjjjjjjjjjjjjjj   R         R C       ",
    "                            #jjjzjjjjjjjjjjjj         E       D     ",
    "                            #jjjjjjjjjjjjjRjj#######################",
    "          qqqqqqqqqqqqqqqqqqdjjjjj<<<<<<<jjjj#######################",
    "          qqqqqqqqqqqqqqqqqqdjjjjj<<<<x<<jjjj#######################",
    "          qqqqRqqqqqqqqqqqqqdjjRjj<<<b<<<jjjj#######################",
    "      R   qqqqqqbqqqqqqqqqqqdjjjjj<<<<<<<jjjj#######################",
    "  P       qqqqqqqqqqqqwqqqqqdjjjjjjjjjjjjjjjj#######################",
    "####################################################################",
    "####################################################################",
    "####################################################################",
  } },
  { "ALTAR DA CIDADE SUBMERSA", 14, 66, {
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                                                  ",
    "                                          +++                     ",
    "                                          +++     R z             ",
    "                                          +R+             A       ",
    "          ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~+++#####################",
    "          ~~~~~~~~~~~~~~~~~~~~~~~~~~~~z~~~+++#####################",
    "          ~~~~~~~~~~z~~~~~~~~~~~~~~~~~~~R~+++#####################",
    "          ~~~~~~~~~~~~~~~~~~~~~~~~~~x~~~~~+++#####################",
    "          ~~~~~R~~~~~~~~s~~~~~~~~~~~~~~~~~+++#####################",
    "          ~~~~~~~~~~~~~~~~~~R~~~b~~~~~~~~~+++#####################",
    "      R   ~~~~~~~~b~~~~~~~~~~~C~~~~~~~~~~~+++#####################",
    "  P       ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~+++#####################",
    "##################################################################",
    "##################################################################",
    "##################################################################",
  } },
};

// ---------------- Estado do jogo ----------------
static const int MAXB = 10;     // feras por nivel
static const int MAXBUL = 24;   // tiros
static const int MAXPLAT = 6;   // plataformas moveis
static const int MAXPAR = 90;   // particulas

struct Beast { float x, y, vx; int hp, hpMax, dir, kind; float t; bool alive; };
struct Bullet { float x, y, vx; bool alive; };
// kind: 0 = vai-e-vem (seno), 1 = contrapeso (peso da jogadora move)
// vel: velocidade do vai-e-vem; alcance: curso do contrapeso em px
struct Plat { float x, y, cx, cy, dx, dy; int axis; float t; bool vert; int kind; float vel; float alcance; };
// tipo: 0 = abre o portao G, 1 = abre o portao g, 2 = inversao do rumo,
// 3 = alavanca de chama (apaga o portao de chamas S)
// requer: indice de outra alavanca que precisa ser puxada antes (-1 = livre)
struct Lever { float x, y; bool puxada; int tipo; int requer; };
struct Particle { float x, y, vx, vy, life, max; u32 c; int sz; bool grav; };
// bocal de brasas do teto (capitulo 3): derruba uma brasa em ciclo
struct Brasa { float x, y; int tx; };
// neve que desaba (capitulo 4): estado 0 firme, 1 rachando sob o peso,
// 2 desabada (aguardando se refazer)
struct Neve { int tx, ty; int estado; float timer; };
// estalactite (capitulo 4): estado 0 pendurada, 1 tremendo (aviso),
// 2 caindo, 3 quebrada no chao (aguardando se refazer)
struct Estal { float x, y, cy; int estado; float timer; };
// bolha de ar (capitulo 5): refaz o folego e renasce depois de um tempo
struct Bolha { float x, y; int tx, ty; bool ativa; float timer; };
// cristal de luz (capitulo 5): fonte de luz na profundidade
struct Luz { float x, y; };

static int dificuldade = 1;    // 0 Facil, 1 Medio (padrao, equilibrio original), 2 Dificil, 3 Hard
static const float DIF_HP[4]   = { 0.7f, 1.0f, 1.3f, 1.6f };   // vida das feras
static const float DIF_VEL[4]  = { 0.85f, 1.0f, 1.12f, 1.25f }; // velocidade das feras
static const float DIF_AR[4]   = { 1.3f, 1.0f, 0.85f, 0.7f };   // folego maximo (12 s no Medio)
static float difHp() { return DIF_HP[dificuldade]; }
static float difVel() { return DIF_VEL[dificuldade]; }
static float folegoMax() { return 12.0f * DIF_AR[dificuldade]; }
static const char *linhaDifTitulo() {
  switch (dificuldade) { case 0: return "DIFICULDADE: < FACIL >"; case 2: return "DIFICULDADE: < DIFICIL >"; case 3: return "DIFICULDADE: < HARD >"; }
  return "DIFICULDADE: < MEDIO >";
}
static const char *linhaDif() {
  switch (dificuldade) { case 0: return "DIFICULDADE: FACIL"; case 2: return "DIFICULDADE: DIFICIL"; case 3: return "DIFICULDADE: HARD"; }
  return "DIFICULDADE: MEDIO";
}
static const int DIF_TITULO_Y = 272;
static int tela;               // 0 titulo, 1 mapa, 2 jogando, 3 nivel completo, 4 fim de jogo, 5 capitulo completo, 6 saga completa
static float tempoGlobal;
static int nivelAtual;         // 0..44 (caps de 9 niveis: 36..44 = cap 5)
static int nivelDesbloqueado;  // maior nivel liberado do capitulo 1 (0..8)
static bool capituloFeito;
static int desblCap2;          // maior nivel liberado do capitulo 2 (0..8, local)
static bool cap2Feito;
static int desblCap3;          // maior nivel liberado do capitulo 3 (0..8, local)
static bool cap3Feito;
static int desblCap4;          // maior nivel liberado do capitulo 4 (0..8, local)
static bool cap4Feito;
static int desblCap5;          // maior nivel liberado do capitulo 5 (0..8, local)
static bool cap5Feito;         // quinta reliquia guardada: saga completa
static int sentidoGlobal;      // 1 normal, -1 maquinas invertidas (alavanca V)
static float gearFundo;        // angulo das engrenagens decorativas de fundo
static int pontos, pontosRecorde;
static int fragmentosTotal;
static float camX;

// grade mutavel do nivel carregado
static char grid[18][72];
static int lvlW;
static float spawnX, spawnY;
static float doorX, doorY; static bool temPorta, portaTrancada;
static float altarX, altarY; static bool temAltar;
static const int MAXLEV = 4;
static Lever levers[MAXLEV]; static int nLevers;
static float gateOpen;         // portao G: 0 fechado, 1 aberto
static float gateOpen2;        // portao g: 0 fechado, 1 aberto
static float gateX, gateY; static bool temGate;
static float gate2X, gate2Y; static bool temGate2;
static float chamaOpen;        // portao de chamas S: 0 aceso, 1 apagado
static const int MAXBRASA = 8;
static Brasa brasas[MAXBRASA]; static int nBrasas;
static const int MAXNEVE = 24;
static Neve neves[MAXNEVE]; static int nNeves;
static const int MAXESTAL = 10;
static Estal estals[MAXESTAL]; static int nEstals;
static int ventoDirAtual;      // rajada sobre a jogadora: -1, 0 ou 1
static bool noGelo, naCorrente;
// capitulo 5: comporta, camaras que enchem/esvaziam, bolhas e luz
static float comportaOpen;     // comporta d: 0 fechada, 1 aberta
static float comportaX, comportaY; static bool temComporta;
static bool camaraCheia;       // alavanca w puxada: j enche, q esvazia
static float camaraNivel;      // 0..1 agua da camara j (animacao)
static float esvaziaNivel;     // 1..0 agua da camara q (animacao)
static const int MAXBOLHA = 8;
static Bolha bolhas[MAXBOLHA]; static int nBolhas; static int bolhasPegadas;
static const int MAXLUZ = 12;
static Luz luzes[MAXLUZ]; static int nLuzes;
static bool nadando;           // centro do corpo dentro da agua
static float folego;           // segundos de ar (maximo 12)
static int correnteSubDir;     // corrente submarina sobre a jogadora
static float keyX, keyY; static bool temChave, temChaveNaMao;
static Beast beasts[MAXB]; static int nBeasts;
static Bullet bullets[MAXBUL];
static Plat plats[MAXPLAT]; static int nPlats;
static Particle parts[MAXPAR];
static int fragNivel, fragPegos;

// jogadora
static float plX, plY, plVX, plVY;
static const int PLW = 12, PLH = 30;
static int plDir;              // 1 direita, -1 esquerda
static bool plChao, plCipo;
static float coyote, jumpBuf, invuln, shootCd, animT;
static int coracoes;
static bool swinging;
static float swingPX, swingPY, swingAng, swingVel;
static float lastSafeX, lastSafeY, safeTimer;
static int pontosInicioNivel;

static bool autoMode, touchMode;
static float autoFace;         // alvo da mira quando o piloto esta ativo
static bool emPlataforma;      // piloto: estava sobre plataforma movel
static bool platVert;          // piloto: a plataforma era vertical
static int emCimaDe;           // indice da plataforma sob a jogadora (-1 = nenhuma)
static int platTipo;           // piloto: 0 nenhuma, 1 vai-e-vem H, 2 vai-e-vem V, 3 contrapeso
static int ptrDown, ptrX, ptrY;
static bool ptrClicked;        // clique/toque neste quadro
static int touchBits;          // botoes de toque ativos (calculados no C++)

// avisos contextuais (prompts)
static int promptAtual;        // 0 = nenhum
static float promptTempo;
static bool promptVisto[48];
static void mostraPrompt(int id) {
  if (id < 1 || id > 47 || promptVisto[id]) return;
  promptVisto[id] = true;
  promptAtual = id;
  promptTempo = 5.0f;
}
// mostra mesmo se ja foi visto (ex.: erro de ordem nas alavancas)
static void mostraPromptForcado(int id) {
  if (id < 1 || id > 47) return;
  promptAtual = id;
  promptTempo = 5.0f;
}

static char tileAt(int tx, int ty) {
  if (tx < 0 || tx >= lvlW || ty < 0 || ty >= 18) return ' ';
  return grid[ty][tx];
}
static bool solidTile(int tx, int ty) {
  char c = tileAt(tx, ty);
  if (c == '#' || c == 'Q' || c == 'i' || c == 'v') return true;
  if (c == 'G' && gateOpen < 0.7f) return true;
  if (c == 'g' && gateOpen2 < 0.7f) return true;
  if (c == 'S' && chamaOpen < 0.7f) return true;
  if (c == 'd' && comportaOpen < 0.7f) return true;
  return false;
}
// capitulo de um nivel: blocos de 9 (0..8 cap 1, ..., 36..44 cap 5)
static int capDoNivel(int idx) { return idx / 9; }
static int inicioDoCapitulo(int cap) { return cap * 9; }
static int fimDoCapitulo(int cap) { return cap * 9 + 8; }
static bool solidPx(float x, float y) {
  return solidTile((int)(x / TILE), (int)(y / TILE));
}
// colisao AABB com solidos; devolve true se bateu no eixo testado
static bool boxSolid(float x, float y, float w, float h) {
  int tx0 = (int)(x / TILE), tx1 = (int)((x + w - 0.01f) / TILE);
  int ty0 = (int)(y / TILE), ty1 = (int)((y + h - 0.01f) / TILE);
  for (int ty = ty0; ty <= ty1; ty++)
    for (int tx = tx0; tx <= tx1; tx++)
      if (solidTile(tx, ty)) return true;
  return false;
}
static void spawnParticles(float x, float y, int n, u32 c, int sz, float spd, bool grav) {
  for (int i = 0; i < MAXPAR && n > 0; i++) {
    if (parts[i].life > 0) continue;
    parts[i].x = x; parts[i].y = y;
    float a = rngF() * 6.28318f;
    float s = spd * (0.3f + rngF() * 0.7f);
    parts[i].vx = cosf2(a) * s; parts[i].vy = sinf2(a) * s - spd * 0.35f;
    parts[i].max = parts[i].life = rngRange(0.25f, 0.6f);
    parts[i].c = c; parts[i].sz = sz; parts[i].grav = grav;
    n--;
  }
}
static void updateParticles(float dt) {
  for (int i = 0; i < MAXPAR; i++) {
    if (parts[i].life <= 0) continue;
    parts[i].life -= dt;
    if (parts[i].grav) parts[i].vy += 500 * dt;
    parts[i].x += parts[i].vx * dt;
    parts[i].y += parts[i].vy * dt;
  }
}

// fase do jato de fogo: 0 desligado, 1 aviso, 2 queimando
static float fireTempo(int tx) {
  float ciclo = 2.6f;
  float t = tempoGlobal + tx * 0.37f;
  return t - (int)(t / ciclo) * ciclo;
}
static int firePhase(int tx) {
  float f = fireTempo(tx);
  if (f < 1.2f) return 0;
  if (f < 1.6f) return 1;
  return 2;
}
// pedra que aquece (Q): ciclo de 4,4 s igual para todas as pedras do
// nivel, para a ponte inteira esquentar e esfriar junta (justo de ler)
// 0 fria (segura), 1 esquentando (aviso), 2 quente (machuca)
static float pedraTempo() {
  float ciclo = 4.4f;
  return tempoGlobal - (int)(tempoGlobal / ciclo) * ciclo;
}
static int pedraPhase() {
  float f = pedraTempo();
  if (f < 2.4f) return 0;
  if (f < 3.0f) return 1;
  return 2;
}
// brasa cadente: ciclo de 2,2 s por bocal; devolve o y da brasa ou
// -1 quando ela esta recarregando no bocal (brilho de aviso)
static float brasaY(const Brasa &b) {
  float ciclo = 2.2f;
  float t = tempoGlobal + b.tx * 0.53f;
  float f = t - (int)(t / ciclo) * ciclo;
  if (f > 1.4f) return -1;
  return b.y + 16 + (f / 1.4f) * 248;
}

// rajada de vento: ciclo de 5 s igual no nivel inteiro (justo de ler):
// 0 calmaria, 1 aviso (o ar comeca a assobiar), 2 rajada empurrando
static float ventoTempo() {
  float ciclo = 5.0f;
  return tempoGlobal - (int)(tempoGlobal / ciclo) * ciclo;
}
static int ventoPhase() {
  float f = ventoTempo();
  if (f < 2.0f) return 0;
  if (f < 2.7f) return 1;
  return 2;
}
// sentido do vento sobre um ponto (tiles { e } no corpo): -1, 0 ou 1
static int ventoEm(float x, float y) {
  int tx0 = (int)(x / TILE), tx1 = (int)((x + PLW - 1) / TILE);
  int ty0 = (int)(y / TILE), ty1 = (int)((y + PLH - 1) / TILE);
  for (int j = ty0; j <= ty1; j++)
    for (int i = tx0; i <= tx1; i++) {
      char c = tileAt(i, j);
      if (c == '}') return 1;
      if (c == '{') return -1;
    }
  return 0;
}
static bool emCorrente(float x, float y) {
  int tx0 = (int)(x / TILE), tx1 = (int)((x + PLW - 1) / TILE);
  int ty0 = (int)(y / TILE), ty1 = (int)((y + PLH - 1) / TILE);
  for (int j = ty0; j <= ty1; j++)
    for (int i = tx0; i <= tx1; i++)
      if (tileAt(i, j) == 'a') return true;
  return false;
}

// agua do capitulo 5: tiles diretos e marcadores mergulhados
// (fragmento, bolha, cristal, chave e alavanca dentro da agua)
static bool aguaDireta(char c) {
  if (c == '~' || c == '<' || c == '>' || c == '+') return true;
  if (c == 'j') return camaraNivel > 0.55f;
  if (c == 'q') return esvaziaNivel > 0.55f;
  return false;
}
static bool aguaTile(int tx, int ty) {
  char c = tileAt(tx, ty);
  if (aguaDireta(c)) return true;
  if (c == 'R' || c == 'C' || c == 'K' || c == 'z' || c == 'b' || c == 'w') {
    return aguaDireta(tileAt(tx - 1, ty)) || aguaDireta(tileAt(tx + 1, ty)) ||
           aguaDireta(tileAt(tx, ty - 1)) || aguaDireta(tileAt(tx, ty + 1));
  }
  return false;
}
static bool aguaEm(float x, float y) {
  return aguaTile((int)(x / TILE), (int)(y / TILE));
}
// corrente submarina sobre o corpo: -1 esquerda, 1 direita, 2 sobe
static int correnteSubEm(float x, float y) {
  int tx0 = (int)(x / TILE), tx1 = (int)((x + PLW - 1) / TILE);
  int ty0 = (int)(y / TILE), ty1 = (int)((y + PLH - 1) / TILE);
  int r = 0;
  for (int j = ty0; j <= ty1; j++)
    for (int i = tx0; i <= tx1; i++) {
      char c = tileAt(i, j);
      if (c == '<') return -1;
      if (c == '>') return 1;
      if (c == '+') r = 2;
    }
  return r;
}

static void carregaNivel(int idx) {
  nivelAtual = idx;
  const LevelDef &L = LEVELS[idx];
  lvlW = L.w;
  nBeasts = 0; nPlats = 0; nLevers = 0; nBrasas = 0; nNeves = 0; nEstals = 0;
  nBolhas = 0; nLuzes = 0; bolhasPegadas = 0;
  ventoDirAtual = 0; noGelo = false; naCorrente = false;
  nadando = false; folego = folegoMax(); correnteSubDir = 0;
  temPorta = temAltar = temChave = false;
  temGate = temGate2 = false; temComporta = false;
  gateOpen = 0; gateOpen2 = 0; chamaOpen = 0; sentidoGlobal = 1;
  comportaOpen = 0; camaraCheia = false; camaraNivel = 0; esvaziaNivel = 1;
  emCimaDe = -1; platTipo = 0;
  temChaveNaMao = false;
  fragNivel = 0; fragPegos = 0;
  for (int i = 0; i < MAXBUL; i++) bullets[i].alive = false;
  for (int i = 0; i < MAXPAR; i++) parts[i].life = 0;
  // passo 1: copia a grade inteira (a procura de chao das feras precisa
  // das linhas de baixo ja carregadas)
  for (int y = 0; y < 18; y++) {
    for (int x = 0; x < 72; x++) {
      char c = ' ';
      if (x < lvlW) {
        const char *row = L.rows[y];
        int len = 0; while (row[len]) len++;
        if (x < len) c = row[x];
      }
      grid[y][x] = c;
    }
  }
  // passo 2: varre os marcadores e cria as entidades
  for (int y = 0; y < 18; y++) {
    for (int x = 0; x < lvlW; x++) {
      char c = grid[y][x];
      float wx = x * TILE, wy = y * TILE;
      switch (c) {
        case 'P': spawnX = wx + 4; spawnY = wy + TILE - PLH; grid[y][x] = ' '; break;
        case 'D': doorX = wx; doorY = wy; temPorta = true; break;
        case 'A': altarX = wx; altarY = wy; temAltar = true; break;
        case 'L': case 'l': case 'V': case 'o': case 'w': {
          if (nLevers < MAXLEV) {
            Lever &lv = levers[nLevers++];
            lv.x = wx; lv.y = wy; lv.puxada = false; lv.requer = -1;
            lv.tipo = (c == 'L') ? 0 : ((c == 'l') ? 1 : ((c == 'V') ? 2 : ((c == 'w') ? 4 : 3)));
          }
          break;
        }
        case 'b': {
          if (nBolhas < MAXBOLHA) {
            bolhas[nBolhas].x = wx + 10; bolhas[nBolhas].y = wy + 10;
            bolhas[nBolhas].tx = x; bolhas[nBolhas].ty = y;
            bolhas[nBolhas].ativa = true; bolhas[nBolhas].timer = 0;
            nBolhas++;
          }
          break;
        }
        case 'z': {
          if (nLuzes < MAXLUZ) {
            luzes[nLuzes].x = wx + 10; luzes[nLuzes].y = wy + 10; nLuzes++;
          }
          break;
        }
        case 'e': {
          if (nBrasas < MAXBRASA) {
            brasas[nBrasas].x = wx + 10; brasas[nBrasas].y = wy;
            brasas[nBrasas].tx = x; nBrasas++;
          }
          break;
        }
        case 'v': {
          if (nNeves < MAXNEVE) {
            neves[nNeves].tx = x; neves[nNeves].ty = y;
            neves[nNeves].estado = 0; neves[nNeves].timer = 0; nNeves++;
          }
          break;
        }
        case 't': {
          if (nEstals < MAXESTAL) {
            estals[nEstals].x = wx + 10; estals[nEstals].y = wy;
            estals[nEstals].cy = wy + 8; estals[nEstals].estado = 0;
            estals[nEstals].timer = 0; nEstals++;
          }
          grid[y][x] = ' ';
          break;
        }
        case 'K': keyX = wx; keyY = wy; temChave = true; break;
        case 'R': fragNivel++; break;
        case 'E': case 'J': case 'X': case 'Y': case 's': case 'x': {
          if (nBeasts < MAXB) {
            Beast &b = beasts[nBeasts++];
            // procura o chao abaixo do marcador
            int gy = y;
            while (gy < 17 && !solidTile(x, gy + 1)) gy++;
            b.kind = (c == 'J') ? 1 : ((c == 'X') ? 2 : ((c == 'Y') ? 3 : ((c == 's') ? 4 : ((c == 'x') ? 5 : 0))));
            b.x = wx + 2;
            // a fera alada e as criaturas aquaticas nascem na altura do marcador
            b.y = (b.kind >= 3) ? wy : (gy + 1) * TILE - (b.kind == 1 ? 26 : (b.kind == 2 ? 22 : 17));
            b.vx = 0; b.dir = (nBeasts % 2) ? 1 : -1;
            { int baseHp = (b.kind == 1) ? 5 : ((b.kind == 2 || b.kind == 5) ? 4 : ((b.kind == 3) ? 3 : ((b.kind == 4) ? 2 : (L.fase == 1 ? 2 : 3))));
              b.hpMax = (int)(baseHp * difHp() + 0.5f); if (b.hpMax < 1) b.hpMax = 1; b.hp = b.hpMax; }
            b.t = rngF() * 2; b.alive = true;
          }
          // criatura aquatica deixa agua no lugar do marcador
          grid[y][x] = (c == 's' || c == 'x') ? '~' : ' ';
          break;
        }
        case 'M': case 'N': case 'm': case 'n': case 'U': case 'u': {
          if (nPlats < MAXPLAT) {
            Plat &p = plats[nPlats++];
            p.cx = wx; p.cy = wy; p.x = wx; p.y = wy;
            p.dx = 0; p.dy = 0;
            p.vert = (c == 'N' || c == 'n' || c == 'U' || c == 'u');
            p.axis = 0; p.t = rngF() * 6.28f;
            p.kind = (c == 'U' || c == 'u') ? 1 : 0;
            p.vel = (c == 'm' || c == 'n') ? 1.7f : 0.9f;
            p.alcance = (c == 'U') ? 60.0f : 40.0f;
            // o contrapeso comeca no extremo de cima, onde a jogadora embarca
            if (p.kind == 1) p.y = wy - p.alcance;
          }
          grid[y][x] = ' ';
          break;
        }
        default: break;
      }
    }
  }
  // posicao dos portoes (para as engrenagens decorativas ao lado deles)
  for (int y = 0; y < 18; y++)
    for (int x = 0; x < lvlW; x++) {
      if (grid[y][x] == 'G' && !temGate) { gateX = x * TILE; gateY = y * TILE; temGate = true; }
      if (grid[y][x] == 'g' && !temGate2) { gate2X = x * TILE; gate2Y = y * TILE; temGate2 = true; }
      if (grid[y][x] == 'd' && !temComporta) { comportaX = x * TILE; comportaY = y * TILE; temComporta = true; }
    }
  // ordem das alavancas: a alavanca do portao g so gira depois da do G,
  // quando o nivel tem as duas (a "ordem certa" da Sala dos Contrapesos)
  for (int i = 0; i < nLevers; i++) {
    if (levers[i].tipo != 1) continue;
    for (int j = 0; j < nLevers; j++)
      if (levers[j].tipo == 0) levers[i].requer = j;
  }
  portaTrancada = temChave;
  plX = spawnX; plY = spawnY; plVX = 0; plVY = 0;
  plDir = 1; plChao = false; plCipo = false; swinging = false;
  invuln = 0; shootCd = 0; coyote = 0; jumpBuf = 0;
  lastSafeX = spawnX; lastSafeY = spawnY; safeTimer = 0;
  pontosInicioNivel = pontos;
  promptAtual = 0; promptTempo = 0;
  camX = clampf(plX - W / 2, 0, lvlW * TILE - W);
}

static void danoJogadora(float fromX) {
  if (invuln > 0 || tela != 2) return;
  coracoes--;
  invuln = 1.4f;
  plVX = (plX + PLW / 2 < fromX) ? -140 : 140;
  plVY = -220;
  swinging = false; plCipo = false;
  spawnParticles(plX + PLW / 2, plY + PLH / 2, 10, rgba(230, 80, 70, 255), 3, 130, true);
  if (coracoes <= 0) {
    tela = 4; // fim de jogo
  }
}

static void completaNivel() {
  pontos += 250;
  int cap = capDoNivel(nivelAtual);
  int ini = inicioDoCapitulo(cap), fim = fimDoCapitulo(cap);
  int local = nivelAtual - ini;
  if (cap == 0) {
    if (local >= nivelDesbloqueado && nivelAtual < fim) nivelDesbloqueado = local + 1;
  } else if (cap == 1) {
    if (local >= desblCap2 && nivelAtual < fim) desblCap2 = local + 1;
  } else if (cap == 2) {
    if (local >= desblCap3 && nivelAtual < fim) desblCap3 = local + 1;
  } else if (cap == 3) {
    if (local >= desblCap4 && nivelAtual < fim) desblCap4 = local + 1;
  } else {
    if (local >= desblCap5 && nivelAtual < fim) desblCap5 = local + 1;
  }
  if (temAltar || nivelAtual == fim) {
    pontos += 1000;
    if (cap == 0) { capituloFeito = true; nivelDesbloqueado = 8; }
    else if (cap == 1) { cap2Feito = true; desblCap2 = 8; }
    else if (cap == 2) { cap3Feito = true; desblCap3 = 8; }
    else if (cap == 3) { cap4Feito = true; desblCap4 = 8; }
    else { cap5Feito = true; desblCap5 = 8; }
    // a quinta reliquia fecha a saga inteira: tela propria
    tela = (cap == 4) ? 6 : 5;
  } else {
    tela = 3;
  }
  if (pontos > pontosRecorde) pontosRecorde = pontos;
}

// ---------------- Piloto automatico (testes e demonstracao) ----------------
static void autoInput(int &in) {
  // alvo: primeira alavanca livre (respeitando a ordem entre elas) >
  // chave (se porta trancada) > porta/altar
  float tx, ty;
  const Lever *alvoAlavanca = 0;
  for (int i = 0; i < nLevers; i++) {
    if (levers[i].puxada) continue;
    if (levers[i].requer >= 0 && !levers[levers[i].requer].puxada) continue;
    alvoAlavanca = &levers[i];
    break;
  }
  if (alvoAlavanca) { tx = alvoAlavanca->x + 10; ty = alvoAlavanca->y; }
  else if (temChave && !temChaveNaMao) { tx = keyX + 10; ty = keyY; }
  else if (temAltar) { tx = altarX + 10; ty = altarY; }
  else { tx = doorX + 10; ty = doorY; }
  float pcx = plX + PLW / 2, pcy = plY + PLH / 2;
  // fera perto: encara, atira e recua para manter distancia
  // (so entra em combate com a linha de tiro livre: atras de um pilar
  // ou de um portao fechado, o tiro morre na pedra e ela avancaria
  // atirando para sempre sem sair do lugar)
  Beast *perto = 0; float melhor = 1e9f;
  for (int i = 0; i < nBeasts; i++) {
    if (!beasts[i].alive) continue;
    float bcx2 = beasts[i].x + 13;
    float d = fabsf2(bcx2 - pcx);
    if (d >= melhor) continue;
    bool bloqueado = false;
    float passo = bcx2 > pcx ? 8.0f : -8.0f;
    for (float sx = pcx + passo * 2; (passo > 0 && sx < bcx2 - 6) || (passo < 0 && sx > bcx2 + 6); sx += passo) {
      if (solidPx(sx, plY + 13)) { bloqueado = true; break; }
    }
    if (!bloqueado) { melhor = d; perto = &beasts[i]; }
  }
  // o tiro sai na altura plY+13: so ha combate de verdade com a fera
  // quase no mesmo piso (num pilar ou patamar acima, o tiro passa por
  // cima da cabeca dela e ninguem sai do lugar)
  if (perto && melhor < 150 && fabsf2(perto->y - plY) < 20 && !nadando) {
    autoFace = perto->x + 13;
    in |= 32; // atira
    if (melhor < 88) {
      // recua, mas nunca para dentro de um vao: sem chao atras, segura e atira
      int recuo = (perto->x + 13 < pcx) ? 1 : -1;
      bool chaoAtras = solidPx(pcx + recuo * 30, plY + PLH + 6);
      if (chaoAtras) in |= (recuo > 0 ? 2 : 1);
    }
    return;
  }
  // nadando: guia nas quatro direcoes ate o alvo; com o folego
  // acabando, desvia para a bolha de ar ativa mais perto
  if (nadando) {
    float gx = tx, gy = ty;
    if (folego < 3.5f) {
      float melhorB = 1e9f;
      for (int i = 0; i < nBolhas; i++) {
        if (!bolhas[i].ativa) continue;
        float d = fabsf2(bolhas[i].x - pcx) + fabsf2(bolhas[i].y - pcy);
        if (d < melhorB) { melhorB = d; gx = bolhas[i].x; gy = bolhas[i].y; }
      }
    }
    if (gx > pcx + 6) in |= 2;
    else if (gx < pcx - 6) in |= 1;
    if (gy < pcy - 10) in |= 4;
    else if (gy > pcy + 16) in |= 8;
    // coral/espinho no fundo da agua: nada por cima, nunca encosta
    {
      int dirN = (in & 2) ? 1 : ((in & 1) ? -1 : 0);
      int ftxN = (int)(pcx / TILE), ftyN = (int)((plY + PLH - 2) / TILE);
      if (tileAt(ftxN, ftyN) == '^' || tileAt(ftxN + dirN, ftyN) == '^' ||
          tileAt(ftxN + dirN, ftyN - 1) == '^') { in &= ~8; in |= 4; }
    }
    // parede do patamar a frente com os pes abaixo do topo: sobe
    // nadando ate passar da beira (saida da camara cheia p/ a porta)
    if (gx > pcx + 6 && solidPx(pcx + 17, plY + PLH + 4)) in |= 4;
    if (gx < pcx - 6 && solidPx(pcx - 17, plY + PLH + 4)) in |= 4;
    // alvo em patamar seco acima: com a cabeca fora da agua, salta p/ fora
    if (ty < pcy - 30 && !aguaEm(pcx, plY + 2)) in |= 16 | 4;
    // criatura aquatica perto e alinhada: atira nadando e abre
    // distancia para tras e para cima, sem encostar nela
    if (perto && melhor < 155 && fabsf2(perto->y - plY) < 28) {
      autoFace = perto->x + 13;
      in |= 32;
      if (melhor < 82) {
        in &= ~(1 | 2 | 8);
        in |= (perto->x + 13 < pcx) ? 2 : 1;
        in |= 4;
      }
    }
    for (int i = 0; i < nLevers; i++) {
      if (levers[i].puxada) continue;
      if (levers[i].requer >= 0 && !levers[levers[i].requer].puxada) continue;
      if (fabsf2(levers[i].x + 10 - pcx) < 18 && fabsf2(levers[i].y - plY) < 44) in |= 64;
    }
    return;
  }
  // corrente ascendente: dentro dela, so guia para o alvo e deixa
  // o ar levantar (nada de pular nem de combater no meio da subida)
  if (emCorrente(plX, plY)) {
    if (tx > pcx + 4) in |= 2;
    else if (tx < pcx - 4) in |= 1;
    return;
  }
  // movimento horizontal em direcao ao alvo
  if (tx > pcx + 8) in |= 2;
  else if (tx < pcx - 8) in |= 1;
  int dir = (in & 2) ? 1 : ((in & 1) ? -1 : plDir);
  // cipo: sobe se o alvo esta acima e ha cipo no corpo
  bool noCipo = false;
  {
    int tx0 = (int)(plX / TILE), tx1 = (int)((plX + PLW - 1) / TILE);
    int ty0 = (int)(plY / TILE), ty1 = (int)((plY + PLH - 1) / TILE);
    for (int j = ty0; j <= ty1 && !noCipo; j++)
      for (int i = tx0; i <= tx1; i++) if (tileAt(i, j) == 'H') noCipo = true;
  }
  if (noCipo) {
    if (!plChao && !plCipo) { in |= 4; return; }   // no ar: agarra o cipo
    if (plCipo) {
      // escalando: se ha plataforma ao lado logo abaixo dos pes, sai para ela
      int lado = tx > pcx ? 1 : -1;
      int bx = (int)((pcx + lado * 16) / TILE);
      int rowPes = (int)((plY + PLH) / TILE);
      int rowAbaixo = (int)((plY + PLH + 8) / TILE);
      if (!solidTile(bx, rowPes) && solidTile(bx, rowAbaixo)) { in |= (lado > 0 ? 2 : 1); return; }
      // com parede/plataforma ao lado, a saida e por cima: continua subindo.
      // so desce se o lado esta livre e o alvo esta bem abaixo.
      bool paredeAoLado = solidTile(bx, rowPes) || solidTile(bx, rowPes - 1);
      if (ty > pcy + 40 && !paredeAoLado) { in |= 8; return; }
      in |= 4; return;   // por padrao, continua subindo
    }
    if (ty < pcy - 30) { in |= 4 | 16; return; }   // no chao: pula segurando para cima
    if (ty > pcy + 40) { in |= 8; return; }
  }
  // balanco: bombeia para ganhar embalo e so solta no pico para a frente
  static int swingQuadros = 0;
  if (!swinging) swingQuadros = 0;
  if (swinging) {
    swingQuadros++;
    // bombeia em fase com o movimento (aperta para o lado para onde o
    // balanco esta indo): o embalo cresce a cada ciclo, como faz um
    // jogador humano; apertar sempre para o mesmo lado nao amplifica
    if (swingVel > 0.05f) in |= 2;
    else if (swingVel < -0.05f) in |= 1;
    else if (dir > 0) in |= 2; else in |= 1;
    if (swingQuadros > 55) {
      if (dir > 0 && swingAng > 0.55f && swingVel > 0) in |= 16;
      if (dir < 0 && swingAng < -0.55f && swingVel < 0) in |= 16;
    }
    return;
  }
  if (plChao) {
    float frenteX = dir > 0 ? plX + PLW + 4 : plX - 4;
    float peY = plY + PLH - 4;
    bool parede = solidPx(frenteX, plY + 6) || solidPx(frenteX, peY);
    bool chaoFrente = solidPx(frenteX, plY + PLH + 6);
    int fty = (int)((plY + PLH - 2) / TILE);
    int ftx = (int)(frenteX / TILE);
    bool perigo = (tileAt(ftx, fty) == '^' || tileAt(ftx, fty) == 'W' || tileAt(ftx, fty) == 'Z');
    // jato de fogo a frente: queimando ou avisando, espera; apagado, atravessa
    int ftx2 = (int)((pcx + dir * 26) / TILE);
    if (tileAt(ftx2, fty) == 'F' && dir != 0) {
      int ph = firePhase(ftx2);
      if (ph == 2) { in &= ~(1 | 2); return; }
      if (ph == 1 && fabsf2(ftx2 * TILE + 10 - pcx) < 44) { in &= ~(1 | 2); return; }
    }
    // chama horizontal (bocal y atirando para a esquerda): espera fora
    // do alcance ate o ciclo apagar com folga para atravessar e pular
    // o pilar; ja dentro do alcance, segue em frente sem parar
    for (int i = 1; i <= 6; i++) {
      int bx3 = (int)(pcx / TILE) + dir * i;
      for (int j = fty - 1; j <= fty; j++) {
        if (tileAt(bx3, j) != 'y') continue;
        float dist = dir > 0 ? (bx3 * TILE - pcx) : (pcx - (bx3 + 1) * TILE);
        if (dist > 34 && dist < 118) {
          int ph = firePhase(bx3);
          if (ph != 0 || fireTempo(bx3) > 0.6f) { in &= ~(1 | 2); return; }
        }
      }
    }
    // pedra que aquece: so pisa na ponte com a pedra fria e com folga
    // de ciclo para atravessar; ja em cima dela, segue sem parar
    {
      char sobPes = tileAt((int)(pcx / TILE), (int)((plY + PLH + 4) / TILE));
      char aFrente = tileAt(ftx, fty);
      char aFrenteBaixo = tileAt(ftx, fty + 1);
      if (sobPes != 'Q' && (aFrente == 'Q' || aFrenteBaixo == 'Q')) {
        if (pedraPhase() != 0 || pedraTempo() > 1.2f) { in &= ~(1 | 2); return; }
      }
    }
    // rajada contraria a frente: espera a calmaria para atravessar
    // (ja dentro da zona, segue em frente sem parar no meio dela)
    if (ventoDirAtual == 0 && ventoPhase() != 0) {
      for (int i = 1; i <= 4; i++) {
        int bx3 = (int)(pcx / TILE) + dir * i;
        for (int j = fty - 3; j <= fty; j++) {
          char c = tileAt(bx3, j);
          if ((c == '{' && dir > 0) || (c == '}' && dir < 0)) {
            if (ventoPhase() == 2 || ventoTempo() > 1.2f) { in &= ~(1 | 2); return; }
          }
        }
      }
    }
    // estalactite tremendo ou caindo a frente: espera ela cair
    for (int i = 0; i < nEstals; i++) {
      if (estals[i].estado != 1 && estals[i].estado != 2) continue;
      float dist = (estals[i].x - pcx) * dir;
      if (dist > 16 && dist < 66) { in &= ~(1 | 2); return; }
    }
    // chuva de brasas: espera a brasa cair antes de passar embaixo
    for (int i = 0; i < nBrasas; i++) {
      float dist = (brasas[i].x - pcx) * dir;
      if (dist < 8 || dist > 52) continue;
      float by = brasaY(brasas[i]);
      if (by > plY - 80 && by < plY + PLH) { in &= ~(1 | 2); return; }
    }
    if (emPlataforma) {
      if (platTipo == 3 && emCimaDe >= 0) {
        // contrapeso: no meio do curso, fica em cima e deixa o peso
        // trabalhar; num extremo, sai para o patamar do lado do alvo
        Plat &cp = plats[emCimaDe];
        bool noTopo = cp.y <= cp.cy - cp.alcance + 3;
        bool naBase = cp.y >= cp.cy + cp.alcance - 3;
        if (noTopo || naBase) {
          int lado = tx > pcx ? 1 : -1;
          int bx2 = (int)((pcx + lado * 16) / TILE);
          int rowPes = (int)((plY + PLH) / TILE);
          bool mesmoNivel = solidTile(bx2, rowPes);
          bool degrauAbaixo = !solidTile(bx2, rowPes) && solidTile(bx2, rowPes + 1);
          if (mesmoNivel || degrauAbaixo) { in |= (lado > 0 ? 2 : 1); return; }
          // no topo, com o alvo ao lado na mesma altura: anda (o salto
          // do fluxo normal cuida do vao ao sair da plataforma)
          if (noTopo && ty < pcy + 40) { in |= (lado > 0 ? 2 : 1); return; }
        }
        return;
      }
      // sobre plataforma movel: nada de pular por impulso
      int bx = (int)((pcx + dir * 16) / TILE);
      if (platVert) {
        // elevador: fica quieto ate o topo do bloco ao lado alinhar com os pes
        int topoLado = -1;
        for (int r = 2; r < 18; r++) if (solidTile(bx, r)) { topoLado = r * TILE; break; }
        if (topoLado >= 0 && fabsf2((plY + PLH) - topoLado) < 24) in |= (dir > 0 ? 2 : 1);
        else in &= ~(1 | 2);
        return;
      }
      if (!chaoFrente) {
        // sobre o vao: so pula quando ha margem pousavel no alcance
        // (a margem pode estar abaixo do nivel da plataforma)
        if (solidPx(pcx + dir * 90, plY + PLH + 64) && !solidPx(pcx + dir * 90, plY + PLH + 44)) { in |= 16; return; }
        // do meio da plataforma a sonda nao alcanca a margem em fossos
        // largos: anda ate a beira do lado do alvo e tenta de novo
        if (emCimaDe >= 0) {
          Plat &p = plats[emCimaDe];
          if (dir > 0 && pcx < p.x + 56 - 16) { in |= 2; return; }
          if (dir < 0 && pcx > p.x + 16) { in |= 1; return; }
        }
        in &= ~(1 | 2);
        return;
      }
      // plataforma sobre terra firme: segue o fluxo normal
    }
    if (parede || perigo) in |= 16;
    else if (!chaoFrente) {
      // beira de vao: decide como atravessar
      bool margemPerto = solidPx(pcx + dir * 100, plY + PLH + 6) && !solidPx(pcx + dir * 100, plY + PLH - 14);
      // sonda a queda sem sair da grade (o fundo do mundo e a fileira 17)
      float sondaY = plY + PLH + 130; if (sondaY > 17 * TILE + 10) sondaY = 17 * TILE + 10;
      bool quedaAbaixo = solidPx(pcx + dir * 40, sondaY);
      bool barraPerto = false;
      for (int i = 0; i < 7 && !barraPerto; i++) {
        int bx2 = (int)((pcx + dir * (20 + i * 18)) / TILE);
        for (int j = -5; j <= -3; j++) if (tileAt(bx2, fty + j) == 'B') barraPerto = true;
      }
      bool embarque = false;
      for (int i = 0; i < nPlats && !embarque; i++) {
        Plat &p = plats[i];
        if (fabsf2((p.x + 28) - (pcx + dir * 55)) < 42 && fabsf2(p.y - (plY + PLH)) < 78) embarque = true;
      }
      bool estaticaPerto = solidPx(pcx + dir * 70, plY - 40);
      // margem pousavel um pouco abaixo a frente (degrau de descida com vao)
      bool margemAbaixo = solidPx(pcx + dir * 85, plY + PLH + 66) && !solidPx(pcx + dir * 85, plY + PLH + 40);
      bool correntePerto = false;
      for (int i = 0; i < 7 && !correntePerto; i++) {
        int bx3 = (int)((pcx + dir * (20 + i * 18)) / TILE);
        for (int j = -6; j <= 1; j++) if (tileAt(bx3, fty + j) == 'a') correntePerto = true;
      }
      bool cipoPerto = false;
      for (int i = 0; i < 6 && !cipoPerto; i++) {
        int bx3 = (int)((pcx + dir * (20 + i * 18)) / TILE);
        for (int j = -6; j <= 0; j++) if (tileAt(bx3, fty + j) == 'H') cipoPerto = true;
      }
      if (margemPerto || margemAbaixo || barraPerto || embarque || estaticaPerto || cipoPerto || correntePerto) in |= 16;
      else if (quedaAbaixo) { /* so anda: e uma descida, nao um vao */ }
      else in &= ~(1 | 2);   // espera a plataforma movel chegar
    }
    // alvo bem acima: se o nivel tem elevador, e ele que leva ate la:
    // anda ate a coluna dele e embarca (pular embaixo de um patamar
    // alto so faz bater a cabeca nele para sempre)
    if (ty < pcy - 80 && chaoFrente && !parede) {
      int elevIdx = -1;
      for (int i = 0; i < nPlats; i++) if (plats[i].vert && plats[i].kind == 0) elevIdx = i;
      if (elevIdx >= 0 && fabsf2(plats[elevIdx].x + 28 - pcx) > 20) {
        in &= ~(1 | 2);
        in |= (plats[elevIdx].x + 28 > pcx) ? 2 : 1;
      } else in |= 16;
    }
  }
  // alavanca: interage quando perto (so as livres na ordem do nivel)
  for (int i = 0; i < nLevers; i++) {
    if (levers[i].puxada) continue;
    if (levers[i].requer >= 0 && !levers[levers[i].requer].puxada) continue;
    if (fabsf2(levers[i].x + 10 - pcx) < 18 && fabsf2(levers[i].y - plY) < 40) in |= 64;
  }
}

// ---------------- Atualizacao do nivel ----------------
static void updatePlats(float dt) {
  for (int i = 0; i < nPlats; i++) {
    Plat &p = plats[i];
    float ox = p.x, oy = p.y;
    if (p.kind == 1) {
      // contrapeso: com o peso da jogadora vai para um extremo, vazia
      // vai para o outro; a alavanca de inversao troca os sentidos e
      // a pedra do outro lado da roldana se move ao contrario
      bool peso = (emCimaDe == i);
      float vel = peso ? (sentidoGlobal == 1 ? 50.0f : -50.0f)
                       : (sentidoGlobal == 1 ? -34.0f : 34.0f);
      p.y = clampf(p.y + vel * dt, p.cy - p.alcance, p.cy + p.alcance);
      p.x = p.cx;
    } else {
      p.t += dt * p.vel * sentidoGlobal;
      float s = sinf2(p.t);
      if (p.vert) { p.y = p.cy + s * 62; p.x = p.cx; }
      else { p.x = p.cx + s * 52; p.y = p.cy; }
    }
    p.dx = p.x - ox; p.dy = p.y - oy;
  }
}
// a plataforma movel conta como chao solido para quem esta em cima
static int platSob(float x, float y, float w, float h, float vy, float *topo) {
  for (int i = 0; i < nPlats; i++) {
    Plat &p = plats[i];
    if (x + w > p.x && x < p.x + 56 && y + h >= p.y - 2 && y + h <= p.y + 12 && vy >= -10) {
      *topo = p.y;
      return i;
    }
  }
  return -1;
}

static void updatePlayer(float dt, int in) {
  emPlataforma = false;
  emCimaDe = -1; platTipo = 0;
  animT += dt * (plChao && (in & 3) ? 1.6f : 1.0f);
  if (invuln > 0) invuln -= dt;
  if (shootCd > 0) shootCd -= dt;
  if (coyote > 0) coyote -= dt;
  if (jumpBuf > 0) jumpBuf -= dt;
  bool querPular = (in & 16) != 0;
  static bool puloAntes = false;
  if (querPular && !puloAntes) jumpBuf = 0.12f;
  puloAntes = querPular;

  float pcx = plX + PLW / 2;

  // ---------- balanco ----------
  if (swinging) {
    float acc = -5.2f * sinf2(swingAng);
    if (in & 2) acc += 1.9f * cosf2(swingAng);
    if (in & 1) acc -= 1.9f * cosf2(swingAng);
    swingVel += acc * dt;
    swingVel *= (1 - 0.12f * dt);
    swingAng += swingVel * dt;
    swingAng = clampf(swingAng, -1.3f, 1.3f);
    const float L = 44;
    plX = swingPX + sinf2(swingAng) * L - PLW / 2;
    plY = swingPY + cosf2(swingAng) * L - 6;
    plVX = cosf2(swingAng) * swingVel * L;
    plVY = -sinf2(swingAng) * swingVel * L;
    if (jumpBuf > 0) {
      swinging = false;
      plVY = -sinf2(swingAng) * swingVel * L - 130;
      plVX = cosf2(swingAng) * swingVel * L * 1.3f;
      jumpBuf = 0;
    }
    return;
  }

  // ---------- cipo ----------
  bool sobreCipo = false;
  {
    int tx0 = (int)(plX / TILE), tx1 = (int)((plX + PLW - 1) / TILE);
    int ty0 = (int)(plY / TILE), ty1 = (int)((plY + PLH - 1) / TILE);
    for (int j = ty0; j <= ty1 && !sobreCipo; j++)
      for (int i = tx0; i <= tx1; i++) if (tileAt(i, j) == 'H') sobreCipo = true;
  }
  if (sobreCipo && ((in & 4) || (in & 8)) && !plChao) plCipo = true;
  if (!sobreCipo) plCipo = false;
  if (plCipo) {
    plVY = 0;
    if (in & 4) plY -= 95 * dt;
    if (in & 8) plY += 95 * dt;
    float oldX = plX;
    if (in & 1) { plX -= 60 * dt; plDir = -1; }
    if (in & 2) { plX += 60 * dt; plDir = 1; }
    if (boxSolid(plX, plY + 2, PLW, PLH - 4)) plX = oldX;
    // nao atravessa solidos enquanto escala (mesma caixa com folga:
    // a caixa cheia prendia a escalada no canto de 1 px dos plato)
    if (boxSolid(plX, plY + 2, PLW, PLH - 4)) { plY += (in & 4) ? 95 * dt : -95 * dt; }
    if (jumpBuf > 0) {
      plCipo = false;
      plVY = -430;
      plVX = (in & 1) ? -140 : ((in & 2) ? 140 : 0);
      jumpBuf = 0;
    }
    if (plChao) plCipo = false;
    return;
  }

  // ---------- movimento normal / nado ----------
  float alvo = 0;
  if (in & 1) { alvo = -155; plDir = -1; }
  if (in & 2) { alvo = 155; plDir = 1; }
  nadando = aguaEm(pcx, plY + PLH / 2);
  if (nadando) {
    mostraPrompt(33);
    // na agua o corpo obedece devagar: setas nadam nas 4 direcoes,
    // ESPACO da o impulso, e sem comando Marina afunda bem devagar
    plVX = lerpf(plVX, alvo * 0.8f, 0.09f);
    float alvoVY = 20.0f;
    if (in & 4) alvoVY = -140;
    if (in & 8) alvoVY = 140;
    plVY = lerpf(plVY, alvoVY, 0.14f);
    if (jumpBuf > 0) { plVY = -215; jumpBuf = 0; }
    // corrente submarina empurra de verdade, contra ou a favor
    correnteSubDir = correnteSubEm(plX, plY);
    if (correnteSubDir != 0) {
      mostraPrompt(35);
      if (correnteSubDir == 2) plVY = lerpf(plVY, -245.0f, 0.12f);
      else plVX += correnteSubDir * 300.0f * dt;
    }
    // sair da agua: cabeca fora + para cima (ou pulo) = salto p/ o patamar
    if (!aguaEm(pcx, plY + 2) && ((in & 4) || jumpBuf > 0)) {
      plVY = -435; jumpBuf = 0;
    }
    // folego: so gasta com a cabeca mergulhada; superficie refaz
    if (aguaEm(pcx, plY + 3)) {
      folego -= dt;
      if (folego < 4.5f) mostraPrompt(34);
      if (folego <= 0) { danoJogadora(pcx); folego = folegoMax() * 0.42f; }
    } else if (folego < folegoMax()) {
      folego += 6.0f * dt; if (folego > folegoMax()) folego = folegoMax();
    }
    if (((int)(tempoGlobal * 14)) % 4 == 0)
      spawnParticles(pcx + rngRange(-8, 8), plY + 4, 1, rgba(200, 240, 255, 255), 2, 24, false);
    if (plChao) coyote = 0.09f;
  } else {
    correnteSubDir = 0;
    if (folego < folegoMax()) { folego += 8.0f * dt; if (folego > folegoMax()) folego = folegoMax(); }
    // gelo escorregadio: no gelo a friccao some, Marina desliza e
    // demora para frear e para virar (o prompt avisa na primeira vez)
    noGelo = plChao && tileAt((int)(pcx / TILE), (int)((plY + PLH + 2) / TILE)) == 'i';
    if (noGelo) mostraPrompt(27);
    plVX = lerpf(plVX, alvo, plChao ? (noGelo ? 0.055f : 0.45f) : 0.25f);
    // rajada de vento: na fase forte ela empurra de verdade, mais no ar
    ventoDirAtual = ventoEm(plX, plY);
    if (ventoDirAtual != 0) {
      mostraPrompt(26);
      if (ventoPhase() == 2) plVX += ventoDirAtual * (plChao ? 300.0f : 460.0f) * dt;
    }
    if (plChao) coyote = 0.09f;
    if (jumpBuf > 0 && (plChao || coyote > 0)) {
      plVY = -545;
      plChao = false; coyote = 0; jumpBuf = 0;
      spawnParticles(plX + PLW / 2, plY + PLH, 4, rgba(190, 220, 160, 255), 2, 60, true);
    }
    plVY += 1650 * dt;
    if (plVY > 620) plVY = 620;
    // corrente ascendente: a coluna de ar quente levanta quem esta
    // dentro dela; as setas guiam a subida para o lado do patamar
    naCorrente = emCorrente(plX, plY);
    if (naCorrente) {
      mostraPrompt(29);
      if (!plChao) plVY = lerpf(plVY, -290.0f, 0.16f);
      if (((int)(tempoGlobal * 20)) % 3 == 0)
        spawnParticles(plX + PLW / 2 + rngRange(-14, 14), plY + PLH, 1, rgba(220, 240, 255, 255), 2, 30, false);
    }
  }

  // eixo X (caixa com folga vertical de 2 px: degraus de beirada nao travam)
  plX += plVX * dt;
  if (boxSolid(plX, plY + 2, PLW, PLH - 4)) {
    if (plVX > 0) { int tx = (int)((plX + PLW) / TILE); plX = tx * TILE - PLW - 0.01f; }
    else if (plVX < 0) { int tx = (int)(plX / TILE); plX = (tx + 1) * TILE + 0.01f; }
    plVX = 0;
  }
  // eixo Y
  bool estavaNoChao = plChao;
  plChao = false;
  plY += plVY * dt;
  if (boxSolid(plX, plY, PLW, PLH)) {
    if (plVY > 0) {
      int ty = (int)((plY + PLH) / TILE);
      plY = ty * TILE - PLH - 0.01f;
      plChao = true;
    } else if (plVY < 0) {
      int ty = (int)(plY / TILE);
      plY = (ty + 1) * TILE + 0.01f;
    }
    plVY = 0;
  }
  // plataformas moveis
  {
    float topo;
    int pi = platSob(plX, plY, PLW, PLH, plVY, &topo);
    if (pi >= 0 && plVY >= 0) {
      plY = topo - PLH;
      plVY = 0; plChao = true;
      Plat &p = plats[pi];
      emPlataforma = true; platVert = p.vert;
      emCimaDe = pi;
      platTipo = p.kind == 1 ? 3 : (p.vert ? 2 : 1);
      // carrega a jogadora junto com o movimento do quadro
      plX += p.dx;
      plY += p.dy;
      if (boxSolid(plX, plY, PLW, PLH)) { plX -= p.dx; plY -= p.dy; }
    }
  }
  if (plChao && !estavaNoChao) spawnParticles(plX + PLW / 2, plY + PLH, 3, rgba(200, 210, 170, 255), 2, 50, true);

  // ---------- agarrar a barra de balanco ----------
  if (!plChao && plVY > -160) {
    int tx0 = (int)(plX / TILE), tx1 = (int)((plX + PLW) / TILE);
    int ty = (int)((plY + 2) / TILE);
    for (int i = tx0; i <= tx1; i++) {
      if (tileAt(i, ty) == 'B') {
        swinging = true;
        swingPX = pcx; swingPY = ty * TILE + 14;
        swingAng = clampf(plVX * 0.0022f, -0.5f, 0.5f);
        swingVel = plVX * 0.012f;
        break;
      }
    }
    if (swinging) return;
  }

  // ---------- tiro ----------
  if (autoMode && autoFace != 0) plDir = autoFace > pcx ? 1 : -1;
  if ((in & 32) && shootCd <= 0) {
    shootCd = 0.24f;
    for (int i = 0; i < MAXBUL; i++) {
      if (bullets[i].alive) continue;
      bullets[i].alive = true;
      bullets[i].x = pcx + plDir * 10;
      bullets[i].y = plY + 13;
      bullets[i].vx = plDir * 400;
      break;
    }
    spawnParticles(pcx + plDir * 13, plY + 13, 2, rgba(255, 210, 90, 255), 2, 40, false);
  }

  // ---------- interacoes por celula ----------
  int ctx = (int)(pcx / TILE), cty = (int)((plY + PLH - 4) / TILE);
  // fragmentos e coracao
  for (int j = cty - 1; j <= cty; j++) {
    for (int i = ctx - 1; i <= ctx + 1; i++) {
      char c = tileAt(i, j);
      if (c == 'R') {
        float rx = i * TILE + 10, ry = j * TILE + 10;
        if (fabsf2(rx - pcx) < 16 && fabsf2(ry - (plY + PLH / 2)) < 24) {
          grid[j][i] = ' ';
          fragPegos++; fragmentosTotal++;
          pontos += 50;
          spawnParticles(rx, ry, 7, rgba(255, 205, 80, 255), 2, 80, false);
          mostraPrompt(2);
        }
      } else if (c == 'C') {
        float rx = i * TILE + 10, ry = j * TILE + 10;
        if (fabsf2(rx - pcx) < 16 && fabsf2(ry - (plY + PLH / 2)) < 24) {
          grid[j][i] = ' ';
          if (coracoes < 3) coracoes++;
          pontos += 30;
          spawnParticles(rx, ry, 8, rgba(255, 110, 130, 255), 2, 80, false);
        }
      } else if (c == 'K' && !temChaveNaMao) {
        float rx = i * TILE + 10, ry = j * TILE + 10;
        if (fabsf2(rx - pcx) < 18 && fabsf2(ry - (plY + PLH / 2)) < 26) {
          temChaveNaMao = true;
          portaTrancada = false;
          pontos += 100;
          spawnParticles(rx, ry, 10, rgba(200, 200, 210, 255), 2, 90, false);
        }
      }
    }
  }
  // espinhos
  {
    char pe = tileAt((int)(pcx / TILE), (int)((plY + PLH - 2) / TILE));
    char pe2 = tileAt((int)((plX + 2) / TILE), (int)((plY + PLH - 2) / TILE));
    char pe3 = tileAt((int)((plX + PLW - 2) / TILE), (int)((plY + PLH - 2) / TILE));
    if (pe == '^' || pe2 == '^' || pe3 == '^') danoJogadora(pcx);
  }
  // engrenagens vivas: os dentes giratorios machucam como os espinhos
  {
    int fx0 = (int)(pcx / TILE), fy0 = (int)((plY + PLH - 2) / TILE);
    if (tileAt(fx0, fy0) == 'W' || tileAt((int)((plX + 2) / TILE), fy0) == 'W' ||
        tileAt((int)((plX + PLW - 2) / TILE), fy0) == 'W') danoJogadora(pcx);
  }
  // jatos de fogo
  for (int i = ctx - 1; i <= ctx + 1; i++) {
    if (tileAt(i, cty) == 'F' && firePhase(i) == 2) {
      float fx = i * TILE + 10;
      if (fabsf2(fx - pcx) < 12 && plY + PLH > cty * TILE - 34) danoJogadora(fx);
    }
  }
  // lava: encostar queima (poco no chao ou rio sob a ponte)
  {
    int fy0 = (int)((plY + PLH - 2) / TILE);
    if (tileAt(ctx, fy0) == 'Z' || tileAt((int)((plX + 2) / TILE), fy0) == 'Z' ||
        tileAt((int)((plX + PLW - 2) / TILE), fy0) == 'Z') danoJogadora(pcx);
  }
  // pedra quente: pisar nela no ciclo quente machuca
  if (pedraPhase() == 2 &&
      tileAt(ctx, (int)((plY + PLH + 2) / TILE)) == 'Q' && plChao) danoJogadora(pcx);
  // portao de chamas aceso: encostar queima
  if (chamaOpen < 0.7f) {
    for (int j = cty - 2; j <= cty; j++)
      for (int i = ctx - 1; i <= ctx + 1; i++)
        if (tileAt(i, j) == 'S' && fabsf2(i * TILE + 10 - pcx) < 17)
          danoJogadora(i * TILE + 10);
  }
  // chama horizontal queimando
  for (int j = cty - 2; j <= cty; j++) {
    for (int i = ctx - 4; i <= ctx + 4; i++) {
      char c = tileAt(i, j);
      if (c != 'y' && c != 'f') continue;
      if (firePhase(i) != 2) continue;
      float fx0 = (c == 'y') ? i * TILE - 60 : (i + 1) * TILE;
      float fx1 = (c == 'y') ? i * TILE : (i + 1) * TILE + 60;
      if (pcx > fx0 && pcx < fx1 && plY + PLH > j * TILE + 2 && plY < (j + 1) * TILE - 2)
        danoJogadora(c == 'y' ? i * TILE + 10 : i * TILE + 10);
    }
  }
  // brasas cadentes
  for (int i = 0; i < nBrasas; i++) {
    float by = brasaY(brasas[i]);
    if (by < 0) continue;
    if (fabsf2(brasas[i].x - pcx) < 11 && fabsf2(by - (plY + PLH / 2)) < 20)
      danoJogadora(brasas[i].x);
  }
  // bolhas de ar: encostar enche o folego; renascem depois de 4 s
  for (int i = 0; i < nBolhas; i++) {
    Bolha &bo = bolhas[i];
    if (!bo.ativa) {
      bo.timer -= dt;
      if (bo.timer <= 0) bo.ativa = true;
      continue;
    }
    if (fabsf2(bo.x - pcx) < 90 && fabsf2(bo.y - (plY + PLH / 2)) < 70) mostraPrompt(34);
    if (fabsf2(bo.x - pcx) < 24 && fabsf2(bo.y - (plY + PLH / 2)) < 28) {
      bo.ativa = false; bo.timer = 4.0f; bolhasPegadas++;
      folego = folegoMax(); pontos += 20;
      spawnParticles(bo.x, bo.y, 10, rgba(200, 240, 255, 255), 2, 70, false);
    }
  }
  // comporta e camaras: a alavanca w abre a comporta, enche a
  // camara j e esvazia a camara q, tudo com animacao de agua
  if (camaraCheia) {
    if (comportaOpen < 1) comportaOpen = clampf(comportaOpen + dt / 0.9f, 0, 1);
    if (camaraNivel < 1) camaraNivel = clampf(camaraNivel + dt / 1.6f, 0, 1);
    if (esvaziaNivel > 0) esvaziaNivel = clampf(esvaziaNivel - dt / 1.6f, 0, 1);
  }
  // alavancas (portoes, inversao e a ordem entre elas)
  for (int i = 0; i < nLevers; i++) {
    Lever &lv = levers[i];
    if (lv.puxada) continue;
    if (fabsf2(lv.x + 10 - pcx) < 20 && fabsf2(lv.y - (plY + PLH)) < 44) {
      bool bloqueada = lv.requer >= 0 && !levers[lv.requer].puxada;
      if (bloqueada) {
        if (in & 64) mostraPromptForcado(17);
      } else {
        mostraPrompt(lv.tipo == 2 ? 14 : (lv.tipo == 3 ? 22 : (lv.tipo == 4 ? 36 : 6)));
        if (in & 64) {
          lv.puxada = true;
          pontos += 50;
          spawnParticles(lv.x + 10, lv.y + 6, 10, rgba(255, 190, 90, 255), 2, 90, false);
          if (lv.tipo == 2) sentidoGlobal = -sentidoGlobal;
          if (lv.tipo == 4) {
            camaraCheia = true;
            spawnParticles(lv.x + 10, lv.y + 4, 14, rgba(140, 225, 255, 255), 2, 110, false);
          }
        }
      }
    }
  }
  {
    bool abreG = false, abreG2 = false, apagaChama = false;
    for (int i = 0; i < nLevers; i++) {
      if (!levers[i].puxada) continue;
      if (levers[i].tipo == 0) abreG = true;
      if (levers[i].tipo == 1) abreG2 = true;
      if (levers[i].tipo == 3) apagaChama = true;
    }
    if (abreG && gateOpen < 1) gateOpen = clampf(gateOpen + dt / 0.9f, 0, 1);
    if (abreG2 && gateOpen2 < 1) gateOpen2 = clampf(gateOpen2 + dt / 0.9f, 0, 1);
    if (apagaChama && chamaOpen < 1) chamaOpen = clampf(chamaOpen + dt / 0.9f, 0, 1);
  }
  // neve que desaba: o peso racha a ponte; parada em cima, ela cai
  for (int i = 0; i < nNeves; i++) {
    Neve &nv = neves[i];
    if (nv.estado == 2) {
      nv.timer -= dt;
      if (nv.timer <= 0 && !(plChao && (int)(pcx / TILE) == nv.tx)) {
        grid[nv.ty][nv.tx] = 'v'; nv.estado = 0; nv.timer = 0;
      }
      continue;
    }
    bool pisando = plChao && (int)(pcx / TILE) == nv.tx &&
                   (int)((plY + PLH + 2) / TILE) == nv.ty;
    if (pisando) {
      mostraPrompt(28);
      nv.estado = 1; nv.timer += dt;
      if (nv.timer > 0.75f) {
        grid[nv.ty][nv.tx] = ' ';
        nv.estado = 2; nv.timer = 3.5f;
        spawnParticles(nv.tx * TILE + 10, nv.ty * TILE + 6, 12, rgba(240, 248, 255, 255), 2, 90, true);
      }
    } else if (nv.estado == 1) {
      nv.timer -= dt * 0.5f;
      if (nv.timer <= 0) { nv.timer = 0; nv.estado = 0; }
    }
  }
  // estalactites: tremem com Marina embaixo (aviso) e depois caem
  for (int i = 0; i < nEstals; i++) {
    Estal &es = estals[i];
    if (fabsf2(es.x - pcx) < 130 && es.estado == 0) mostraPrompt(30);
    if (es.estado == 0) {
      if (fabsf2(es.x - pcx) < 34 && plY > es.y) { es.estado = 1; es.timer = 0.55f; }
    } else if (es.estado == 1) {
      es.timer -= dt;
      if (es.timer <= 0) es.estado = 2;
    } else if (es.estado == 2) {
      es.cy += 560 * dt;
      if (fabsf2(es.x - pcx) < 12 && fabsf2(es.cy - (plY + PLH / 2)) < 22)
        danoJogadora(es.x);
      if (solidPx(es.x, es.cy + 14) || es.cy > H) {
        es.estado = 3; es.timer = 2.8f;
        spawnParticles(es.x, es.cy + 12, 10, rgba(210, 235, 250, 255), 2, 100, true);
      }
    } else {
      es.timer -= dt;
      if (es.timer <= 0) { es.estado = 0; es.cy = es.y + 8; }
    }
  }
  // porta / altar
  if (temPorta) {
    if (fabsf2(doorX + 10 - pcx) < 16 && fabsf2(doorY - (plY + PLH)) < 46) {
      if (portaTrancada) mostraPrompt(12);
      else completaNivel();
    }
  }
  if (temAltar) {
    if (fabsf2(altarX + 10 - pcx) < 18 && fabsf2(altarY - (plY + PLH)) < 46) {
      mostraPrompt(capDoNivel(nivelAtual) == 4 ? 39 : (capDoNivel(nivelAtual) == 3 ? 32 : (capDoNivel(nivelAtual) == 2 ? 24 : (capDoNivel(nivelAtual) == 1 ? 18 : 13))));
      completaNivel();
    }
  }
  // caiu no fosso
  if (plY > H + 30) {
    coracoes--;
    if (coracoes <= 0) { tela = 4; return; }
    plX = lastSafeX; plY = lastSafeY - 2;
    plVX = 0; plVY = 0; invuln = 1.2f;
  }
  // ponto seguro
  if (plChao) {
    safeTimer += dt;
    if (safeTimer > 0.35f) {
      // so guarda ponto seguro longe de espinhos/fogo
      char sob = tileAt((int)(pcx / TILE), (int)((plY + PLH + 4) / TILE));
      (void)sob;
      lastSafeX = plX; lastSafeY = plY;
      safeTimer = 0;
    }
  } else safeTimer = 0;
  // prompts de proximidade
  {
    int tx = (int)(pcx / TILE), ty2 = (int)((plY + PLH / 2) / TILE);
    for (int j = ty2 - 2; j <= ty2 + 1; j++)
      for (int i = tx - 2; i <= tx + 2; i++) {
        char c = tileAt(i, j);
        if (c == 'H') mostraPrompt(3);
        else if (c == 'B') mostraPrompt(4);
        else if (c == '^') mostraPrompt(8);
        else if (c == 'K') mostraPrompt(9);
        else if (c == 'F') mostraPrompt(10);
        else if (c == 'W') mostraPrompt(16);
      }
    // mecanismos de fogo: alcance um pouco maior, o aviso chega antes
    for (int j = ty2 - 2; j <= ty2 + 2; j++)
      for (int i = tx - 4; i <= tx + 4; i++) {
        char c = tileAt(i, j);
        if (c == 'Z') mostraPrompt(19);
        else if (c == 'y' || c == 'f') mostraPrompt(20);
        else if (c == 'Q') mostraPrompt(21);
        else if (c == 'S') mostraPrompt(22);
      }
    for (int i = 0; i < nBrasas; i++)
      if (fabsf2(brasas[i].x - pcx) < 120) mostraPrompt(23);
    // mecanismos do pico: aviso um pouco antes de encostar neles
    for (int j = ty2 - 3; j <= ty2 + 2; j++)
      for (int i = tx - 5; i <= tx + 5; i++) {
        char c = tileAt(i, j);
        if (c == '{' || c == '}') mostraPrompt(26);
        else if (c == 'i') mostraPrompt(27);
        else if (c == 'v') mostraPrompt(28);
        else if (c == 'a') mostraPrompt(29);
      }
    if (nPlats > 0) {
      for (int i = 0; i < nPlats; i++) {
        if (fabsf2(plats[i].x + 28 - pcx) < 90 && fabsf2(plats[i].y - (plY + PLH)) < 70) {
          if (plats[i].kind == 1) mostraPrompt(15);
          else mostraPrompt(7);
        }
      }
    }
    for (int j = ty2 - 2; j <= ty2 + 2; j++)
      for (int i = tx - 4; i <= tx + 4; i++) {
        char c = tileAt(i, j);
        if (c == '<' || c == '>' || c == '+') mostraPrompt(35);
        else if (c == 'd' || c == 'w') mostraPrompt(36);
        else if (c == 'b') mostraPrompt(34);
      }
    for (int i = 0; i < nBeasts; i++) {
      if (!beasts[i].alive) continue;
      if (fabsf2(beasts[i].x - pcx) < 130) {
        if (beasts[i].kind >= 4) mostraPrompt(37);
        else if (beasts[i].kind == 3) mostraPrompt(31);
        else if (beasts[i].kind == 2) mostraPrompt(25);
        else if (beasts[i].kind == 1) mostraPrompt(11);
        else mostraPrompt(5);
      }
    }
  }
}

static int beastW(const Beast &b) { return b.kind == 1 ? 40 : (b.kind == 5 ? 42 : (b.kind == 4 ? 30 : (b.kind >= 2 ? 34 : 27))); }
static int beastH(const Beast &b) { return b.kind == 1 ? 26 : (b.kind == 2 ? 22 : (b.kind == 3 ? 20 : (b.kind == 4 ? 16 : (b.kind == 5 ? 14 : 17)))); }
static void updateBeasts(float dt) {
  float pcx = plX + PLW / 2;
  for (int i = 0; i < nBeasts; i++) {
    Beast &b = beasts[i];
    if (!b.alive) continue;
    b.t += dt;
    int bw = beastW(b), bh = beastH(b);
    if (b.kind == 3) {
      // fera alada: patrulha voando e mergulha na jogadora quando ela
      // chega perto; nao depende de chao nenhum
      float bcx3 = b.x + bw / 2;
      float dist3 = pcx - bcx3;
      bool perto3 = fabsf2(dist3) < 175 && fabsf2(plY - b.y) < 90;
      float spd3 = (perto3 ? 108.0f : 52.0f) * difVel();
      if (perto3) b.dir = dist3 > 0 ? 1 : -1;
      b.x += b.dir * spd3 * dt;
      if (b.x < 10) { b.x = 10; b.dir = 1; }
      if (b.x > lvlW * TILE - bw - 10) { b.x = lvlW * TILE - bw - 10; b.dir = -1; }
      float alvoY = perto3 ? plY + 2 : b.y;
      b.y = lerpf(b.y, alvoY, perto3 ? 0.03f : 0.0f) + sinf2(b.t * 5.0f) * 0.55f;
      b.y = clampf(b.y, 40, H - 60);
      if (plX + PLW > b.x + 3 && plX < b.x + bw - 3 && plY + PLH > b.y + 3 && plY < b.y + bh)
        danoJogadora(bcx3);
      continue;
    }
    if (b.kind >= 4) {
      // criatura aquatica: patrulha nadando e persegue Marina na agua;
      // a enguia e mais rapida e resistente que o peixe guardiao
      float bcx4 = b.x + bw / 2, bcy4 = b.y + bh / 2;
      float dx4 = pcx - bcx4, dy4 = (plY + PLH / 2) - bcy4;
      bool perto4 = nadando && fabsf2(dx4) < 180 && fabsf2(dy4) < 110;
      float spd4 = (perto4 ? (b.kind == 5 ? 128.0f : 96.0f) : 46.0f) * difVel();
      if (perto4) {
        b.dir = dx4 > 0 ? 1 : -1;
        float len4 = sqrtf2(dx4 * dx4 + dy4 * dy4) + 0.01f;
        b.x += dx4 / len4 * spd4 * dt;
        b.y += dy4 / len4 * spd4 * dt;
      } else {
        b.x += b.dir * spd4 * dt;
        b.y += sinf2(b.t * 3.2f) * 14.0f * dt;
        if (solidPx(b.dir > 0 ? b.x + bw + 2 : b.x - 2, bcy4)) b.dir = -b.dir;
      }
      if (b.x < 10) { b.x = 10; b.dir = 1; }
      if (b.x > lvlW * TILE - bw - 10) { b.x = lvlW * TILE - bw - 10; b.dir = -1; }
      b.y = clampf(b.y, 30, H - 70);
      if (plX + PLW > b.x + 3 && plX < b.x + bw - 3 && plY + PLH > b.y + 3 && plY < b.y + bh)
        danoJogadora(bcx4);
      continue;
    }
    float bcx = b.x + bw / 2;
    float dist = pcx - bcx;
    bool perto = fabsf2(dist) < 120 && fabsf2(plY - b.y) < 50;
    float spd = (b.kind == 2 ? 58 : (b.kind ? 46 : 42)) * difVel();
    if (perto) { b.dir = dist > 0 ? 1 : -1; spd = (b.kind == 2 ? 128 : (b.kind ? 118 : 105)) * difVel(); }
    b.vx = b.dir * spd;
    float nx = b.x + b.vx * dt;
    // nao cai em fosso nem atravessa parede: vira no limite
    float frenteX = b.dir > 0 ? nx + bw : nx;
    bool parede = solidPx(frenteX, b.y + 4) || solidPx(frenteX, b.y + bh - 2);
    bool chao = solidPx(frenteX + (b.dir > 0 ? 2 : -2), b.y + bh + 6);
    if (parede || !chao) { b.dir = -b.dir; nx = b.x; }
    b.x = nx;
    // contato com a jogadora
    if (plX + PLW > b.x + 3 && plX < b.x + bw - 3 && plY + PLH > b.y + 3 && plY < b.y + bh) {
      danoJogadora(bcx);
    }
  }
}
static void updateBullets(float dt) {
  for (int i = 0; i < MAXBUL; i++) {
    Bullet &bu = bullets[i];
    if (!bu.alive) continue;
    bu.x += bu.vx * dt;
    if (solidPx(bu.x, bu.y) || bu.x < camX - 20 || bu.x > camX + W + 20) { bu.alive = false; continue; }
    for (int j = 0; j < nBeasts; j++) {
      Beast &b = beasts[j];
      if (!b.alive) continue;
      int bw = beastW(b), bh = beastH(b);
      if (bu.x > b.x && bu.x < b.x + bw && bu.y > b.y - 2 && bu.y < b.y + bh) {
        bu.alive = false;
        b.hp--;
        spawnParticles(bu.x, bu.y, 5, rgba(200, 120, 80, 255), 2, 90, true);
        if (b.hp <= 0) {
          b.alive = false;
          pontos += b.kind == 1 ? 300 : (b.kind >= 2 ? 200 : 100);
          spawnParticles(b.x + bw / 2, b.y + bh / 2, 16, rgba(170, 90, 60, 255), 3, 140, true);
        }
        break;
      }
    }
  }
}

// ---------------- Textos dos avisos ----------------
static const char *PROMPT_TXT[48] = {
  "",
  "SETAS OU BOTOES NA TELA P/ ANDAR - ESPACO P/ PULAR",
  "PEGUE OS FRAGMENTOS DOURADOS: ELES VALEM PONTOS",
  "CIPO! APERTE PARA CIMA OU PARA BAIXO PARA ESCALAR",
  "BARRA DE BALANCO: PULE P/ AGARRAR, PULE DE NOVO P/ SOLTAR",
  "FERA A FRENTE! TECLA X OU J PARA ATIRAR COM AS PISTOLAS",
  "ALAVANCA ANTIGA: APERTE E PERTO DELA P/ GIRAR A ENGRENAGEM",
  "PLATAFORMA MOVEL: SUBA NELA E DEIXE ELA TE LEVAR",
  "ESPINHOS NO CHAO: PULE POR CIMA DELES",
  "A CHAVE DE PEDRA ABRE A PORTA FINAL DESTE NIVEL",
  "JATO DE FOGO: ESPERE ELE APAGAR PARA ATRAVESSAR",
  "GUARDIAO DE BARRO! AGUENTA MAIS TIROS: MANTENHA DISTANCIA",
  "PORTA TRANCADA: ENCONTRE A CHAVE DE PEDRA DO NIVEL",
  "O ALTAR DO AMANHECER: A PRIMEIRA RELIQUIA E SUA!",
  "ALAVANCA DE INVERSAO: APERTE E E TODAS AS MAQUINAS MUDAM DE RUMO",
  "CONTRAPESO: SUBA NELE! SEU PESO MOVE A PLATAFORMA",
  "ENGRENAGEM VIVA: OS DENTES DELA MACHUCAM - PULE POR CIMA",
  "ESTA ALAVANCA ESTA TRAVADA: ACHE A OUTRA E GIRE NA ORDEM CERTA",
  "O ALTAR DAS ENGRENAGENS: A SEGUNDA RELIQUIA E SUA!",
  "LAVA! PULE POR CIMA, ELA QUEIMA QUEM ENCOSTA",
  "CHAMA DA PAREDE: ESPERE APAGAR E ATRAVESSE NO RITMO",
  "PEDRA QUE ESQUENTA: ATRAVESSE FRIA, QUENTE ELA MACHUCA",
  "PORTAO DE CHAMAS: APERTE E NA ALAVANCA P/ APAGAR O FOGO",
  "CHUVA DE BRASAS: ESPERE A BRASA CAIR P/ PASSAR EMBAIXO",
  "O ALTAR DO FOGO ETERNO: A TERCEIRA RELIQUIA E SUA!",
  "FERA DE BRASAS! RAPIDA E RESISTENTE: ATIRE DE LONGE",
  "RAJADA DE VENTO! ELA EMPURRA: ESPERE A CALMARIA P/ ATRAVESSAR",
  "GELO ESCORREGADIO: FREIE ANTES E VIRE COM CALMA",
  "NEVE QUE DESABA: ATRAVESSE SEM PARAR EM CIMA DELA",
  "CORRENTE ASCENDENTE: PULE NELA E GUIE A SUBIDA COM AS SETAS",
  "ESTALACTITE! SE ELA TREMER, SAIA DE BAIXO DELA",
  "FERA ALADA! ELA MERGULHA EM VOCE: ATIRE COM X DE LONGE",
  "O ALTAR DAS NUVENS: A QUARTA RELIQUIA E SUA!",
  "AGUA! SETAS NADAM - O FOLEGO ACABA: SUBA P/ RESPIRAR",
  "BOLHA DE AR: ENCOSTE NELA P/ ENCHER O FOLEGO",
  "CORRENTE SUBMARINA: ELA EMPURRA - NADE COM CALMA",
  "COMPORTA: APERTE E NA ALAVANCA P/ ENCHER A CAMARA",
  "CRIATURA AQUATICA! ATIRE COM X E MANTENHA DISTANCIA",
  "PROFUNDIDADE ESCURA: SIGA A LUZ DOS CRISTAIS",
  "O ALTAR DA CIDADE SUBMERSA: A QUINTA RELIQUIA!",
  "", "", "", "", "", "", "", ""
};
static const char *CAP_NOMES[5] = {
  "A SELVA DE VERDEMAR", "O TEMPLO DAS ENGRENAGENS", "A TUMBA DO FOGO ETERNO",
  "O PICO DAS NUVENS", "A CIDADE SUBMERSA"
};
static int selCap, selNivel;
static float gearAng;

static u32 hash2(int x, int y) {
  u32 h = (u32)(x * 374761393 + y * 668265263);
  h = (h ^ (h >> 13)) * 1274126177;
  return h ^ (h >> 16);
}

// ---------------- Cenarios de fundo ----------------
static void drawGear(float cx, float cy, float r, float ang, u32 c, u32 c2);
static void drawBackground(int fase) {
  if (fase == 1) {
    rectGrad(0, 0, W, H, rgba(110, 180, 230, 255), rgba(215, 240, 215, 255));
    disc(560, 52, 26, rgba(255, 240, 180, 255));
    disca(560, 52, 40, rgba(255, 240, 180, 255), 0.35f);
    // serra distante
    for (int x = 0; x < W; x++) {
      float hgt = 120 + 34 * sinf2((x + camX * 0.15f) * 0.011f) + 18 * sinf2((x + camX * 0.15f) * 0.033f);
      for (int y = (int)hgt; y < 210; y++) px(x, y, rgba(90, 150, 130, 255));
    }
    // cachoeira ao fundo (inicio do nivel)
    float wx = 120 - camX * 0.45f;
    if (wx > -90 && wx < W + 40) {
      rect((int)wx, 96, 34, 210, rgba(170, 215, 245, 255));
      rect((int)wx + 6, 96, 8, 210, rgba(230, 248, 255, 255));
      rect((int)wx + 20, 96, 6, 210, rgba(230, 248, 255, 255));
      for (int i = 0; i < 8; i++) {
        int fx = (int)wx + (int)(hash2(i, (int)(tempoGlobal * 2)) % 30);
        int fy = 290 + (int)(hash2(i * 3, (int)(tempoGlobal * 3)) % 12);
        pxa(fx, fy, rgba(255, 255, 255, 255), 0.7f);
      }
    }
    // copas de arvores ao fundo
    for (int i = 0; i < 9; i++) {
      float tx = i * 90 - (int)(camX * 0.35f) % 90 + ((i % 2) ? 18 : -8);
      disca(tx, 268 + (i % 3) * 14, 44, rgba(60, 130, 85, 255), 0.55f);
      disca(tx + 26, 282, 30, rgba(50, 115, 75, 255), 0.5f);
    }
  } else if (fase == 2) {
    rectGrad(0, 0, W, H, rgba(240, 150, 80, 255), rgba(250, 220, 160, 255));
    disc(90, 60, 30, rgba(255, 230, 170, 255));
    disca(90, 60, 48, rgba(255, 230, 170, 255), 0.3f);
    for (int x = 0; x < W; x++) {
      float hgt = 140 + 26 * sinf2((x + camX * 0.15f) * 0.013f + 2.0f);
      for (int y = (int)hgt; y < 220; y++) px(x, y, rgba(180, 120, 80, 255));
    }
    // ruinas distantes: torres e uma piramide
    for (int i = 0; i < 5; i++) {
      float bx = i * 150 - (int)(camX * 0.3f) % 150;
      rect((int)bx, 190, 26, 90, rgba(160, 105, 70, 255));
      rect((int)bx - 4, 182, 34, 10, rgba(150, 98, 64, 255));
    }
    float px2 = 430 - camX * 0.3f;
    for (int j = 0; j < 6; j++) rect((int)(px2 + j * 9), 236 - j * 12, 108 - j * 18, 12, rgba(165, 108, 72, 255));
  } else if (fase == 4) {
    // interior do templo: pedra quente, poeira dourada, engrenagens ao fundo
    rectGrad(0, 0, W, H, rgba(58, 40, 26, 255), rgba(96, 66, 38, 255));
    for (int y = 0; y < H; y += 26) {
      for (int x = -((int)(camX * 0.15f) % 72); x < W; x += 72) {
        rect(x, y, 70, 1, rgba(46, 32, 20, 255));
        rect(x + ((y / 26) % 2) * 36, y, 1, 26, rgba(46, 32, 20, 255));
      }
    }
    // engrenagens gigantes girando devagar atras das paredes
    for (int i = 0; i < 3; i++) {
      float gx = i * 260 - (int)(camX * 0.25f) % 260 + 80;
      float gy = 120 + (i % 2) * 90;
      float ga = gearFundo * (i % 2 ? -0.7f : 1.0f) + i * 1.3f;
      disca(gx, gy, 74, rgba(70, 50, 30, 255), 0.5f);
      drawGear(gx, gy, 58, ga, rgba(84, 60, 36, 255), rgba(58, 40, 24, 255));
    }
    // feixes de luz das frestas do teto
    for (int i = 0; i < 3; i++) {
      float lx = i * 240 - (int)(camX * 0.4f) % 240 + 60;
      recta((int)lx, 0, 16, 240, rgba(255, 214, 130, 255), 0.10f);
      recta((int)lx + 16, 0, 30, 240, rgba(255, 214, 130, 255), 0.05f);
    }
    // poeira dourada flutuando
    for (int i = 0; i < 14; i++) {
      int fx = (int)(hash2(i, 7) % W);
      int fy = (int)((hash2(i, 11) + (int)(tempoGlobal * 6)) % H);
      pxa(fx, fy, rgba(255, 220, 150, 255), 0.5f);
    }
  } else if (fase == 5) {
    // camara profunda: bronze frio, azul petroleo, rachaduras de luz
    rectGrad(0, 0, W, H, rgba(16, 26, 34, 255), rgba(30, 44, 52, 255));
    for (int y = 0; y < H; y += 26) {
      for (int x = -((int)(camX * 0.15f) % 72); x < W; x += 72) {
        rect(x, y, 70, 1, rgba(10, 16, 22, 255));
        rect(x + ((y / 26) % 2) * 36, y, 1, 26, rgba(10, 16, 22, 255));
      }
    }
    // engrenagens distantes, quase na sombra
    for (int i = 0; i < 3; i++) {
      float gx = i * 300 - (int)(camX * 0.2f) % 300 + 120;
      float gy = 110 + (i % 2) * 110;
      float ga = gearFundo * (i % 2 ? 0.8f : -1.0f) + i * 0.9f;
      drawGear(gx, gy, 50, ga, rgba(34, 48, 58, 255), rgba(22, 32, 40, 255));
    }
    // rachaduras com luz de cobre nas paredes
    for (int i = 0; i < 5; i++) {
      int cx2 = (int)(i * 170 - (int)(camX * 0.3f) % 170 + 40);
      int cy2 = 60 + (int)(hash2(i, 3) % 160);
      line(cx2, cy2, cx2 + 8, cy2 + 14, rgba(255, 170, 80, 255));
      line(cx2 + 8, cy2 + 14, cx2 + 3, cy2 + 26, rgba(255, 150, 60, 255));
      line(cx2 + 8, cy2 + 14, cx2 + 16, cy2 + 22, rgba(200, 120, 50, 255));
    }
    // correntes penduradas do teto
    for (int i = 0; i < 4; i++) {
      int cx2 = (int)(i * 190 - (int)(camX * 0.45f) % 190 + 30);
      for (int j = 0; j < 9; j++) px(cx2 + (j % 2), j * 7, rgba(120, 130, 140, 255));
    }
  } else if (fase >= 12) {
    if (fase == 12) {
      // margem do Lago Fundo ao amanhecer: ceu claro, serra e a
      // superficie do lago brilhando na base da tela
      rectGrad(0, 0, W, H, rgba(120, 190, 226, 255), rgba(226, 242, 228, 255));
      disc(110, 56, 26, rgba(255, 240, 190, 255));
      disca(110, 56, 44, rgba(255, 236, 180, 255), 0.35f);
      for (int x = 0; x < W; x++) {
        float hgt = 128 + 30 * sinf2((x + camX * 0.15f) * 0.012f + 1.0f);
        for (int y = (int)hgt; y < 226; y++) px(x, y, rgba(96, 150, 148, 255));
      }
      // ruinas emergindo do lago ao fundo
      for (int i = 0; i < 4; i++) {
        float bx = i * 190 - (int)(camX * 0.3f) % 190 + 50;
        rect((int)bx, 196, 16, 74, rgba(140, 146, 128, 255));
        rect((int)bx - 4, 188, 24, 10, rgba(126, 132, 114, 255));
      }
      // superficie do lago com reflexos
      recta(0, 252, W, 108, rgba(64, 150, 196, 255), 0.55f);
      for (int i = 0; i < 26; i++) {
        int fx = (int)((hash2(i, 71) + (int)(tempoGlobal * 18)) % W);
        int fy = 258 + (int)(hash2(i, 73) % 92);
        recta(fx, fy, 16, 2, rgba(230, 250, 255, 255), 0.4f);
      }
      // juncos nas margens
      for (int i = 0; i < 12; i++) {
        int fx = i * 62 - (int)(camX * 0.5f) % 62 + 8;
        line(fx, 300, fx - 3, 258, rgba(70, 140, 92, 255));
        line(fx + 5, 300, fx + 8, 264, rgba(82, 152, 100, 255));
      }
    } else {
      // ruas submersas (13) e profundidade (14): agua azul-esverdeada
      // escurecendo, raios de luz descendo, ruinas e bolhas subindo
      u32 topo = fase == 13 ? rgba(18, 74, 96, 255) : rgba(6, 30, 54, 255);
      u32 baixo = fase == 13 ? rgba(10, 48, 70, 255) : rgba(4, 18, 38, 255);
      rectGrad(0, 0, W, H, topo, baixo);
      for (int i = 0; i < 4; i++) {
        float lx = i * 190 - (int)(camX * 0.25f) % 190 + 40;
        float a = fase == 13 ? 0.10f : 0.05f;
        for (int j = 0; j < 12; j++)
          recta((int)lx + j * 7, j * 30, 26, 30, rgba(170, 230, 250, 255), a);
      }
      // colunas e arcos da cidade afundada
      for (int i = 0; i < 4; i++) {
        float bx = i * 210 - (int)(camX * 0.3f) % 210 + 30;
        u32 pedra = fase == 13 ? rgba(26, 66, 80, 255) : rgba(14, 38, 58, 255);
        rect((int)bx, 90, 22, 270, pedra);
        rect((int)bx + 110, 90, 22, 270, pedra);
        rect((int)bx - 6, 78, 150, 16, pedra);
        rect((int)bx - 4, 150, 30, 8, pedra);
        rect((int)bx + 106, 150, 30, 8, pedra);
      }
      // corais e algas no fundo
      for (int i = 0; i < 10; i++) {
        int fx = i * 74 - (int)(camX * 0.45f) % 74 + 16;
        u32 coral = fase == 13 ? rgba(196, 110, 96, 255) : rgba(120, 80, 96, 255);
        lineThick(fx, 352, fx - 6, 330, 3, coral);
        lineThick(fx, 352, fx + 7, 326, 3, coral);
        lineThick(fx, 352, fx + 1, 320, 3, coral);
        line(fx + 22, 356, fx + 18 + (int)(4 * sinf2(tempoGlobal * 1.6f + i)), 318, rgba(52, 140, 110, 255));
      }
      // bolhas e poeira da agua subindo
      for (int i = 0; i < 30; i++) {
        int fx = (int)((hash2(i, 83) + (int)(tempoGlobal * 6)) % W);
        int fy = H - (int)((hash2(i, 89) + (int)(tempoGlobal * (12 + (i % 4) * 5))) % H);
        pxa(fx, fy, rgba(200, 240, 255, 255), 0.55f);
        if (i % 5 == 0) { pxa(fx + 1, fy, rgba(200, 240, 255, 255), 0.4f); pxa(fx, fy + 1, rgba(200, 240, 255, 255), 0.4f); }
      }
      if (fase == 14) {
        // pontos de luz dos cristais distantes na escuridao
        for (int i = 0; i < 9; i++) {
          int fx = (int)(hash2(i, 97) % W), fy = 60 + (int)(hash2(i, 101) % 240);
          float pul = 0.5f + 0.5f * sinf2(tempoGlobal * 2.2f + i * 1.7f);
          disca(fx, fy, 7, rgba(110, 230, 220, 255), 0.10f + 0.12f * pul);
          pxa(fx, fy, rgba(190, 255, 246, 255), 0.8f);
        }
      }
    }
  } else if (fase >= 9) {
    // pico das nuvens: amanhecer frio acima das nuvens; cada fase
    // sobe mais (encosta, crista e cume com o sol nascendo)
    u32 topo = fase == 9 ? rgba(96, 140, 196, 255) : (fase == 10 ? rgba(74, 116, 182, 255) : rgba(52, 84, 152, 255));
    u32 baixo = fase == 9 ? rgba(214, 232, 244, 255) : (fase == 10 ? rgba(226, 222, 236, 255) : rgba(252, 214, 178, 255));
    rectGrad(0, 0, W, H, topo, baixo);
    // sol nascendo no cume
    float solY = fase == 11 ? 150 : 64;
    disc(540, solY, 24, rgba(255, 236, 190, 255));
    disca(540, solY, 44, rgba(255, 226, 170, 255), 0.35f);
    // picos nevados distantes em duas camadas
    for (int camada = 0; camada < 2; camada++) {
      float par = camada ? 0.3f : 0.15f;
      u32 cor = camada ? rgba(118, 140, 168, 255) : rgba(150, 172, 198, 255);
      for (int i = 0; i < 5; i++) {
        float bx = i * 170 - (int)(camX * par) % 170 - 40;
        float base = camada ? 312 : 296;
        float alt = (camada ? 96 : 72) + (i % 3) * 16;
        for (int j = 0; j < (int)alt; j += 4) {
          float larg = (alt - j) * 0.85f;
          rect((int)(bx + 80 - larg / 2), (int)(base - j - 4), (int)larg, 4, cor);
        }
        // capuz de neve no topo
        for (int j = 0; j < 18; j += 4) {
          float larg = (18 - j) * 0.85f;
          rect((int)(bx + 80 - larg / 2), (int)(base - alt + j), (int)larg, 4, rgba(244, 248, 252, 255));
        }
      }
    }
    // mar de nuvens embaixo, deslizando com o vento
    for (int i = 0; i < 8; i++) {
      float cx2 = i * 110 - (int)(camX * 0.45f + tempoGlobal * 14) % 110;
      disca(cx2, 336 + (i % 3) * 9, 52, rgba(248, 250, 253, 255), 0.85f);
      disca(cx2 + 44, 346 + (i % 2) * 8, 38, rgba(238, 244, 250, 255), 0.8f);
    }
    // neve caindo de lado, levada pelo vento da altitude
    for (int i = 0; i < 42; i++) {
      int fx = (int)((hash2(i, 41) + (int)(tempoGlobal * (26 + (i % 4) * 9))) % (W + 40)) - 20;
      int fy = (int)((hash2(i, 53) + (int)(tempoGlobal * (22 + (i % 3) * 8))) % H);
      pxa(fx, fy, rgba(255, 255, 255, 255), 0.75f);
      if (i % 4 == 0) pxa(fx + 1, fy, rgba(255, 255, 255, 255), 0.5f);
    }
    // linhas de vento atravessando a tela nas rajadas
    if (ventoPhase() == 2) {
      for (int i = 0; i < 7; i++) {
        int fy = 60 + i * 38 + (int)(hash2(i, (int)(tempoGlobal * 2)) % 16);
        int fx = (int)((hash2(i, 61) + (int)(tempoGlobal * 340)) % (W + 160)) - 80;
        recta(fx, fy, 54, 2, rgba(255, 255, 255, 255), 0.35f);
        recta(fx + 10, fy + 4, 34, 1, rgba(255, 255, 255, 255), 0.25f);
      }
    }
  } else if (fase >= 6) {
    // tumba do fogo: pedra escura avermelhada, brasas subindo e o
    // brilho da lava ao fundo; cada fase aprofunda o vermelho
    u32 topo = fase == 6 ? rgba(38, 22, 18, 255) : (fase == 7 ? rgba(30, 14, 12, 255) : rgba(24, 10, 16, 255));
    u32 baixo = fase == 6 ? rgba(74, 38, 24, 255) : (fase == 7 ? rgba(88, 34, 16, 255) : rgba(96, 26, 20, 255));
    rectGrad(0, 0, W, H, topo, baixo);
    for (int y = 0; y < H; y += 24) {
      for (int x = -((int)(camX * 0.15f) % 68); x < W; x += 68) {
        rect(x, y, 66, 1, rgba(20, 12, 10, 255));
        rect(x + ((y / 24) % 2) * 34, y, 1, 24, rgba(20, 12, 10, 255));
      }
    }
    // arcos distantes da tumba
    for (int i = 0; i < 4; i++) {
      float bx = i * 200 - (int)(camX * 0.3f) % 200 + 40;
      rect((int)bx, 70, 10, 250, rgba(46, 28, 22, 255));
      rect((int)bx + 90, 70, 10, 250, rgba(46, 28, 22, 255));
      rect((int)bx, 60, 100, 12, rgba(50, 30, 24, 255));
    }
    // rio de lava ao fundo, na base da tela
    for (int x = 0; x < W; x += 4) {
      float onda = 3 * sinf2((x + camX * 0.5f) * 0.05f + tempoGlobal * 2.2f);
      recta(x, (int)(338 + onda), 4, 22, rgba(230, 90, 26, 255), 0.35f);
      recta(x, (int)(344 + onda), 4, 16, rgba(255, 150, 44, 255), 0.3f);
    }
    // brasas subindo no ar quente
    for (int i = 0; i < 22; i++) {
      int fx = (int)((hash2(i, 21) + (int)(tempoGlobal * (8 + i % 5))) % W);
      int fy = H - (int)((hash2(i, 33) + (int)(tempoGlobal * (16 + (i % 4) * 6))) % H);
      pxa(fx, fy, rgba(255, 170, 70, 255), 0.65f);
      if (i % 3 == 0) pxa(fx + 1, fy, rgba(255, 210, 120, 255), 0.5f);
    }
    if (fase == 8) {
      // a chama eterna ao fundo do coracao da tumba
      float fx = 500 - (int)(camX * 0.2f) % 640;
      float fl = 1 + 0.1f * sinf2(tempoGlobal * 7);
      disca(fx, 196, 48 * fl, rgba(255, 120, 40, 255), 0.12f);
      disca(fx, 208, 27 * fl, rgba(255, 160, 60, 255), 0.16f);
      disca(fx, 218, 14 * fl, rgba(255, 220, 140, 255), 0.22f);
    }
  } else {
    rectGrad(0, 0, W, H, rgba(10, 12, 26, 255), rgba(34, 30, 52, 255));
    // tijolos da tumba ao fundo
    for (int y = 0; y < H; y += 22) {
      for (int x = -((int)(camX * 0.2f) % 64); x < W; x += 64) {
        rect(x, y, 62, 1, rgba(52, 48, 74, 255));
        rect(x + ((y / 22) % 2) * 32, y, 1, 22, rgba(52, 48, 74, 255));
      }
    }
    // colunas distantes
    for (int i = 0; i < 4; i++) {
      float bx = i * 190 - (int)(camX * 0.3f) % 190 + 30;
      rect((int)bx, 60, 20, 260, rgba(24, 24, 44, 255));
      rect((int)bx - 5, 52, 30, 10, rgba(28, 28, 50, 255));
    }
  }
}

static void drawGear(float cx, float cy, float r, float ang, u32 c, u32 c2) {
  disc(cx, cy, r, c);
  for (int i = 0; i < 8; i++) {
    float a = ang + i * 0.7853981f;
    float tx = cx + cosf2(a) * r, ty = cy + sinf2(a) * r;
    rect((int)tx - 5, (int)ty - 5, 10, 10, c);
  }
  disc(cx, cy, r * 0.55f, c2);
  disc(cx, cy, r * 0.22f, c);
}

static void drawTile(int tx, int ty, int fase) {
  char c = tileAt(tx, ty);
  int x = tx * TILE - (int)camX, y = ty * TILE;
  if (x < -TILE || x > W) return;
  u32 h = hash2(tx, ty);
  // marcador mergulhado (fragmento, chave, cristal) ganha o fundo da agua
  if (fase >= 12 && (c == 'R' || c == 'C' || c == 'K' || c == 'z' || c == 'w') && aguaTile(tx, ty))
    recta(x, y, TILE, TILE, rgba(38, 130, 186, 255), 0.46f);
  switch (c) {
    case '#': {
      u32 base, top, dark;
      if (fase == 1) { base = rgba(106, 116, 96, 255); top = rgba(88, 160, 84, 255); dark = rgba(78, 86, 70, 255); }
      else if (fase == 2) { base = rgba(168, 128, 88, 255); top = rgba(196, 156, 104, 255); dark = rgba(128, 94, 60, 255); }
      else if (fase == 4) { base = rgba(122, 96, 70, 255); top = rgba(158, 124, 86, 255); dark = rgba(84, 64, 44, 255); }
      else if (fase == 5) { base = rgba(66, 76, 88, 255); top = rgba(96, 112, 128, 255); dark = rgba(42, 50, 62, 255); }
      else if (fase == 6) { base = rgba(96, 66, 50, 255); top = rgba(128, 88, 62, 255); dark = rgba(64, 42, 32, 255); }
      else if (fase == 7) { base = rgba(84, 52, 44, 255); top = rgba(116, 72, 54, 255); dark = rgba(54, 32, 28, 255); }
      else if (fase == 8) { base = rgba(76, 44, 46, 255); top = rgba(108, 62, 58, 255); dark = rgba(48, 28, 30, 255); }
      else if (fase == 12) { base = rgba(146, 140, 112, 255); top = rgba(104, 176, 148, 255); dark = rgba(104, 100, 80, 255); }
      else if (fase == 13) { base = rgba(72, 112, 114, 255); top = rgba(214, 132, 108, 255); dark = rgba(46, 78, 84, 255); }
      else if (fase >= 14) { base = rgba(46, 70, 96, 255); top = rgba(96, 168, 196, 255); dark = rgba(28, 46, 68, 255); }
      else if (fase >= 9) { base = rgba(104, 116, 134, 255); top = rgba(246, 250, 253, 255); dark = rgba(72, 84, 102, 255); }
      else { base = rgba(74, 72, 96, 255); top = rgba(96, 94, 120, 255); dark = rgba(50, 48, 68, 255); }
      rect(x, y, TILE, TILE, base);
      rect(x, y, TILE, 2, dark);
      rect(x, y, 2, TILE, dark);
      if ((h % 5) == 0) rect(x + 4 + (h % 9), y + 8 + (h % 7), 5, 3, dark);
      if ((h % 7) == 0) rect(x + 3 + (h % 11), y + 13, 6, 2, dark);
      // musgo/grama no topo quando ha ar acima
      if (tileAt(tx, ty - 1) != '#') {
        rect(x, y, TILE, (fase >= 9 && fase <= 11) ? 6 : 4, top);
        if (fase >= 9 && fase <= 11 && (h % 3) == 0) rect(x + (h % 10), y + 6, 5, 3, rgba(232, 242, 250, 255));
        if (fase >= 13 && (h % 4) == 0) { disc(x + 5 + (h % 9), y + 3, 2, rgba(226, 140, 116, 255)); }
        if (fase == 1) { rect(x + (h % 12), y - 2, 3, 3, top); rect(x + ((h >> 3) % 14), y - 1, 2, 2, top); }
        if (fase == 3 && (h % 4) == 0) { rect(x + 8, y + 6, 4, 6, dark); rect(x + 9, y + 7, 2, 2, rgba(255, 190, 90, 255)); }
      }
      break;
    }
    case 'H': { // cipo
      rect(x + 9, y, 3, TILE, rgba(52, 110, 52, 255));
      rect(x + 10, y, 1, TILE, rgba(80, 150, 70, 255));
      if ((ty + tx) % 2 == 0) { ellipse(x + 5, y + 6, 4, 2, rgba(70, 145, 66, 255)); ellipse(x + 15, y + 14, 4, 2, rgba(64, 132, 60, 255)); }
      break;
    }
    case 'B': { // barra de balanco
      bool esq = tileAt(tx - 1, ty) != 'B', dir2 = tileAt(tx + 1, ty) != 'B';
      rect(x, y + 8, TILE, 4, rgba(120, 84, 50, 255));
      rect(x, y + 8, TILE, 2, rgba(150, 110, 66, 255));
      if (esq) { rect(x + 1, y + 2, 3, 16, rgba(90, 64, 40, 255)); }
      if (dir2) { rect(x + TILE - 4, y + 2, 3, 16, rgba(90, 64, 40, 255)); }
      break;
    }
    case '^': { // espinhos
      u32 sc = fase == 3 ? rgba(170, 170, 185, 255) : rgba(150, 148, 140, 255);
      for (int s = 0; s < 3; s++) {
        int bx = x + 1 + s * 7;
        for (int j = 0; j < 9; j++) {
          int wdt = 3 - (j * 3) / 9;
          rect(bx + 3 - wdt, y + TILE - 1 - j, wdt * 2 + 1, 1, sc);
        }
      }
      break;
    }
    case 'F': { // jato de fogo
      rect(x + 4, y + 12, 12, 8, rgba(90, 84, 80, 255));
      rect(x + 7, y + 9, 6, 4, rgba(60, 56, 54, 255));
      int ph = firePhase(tx);
      if (ph == 1) {
        disca(x + 10, y + 4, 4 + 2 * sinf2(tempoGlobal * 22), rgba(255, 150, 50, 255), 0.8f);
      } else if (ph == 2) {
        float fl = 1 + 0.12f * sinf2(tempoGlobal * 30 + tx);
        rectGrad(x + 5, y - (int)(30 * fl), 10, (int)(30 * fl) + 8, rgba(255, 220, 120, 255), rgba(230, 90, 30, 255));
        rect(x + 8, y - (int)(22 * fl), 4, (int)(22 * fl) + 6, rgba(255, 245, 200, 255));
        disca(x + 10, y - 16, 20, rgba(255, 140, 50, 255), 0.25f);
      }
      break;
    }
    case 'G': { // portao de pedra (afunda ao abrir)
      int off = (int)(gateOpen * (TILE + 2));
      u32 base = rgba(120, 104, 84, 255), dark = rgba(88, 74, 58, 255);
      rect(x, y + off, TILE, TILE, base);
      rect(x, y + off, TILE, 2, dark);
      rect(x + 8, y + off + 6, 4, 8, dark);
      if (off > 2) rect(x, y, TILE, off, rgba(40, 32, 24, 255));
      break;
    }
    case 'g': { // segundo portao, de bronze e aco
      int off = (int)(gateOpen2 * (TILE + 2));
      u32 base = rgba(96, 110, 132, 255), dark = rgba(64, 74, 92, 255);
      rect(x, y + off, TILE, TILE, base);
      rect(x, y + off, TILE, 2, dark);
      rect(x + 8, y + off + 6, 4, 8, dark);
      px(x + 3, y + off + 3, rgba(220, 180, 110, 255));
      px(x + TILE - 4, y + off + 3, rgba(220, 180, 110, 255));
      if (off > 2) rect(x, y, TILE, off, rgba(30, 34, 44, 255));
      break;
    }
    case 'Z': { // lava: superficie incandescente com bolhas
      float onda = 1.5f * sinf2(tempoGlobal * 3 + tx * 1.7f);
      rect(x, y + 3 + (int)onda, TILE, TILE - 3, rgba(214, 74, 20, 255));
      rect(x, y + 3 + (int)onda, TILE, 4, rgba(255, 138, 36, 255));
      rect(x, y + 5 + (int)onda, TILE, 2, rgba(255, 196, 84, 255));
      if ((h + (int)(tempoGlobal * 2)) % 5 == 0)
        disc(x + 4 + (h % 12), y + 9 + (h % 7), 2, rgba(255, 170, 60, 255));
      disca(x + 10, y + 2, 14, rgba(255, 120, 40, 255), 0.18f);
      break;
    }
    case 'Q': { // pedra que aquece: fria cinza, esquentando laranja,
      // quente incandescente com rachaduras de luz
      int ph = pedraPhase();
      u32 base = ph == 0 ? rgba(104, 100, 98, 255) : (ph == 1 ? rgba(150, 96, 62, 255) : rgba(196, 84, 34, 255));
      u32 top = ph == 0 ? rgba(138, 134, 130, 255) : (ph == 1 ? rgba(196, 128, 70, 255) : rgba(255, 150, 54, 255));
      rect(x, y, TILE, TILE, base);
      rect(x, y, TILE, 4, top);
      rect(x, y, 2, TILE, rgba(52, 44, 42, 255));
      if (ph > 0) {
        line(x + 3, y + 6, x + 9, y + 12, rgba(255, 190, 90, 255));
        line(x + 9, y + 12, x + 6, y + 17, rgba(255, 160, 70, 255));
        line(x + 13, y + 5, x + 16, y + 11, rgba(255, 190, 90, 255));
      }
      if (ph == 2) disca(x + 10, y + 2, 15, rgba(255, 130, 44, 255), 0.22f);
      if (ph == 1 && (int)(tempoGlobal * 6) % 2 == 0)
        disca(x + 10, y + 2, 11, rgba(255, 150, 60, 255), 0.16f);
      break;
    }
    case 'S': { // portao de chamas: coluna de fogo que apaga na alavanca
      float alt = 1 - chamaOpen;
      if (alt > 0.03f) {
        float fl = 1 + 0.14f * sinf2(tempoGlobal * 24 + ty * 2.2f);
        int larg = (int)(14 * alt * fl);
        rectGrad(x + 10 - larg / 2, y, larg, TILE, rgba(255, 214, 110, 255), rgba(226, 84, 26, 255));
        rect(x + 10 - larg / 4, y, larg / 2 > 0 ? larg / 2 : 1, TILE, rgba(255, 244, 196, 255));
        disca(x + 10, y + 10, 17 * alt, rgba(255, 130, 44, 255), 0.2f);
      } else {
        // cinzas no chao do portao apagado
        rect(x + 3, y + TILE - 3, 14, 3, rgba(70, 62, 58, 255));
      }
      break;
    }
    case 'y': case 'f': { // bocal de chama horizontal em ritmo
      bool esq = c == 'y';
      rect(x + 2, y + 4, 16, 12, rgba(92, 76, 66, 255));
      rect(esq ? x : x + 14, y + 7, 6, 6, rgba(56, 44, 40, 255));
      int ph = firePhase(tx);
      int dirF = esq ? -1 : 1;
      int bx = esq ? x : x + TILE;
      if (ph == 1) {
        disca(bx + dirF * 5, y + 10, 4 + 2 * sinf2(tempoGlobal * 22), rgba(255, 150, 50, 255), 0.85f);
      } else if (ph == 2) {
        float fl = 1 + 0.1f * sinf2(tempoGlobal * 28 + tx);
        int comp = (int)(60 * fl);
        int fx0 = esq ? bx - comp : bx;
        rectGrad(fx0, y + 4, comp, 12, rgba(230, 90, 30, 255), rgba(255, 200, 100, 255));
        rect(fx0, y + 7, comp, 6, rgba(255, 240, 190, 255));
        disca(bx + dirF * 30, y + 10, 22, rgba(255, 140, 50, 255), 0.22f);
      }
      break;
    }
    case 'e': { // bocal de brasas no teto
      rect(x + 4, y, 12, 8, rgba(92, 76, 66, 255));
      rect(x + 7, y + 8, 6, 4, rgba(56, 44, 40, 255));
      float pul = 0.5f + 0.5f * sinf2(tempoGlobal * 9 + tx * 2.0f);
      disca(x + 10, y + 13, 5, rgba(255, 150, 56, 255), 0.35f + 0.4f * pul);
      break;
    }
    case 'W': { // engrenagem viva: gira sem parar, os dentes machucam
      float dirG = ((tx + ty) % 2 == 0) ? 1.0f : -1.0f;
      float ang = tempoGlobal * 2.1f * dirG * sentidoGlobal + tx * 0.7f;
      disca(x + 10, y + 10, 13, rgba(255, 150, 60, 255), 0.16f);
      drawGear(x + 10, y + 10, 10, ang, rgba(178, 132, 62, 255), rgba(110, 80, 40, 255));
      break;
    }
    case 'D': { // porta de saida (desenha 2 celulas de altura)
      rect(x - 2, y - TILE, TILE + 4, TILE * 2, rgba(70, 60, 48, 255));
      rect(x, y - TILE + 3, TILE, TILE * 2 - 3, rgba(30, 26, 34, 255));
      disca(x + 10, y - 4, 15, rgba(255, 205, 110, 255), portaTrancada ? 0.05f : 0.22f + 0.06f * sinf2(tempoGlobal * 3));
      rect(x - 2, y - TILE, TILE + 4, 3, rgba(96, 82, 62, 255));
      if (portaTrancada) {
        line(x + 2, y - 12, x + TILE - 2, y + 8, rgba(180, 180, 190, 255));
        line(x + TILE - 2, y - 12, x + 2, y + 8, rgba(180, 180, 190, 255));
        disc(x + 10, y - 2, 4, rgba(200, 200, 210, 255));
      }
      break;
    }
    case 'K': { // chave de pedra
      float bob = 2 * sinf2(tempoGlobal * 2.4f + tx);
      int kx = x + 10, ky = y + 9 + (int)bob;
      if (!temChaveNaMao) {
        disca(kx, ky, 10, rgba(210, 210, 220, 255), 0.25f);
        disc(kx - 3, ky - 3, 4, rgba(190, 190, 200, 255));
        rect(kx - 1, ky - 1, 10, 3, rgba(190, 190, 200, 255));
        rect(kx + 6, ky + 2, 3, 4, rgba(190, 190, 200, 255));
        rect(kx + 2, ky + 2, 3, 3, rgba(190, 190, 200, 255));
      }
      break;
    }
    case 'R': { // fragmento de reliquia
      float bob = 2.2f * sinf2(tempoGlobal * 2.8f + tx * 1.3f + ty);
      int cx = x + 10, cy = y + 10 + (int)bob;
      disca(cx, cy, 9, rgba(255, 205, 80, 255), 0.3f);
      // losango dourado
      for (int j = -5; j <= 5; j++) {
        int wdt = 5 - (j < 0 ? -j : j);
        rect(cx - wdt, cy + j, wdt * 2 + 1, 1, j < 0 ? rgba(255, 220, 120, 255) : rgba(230, 165, 50, 255));
      }
      px(cx - 1, cy - 2, rgba(255, 255, 230, 255));
      break;
    }
    case 'C': { // coracao
      float bob = 1.6f * sinf2(tempoGlobal * 3 + tx);
      int cx = x + 10, cy = y + 10 + (int)bob;
      disca(cx, cy, 10, rgba(255, 110, 130, 255), 0.25f);
      disc(cx - 3, cy - 2, 4, rgba(240, 80, 100, 255));
      disc(cx + 3, cy - 2, 4, rgba(240, 80, 100, 255));
      for (int j = 0; j < 6; j++) rect(cx - 5 + (j * 5) / 6, cy + 1 + j, 10 - (j * 10) / 6, 1, rgba(240, 80, 100, 255));
      break;
    }
    case 'T': { // tocha
      rect(x + 9, y + 8, 3, 10, rgba(110, 76, 44, 255));
      float fl = sinf2(tempoGlobal * 11 + tx * 2.1f);
      disca(x + 10, y + 2, 16 + 3 * fl, rgba(255, 160, 60, 255), 0.16f);
      disca(x + 10, y + 4, 6, rgba(255, 170, 70, 255), 0.9f);
      disca(x + 10, y + 5, 3, rgba(255, 230, 160, 255), 0.95f);
      break;
    }
    case 'A': { // altar com a reliquia
      rect(x - 8, y + 12, TILE + 16, 8, rgba(96, 88, 76, 255));
      rect(x - 3, y + 5, TILE + 6, 8, rgba(112, 102, 86, 255));
      float pul = 1 + 0.15f * sinf2(tempoGlobal * 2.6f);
      disca(x + 10, y - 6, 20 * pul, fase >= 12 ? rgba(120, 245, 225, 255) : (fase >= 9 ? rgba(190, 235, 255, 255) : (fase >= 6 ? rgba(255, 160, 70, 255) : rgba(120, 230, 255, 255))), 0.3f);
      for (int j = -8; j <= 8; j++) {
        int wdt = (8 - (j < 0 ? -j : j)) * 3 / 4;
        rect(x + 10 - wdt, y - 12 + j, wdt * 2 + 1, 1, j < 0 ? rgba(170, 240, 255, 255) : rgba(70, 180, 220, 255));
      }
      px(x + 9, y - 15, rgba(255, 255, 255, 255));
      break;
    }
    case 'i': { // gelo escorregadio: placa azulada com brilho e riscos
      rect(x, y, TILE, TILE, rgba(150, 196, 228, 255));
      rect(x, y, TILE, 5, rgba(214, 240, 252, 255));
      rect(x, y + TILE - 3, TILE, 3, rgba(104, 152, 196, 255));
      line(x + 3, y + 12, x + 12, y + 8, rgba(240, 250, 255, 255));
      line(x + 9, y + 16, x + 17, y + 12, rgba(226, 244, 252, 255));
      if ((h % 3) == 0) px(x + 5 + (h % 9), y + 3, rgba(255, 255, 255, 255));
      break;
    }
    case 'v': { // neve que desaba: bloco fofo; rachando, treme e risca
      int tremor = 0;
      for (int i = 0; i < nNeves; i++)
        if (neves[i].tx == tx && neves[i].ty == ty && neves[i].estado == 1)
          tremor = ((int)(tempoGlobal * 30) % 2) ? 1 : -1;
      rect(x + tremor, y + 2, TILE, TILE - 2, rgba(226, 238, 248, 255));
      rect(x + tremor, y, TILE, 6, rgba(252, 253, 255, 255));
      ellipse(x + 6 + tremor, y + 3, 6, 3, rgba(255, 255, 255, 255));
      ellipse(x + 15 + tremor, y + 4, 5, 3, rgba(248, 251, 254, 255));
      if (tremor != 0) {
        line(x + 4, y + 7, x + 10, y + 13, rgba(150, 175, 200, 255));
        line(x + 10, y + 13, x + 8, y + 18, rgba(150, 175, 200, 255));
        line(x + 14, y + 6, x + 17, y + 12, rgba(150, 175, 200, 255));
      }
      break;
    }
    case '{': case '}': { // zona de rajada: riscos de ar no sentido
      int ph = ventoPhase();
      int dirV = c == '}' ? 1 : -1;
      float a = ph == 2 ? 0.55f : (ph == 1 ? 0.3f : 0.13f);
      int desl = ph == 0 ? 0 : (int)(tempoGlobal * (ph == 2 ? 260 : 90) * dirV);
      for (int j = 0; j < 2; j++) {
        int lx = x + ((desl + (int)(h % 14) + j * 11) % 26 + 26) % 26 - 3;
        int ly = y + 5 + j * 9 + (int)(h % 4);
        recta(lx, ly, 11, 2, rgba(255, 255, 255, 255), a);
        recta(lx + (dirV > 0 ? 8 : -3), ly - 2, 4, 1, rgba(255, 255, 255, 255), a * 0.8f);
      }
      break;
    }
    case 'a': { // corrente ascendente: coluna de ar subindo em espiral
      float sobe = tempoGlobal * 90 + tx * 13;
      if (((tx * 7 + ty * 3) % 4) == 0) {
        float cicloSobe = sobe + (h % 7);
        int ly = y + TILE - (int)(cicloSobe - (int)(cicloSobe / 20) * 20);
        int lx = x + 5 + (int)(6 * sinf2(tempoGlobal * 3 + ty * 0.9f));
        recta(lx, ly, 8, 2, rgba(255, 255, 255, 255), 0.55f);
        recta(lx + 2, ly - 4, 4, 1, rgba(235, 248, 255, 255), 0.4f);
      }
      recta(x, y, 1, TILE, rgba(255, 255, 255, 255), 0.10f);
      break;
    }
    case '~': case 'q': case 'j': case '<': case '>': case '+': {
      // agua: corpo translucido, superficie brilhando e bolhinhas;
      // a camara j so aparece cheia depois da comporta, a q esvazia
      float nivel = c == 'j' ? camaraNivel : (c == 'q' ? esvaziaNivel : 1.0f);
      if (nivel <= 0.03f) {
        // camara seca: pedra molhada esperando a agua
        recta(x, y, TILE, TILE, rgba(30, 70, 90, 255), 0.18f);
        rect(x + 2, y + TILE - 3, TILE - 4, 2, rgba(90, 170, 200, 255));
        break;
      }
      int alt = (int)(TILE * nivel);
      recta(x, y + TILE - alt, TILE, alt, rgba(38, 130, 186, 255), 0.46f);
      recta(x, y + TILE - alt, TILE, 3, rgba(110, 200, 238, 255), 0.16f);
      if (!aguaDireta(tileAt(tx, ty - 1)) && nivel > 0.8f) {
        float onda = 1.5f * sinf2(tempoGlobal * 3.4f + tx * 1.9f);
        recta(x, y + 1 + (int)onda, TILE, 2, rgba(235, 252, 255, 255), 0.85f);
        recta(x, y + 4 + (int)onda, TILE, 2, rgba(170, 230, 250, 255), 0.5f);
      }
      if ((h + (int)(tempoGlobal * 1.5f)) % 6 == 0)
        pxa(x + 4 + (h % 12), y + 6 + (h % 10), rgba(220, 248, 255, 255), 0.7f);
      // corrente submarina: riscos no sentido da agua
      if (c == '<' || c == '>') {
        int dirC = c == '>' ? 1 : -1;
        int desl = (int)(tempoGlobal * 130 * dirC);
        for (int j = 0; j < 2; j++) {
          int lx = x + ((desl + (int)(h % 12) + j * 9) % 24 + 24) % 24 - 2;
          recta(lx, y + 6 + j * 8, 10, 2, rgba(235, 252, 255, 255), 0.6f);
          recta(lx + (dirC > 0 ? 7 : -2), y + 4 + j * 8, 3, 1, rgba(235, 252, 255, 255), 0.6f);
        }
      } else if (c == '+') {
        int desl = (int)(tempoGlobal * 110);
        for (int j = 0; j < 2; j++) {
          int ly = y + TILE - ((desl + (int)(h % 10) + j * 9) % 22);
          recta(x + 6 + j * 7, ly, 2, 8, rgba(235, 252, 255, 255), 0.6f);
          recta(x + 4 + j * 7, ly - 2, 6, 2, rgba(235, 252, 255, 255), 0.6f);
        }
      }
      break;
    }
    case 'b': { // bolha de ar: cacho de bolhas subindo do fundo
      bool ativa = false;
      for (int i = 0; i < nBolhas; i++)
        if (bolhas[i].tx == tx && bolhas[i].ty == ty) ativa = bolhas[i].ativa;
      recta(x, y, TILE, TILE, rgba(38, 130, 186, 255), 0.46f);
      if (ativa) {
        float pul = 1 + 0.18f * sinf2(tempoGlobal * 4.5f + tx);
        disca(x + 10, y + 10, 11 * pul, rgba(200, 245, 255, 255), 0.30f);
        for (int j = 0; j < 4; j++) {
          int bx = x + 6 + (j % 2) * 8 + (int)(2 * sinf2(tempoGlobal * 3 + j * 1.8f + tx));
          int by = y + 14 - j * 4 - ((int)(tempoGlobal * 14 + j * 5) % 6);
          disca(bx, by, 3.2f, rgba(235, 252, 255, 255), 0.75f);
          px(bx - 1, by - 1, rgba(255, 255, 255, 255));
        }
      }
      break;
    }
    case 'z': { // cristal de luz da profundidade
      float pul = 1 + 0.2f * sinf2(tempoGlobal * 2.6f + tx * 1.4f);
      disca(x + 10, y + 11, 17 * pul, rgba(110, 235, 220, 255), 0.28f);
      for (int j = -7; j <= 7; j++) {
        int wdt = (7 - (j < 0 ? -j : j)) * 2 / 3;
        rect(x + 10 - wdt, y + 11 + j, wdt * 2 + 1, 1, j < 0 ? rgba(190, 255, 246, 255) : rgba(70, 200, 196, 255));
      }
      px(x + 9, y + 6, rgba(255, 255, 255, 255));
      rect(x + 4, y + 17, 12, 3, rgba(40, 70, 84, 255));
      break;
    }
    case 'd': { // comporta: grade de metal que sobe ao abrir
      int off = (int)(comportaOpen * (TILE + 2));
      rect(x, y - off, TILE, TILE, rgba(84, 104, 116, 255));
      rect(x, y - off, TILE, 3, rgba(140, 170, 186, 255));
      for (int j = 0; j < 3; j++) rect(x + 3 + j * 6, y - off + 3, 3, TILE - 5, rgba(52, 70, 84, 255));
      px(x + 3, y - off + 3, rgba(220, 190, 110, 255));
      px(x + TILE - 4, y - off + 3, rgba(220, 190, 110, 255));
      if (off > 2) recta(x, y + TILE - off, TILE, off, rgba(38, 130, 186, 255), 0.45f);
      if (comportaOpen > 0.05f && comportaOpen < 0.95f) {
        // jatos de agua enquanto a comporta abre
        for (int j = 0; j < 3; j++)
          recta(x - 4, y + 4 + j * 6, TILE + 8, 2, rgba(220, 248, 255, 255), 0.55f);
      }
      break;
    }
    default: break;
  }
}

static void drawLeverGear() {
  for (int i = 0; i < nLevers; i++) {
    Lever &lv = levers[i];
    int lx = (int)lv.x - (int)camX, ly = (int)lv.y;
    if (lx < -40 || lx > W + 40) continue;
    // base e haste da alavanca (a ponta muda de cor conforme a funcao)
    rect(lx + 3, ly + 14, 14, 6, rgba(96, 84, 68, 255));
    int tipX = lv.puxada ? lx + 16 : lx + 4;
    lineThick(lx + 10, ly + 15, tipX, ly + 3, 2, rgba(150, 130, 100, 255));
    u32 ponta = lv.tipo == 4 ? rgba(90, 235, 220, 255)
              : (lv.tipo == 2 ? rgba(120, 220, 255, 255)
              : (lv.tipo == 3 ? rgba(255, 120, 40, 255)
              : (lv.tipo == 1 ? rgba(255, 170, 60, 255) : rgba(220, 80, 60, 255))));
    disc(tipX, ly + 3, 3, ponta);
    if (lv.tipo == 3 && !lv.puxada)
      disca(tipX, ly + 1, 6 + 2 * sinf2(tempoGlobal * 10), rgba(255, 140, 50, 255), 0.4f);
    // alavanca travada na ordem: correntinha sobre a base
    if (!lv.puxada && lv.requer >= 0 && !levers[lv.requer].puxada) {
      rect(lx + 2, ly + 11, 16, 2, rgba(70, 66, 60, 255));
      rect(lx + 6, ly + 9, 2, 4, rgba(70, 66, 60, 255));
      rect(lx + 12, ly + 9, 2, 4, rgba(70, 66, 60, 255));
    }
  }
  // engrenagens grandes atras de cada portao de pedra
  if (temGate) {
    float gx = gateX - 46 - camX, gy = gateY - 40;
    bool pico = LEVELS[nivelAtual].fase >= 9 && LEVELS[nivelAtual].fase <= 11;
    drawGear(gx, gy, 26, gearAng, pico ? rgba(140, 160, 184, 255) : rgba(146, 120, 88, 255), pico ? rgba(92, 110, 134, 255) : rgba(96, 78, 56, 255));
    drawGear(gx + 38, gy + 16, 16, -gearAng * 1.4f, pico ? rgba(124, 144, 170, 255) : rgba(132, 108, 80, 255), pico ? rgba(80, 98, 122, 255) : rgba(88, 70, 50, 255));
  }
  if (temComporta) {
    // roda da comporta ao lado da grade
    float gx = comportaX - 34 - camX, gy = comportaY - 26;
    drawGear(gx, gy, 18, gearAng * 1.2f, rgba(96, 140, 152, 255), rgba(56, 88, 104, 255));
    disc(gx, gy, 4, rgba(220, 190, 110, 255));
  }
  if (temGate2) {
    float gx = gate2X - 46 - camX, gy = gate2Y - 40;
    drawGear(gx, gy, 26, gearAng * 0.9f, rgba(120, 130, 150, 255), rgba(78, 84, 100, 255));
    drawGear(gx + 38, gy + 16, 16, -gearAng * 1.3f, rgba(110, 118, 138, 255), rgba(70, 76, 92, 255));
  }
}

static void drawPlayer() {
  if (invuln > 0 && ((int)(tempoGlobal * 14) % 2 == 0) && !swinging) { /* pisca */ }
  bool blink = invuln > 0 && ((int)(tempoGlobal * 14) % 2 == 0);
  if (blink) return;
  int x = (int)plX - 3 - (int)camX, y = (int)plY - 3;
  int d = plDir;
  u32 pele = rgba(222, 170, 128, 255), cabelo = rgba(84, 52, 30, 255);
  u32 chapeu = rgba(146, 104, 58, 255), camisa = rgba(46, 140, 110, 255);
  u32 shorts = rgba(70, 84, 96, 255), bota = rgba(96, 64, 38, 255), mochila = rgba(120, 88, 52, 255);
  bool correndo = plChao && (plVX > 20 || plVX < -20);
  int passo = correndo ? (int)(animT * 10) % 2 : 0;
  // mochila (atras)
  rect(x + (d > 0 ? 1 : 11), y + 12, 6, 11, mochila);
  // pernas e botas
  if (nadando) {
    int tesoura = (int)(animT * 12) % 2;
    if (tesoura) { rect(x + 3, y + 24, 5, 6, pele); rect(x + 11, y + 23, 5, 5, pele); rect(x + 2, y + 29, 6, 3, bota); rect(x + 12, y + 27, 6, 3, bota); }
    else { rect(x + 5, y + 23, 5, 5, pele); rect(x + 10, y + 24, 5, 6, pele); rect(x + 4, y + 27, 6, 3, bota); rect(x + 11, y + 29, 6, 3, bota); }
  } else if (plCipo || swinging) {
    rect(x + 5, y + 24, 4, 7, pele); rect(x + 10, y + 24, 4, 7, pele);
    rect(x + 4, y + 30, 6, 3, bota); rect(x + 10, y + 30, 6, 3, bota);
  } else if (!plChao) {
    rect(x + 4, y + 23, 4, 6, pele); rect(x + 11, y + 22, 4, 7, pele);
    rect(x + 3, y + 28, 6, 3, bota); rect(x + 11, y + 28, 6, 3, bota);
  } else if (correndo) {
    if (passo == 0) { rect(x + 4, y + 23, 4, 7, pele); rect(x + 11, y + 24, 4, 5, pele); rect(x + 3, y + 29, 6, 3, bota); rect(x + 11, y + 28, 6, 3, bota); }
    else { rect(x + 5, y + 24, 4, 5, pele); rect(x + 10, y + 23, 4, 7, pele); rect(x + 4, y + 28, 6, 3, bota); rect(x + 10, y + 29, 6, 3, bota); }
  } else {
    rect(x + 5, y + 23, 4, 7, pele); rect(x + 10, y + 23, 4, 7, pele);
    rect(x + 4, y + 29, 6, 3, bota); rect(x + 10, y + 29, 6, 3, bota);
  }
  // shorts e torso
  rect(x + 4, y + 19, 11, 5, shorts);
  rect(x + 4, y + 11, 11, 9, camisa);
  rect(x + 4, y + 11, 11, 2, rgba(38, 118, 92, 255));
  // bracos
  if (plCipo || swinging) {
    rect(x + 3, y + 2, 3, 10, pele); rect(x + 13, y + 2, 3, 10, pele);
  } else if (shootCd > 0.12f) {
    // braco estendido com a pistola
    int ax = d > 0 ? x + 14 : x - 2;
    rect(ax, y + 13, 7, 3, pele);
    rect(d > 0 ? x + 20 : x - 6, y + 12, 5, 3, rgba(60, 60, 66, 255));
  } else {
    rect(x + 2, y + 12, 3, 8, pele); rect(x + 14, y + 12, 3, 8, pele);
  }
  // cabeca, cabelo e chapeu
  disc(x + 9, y + 7, 5, pele);
  rect(x + 4, y + 2, 4, 9, cabelo);
  rect(x + 1, y + 3, 17, 3, chapeu);
  rect(x + 5, y - 1, 9, 4, chapeu);
  rect(x + 5, y + 2, 9, 1, rgba(110, 76, 40, 255));
  // olho
  px(x + (d > 0 ? 12 : 6), y + 7, rgba(30, 22, 18, 255));
  // mascara de mergulho na cidade submersa
  if (LEVELS[nivelAtual].fase >= 12) {
    rect(x + 3, y + 5, 13, 4, rgba(36, 110, 150, 255));
    rect(x + (d > 0 ? 10 : 4), y + 6, 5, 2, rgba(170, 235, 255, 255));
    rect(x + (d > 0 ? 15 : 2), y + 1, 2, 7, rgba(240, 170, 60, 255));
  }
  // corda do balanco
  if (swinging) {
    lineThick(x + 9, y + 2, (int)(swingPX - camX), (int)swingPY, 1, rgba(90, 70, 44, 255));
  }
}

static void drawBeast(const Beast &b) {
  int bw = beastW(b), bh = beastH(b);
  int x = (int)b.x - (int)camX, y = (int)b.y;
  if (b.kind == 3) {
    // fera alada: corpo claro, asas grandes batendo e bico de rapina
    int d3 = b.dir;
    float batida = sinf2(b.t * 11.0f);
    u32 pena = rgba(196, 208, 224, 255), penaEsc = rgba(128, 146, 172, 255);
    // asa de tras e da frente
    for (int lado = 0; lado < 2; lado++) {
      int raizX = x + bw / 2 + (lado ? 2 : -3);
      int pontaX = raizX - d3 * (lado ? 26 : 20);
      int pontaY = y + 4 - (int)(batida * (lado ? 15 : 11));
      lineThick(raizX, y + 8, pontaX, pontaY, lado ? 5 : 4, lado ? pena : penaEsc);
      lineThick(raizX, y + 11, pontaX + d3 * 4, pontaY + 7, 3, lado ? penaEsc : pena);
    }
    ellipse(x + bw / 2, y + bh / 2 + 2, bw / 2 - 3, bh / 2 - 2, pena);
    ellipse(x + bw / 2, y + bh / 2 + 5, bw / 2 - 8, bh / 2 - 5, rgba(240, 246, 252, 255));
    // cauda em leque
    lineThick(x + (d3 > 0 ? 3 : bw - 3), y + 12, x + (d3 > 0 ? -6 : bw + 6), y + 16, 4, penaEsc);
    // cabeca, bico e olho
    int hx3 = d3 > 0 ? x + bw - 9 : x + 1;
    disc(hx3 + 4, y + 6, 6, rgba(238, 244, 250, 255));
    lineThick(hx3 + (d3 > 0 ? 8 : 0), y + 7, hx3 + (d3 > 0 ? 15 : -7), y + 10, 3, rgba(240, 170, 60, 255));
    px(hx3 + (d3 > 0 ? 6 : 2), y + 5, rgba(30, 40, 60, 255));
    // garras
    line(x + bw / 2 - 4, y + bh - 2, x + bw / 2 - 6, y + bh + 3, rgba(240, 170, 60, 255));
    line(x + bw / 2 + 4, y + bh - 2, x + bw / 2 + 6, y + bh + 3, rgba(240, 170, 60, 255));
    if (b.hp < b.hpMax) {
      rect(x + 2, y - 7, bw - 4, 3, rgba(40, 30, 28, 255));
      rect(x + 2, y - 7, (bw - 4) * b.hp / b.hpMax, 3, rgba(230, 90, 70, 255));
    }
    return;
  }
  if (b.kind >= 4) {
    int d4 = b.dir;
    if (b.kind == 4) {
      // peixe guardiao: corpo prateado-esverdeado, cauda e nadadeiras
      u32 escama = rgba(96, 178, 168, 255), escamaEsc = rgba(58, 128, 126, 255);
      float abana = sinf2(b.t * 10.0f);
      lineThick(x + (d4 > 0 ? 4 : bw - 4), y + bh / 2, x + (d4 > 0 ? -7 : bw + 7), y + 2 + (int)(abana * 4), 4, escamaEsc);
      lineThick(x + (d4 > 0 ? 4 : bw - 4), y + bh / 2, x + (d4 > 0 ? -7 : bw + 7), y + bh - 2 - (int)(abana * 4), 4, escamaEsc);
      ellipse(x + bw / 2, y + bh / 2, bw / 2 - 2, bh / 2 - 1, escama);
      ellipse(x + bw / 2, y + bh / 2 + 3, bw / 2 - 7, bh / 2 - 4, rgba(214, 244, 236, 255));
      lineThick(x + bw / 2 - 2, y + 3, x + bw / 2 - d4 * 6, y - 4, 3, escamaEsc);
      int hx4 = d4 > 0 ? x + bw - 8 : x + 2;
      px(hx4 + (d4 > 0 ? 4 : 1), y + 5, rgba(20, 40, 44, 255));
      line(hx4 + (d4 > 0 ? 6 : 0), y + 10, hx4 + (d4 > 0 ? 2 : 4), y + 11, escamaEsc);
      for (int j = 0; j < 3; j++) px(x + 10 + j * 5, y + 5 + (j % 2) * 4, rgba(230, 252, 246, 255));
    } else {
      // enguia guardia: corpo longo ondulando, olhos brilhantes
      u32 peleE = rgba(64, 96, 128, 255), peleEsc = rgba(38, 62, 92, 255);
      for (int j = 0; j < 7; j++) {
        int segX = x + (d4 > 0 ? bw - 6 - j * 6 : 6 + j * 6);
        int segY = y + bh / 2 + (int)(sinf2(b.t * 7.0f - j * 0.9f) * 4);
        disc(segX, segY, j == 0 ? 7 : 5 - j / 3, j % 2 ? peleEsc : peleE);
      }
      int hx5 = d4 > 0 ? x + bw - 4 : x + 4;
      int hy5 = y + bh / 2 + (int)(sinf2(b.t * 7.0f) * 4);
      px(hx5 + (d4 > 0 ? 2 : -2), hy5 - 2, rgba(255, 220, 90, 255));
      line(hx5, hy5 + 3, hx5 + d4 * 6, hy5 + 5, rgba(230, 240, 250, 255));
      disca(hx5, hy5, 10, rgba(120, 200, 255, 255), 0.14f);
    }
    if (b.hp < b.hpMax) {
      rect(x + 2, y - 7, bw - 4, 3, rgba(40, 30, 28, 255));
      rect(x + 2, y - 7, (bw - 4) * b.hp / b.hpMax, 3, rgba(230, 90, 70, 255));
    }
    return;
  }
  u32 corpo = b.kind == 2 ? rgba(74, 44, 40, 255) : (b.kind ? rgba(146, 84, 58, 255) : rgba(168, 96, 62, 255));
  u32 escuro = b.kind == 2 ? rgba(48, 28, 28, 255) : (b.kind ? rgba(110, 60, 42, 255) : rgba(128, 70, 46, 255));
  int d = b.dir;
  int passo = (int)(b.t * 9) % 2;
  // pernas
  rect(x + 4, y + bh - 6, 4, 6, escuro); rect(x + bw - 8, y + bh - 6, 4, 6, escuro);
  if (passo) { rect(x + 8, y + bh - 5, 4, 5, escuro); rect(x + bw - 13, y + bh - 5, 4, 5, escuro); }
  else { rect(x + 6, y + bh - 5, 4, 5, escuro); rect(x + bw - 11, y + bh - 5, 4, 5, escuro); }
  // corpo e cauda
  ellipse(x + bw / 2, y + bh / 2 + 1, bw / 2, bh / 2 - 1, corpo);
  lineThick(d > 0 ? x + 1 : x + bw - 1, y + 6, d > 0 ? x - 5 : x + bw + 5, y + 2 + (int)(3 * sinf2(b.t * 6)), 2, escuro);
  // rachaduras incandescentes da fera de brasas
  if (b.kind == 2) {
    line(x + 8, y + 5, x + 14, y + 11, rgba(255, 150, 50, 255));
    line(x + 14, y + 11, x + 11, y + 16, rgba(255, 120, 40, 255));
    line(x + 20, y + 4, x + 25, y + 10, rgba(255, 170, 70, 255));
    disca(x + bw / 2, y + bh / 2, 18, rgba(255, 120, 40, 255), 0.14f);
    // chifres de brasa
    line(x + (d > 0 ? bw - 6 : 6), y + 2, x + (d > 0 ? bw - 3 : 3), y - 5, rgba(255, 160, 70, 255));
  }
  // placas de pedra do guardiao
  if (b.kind == 1) {
    rect(x + 10, y + 1, 9, 5, rgba(120, 116, 110, 255));
    rect(x + 21, y + 0, 8, 5, rgba(108, 104, 98, 255));
  }
  // cabeca
  int hx = d > 0 ? x + bw - 8 : x - 2;
  disc(hx + 4, y + 6, b.kind ? 8 : 6, corpo);
  rect(d > 0 ? hx + 6 : hx - 3, y + 7, 6, 4, escuro); // focinho
  // orelhas/chifres
  if (b.kind == 1) { line(hx + 1, y + 1, hx - 2, y - 4, rgba(210, 200, 180, 255)); line(hx + 7, y + 1, hx + 10, y - 4, rgba(210, 200, 180, 255)); }
  else { rect(hx + 1, y - 1, 3, 4, escuro); rect(hx + 6, y - 1, 3, 4, escuro); }
  // olho ambar brilhante
  pxa(hx + (d > 0 ? 6 : 2), y + 5, rgba(255, 190, 60, 255), 1);
  pxa(hx + (d > 0 ? 6 : 2), y + 5, rgba(255, 190, 60, 255), 1);
  // barra de vida quando ferida
  if (b.hp < b.hpMax) {
    rect(x + 2, y - 7, bw - 4, 3, rgba(40, 30, 28, 255));
    rect(x + 2, y - 7, (bw - 4) * b.hp / b.hpMax, 3, rgba(230, 90, 70, 255));
  }
}

static void drawHeartIcon(int x, int y, bool cheio) {
  u32 c = cheio ? rgba(240, 80, 100, 255) : rgba(90, 84, 96, 255);
  disc(x + 4, y + 4, 4, c); disc(x + 11, y + 4, 4, c);
  for (int j = 0; j < 7; j++) rect(x + 1 + (j * 6) / 7, y + 6 + j, 13 - (j * 12) / 7, 1, c);
}

static void drawHUD() {
  // painel superior translucido
  recta(0, 0, W, 30, rgba(8, 10, 18, 255), 0.45f);
  for (int i = 0; i < 3; i++) drawHeartIcon(10 + i * 22, 8, i < coracoes);
  // barra de folego (so aparece mergulhando ou com o ar acabando)
  if (nadando || folego < 11.9f) {
    rect(10, 25, 66, 4, rgba(10, 26, 40, 255));
    float frac = clampf(folego / 12.0f, 0, 1);
    u32 corAr = folego < 3.5f ? (((int)(tempoGlobal * 6) % 2) ? rgba(255, 110, 90, 255) : rgba(255, 190, 90, 255)) : rgba(120, 225, 255, 255);
    rect(11, 26, (int)(64 * frac), 2, corAr);
  }
  // fragmentos
  int cx = 92, cy = 15;
  for (int j = -5; j <= 5; j++) { int wdt = 5 - (j < 0 ? -j : j); rect(cx - wdt, cy + j, wdt * 2 + 1, 1, j < 0 ? rgba(255, 220, 120, 255) : rgba(230, 165, 50, 255)); }
  char buf[24];
  intToStr(fragmentosTotal, buf);
  drawText(104, 5, buf, 1, rgba(255, 230, 160, 255));
  if (temChaveNaMao) {
    disc(140, 11, 4, rgba(200, 200, 210, 255));
    rect(142, 13, 11, 3, rgba(200, 200, 210, 255));
    rect(149, 16, 3, 4, rgba(200, 200, 210, 255));
  }
  // nome do nivel no centro
  drawTextC(W / 2, 5, LEVELS[nivelAtual].name, 1, rgba(230, 236, 245, 255));
  // pontos a direita
  char pb[24]; intToStr(pontos, pb);
  char rot[32]; rot[0] = 0;
  { const char *a = "PONTOS "; int j = 0; while (a[j]) { rot[j] = a[j]; j++; } rot[j] = 0;
    int k = 0; while (pb[k]) { rot[j++] = pb[k++]; } rot[j] = 0; }
  drawText(W - textWidth(rot, 1) - 10, 5, rot, 1, rgba(255, 230, 160, 255));
  // aviso contextual
  if (promptAtual > 0 && promptTempo > 0) {
    const char *t = PROMPT_TXT[promptAtual];
    int tw = textWidth(t, 1);
    int bw = tw + 24, bx = (W - bw) / 2, by = 36;
    float a = promptTempo < 0.5f ? promptTempo * 2 : 1.0f;
    recta(bx, by, bw, 26, rgba(8, 12, 22, 255), 0.88f * a);
    for (int i = 0; i < bw; i += 4) pxa(bx + i, by, rgba(140, 225, 255, 255), a);
    drawText(bx + 12, by + 5, t, 1, rgba(190, 235, 255, 255));
  }
}

// botoes de toque desenhados pelo nucleo quando o ultimo toque foi na tela
static const int BTN[7][4] = {
  { 10, 296, 54, 54 },   // 0 esquerda
  { 72, 296, 54, 54 },   // 1 direita
  { 10, 236, 54, 54 },   // 2 cima (escalar)
  { 72, 236, 54, 54 },   // 3 baixo
  { 576, 296, 54, 54 },  // 4 pular
  { 514, 296, 54, 54 },  // 5 atirar
  { 545, 236, 54, 54 },  // 6 acao (interagir)
};
static const int BTN_BIT[7] = { 1, 2, 4, 8, 16, 32, 64 };
static void drawTouchButtons() {
  if (!touchMode || tela != 2) return;
  for (int i = 0; i < 7; i++) {
    int x = BTN[i][0], y = BTN[i][1], w = BTN[i][2], h = BTN[i][3];
    bool ativo = (touchBits & BTN_BIT[i]) != 0;
    disca(x + w / 2, y + h / 2, w / 2, rgba(16, 22, 36, 255), ativo ? 0.75f : 0.45f);
    disca(x + w / 2, y + h / 2, w / 2 - 2, rgba(140, 200, 255, 255), ativo ? 0.5f : 0.22f);
    u32 ic = rgba(230, 242, 255, 255);
    int cx = x + w / 2, cy = y + h / 2;
    if (i == 0) { lineThick(cx + 6, cy - 8, cx - 6, cy, 3, ic); lineThick(cx - 6, cy, cx + 6, cy + 8, 3, ic); }
    else if (i == 1) { lineThick(cx - 6, cy - 8, cx + 6, cy, 3, ic); lineThick(cx + 6, cy, cx - 6, cy + 8, 3, ic); }
    else if (i == 2) { lineThick(cx - 8, cy + 6, cx, cy - 6, 3, ic); lineThick(cx, cy - 6, cx + 8, cy + 6, 3, ic); }
    else if (i == 3) { lineThick(cx - 8, cy - 6, cx, cy + 6, 3, ic); lineThick(cx, cy + 6, cx + 8, cy - 6, 3, ic); }
    else if (i == 4) { lineThick(cx - 7, cy + 7, cx, cy - 7, 3, ic); lineThick(cx, cy - 7, cx + 7, cy + 7, 3, ic); drawTextC(cx, cy + 10, "PULA", 1, ic); }
    else if (i == 5) { disc(cx, cy - 2, 7, ic); rect(cx - 1, cy - 14, 3, 6, ic); rect(cx - 1, cy + 6, 3, 6, ic); rect(cx - 13, cy - 3, 6, 3, ic); rect(cx + 8, cy - 3, 6, 3, ic); drawTextC(cx, cy + 10, "TIRO", 1, ic); }
    else { drawTextC(cx, cy - 8, "E", 2, ic); drawTextC(cx, cy + 12, "ACAO", 1, ic); }
  }
}
static int touchBitsFromPointer() {
  if (!ptrDown || tela != 2) return 0;
  int bits = 0;
  for (int i = 0; i < 7; i++) {
    if (ptrX >= BTN[i][0] && ptrX < BTN[i][0] + BTN[i][2] && ptrY >= BTN[i][1] && ptrY < BTN[i][1] + BTN[i][3])
      bits |= BTN_BIT[i];
  }
  return bits;
}

// ---------------- Telas ----------------
static void drawWorld() {
  int fase = LEVELS[nivelAtual].fase;
  drawBackground(fase);
  int tx0 = (int)(camX / TILE) - 1, tx1 = tx0 + W / TILE + 2;
  for (int ty = 0; ty < 18; ty++)
    for (int tx = tx0; tx <= tx1; tx++)
      drawTile(tx, ty, fase);
  // plataformas moveis
  for (int i = 0; i < nPlats; i++) {
    Plat &p = plats[i];
    int x = (int)p.x - (int)camX, y = (int)p.y;
    if (p.kind == 1) {
      // contrapeso: roldana no teto, cordas dos dois lados, a pedra
      // pareada do outro lado e a plataforma de bronze com dentes
      int topo = (int)p.cy - (int)p.alcance - 34;
      int pedraY = (int)(2 * p.cy - p.y);
      int pedraX = x + 74;
      line(x + 28, topo, x + 28, y, rgba(96, 82, 60, 255));
      line(pedraX + 14, topo, pedraX + 14, pedraY, rgba(96, 82, 60, 255));
      line(x + 28, topo, pedraX + 14, topo, rgba(96, 82, 60, 255));
      disc(x + 28, topo, 5, rgba(140, 112, 70, 255));
      disc(pedraX + 14, topo, 5, rgba(140, 112, 70, 255));
      rect(pedraX, pedraY, 28, 22, rgba(104, 96, 88, 255));
      rect(pedraX, pedraY, 28, 3, rgba(140, 132, 120, 255));
      rect(pedraX + 4, pedraY + 8, 6, 3, rgba(76, 70, 64, 255));
      rect(pedraX + 18, pedraY + 14, 6, 3, rgba(76, 70, 64, 255));
      rect(x, y, 56, 9, rgba(146, 110, 58, 255));
      rect(x, y, 56, 3, rgba(216, 178, 96, 255));
      for (int d = 0; d < 4; d++) rect(x + 6 + d * 13, y + 9, 5, 3, rgba(110, 82, 42, 255));
      continue;
    }
    bool rapida = p.vel > 1.2f;
    rect(x, y, 56, 9, rapida ? rgba(104, 116, 134, 255) : rgba(128, 106, 78, 255));
    rect(x, y, 56, 3, fase == 1 ? rgba(88, 160, 84, 255) : (rapida ? rgba(190, 200, 214, 255) : rgba(170, 140, 96, 255)));
    rect(x + 4, y + 4, 3, 3, rgba(90, 74, 52, 255));
    rect(x + 49, y + 4, 3, 3, rgba(90, 74, 52, 255));
    // trilho/corda de referencia
    if (p.vert) line(x + 28, (int)p.cy - 46, x + 28, (int)p.cy + 46, rgba(70, 58, 44, 255));
    else line((int)p.cx - 54 - (int)camX, y + 4, (int)p.cx + 106 - (int)camX, y + 4, rgba(70, 58, 44, 255));
  }
  drawLeverGear();
  for (int i = 0; i < nBrasas; i++) {
    float by = brasaY(brasas[i]);
    int bx = (int)brasas[i].x - (int)camX;
    if (by < 0) {
      // recarregando: brilho crescendo no bocal avisa a proxima brasa
      disca(bx, (int)brasas[i].y + 14, 6, rgba(255, 150, 56, 255), 0.55f);
    } else {
      line(bx, (int)by - 14, bx, (int)by - 3, rgba(255, 140, 50, 255));
      disca(bx, by, 7, rgba(255, 130, 44, 255), 0.35f);
      disc(bx, by, 3, rgba(255, 190, 90, 255));
      px(bx, (int)by - 1, rgba(255, 244, 200, 255));
    }
  }
  for (int i = 0; i < nEstals; i++) {
    Estal &es = estals[i];
    if (es.estado == 3) continue;
    int ex = (int)es.x - (int)camX;
    int tremor = es.estado == 1 ? (((int)(tempoGlobal * 34) % 2) ? 1 : -1) : 0;
    int topoY = es.estado == 2 ? (int)es.cy - 16 : (int)es.y;
    int pontaY = es.estado == 2 ? (int)es.cy + 14 : (int)es.y + 30;
    // cone de gelo: largo no teto, ponta fina embaixo
    for (int j = 0; j < pontaY - topoY; j += 2) {
      float t2 = (float)j / (pontaY - topoY);
      int larg = (int)(9 * (1 - t2)) + 1;
      rect(ex - larg + tremor, topoY + j, larg * 2, 2,
           j % 6 == 0 ? rgba(214, 240, 252, 255) : rgba(168, 210, 236, 255));
    }
    px(ex + tremor, pontaY, rgba(255, 255, 255, 255));
    if (es.estado == 1) disca(ex, pontaY + 4, 5, rgba(255, 255, 255, 255), 0.35f);
  }
  for (int i = 0; i < nBeasts; i++) if (beasts[i].alive) drawBeast(beasts[i]);
  for (int i = 0; i < MAXBUL; i++) if (bullets[i].alive) {
    int bx = (int)bullets[i].x - (int)camX;
    rect(bx - 3, (int)bullets[i].y - 1, 6, 2, rgba(255, 220, 120, 255));
  }
  drawPlayer();
  for (int i = 0; i < MAXPAR; i++) {
    if (parts[i].life <= 0) continue;
    float a = parts[i].life / parts[i].max;
    pxa((int)parts[i].x - (int)camX, (int)parts[i].y, parts[i].c, a);
    if (parts[i].sz > 1) pxa((int)parts[i].x - (int)camX + 1, (int)parts[i].y, parts[i].c, a * 0.7f);
  }
  if (nadando) recta(0, 0, W, H, rgba(40, 140, 200, 255), 0.07f);
  if (fase >= 13) {
    // profundidade escura: a luz vem de Marina, dos cristais, da
    // porta e do altar; o resto da cidade dorme na sombra azul
    float base = fase == 13 ? 0.50f : 0.76f;
    float pxTela = plX + PLW / 2 - camX, pyTela = plY + PLH / 2;
    for (int by = 0; by < H; by += 6) {
      for (int bx = 0; bx < W; bx += 6) {
        float dx = bx + 3 - pxTela, dy = by + 3 - pyTela;
        float dist = sqrtf2(dx * dx + dy * dy);
        for (int i = 0; i < nLuzes; i++) {
          float lx = luzes[i].x - camX, ly = luzes[i].y;
          float ddx = bx + 3 - lx, ddy = by + 3 - ly;
          float dd = sqrtf2(ddx * ddx + ddy * ddy);
          if (dd < dist) dist = dd;
        }
        if (temAltar) {
          float ddx = bx + 3 - (altarX + 10 - camX), ddy = by + 3 - altarY;
          float dd = sqrtf2(ddx * ddx + ddy * ddy);
          if (dd < dist) dist = dd;
        }
        if (temPorta) {
          float ddx = bx + 3 - (doorX + 10 - camX), ddy = by + 3 - doorY;
          float dd = sqrtf2(ddx * ddx + ddy * ddy);
          if (dd < dist) dist = dd;
        }
        float a = base * clampf((dist - 74) / 135.0f, 0, 1);
        if (a > 0.02f) recta(bx, by, 6, 6, rgba(2, 8, 20, 255), a);
      }
    }
  }
  drawHUD();
  drawTouchButtons();
}

static void drawTitle() {
  drawBackground(1);
  // chao e pedra em primeiro plano
  rect(0, 300, W, 60, rgba(70, 88, 62, 255));
  rect(0, 300, W, 6, rgba(88, 160, 84, 255));
  rect(452, 262, 120, 40, rgba(96, 104, 86, 255));
  rect(452, 262, 120, 5, rgba(88, 160, 84, 255));
  // heroina sobre a pedra (pose simplificada, costas para a cachoeira)
  {
    float sx = plX, sy = plY; int sd = plDir; float svx = plVX;
    plX = 492; plY = 262 - PLH; plDir = 1; plVX = 0;
    camX = 0;
    drawPlayer();
    plX = sx; plY = sy; plDir = sd; plVX = svx;
  }
  // painel do titulo
  recta(70, 34, 500, 168, rgba(10, 16, 26, 255), 0.62f);
  drawTextCShadow(W / 2, 48, "RELÍQUIAS", 5, rgba(255, 214, 110, 255));
  drawTextCShadow(W / 2, 108, "DO AMANHECER", 3, rgba(170, 235, 255, 255));
  drawTextC(W / 2, 152, "SAGA DE AVENTURA E EXPLORACAO", 1, rgba(220, 230, 240, 255));
  drawTextC(W / 2, 168, cap5Feito ? "SAGA COMPLETA - AS CINCO RELIQUIAS GUARDADAS" : "SAGA COMPLETA - OS CINCO CAPITULOS NO MAPA", 1, rgba(255, 230, 170, 255));
  if ((int)(tempoGlobal * 1.6f) % 2 == 0)
    drawTextC(W / 2, 224, "APERTE ENTER OU TOQUE PARA COMECAR", 1, rgba(240, 246, 255, 255));
  drawTextC(W / 2, 248, "MARINA DUARTE PROCURA AS CINCO RELIQUIAS DO VALE DE AURORIA", 1, rgba(190, 205, 220, 255));
  drawTextC(W / 2, DIF_TITULO_Y, linhaDifTitulo(), 2, rgba(255, 220, 140, 255));
  drawTextC(W / 2, 296, touchMode ? "TOQUE NAS METADES DA LINHA P/ TROCAR - ENTER COMECA" : "A/D TROCA A DIFICULDADE - ENTER COMECA", 1, rgba(190, 205, 220, 255));
  if (pontosRecorde > 0) {
    char buf[40]; char nb[16]; intToStr(pontosRecorde, nb);
    const char *a = "RECORDE: "; int j = 0; while (a[j]) { buf[j] = a[j]; j++; }
    int k = 0; while (nb[k]) buf[j++] = nb[k++]; buf[j] = 0;
    drawTextC(W / 2, 330, buf, 1, rgba(255, 220, 130, 255));
  }
  drawTextC(W / 2, 344, "UM JOGO LUDURANOFICIAL", 1, rgba(150, 168, 190, 255));
}

// capitulo aberto no mapa: 1 sempre, 2 com a 1a reliquia, 3 com a
// Reliquia das Engrenagens, 4 com a Reliquia do Fogo Eterno e o 5,
// a Cidade Submersa, com a Reliquia das Nuvens
static bool capAberto(int cap) {
  if (cap == 0) return true;
  if (cap == 1) return capituloFeito;
  if (cap == 2) return cap2Feito;
  if (cap == 3) return cap3Feito;
  if (cap == 4) return cap4Feito;
  return false;
}
static bool capFeitoDe(int cap) {
  if (cap == 0) return capituloFeito;
  if (cap == 1) return cap2Feito;
  if (cap == 2) return cap3Feito;
  if (cap == 3) return cap4Feito;
  if (cap == 4) return cap5Feito;
  return false;
}
static int desblDe(int cap) {
  if (cap == 0) return nivelDesbloqueado;
  if (cap == 1) return desblCap2;
  if (cap == 2) return desblCap3;
  if (cap == 3) return desblCap4;
  if (cap == 4) return desblCap5;
  return -1;
}
// posicoes dos capitulos no mapa do Vale de Auroria
static const int CAPX[5] = { 105, 258, 398, 522, 330 };
static const int CAPY[5] = { 108, 190, 118, 205, 292 };
static void drawMap() {
  // pergaminho
  rectGrad(0, 0, W, H, rgba(216, 188, 138, 255), rgba(186, 152, 102, 255));
  for (int i = 0; i < 260; i++) {
    int x = (int)(hash2(i, 7) % W), y = (int)(hash2(i, 13) % H);
    pxa(x, y, rgba(150, 118, 76, 255), 0.25f);
  }
  rect(0, 0, W, 4, rgba(140, 108, 66, 255)); rect(0, H - 4, W, 4, rgba(140, 108, 66, 255));
  rect(0, 0, 4, H, rgba(140, 108, 66, 255)); rect(W - 4, 0, 4, H, rgba(140, 108, 66, 255));
  drawTextCShadow(W / 2, 12, "VALE DE AURORIA", 3, rgba(96, 64, 32, 255));
  drawTextC(W / 2, 44, "MAPA DA SAGA - RELIQUIAS DO AMANHECER", 1, rgba(110, 80, 44, 255));
  // rio: nasce na cachoeira (cap 1) e desce ate o lago (cap 5)
  for (int i = 0; i < 40; i++) {
    float t = i / 39.0f;
    float rx = lerpf(105, 330, t) + 26 * sinf2(t * 9.0f);
    float ry = lerpf(70, 292, t);
    disca(rx, ry, 7, rgba(96, 160, 205, 255), 0.75f);
  }
  // cachoeira
  rect(88, 40, 30, 42, rgba(120, 180, 225, 255));
  rect(94, 40, 6, 42, rgba(235, 248, 255, 255));
  rect(106, 40, 5, 42, rgba(235, 248, 255, 255));
  // selva em volta do cap 1
  for (int i = 0; i < 7; i++) disca(60 + (int)(hash2(i, 3) % 110), 92 + (int)(hash2(i, 5) % 60), 13, rgba(74, 138, 74, 255), 0.8f);
  // templo do cap 2: piramide com engrenagem
  for (int j = 0; j < 5; j++) rect(232 + j * 6, 168 - j * 9, 56 - j * 12, 9, rgba(150, 118, 78, 255));
  drawGear(258, 138, 11, tempoGlobal * 0.4f, rgba(120, 96, 64, 255), rgba(216, 188, 138, 255));
  // tumba do cap 3: morro com porta escura
  ellipse(398, 128, 44, 26, rgba(120, 96, 66, 255));
  rect(388, 104, 20, 24, rgba(40, 32, 30, 255));
  disca(398, 100, 12, rgba(255, 150, 60, 255), 0.35f);
  // pico do cap 4
  for (int j = 0; j < 12; j++) rect(522 - (12 - j) * 4, 196 - j * 8, (12 - j) * 8, 8, rgba(130, 118, 104, 255));
  for (int j = 0; j < 4; j++) rect(522 - (4 - j) * 3, 196 - (8 + j) * 8 + 32, (4 - j) * 6, 8, rgba(240, 244, 248, 255));
  // lago e cidade submersa do cap 5
  ellipse(330, 298, 62, 22, rgba(80, 140, 190, 255));
  ellipse(330, 298, 62, 22, rgba(120, 190, 230, 255));
  rect(306, 282, 6, 16, rgba(150, 140, 120, 255)); rect(348, 280, 6, 18, rgba(150, 140, 120, 255));
  rect(324, 286, 12, 12, rgba(150, 140, 120, 255));
  // trilha pontilhada entre os capitulos
  for (int s = 0; s < 4; s++) {
    for (int i = 1; i < 12; i++) {
      float t = i / 12.0f;
      float x = lerpf(CAPX[s], CAPX[s + 1], t), y = lerpf(CAPY[s], CAPY[s + 1], t);
      disca(x, y, 2, capFeitoDe(s) ? rgba(60, 140, 70, 255) : rgba(120, 92, 58, 255), 0.8f);
    }
  }
  // nos dos capitulos
  for (int i = 0; i < 5; i++) {
    int x = CAPX[i], y = CAPY[i];
    bool aberto = capAberto(i);
    bool sel = (selCap == i);
    if (sel) {
      float pul = 3 + 2 * sinf2(tempoGlobal * 4);
      disca(x, y, 17 + pul, rgba(255, 240, 180, 255), 0.5f);
    }
    disc(x, y, 14, aberto ? rgba(196, 148, 52, 255) : rgba(140, 128, 108, 255));
    disc(x, y, 11, aberto ? rgba(240, 196, 92, 255) : rgba(168, 158, 140, 255));
    if (i == 0 && capituloFeito) {
      // reliquia conquistada
      for (int j = -5; j <= 5; j++) { int wdt = 5 - (j < 0 ? -j : j); rect(x - wdt, y + j - 1, wdt * 2 + 1, 1, j < 0 ? rgba(170, 240, 255, 255) : rgba(70, 180, 220, 255)); }
    } else if (i == 1 && cap2Feito) {
      // engrenagem conquistada
      drawGear(x, y, 8, tempoGlobal * 0.8f, rgba(150, 104, 44, 255), rgba(216, 178, 96, 255));
    } else if (i == 2 && cap3Feito) {
      // chama conquistada
      float fl = 1 + 0.12f * sinf2(tempoGlobal * 8);
      disca(x, y + 1, 8 * fl, rgba(230, 100, 32, 255), 0.95f);
      disca(x, y + 2, 5 * fl, rgba(255, 170, 60, 255), 0.95f);
      disca(x, y + 3, 2.5f, rgba(255, 240, 190, 255), 0.95f);
    } else if (i == 3 && cap4Feito) {
      // floco de neve conquistado
      line(x - 6, y, x + 6, y, rgba(240, 250, 255, 255));
      line(x, y - 7, x, y + 7, rgba(240, 250, 255, 255));
      line(x - 5, y - 5, x + 5, y + 5, rgba(214, 240, 252, 255));
      line(x + 5, y - 5, x - 5, y + 5, rgba(214, 240, 252, 255));
      disc(x, y, 2, rgba(255, 255, 255, 255));
    } else if (i == 4 && cap5Feito) {
      // gota da Cidade Submersa conquistada
      for (int j = -7; j <= 5; j++) {
        int wdt = j < -2 ? (j + 8) : 6 - (j > 2 ? j - 2 : 0);
        if (wdt < 1) wdt = 1;
        rect(x - wdt, y + j, wdt * 2 + 1, 1, j < 0 ? rgba(150, 240, 230, 255) : rgba(50, 180, 200, 255));
      }
      px(x - 2, y + 1, rgba(255, 255, 255, 255));
    } else if (!aberto) {
      // cadeado
      rect(x - 5, y - 1, 10, 8, rgba(80, 72, 60, 255));
      for (int a = 0; a < 6; a++) { float an = 3.14159f * a / 5; px(x + (int)(cosf2(an) * 4), y - 3 - (int)(sinf2(an) * 4), rgba(80, 72, 60, 255)); px(x + (int)(cosf2(an) * 4) + 1, y - 3 - (int)(sinf2(an) * 4), rgba(80, 72, 60, 255)); }
      px(x, y + 3, rgba(230, 220, 200, 255));
    } else {
      char nb[4]; intToStr(i + 1, nb);
      drawTextC(x, y - 5, nb, 1, rgba(80, 54, 20, 255));
    }
    // nome do capitulo
    u32 corNome = sel ? rgba(70, 44, 16, 255) : rgba(104, 80, 48, 255);
    int ly = y + 20;
    if (i == 4) ly = y - 40;
    char rot[48]; { const char *p = "CAP "; int j = 0; while (p[j]) { rot[j] = p[j]; j++; } char nb[4]; intToStr(i + 1, nb); int k = 0; while (nb[k]) rot[j++] = nb[k++]; rot[j] = 0; }
    drawTextC(x, ly, rot, 1, corNome);
    if (!aberto) drawTextC(x, ly + 12, "TRANCADO", 1, rgba(130, 100, 62, 255));
  }
  // painel inferior: capitulo selecionado
  recta(60, 302, 520, 42, rgba(60, 42, 22, 255), 0.82f);
  if (selCap <= 4) {
    int desbl = desblDe(selCap);
    bool capFeito = capFeitoDe(selCap);
    bool trancado = !capAberto(selCap);
    static const char *CAP_TITULOS[5] = {
      "CAPITULO 1 - A SELVA DE VERDEMAR",
      "CAPITULO 2 - O TEMPLO DAS ENGRENAGENS",
      "CAPITULO 3 - A TUMBA DO FOGO ETERNO",
      "CAPITULO 4 - O PICO DAS NUVENS",
      "CAPITULO 5 - A CIDADE SUBMERSA"
    };
    drawTextC(W / 2, 306, CAP_TITULOS[selCap], 1, rgba(255, 230, 170, 255));
    if (trancado) {
      drawTextC(W / 2, 324, selCap == 4
        ? "GUARDE A RELIQUIA DAS NUVENS PARA MERGULHAR NO LAGO"
        : (selCap == 3
        ? "GUARDE A RELIQUIA DO FOGO ETERNO PARA SUBIR AO PICO"
        : (selCap == 2
          ? "GUARDE A RELIQUIA DAS ENGRENAGENS PARA ABRIR A TUMBA"
          : "GUARDE A RELIQUIA DO CAPITULO 1 PARA ABRIR O TEMPLO")), 1, rgba(220, 200, 160, 255));
    } else {
      // pontos dos 9 niveis
      for (int i = 0; i < 9; i++) {
        int dx = W / 2 - 9 * 13 + i * 26, dy = 324;
        bool liberado = i <= desbl;
        disc(dx + 6, dy + 6, 7, !liberado ? rgba(120, 108, 92, 255) : (i == selNivel ? rgba(255, 214, 110, 255) : rgba(210, 180, 130, 255)));
        char nb[4]; intToStr(i + 1, nb);
        drawTextC(dx + 6, dy + 1, nb, 1, liberado ? rgba(70, 48, 20, 255) : rgba(200, 190, 170, 255));
        (void)capFeito;
      }
    }
  } else {
    char linha[64];
    const char *a = "CAPITULO "; int j = 0; while (a[j]) { linha[j] = a[j]; j++; }
    char nb[4]; intToStr(selCap + 1, nb); int k = 0; while (nb[k]) linha[j++] = nb[k++];
    linha[j++] = ' '; linha[j++] = '-'; linha[j++] = ' ';
    const char *nm = CAP_NOMES[selCap]; k = 0; while (nm[k]) linha[j++] = nm[k++];
    linha[j] = 0;
    drawTextC(W / 2, 308, linha, 1, rgba(255, 230, 170, 255));
    drawTextC(W / 2, 324, "A SAGA INTEIRA ESTA NO MAPA", 1, rgba(220, 200, 160, 255));
  }
  drawTextC(W / 2, 347, "SETAS ESCOLHEM - ENTER JOGA", 1, rgba(96, 70, 38, 255));
}

static void drawPanel(const char *l1, const char *l2, const char *l3, const char *l4) {
  drawWorld();
  recta(0, 0, W, H, rgba(6, 8, 16, 255), 0.55f);
  recta(120, 96, 400, 168, rgba(12, 18, 30, 255), 0.94f);
  rect(120, 96, 400, 2, rgba(140, 225, 255, 255));
  if (l1) drawTextCShadow(W / 2, 116, l1, 2, rgba(255, 214, 110, 255));
  if (l2) drawTextC(W / 2, 158, l2, 1, rgba(230, 238, 248, 255));
  if (l3) drawTextC(W / 2, 182, l3, 1, rgba(190, 210, 230, 255));
  drawTextC(W / 2, 202, linhaDif(), 1, rgba(255, 220, 140, 255));
  if (l4) {
    if ((int)(tempoGlobal * 1.6f) % 2 == 0) drawTextC(W / 2, 224, l4, 1, rgba(160, 230, 255, 255));
  }
}

// conclusao da saga: as cinco reliquias guardadas no amanhecer
static void drawSagaCompleta() {
  drawBackground(12);
  recta(0, 0, W, H, rgba(6, 16, 30, 255), 0.42f);
  recta(46, 40, 548, 280, rgba(10, 22, 38, 255), 0.94f);
  rect(46, 40, 548, 2, rgba(140, 235, 220, 255));
  drawTextCShadow(W / 2, 56, "SAGA COMPLETA!", 3, rgba(255, 214, 110, 255));
  drawTextC(W / 2, 98, "MARINA GUARDOU AS CINCO RELIQUIAS DO AMANHECER", 1, rgba(230, 244, 250, 255));
  drawTextC(W / 2, 114, "O VALE DE AURORIA ACORDA COM A PRIMEIRA LUZ", 1, rgba(170, 215, 230, 255));
  // as cinco reliquias em fila, cada uma com o seu nome
  static const char *NOMES_REL[5] = { "AMANHECER", "ENGRENAGENS", "FOGO ETERNO", "NUVENS", "CIDADE SUBMERSA" };
  for (int i = 0; i < 5; i++) {
    int cx = 116 + i * 102, cy = 168;
    float pul = 1 + 0.10f * sinf2(tempoGlobal * 2.6f + i * 1.2f);
    disca(cx, cy, 34 * pul, rgba(150, 230, 245, 255), 0.20f);
    disc(cx, cy, 26, rgba(24, 44, 66, 255));
    disc(cx, cy, 23, rgba(34, 60, 88, 255));
    if (i == 0) {
      for (int j = -11; j <= 11; j++) { int wdt = (11 - (j < 0 ? -j : j)) * 3 / 4; rect(cx - wdt, cy + j, wdt * 2 + 1, 1, j < 0 ? rgba(170, 240, 255, 255) : rgba(70, 180, 220, 255)); }
    } else if (i == 1) {
      drawGear(cx, cy, 15, tempoGlobal * 0.7f, rgba(216, 170, 84, 255), rgba(150, 104, 44, 255));
    } else if (i == 2) {
      float fl = 1 + 0.12f * sinf2(tempoGlobal * 8);
      disca(cx, cy + 3, 15 * fl, rgba(230, 100, 32, 255), 0.95f);
      disca(cx, cy + 5, 9 * fl, rgba(255, 170, 60, 255), 0.95f);
      disca(cx, cy + 7, 4.5f, rgba(255, 240, 190, 255), 0.95f);
    } else if (i == 3) {
      line(cx - 12, cy, cx + 12, cy, rgba(240, 250, 255, 255));
      line(cx, cy - 13, cx, cy + 13, rgba(240, 250, 255, 255));
      line(cx - 9, cy - 9, cx + 9, cy + 9, rgba(190, 230, 250, 255));
      line(cx + 9, cy - 9, cx - 9, cy + 9, rgba(190, 230, 250, 255));
      disc(cx, cy, 3, rgba(255, 255, 255, 255));
    } else {
      for (int j = -13; j <= 9; j++) {
        int wdt = j < -4 ? (j + 15) * 2 / 3 : 10 - (j > 3 ? (j - 3) : 0);
        if (wdt < 1) wdt = 1;
        rect(cx - wdt, cy + j, wdt * 2 + 1, 1, j < 0 ? rgba(150, 240, 230, 255) : rgba(50, 180, 200, 255));
      }
      px(cx - 3, cy + 2, rgba(255, 255, 255, 255));
    }
    drawTextC(cx, cy + 36, NOMES_REL[i], 1, rgba(255, 230, 170, 255));
  }
  char l3[64];
  { const char *a = "PONTOS "; int j = 0; while (a[j]) { l3[j] = a[j]; j++; }
    char nb[16]; intToStr(pontos, nb); int k = 0; while (nb[k]) l3[j++] = nb[k++];
    const char *b = " - FRAGMENTOS "; k = 0; while (b[k]) l3[j++] = b[k++];
    intToStr(fragmentosTotal, nb); k = 0; while (nb[k]) l3[j++] = nb[k++];
    const char *c = " - RECORDE "; k = 0; while (c[k]) l3[j++] = c[k++];
    intToStr(pontosRecorde, nb); k = 0; while (nb[k]) l3[j++] = nb[k++];
    l3[j] = 0; }
  drawTextC(W / 2, 230, linhaDif(), 1, rgba(255, 220, 140, 255));
  drawTextC(W / 2, 248, l3, 1, rgba(220, 238, 248, 255));
  drawTextC(W / 2, 266, "OBRIGADO POR JOGAR - UM JOGO LUDURANOFICIAL", 1, rgba(160, 200, 220, 255));
  if ((int)(tempoGlobal * 1.6f) % 2 == 0)
    drawTextC(W / 2, 292, "ENTER PARA VOLTAR AO MAPA SEM CADEADOS", 1, rgba(160, 240, 225, 255));
}

// ---------------- Quadro principal ----------------
static bool acaoAntes = false;
static void framePlay(float dt, int in) {
  if ((gateOpen > 0 && gateOpen < 1) || (gateOpen2 > 0 && gateOpen2 < 1)) gearAng += dt * 3.2f * sentidoGlobal;
  gearFundo += dt * 0.5f * sentidoGlobal;
  updatePlats(dt);
  updatePlayer(dt, in);
  if (tela == 2) { updateBeasts(dt); updateBullets(dt); }
  updateParticles(dt);
  if (promptTempo > 0) { promptTempo -= dt; if (promptTempo <= 0) promptAtual = 0; }
  float alvo = clampf(plX + PLW / 2 - W / 2, 0, lvlW * TILE - W);
  camX = lerpf(camX, alvo, 1 - (1 - 0.12f));
  if (fabsf2(camX - alvo) < 0.4f) camX = alvo;
  if (nivelAtual == 0 && tela == 2 && pontosInicioNivel == 0 && plX < spawnX + 130) mostraPrompt(1);
  if (tela == 2 && LEVELS[nivelAtual].fase >= 13) mostraPrompt(38);
}

extern "C" {
u32 *fb_ptr() { return fb; }
int fb_w() { return W; }
int fb_h() { return H; }

void game_init(u32 seed, int recorde, int desbloqueado, int capFeito, int desbl2, int cap2, int desbl3, int cap3, int desbl4, int cap4, int desbl5, int cap5) {
  rngSeed(seed);
  tela = 0;
  tempoGlobal = 0;
  pontos = 0; fragmentosTotal = 0; coracoes = 3;
  pontosRecorde = recorde;
  nivelDesbloqueado = clampi(desbloqueado, 0, 8);
  capituloFeito = capFeito != 0;
  if (capituloFeito) nivelDesbloqueado = 8;
  // capitulo 2 so existe para quem ja guardou a primeira reliquia;
  // salvamento antigo (sem os campos novos) chega com desbl2 = 0
  desblCap2 = capituloFeito ? clampi(desbl2, 0, 8) : 0;
  cap2Feito = capituloFeito && cap2 != 0;
  if (cap2Feito) desblCap2 = 8;
  // capitulo 3 so abre com a Reliquia das Engrenagens; salvamento
  // dos capitulos 1 e 2 (sem os campos novos) chega com desbl3 = 0
  desblCap3 = cap2Feito ? clampi(desbl3, 0, 8) : 0;
  cap3Feito = cap2Feito && cap3 != 0;
  if (cap3Feito) desblCap3 = 8;
  // capitulo 4 so abre com a Reliquia do Fogo Eterno; salvamento
  // dos capitulos 1 a 3 (sem os campos novos) chega com desbl4 = 0
  desblCap4 = cap3Feito ? clampi(desbl4, 0, 8) : 0;
  cap4Feito = cap3Feito && cap4 != 0;
  if (cap4Feito) desblCap4 = 8;
  // capitulo 5 so abre com a Reliquia das Nuvens; salvamento dos
  // capitulos 1 a 4 (sem os campos novos) chega com desbl5 = 0
  desblCap5 = cap4Feito ? clampi(desbl5, 0, 8) : 0;
  cap5Feito = cap4Feito && cap5 != 0;
  if (cap5Feito) desblCap5 = 8;
  sentidoGlobal = 1; gearFundo = 0;
  selCap = 0; selNivel = nivelDesbloqueado;
  autoMode = false; touchMode = false;
  ptrDown = 0; ptrClicked = false; touchBits = 0;
  for (int i = 0; i < 48; i++) promptVisto[i] = false;
  promptAtual = 0; promptTempo = 0;
  gearAng = 0;
  carregaNivel(0);
  tela = 0;
}

void set_pointer(int down, int x, int y) {
  if (down && !ptrDown) ptrClicked = true;
  ptrDown = down; ptrX = x; ptrY = y;
}
void set_touch(int m) { touchMode = m != 0; }
void set_auto(int on) { autoMode = on != 0; }
void set_dif(int d) { dificuldade = d < 0 ? 0 : (d > 3 ? 3 : d); }
void debug_goto(int nivel) {
  if (nivel < 0 || nivel > 44) return;
  pontos = 0; fragmentosTotal = 0; coracoes = 3;
  carregaNivel(nivel);
  tela = 2;
}

int get_state(int i) {
  switch (i) {
    case 0: return pontos;
    case 1: return coracoes;
    case 2: return fragmentosTotal;
    case 3: return nivelAtual;
    case 4: return tela;
    case 5: return promptAtual;
    case 6: return (int)(gateOpen * 100);
    case 7: { int n = 0; for (int j = 0; j < nBeasts; j++) if (beasts[j].alive) n++; return n; }
    case 8: return pontosRecorde;
    case 9: return nivelDesbloqueado;
    case 10: return capituloFeito ? 1 : 0;
    case 11: return LEVELS[nivelAtual].fase;
    case 12: return swinging ? 1 : 0;
    case 13: return temChaveNaMao ? 1 : 0;
    case 14: return selCap;
    case 15: return selNivel;
    case 16: return fragPegos;
    case 17: return fragNivel;
    case 18: return (int)plX;
    case 19: return (int)plY;
    case 20: return plCipo ? 1 : 0;
    case 21: return plChao ? 1 : 0;
    case 22: return desblCap2;
    case 23: return cap2Feito ? 1 : 0;
    case 24: return capDoNivel(nivelAtual);
    case 25: return sentidoGlobal;
    case 26: { int n = 0; for (int j = 0; j < nLevers; j++) if (levers[j].puxada) n++; return n; }
    case 27: return (int)(gateOpen2 * 100);
    case 28: return platTipo;
    case 29: return (int)(chamaOpen * 100);
    case 30: return desblCap3;
    case 31: return cap3Feito ? 1 : 0;
    case 32: return pedraPhase();
    case 33: {
      for (int j = 0; j < 18; j++)
        for (int i = 0; i < lvlW; i++)
          if (grid[j][i] == 'y' || grid[j][i] == 'f') return firePhase(i);
      return -1;
    }
    case 34: return desblCap4;
    case 35: return cap4Feito ? 1 : 0;
    case 36: return ventoPhase();
    case 37: return ventoDirAtual;
    case 38: return noGelo ? 1 : 0;
    case 39: { int n = 0; for (int j = 0; j < nNeves; j++) if (neves[j].estado == 2) n++; return n; }
    case 40: return naCorrente ? 1 : 0;
    case 41: { int n = 0; for (int j = 0; j < nEstals; j++) if (estals[j].estado == 1 || estals[j].estado == 2) n++; return n; }
    case 42: { int n = 0; for (int j = 0; j < nBeasts; j++) if (beasts[j].alive && beasts[j].kind == 3) n++; return n; }
    case 43: return desblCap5;
    case 44: return cap5Feito ? 1 : 0;
    case 45: return nadando ? 1 : 0;
    case 46: return (int)(folego * 100 / folegoMax());
    case 47: return (int)(comportaOpen * 100);
    case 48: return camaraCheia ? 1 : 0;
    case 49: { int n = 0; for (int j = 0; j < nBeasts; j++) if (beasts[j].alive && beasts[j].kind >= 4) n++; return n; }
    case 50: return bolhasPegadas;
    case 51: return cap5Feito ? 1 : 0;
    case 52: return correnteSubDir;
    case 90: return dificuldade;
    case 91: return (int)(difHp() * 100 + 0.5f);
    case 92: return (int)(difVel() * 100 + 0.5f);
    case 93: return (int)(folegoMax() * 100 + 0.5f);
    case 94: { int m = 0; for (int j = 0; j < nBeasts; j++) if (beasts[j].alive && beasts[j].hpMax > m) m = beasts[j].hpMax; return m; }
    default: return 0;
  }
}

void game_frame(float dt, int keys) {
  if (dt > 0.05f) dt = 0.05f;
  tempoGlobal += dt;
  touchBits = touchBitsFromPointer();
  int in = keys | touchBits;
  bool clique = ptrClicked;
  ptrClicked = false;
  bool acao = (in & 16) != 0 || (in & 64) != 0;
  bool acaoEdge = (acao && !acaoAntes) || clique;
  acaoAntes = acao;

  switch (tela) {
    case 0: { // titulo: A/D (bits 1/2) troca a dificuldade na borda de subida;
      // toque/clique na faixa da linha da dificuldade troca pelo lado tocado
      static bool difAntL = false, difAntR = false;
      bool dl = (in & 1) != 0, dr = (in & 2) != 0;
      if (dl && !difAntL) dificuldade = dificuldade > 0 ? dificuldade - 1 : 0;
      if (dr && !difAntR) dificuldade = dificuldade < 3 ? dificuldade + 1 : 3;
      difAntL = dl; difAntR = dr;
      bool cliqueDif = false;
      if (clique && ptrY >= DIF_TITULO_Y - 4 && ptrY < DIF_TITULO_Y + 22) {
        dificuldade = clampi(dificuldade + (ptrX < W / 2 ? -1 : 1), 0, 3);
        cliqueDif = true;
      }
      if (acaoEdge && !cliqueDif) tela = 1;
      break;
    }
    case 1: { // mapa
      static bool navAntesL = false, navAntesR = false, navAntesU = false, navAntesD = false;
      bool l = (in & 1) != 0, r = (in & 2) != 0, u = (in & 4) != 0, dn = (in & 8) != 0;
      if (l && !navAntesL) { selCap = (selCap + 4) % 5; selNivel = 0; }
      if (r && !navAntesR) { selCap = (selCap + 1) % 5; selNivel = 0; }
      {
        int limNav = capAberto(selCap) ? desblDe(selCap) : -1;
        if (limNav >= 0) {
          if (u && !navAntesU) selNivel = clampi(selNivel - 1, 0, limNav);
          if (dn && !navAntesD) selNivel = clampi(selNivel + 1, 0, limNav);
        }
      }
      navAntesL = l; navAntesR = r; navAntesU = u; navAntesD = dn;
      // toque: toca num no para selecionar; toca de novo no capitulo
      // aberto selecionado para jogar o nivel escolhido (o toque que
      // seleciona nao inicia o jogo no mesmo toque)
      if (clique && touchMode) {
        bool selecionou = false;
        for (int i = 0; i < 5; i++) {
          int dx = ptrX - CAPX[i], dy = ptrY - CAPY[i];
          if (dx * dx + dy * dy < 26 * 26) {
            if (selCap == i && capAberto(i)) { acaoEdge = true; }
            else if (selCap != i) { selCap = i; selNivel = 0; selecionou = true; }
          }
        }
        {
          int limToque = capAberto(selCap) ? desblDe(selCap) : -1;
          if (limToque >= 0) {
            for (int i = 0; i < 9; i++) {
              int dx = W / 2 - 9 * 13 + i * 26 + 6, dy = 336;
              if (ptrX > dx - 9 && ptrX < dx + 9 && ptrY > dy - 9 && ptrY < dy + 21 && i <= limToque && selNivel != i) {
                selNivel = i; selecionou = true;
              }
            }
          }
        }
        if (selecionou) acaoEdge = false;
      }
      if (acaoEdge && capAberto(selCap)) {
        int limJoga = desblDe(selCap);
        if (selNivel <= limJoga) {
          pontos = 0; fragmentosTotal = 0; coracoes = 3;
          carregaNivel(selCap * 9 + selNivel);
          tela = 2;
        }
      }
      break;
    }
    case 2: { // jogando
      int pin = in;
      if (autoMode) {
        pin = 0;
        autoFace = 0;
        autoInput(pin);
      }
      if (in & 128) { tela = 1; break; } // M volta ao mapa
      framePlay(dt, pin);
      break;
    }
    case 3: // nivel completo
      if (acaoEdge) {
        coracoes = 3;
        carregaNivel(nivelAtual + 1);
        tela = 2;
      }
      break;
    case 4: // fim de jogo
      if (in & 128) { tela = 1; break; }
      if (acaoEdge) {
        pontos = pontosInicioNivel;
        coracoes = 3;
        carregaNivel(nivelAtual);
        tela = 2;
      }
      break;
    case 5: // capitulo completo
      if (acaoEdge) tela = 1;
      break;
    case 6: // saga completa (quinta reliquia guardada)
      if (acaoEdge) tela = 1;
      break;
  }

  // ---------------- desenho ----------------
  if (tela == 0) drawTitle();
  else if (tela == 1) drawMap();
  else if (tela == 2) drawWorld();
  else if (tela == 3) {
    char l2[48]; { const char *a = "FRAGMENTOS "; int j = 0; while (a[j]) { l2[j] = a[j]; j++; }
      char nb[12]; intToStr(fragPegos, nb); int k = 0; while (nb[k]) l2[j++] = nb[k++];
      l2[j++] = ' '; l2[j++] = 'D'; l2[j++] = 'E'; l2[j++] = ' ';
      intToStr(fragNivel, nb); k = 0; while (nb[k]) l2[j++] = nb[k++]; l2[j] = 0; }
    char l3[48]; { const char *a = "PONTOS "; int j = 0; while (a[j]) { l3[j] = a[j]; j++; }
      char nb[12]; intToStr(pontos, nb); int k = 0; while (nb[k]) l3[j++] = nb[k++]; l3[j] = 0; }
    drawPanel("NIVEL COMPLETO!", l2, l3, "ENTER PARA O PROXIMO NIVEL");
  }
  else if (tela == 4) drawPanel("FIM DA EXPEDICAO", "MARINA PRECISA DE UM NOVO PLANO...", "ENTER TENTA DE NOVO - M VOLTA AO MAPA", "ENTER PARA TENTAR DE NOVO");
  else if (tela == 6) drawSagaCompleta();
  else if (tela == 5) {
    if (capDoNivel(nivelAtual) == 3)
      drawPanel("CAPITULO 4 COMPLETO!", "MARINA GUARDOU A RELIQUIA DAS NUVENS", "A CIDADE SUBMERSA AGORA ESTA ABERTA NO MAPA", "ENTER PARA VOLTAR AO MAPA");
    else if (capDoNivel(nivelAtual) == 2)
      drawPanel("CAPITULO 3 COMPLETO!", "MARINA GUARDOU A RELIQUIA DO FOGO ETERNO", "O PICO DAS NUVENS AGORA ESTA ABERTO NO MAPA", "ENTER PARA VOLTAR AO MAPA");
    else if (capDoNivel(nivelAtual) == 1)
      drawPanel("CAPITULO 2 COMPLETO!", "MARINA GUARDOU A RELIQUIA DAS ENGRENAGENS", "A TUMBA DO FOGO ETERNO AGORA ESTA ABERTA NO MAPA", "ENTER PARA VOLTAR AO MAPA");
    else
      drawPanel("CAPITULO 1 COMPLETO!", "MARINA GUARDOU A RELIQUIA DO AMANHECER", "O TEMPLO DAS ENGRENAGENS AGORA ESTA ABERTO NO MAPA", "ENTER PARA VOLTAR AO MAPA");
  }
}
} // extern "C"
