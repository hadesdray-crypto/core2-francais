#pragma once
// Module « Écran LED » (3.1.47) : pilote un écran B.K.Light ACT1026 32x32 par Bluetooth basse énergie (NimBLE).
// Modes : horloge, météo, compagnon (petit corbeau), texte défilant, image reçue, éteint.
// Entrées : page « Écran LED » du Core2, liaison USB série (lignes « LED ... »), serveur web (/api/led/...).
// Le Bluetooth vit dans une tâche à part (cœur 0) : la boucle principale ne l'attend jamais.
// Première partie (dessin, police, PNG, base64) : du C++ pur, testable sur un ordinateur (LED_HOTE).
// Police 5x7 d'après font7.py du projet ha-bk-light-panel et protocole d'après Bk-Light-AppBypass (licence MIT).
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

namespace led {

// ---------------------------------------------------------------- dessin 32x32 (RVB 8 bits)
inline uint8_t fb[3072];
#define LED_RVB(r, g, b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
inline void px(int x, int y, uint32_t c) {
  if ((unsigned)x >= 32u || (unsigned)y >= 32u) return;
  uint8_t* p = fb + (y * 32 + x) * 3; p[0] = (uint8_t)(c >> 16); p[1] = (uint8_t)(c >> 8); p[2] = (uint8_t)c;
}
inline void effacer(uint32_t c = 0) { for (int i = 0; i < 1024; i++) { fb[i * 3] = (uint8_t)(c >> 16); fb[i * 3 + 1] = (uint8_t)(c >> 8); fb[i * 3 + 2] = (uint8_t)c; } }
inline void rect(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(x + i, y + j, c); }
inline void ellipse(float cx, float cy, float rx, float ry, uint32_t c) {
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float dx = (x - cx) / rx, dy = (y - cy) / ry; if (dx * dx + dy * dy <= 1.0f) px(x, y, c); }
}
inline void triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c) {
  int xa = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2), xb = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
  int ya = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2), yb = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
  int d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2); if (!d) return;
  for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) {
    int a = (y1 - y2) * (x - x2) + (x2 - x1) * (y - y2), b = (y2 - y0) * (x - x2) + (x0 - x2) * (y - y2), cc = d - a - b;
    if (d > 0 ? (a >= 0 && b >= 0 && cc >= 0) : (a <= 0 && b <= 0 && cc <= 0)) px(x, y, c);
  }
}
inline void ligne(int x0, int y0, int x1, int y1, uint32_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) { px(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
// petit motif : lignes de texte, '#' allumé
inline void motif(int x, int y, const char* const* l, int n, uint32_t c) { for (int j = 0; j < n; j++) for (int i = 0; l[j][i]; i++) if (l[j][i] == '#') px(x + i, y + j, c); }

// ---------------------------------------------------------------- police 5x7 (7 lignes, largeur variable)
struct Gl { char c; const char* r; };
inline const Gl GLY[] = {
  {' ', "..|..|..|..|..|..|.."},
  {'0', ".##.|#..#|#..#|#..#|#..#|#..#|.##."},
  {'1', ".#.|##.|.#.|.#.|.#.|.#.|###"},
  {'2', ".##.|#..#|...#|..#.|.#..|#...|####"},
  {'3', ".##.|#..#|...#|..#.|...#|#..#|.##."},
  {'4', "..#.|.##.|#.#.|#.#.|####|..#.|..#."},
  {'5', "####|#...|###.|...#|...#|#..#|.##."},
  {'6', ".##.|#...|#...|###.|#..#|#..#|.##."},
  {'7', "####|...#|..#.|..#.|.#..|.#..|.#.."},
  {'8', ".##.|#..#|#..#|.##.|#..#|#..#|.##."},
  {'9', ".##.|#..#|#..#|.###|...#|...#|.##."},
  {'A', ".##.|#..#|#..#|####|#..#|#..#|#..#"},
  {'B', "###.|#..#|#..#|###.|#..#|#..#|###."},
  {'C', ".##.|#..#|#...|#...|#...|#..#|.##."},
  {'D', "###.|#..#|#..#|#..#|#..#|#..#|###."},
  {'E', "####|#...|#...|###.|#...|#...|####"},
  {'F', "####|#...|#...|###.|#...|#...|#..."},
  {'G', ".##.|#..#|#...|#.##|#..#|#..#|.###"},
  {'H', "#..#|#..#|#..#|####|#..#|#..#|#..#"},
  {'I', "###|.#.|.#.|.#.|.#.|.#.|###"},
  {'J', "..##|...#|...#|...#|...#|#..#|.##."},
  {'K', "#..#|#..#|#.#.|##..|#.#.|#..#|#..#"},
  {'L', "#...|#...|#...|#...|#...|#...|####"},
  {'M', "#...#|##.##|#.#.#|#.#.#|#...#|#...#|#...#"},
  {'N', "#...#|##..#|#.#.#|#..##|#...#|#...#|#...#"},
  {'O', ".###.|#...#|#...#|#...#|#...#|#...#|.###."},
  {'P', "###.|#..#|#..#|###.|#...|#...|#..."},
  {'Q', ".###.|#...#|#...#|#...#|#.#.#|#..#.|.##.#"},
  {'R', "###.|#..#|#..#|###.|#.#.|#..#|#..#"},
  {'S', ".##.|#..#|#...|.##.|...#|#..#|.##."},
  {'T', "#####|..#..|..#..|..#..|..#..|..#..|..#.."},
  {'U', "#..#|#..#|#..#|#..#|#..#|#..#|.##."},
  {'V', "#...#|#...#|#...#|#...#|.#.#.|.#.#.|..#.."},
  {'W', "#...#|#...#|#...#|#.#.#|#.#.#|##.##|#...#"},
  {'X', "#...#|#...#|.#.#.|..#..|.#.#.|#...#|#...#"},
  {'Y', "#...#|#...#|.#.#.|..#..|..#..|..#..|..#.."},
  {'Z', "####|...#|..#.|..#.|.#..|#...|####"},
  {'\x01', ".#.|#.#|.#.|...|...|...|..."},
  {'%', "##...|##..#|...#.|..#..|.#...|#..##|...##"},
  {'.', ".|.|.|.|.|.|#"},
  {',', ".|.|.|.|.|#|#"},
  {':', ".|.|#|.|.|#|."},
  {'-', "...|...|...|###|...|...|..."},
  {'+', "...|.#.|.#.|###|.#.|.#.|..."},
  {'=', "...|...|###|...|###|...|..."},
  {'/', "...#|...#|..#.|..#.|.#..|#...|#..."},
  {'\'', "#|#|.|.|.|.|."},
  {'!', "#|#|#|#|#|.|#"},
  {'?', ".##.|#..#|...#|..#.|.#..|....|.#.."},
  {'(', ".#|#.|#.|#.|#.|#.|.#"},
  {')', "#.|.#|.#|.#|.#|.#|#."},
};
inline const Gl* glyphe(uint8_t c) {
  for (size_t i = 0; i < sizeof(GLY) / sizeof(GLY[0]); i++) if ((uint8_t)GLY[i].c == c) return &GLY[i];
  return nullptr;
}
inline int largGl(const Gl* g) { int w = 0; while (g->r[w] && g->r[w] != '|') w++; return w; }
// lit un caractère UTF-8 et le ramène à la police (majuscule, accents retirés) ; 0 = fin du texte
inline uint8_t lireCar(const char*& s) {
  uint8_t c = (uint8_t)*s; if (!c) return 0; s++;
  if (c < 0x80) { if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32); if (c == 1) return 1; if (c < 32) return ' '; return glyphe(c) ? c : '?'; }
  uint32_t cp = 0;
  if ((c & 0xE0) == 0xC0 && ((uint8_t)s[0] & 0xC0) == 0x80) { cp = ((uint32_t)(c & 0x1F) << 6) | ((uint8_t)s[0] & 0x3F); s += 1; }
  else if ((c & 0xF0) == 0xE0 && ((uint8_t)s[0] & 0xC0) == 0x80 && ((uint8_t)s[1] & 0xC0) == 0x80) { cp = ((uint32_t)(c & 0x0F) << 12) | (((uint32_t)(uint8_t)s[0] & 0x3F) << 6) | ((uint8_t)s[1] & 0x3F); s += 2; }
  else { while (((uint8_t)*s & 0xC0) == 0x80) s++; return '?'; }
  if (cp == 0xB0) return 1;
  if (cp == 0x2019 || cp == 0x2018) return '\'';
  if (cp == 0x152 || cp == 0x153) return 'O';
  if (cp >= 0xC0 && cp <= 0xFF) {
    static const char T[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY";
    char r = T[cp - 0xC0]; return glyphe((uint8_t)r) ? (uint8_t)r : '?';
  }
  return '?';
}
inline int largTexte(const char* t, int ech) {
  int w = 0; const char* s = t; uint8_t c;
  while ((c = lireCar(s)) != 0) { const Gl* g = glyphe(c); if (!g) g = glyphe('?'); w += (largGl(g) + 1) * ech; }
  return w > 0 ? w - ech : 0;
}
inline int texte(int x, int y, const char* t, int ech, uint32_t col) {
  const char* s = t; uint8_t c;
  while ((c = lireCar(s)) != 0) {
    const Gl* g = glyphe(c); if (!g) g = glyphe('?');
    const char* r = g->r; int w = largGl(g);
    for (int j = 0; j < 7; j++) { for (int i = 0; i < w; i++) if (r[i] == '#') rect(x + i * ech, y + j * ech, ech, ech, col); r += w + 1; }
    x += (w + 1) * ech;
  }
  return x;
}
inline void texteCentre(int y, const char* t, int ech, uint32_t col) { int w = largTexte(t, ech); texte((32 - w) / 2, y, t, ech, col); }

// ---------------------------------------------------------------- images : horloge, météo, texte
inline void rendreHorloge(int h, int m, bool valide) {
  effacer(0);
  char a[8], b[8];
  if (valide) { snprintf(a, sizeof(a), "%02d", h % 100); snprintf(b, sizeof(b), "%02d", m % 100); } else { strcpy(a, "--"); strcpy(b, "--"); }
  texteCentre(2, a, 2, LED_RVB(0, 220, 255));
  texteCentre(18, b, 2, LED_RVB(255, 200, 60));
}
inline void nuage(int ox, int oy, uint32_t c) {      // nuage de 16 de large, 11 de haut
  ellipse(ox + 5.0f, oy + 6.5f, 3.6f, 3.6f, c); ellipse(ox + 9.0f, oy + 4.5f, 4.6f, 4.6f, c); ellipse(ox + 12.0f, oy + 7.0f, 3.2f, 3.2f, c);
  rect(ox + 3, oy + 7, 11, 4, c);
}
inline void soleil(float cx, float cy, float r, uint32_t c) {
  ellipse(cx, cy, r, r, c);
  for (int k = 0; k < 8; k++) { float a = k * 0.7853982f; int x1 = (int)lroundf(cx + cosf(a) * (r + 1.5f)), y1 = (int)lroundf(cy + sinf(a) * (r + 1.5f)); int x2 = (int)lroundf(cx + cosf(a) * (r + 3.0f)), y2 = (int)lroundf(cy + sinf(a) * (r + 3.0f)); ligne(x1, y1, x2, y2, c); }
}
// code météo (WMO, comme Open-Meteo) : 0 clair, 1-2 peu nuageux, 3 couvert, 45-48 brouillard, 51-67 et 80-82 pluie, 71-77 et 85-86 neige, 95+ orage
inline int famMeteo(int code) {
  if (code < 0) return -1;
  if (code == 0) return 0;
  if (code <= 2) return 1;
  if (code == 3) return 2;
  if (code == 45 || code == 48) return 3;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 5;
  if (code >= 95) return 6;
  if (code >= 51) return 4;
  return 2;
}
inline void rendreMeteo(bool valide, float temp, int code) {
  effacer(0);
  const int f = valide ? famMeteo(code) : -1; const int ox = 8, oy = 0;
  const uint32_t gris = LED_RVB(190, 200, 220), sombre = LED_RVB(120, 130, 160), bleu = LED_RVB(80, 160, 255), jaune = LED_RVB(255, 200, 0);
  if (f == 0) soleil(ox + 8.0f, oy + 8.0f, 3.6f, jaune);
  else if (f == 1) { soleil(ox + 5.0f, oy + 5.0f, 2.6f, jaune); nuage(ox + 1, oy + 4, gris); }
  else if (f == 2) nuage(ox, oy + 2, gris);
  else if (f == 3) { for (int k = 0; k < 4; k++) rect(ox + 1 + (k & 1) * 2, oy + 2 + k * 4, 12 + (k & 1), 2, gris); }
  else if (f == 4) { nuage(ox, oy, gris); for (int k = 0; k < 4; k++) { px(ox + 3 + k * 3, oy + 12 + (k & 1), bleu); px(ox + 2 + k * 3, oy + 13 + (k & 1), bleu); } }
  else if (f == 5) { nuage(ox, oy, gris); for (int k = 0; k < 4; k++) { px(ox + 3 + k * 3, oy + 12 + (k & 1) * 2, 0xFFFFFF); px(ox + 4 + k * 3, oy + 13 + (k & 1) * 2, LED_RVB(200, 220, 255)); } }
  else if (f == 6) { nuage(ox, oy, sombre); ligne(ox + 9, oy + 10, ox + 6, oy + 13, jaune); ligne(ox + 6, oy + 13, ox + 9, oy + 13, jaune); ligne(ox + 9, oy + 13, ox + 7, oy + 15, jaune); }
  else { texteCentre(6, "?", 2, gris); }
  char b[16];
  if (valide) {
    int t = (int)lroundf(temp); snprintf(b, sizeof(b), "%d", t);
    uint32_t c = t <= 4 ? LED_RVB(120, 190, 255) : (t >= 28 ? LED_RVB(255, 140, 60) : LED_RVB(255, 255, 255));
    int w = largTexte(b, 2) + 5;      // le petit degré (3 de large) se colle à droite
    int x = (32 - w) / 2; x = texte(x, 17, b, 2, c); texte(x, 17, "\x01", 1, c);
  } else texteCentre(17, "--", 2, LED_RVB(160, 160, 190));
}
inline void rendreDefil(const char* t, uint32_t col, int decal) {
  effacer(0);
  int w = largTexte(t, 2);
  if (w <= 32) texte((32 - w) / 2, 9, t, 2, col); else texte(32 - decal, 9, t, 2, col);
}
inline void rendreMot(const char* t, uint32_t col) { effacer(0); texteCentre(12, t, 1, col); }

// ---------------------------------------------------------------- compagnon : petit corbeau
// humeurs : mêmes numéros que l'énumération Attitude du programme ; réactions : EVL_*
enum { HU_NORMALE = 0, HU_CONTENT, HU_TRISTE, HU_PEUR, HU_SOMMEIL, HU_SURPRIS, HU_FROID, HU_CHAUD, HU_AFFAME, HU_ECOUTE, HU_ETOURDI, HU_PLUIE, HU_ENERVE };
enum { EVL_AUCUN = 0, EVL_NOURRI, EVL_CARESSE, EVL_SECOUSSE, EVL_BRUIT };
inline void rendreCorbeau(int hum, uint32_t ms, int ev) {
  effacer(0);
  const int seq = (int)((ms / 500u) & 1u);
  const bool clin = ((ms / 500u) % 9u) == 8u;
  uint32_t cc = LED_RVB(70, 78, 130), cl = LED_RVB(104, 114, 172), bec = LED_RVB(176, 170, 150);
  if (hum == HU_FROID) { cc = LED_RVB(58, 96, 160); cl = LED_RVB(92, 140, 205); }
  else if (hum == HU_CHAUD) { cc = LED_RVB(138, 72, 84); cl = LED_RVB(180, 104, 108); }
  else if (hum == HU_ENERVE) { cc = LED_RVB(120, 54, 96); cl = LED_RVB(160, 84, 128); }
  int oeil = 0;      // 0 ouvert, 1 fermé, 2 content, 3 triste, 4 grand, 5 en colère
  bool bOuv = false;
  switch (hum) {
    case HU_CONTENT: oeil = 2; break;
    case HU_TRISTE: oeil = 3; break;
    case HU_PEUR: case HU_SURPRIS: oeil = 4; break;
    case HU_SOMMEIL: oeil = 1; break;
    case HU_ENERVE: oeil = 5; bOuv = (seq == 1); break;
    case HU_AFFAME: bOuv = true; break;
    case HU_ETOURDI: oeil = 4; break;
    default: break;
  }
  if (ev == EVL_NOURRI) { oeil = 2; bOuv = (seq == 0); }
  else if (ev == EVL_CARESSE) oeil = 2;
  else if (ev == EVL_SECOUSSE || ev == EVL_BRUIT) oeil = 4;
  if (clin && oeil == 0) oeil = 1;
  const int dy = (hum == HU_SOMMEIL || hum == HU_TRISTE) ? 2 : seq;      // la tête se baisse quand il dort ou qu'il est triste ; sinon il respire
  const int tremble = (hum == HU_FROID && seq) ? 1 : 0;
  // branche
  rect(0, 27, 32, 2, LED_RVB(128, 84, 40)); rect(22, 29, 4, 1, LED_RVB(100, 66, 32)); px(6, 26, LED_RVB(60, 150, 60)); px(7, 25, LED_RVB(60, 150, 60));
  // queue, corps, aile
  triangle(1, 25, 9, 16, 13, 23, cc); triangle(3, 25, 9, 19, 12, 24, cl);
  ellipse(14.0f + tremble, 19.0f, 9.5f, 6.0f, cc); ellipse(13.0f + tremble, 19.5f, 6.5f, 3.5f, cl);
  ligne(8 + tremble, 21, 3, 24, cl);
  // cou et tête
  ellipse(20.5f + tremble, 15.0f + dy * 0.5f, 4.0f, 4.5f, cc);
  ellipse(22.0f + tremble, 11.0f + dy, 5.0f, 4.6f, cc);
  // bec
  const int bx = 26 + tremble, by = 11 + dy;
  if (bOuv) { triangle(bx, by - 2, bx + 5, by - 1, bx, by, bec); triangle(bx, by + 1, bx + 4, by + 3, bx, by + 3, bec); }
  else triangle(bx, by - 1, bx + 5, by + 1, bx, by + 3, bec);
  // pattes
  ligne(13 + tremble, 24, 13, 27, LED_RVB(190, 160, 90)); ligne(17 + tremble, 24, 17, 27, LED_RVB(190, 160, 90));
  // œil
  const int ex = 23 + tremble, ey = 9 + dy; const uint32_t blanc = LED_RVB(245, 245, 245);
  switch (oeil) {
    case 0: rect(ex, ey, 2, 2, blanc); px(ex + 1, ey + 1, 0); break;
    case 1: px(ex, ey + 1, LED_RVB(190, 200, 240)); px(ex + 1, ey + 1, LED_RVB(190, 200, 240)); px(ex + 2, ey + 1, LED_RVB(190, 200, 240)); break;
    case 2: px(ex, ey + 2, blanc); px(ex + 1, ey + 1, blanc); px(ex + 2, ey + 2, blanc); break;
    case 3: rect(ex, ey, 2, 2, blanc); px(ex + 1, ey + 1, 0); px(ex + 2, ey + 3, LED_RVB(90, 170, 255)); px(ex + 2, ey + 4, LED_RVB(90, 170, 255)); px(ex - 1, ey - 1, cl); px(ex, ey - 1, cl); break;
    case 4: rect(ex - 1, ey - 1, 4, 4, blanc); px(ex + 1, ey + 1, 0); break;
    default: rect(ex, ey, 2, 2, LED_RVB(255, 70, 70)); px(ex - 1, ey - 1, LED_RVB(255, 90, 60)); px(ex, ey - 1, LED_RVB(255, 90, 60)); px(ex + 1, ey, LED_RVB(255, 90, 60)); break;
  }
  // décors selon l'humeur ou la réaction
  static const char* const coeur[4] = {".#.#.", "#####", ".###.", "..#.."};
  static const char* const zz[3] = {"###", ".#.", "###"};
  const uint32_t rose = LED_RVB(255, 90, 150);
  if (ev == EVL_CARESSE || ev == EVL_NOURRI || (hum == HU_CONTENT && ev == EVL_AUCUN)) {
    motif(25 + seq, 2 + seq, coeur, 4, rose);
    if (ev != EVL_AUCUN) motif(16 - seq, 1 + (1 - seq) * 2, coeur, 4, rose);
  }
  if (ev == EVL_NOURRI) { rect(26, 25, 3, 2, LED_RVB(230, 190, 60)); px(27, 24, LED_RVB(230, 190, 60)); px(25, 26, LED_RVB(230, 190, 60)); }
  if (hum == HU_SOMMEIL && ev == EVL_AUCUN) { motif(26, 3 + seq, zz, 3, LED_RVB(150, 180, 255)); motif(29, 0 + seq, zz, 3, LED_RVB(110, 140, 230)); }
  if (hum == HU_SURPRIS || ev == EVL_SECOUSSE || ev == EVL_BRUIT || hum == HU_PEUR) { rect(28, 1, 2, 5, LED_RVB(255, 220, 60)); rect(28, 7, 2, 2, LED_RVB(255, 220, 60)); }
  if (hum == HU_PLUIE) for (int i = 0; i < 6; i++) { int x = (i * 6 + 2 + seq * 3) % 32, y = (i * 5 + seq * 4) % 24; px(x, y, LED_RVB(80, 160, 255)); px(x - 1, y + 1, LED_RVB(80, 160, 255)); }
  if (hum == HU_FROID) for (int i = 0; i < 5; i++) { int x = (i * 7 + 3 + seq * 2) % 32, y = (i * 6 + seq * 3) % 22; px(x, y, 0xFFFFFF); }
  if (hum == HU_CHAUD) { px(28, 7 + seq, LED_RVB(90, 180, 255)); px(28, 8 + seq, LED_RVB(90, 180, 255)); px(27, 9 + seq, LED_RVB(90, 180, 255)); px(29, 9 + seq, LED_RVB(90, 180, 255)); }
  if (hum == HU_ETOURDI) for (int i = 0; i < 3; i++) { int x = 16 + i * 5 + seq, y = 2 + (i & 1) * 2; px(x, y, LED_RVB(255, 230, 60)); px(x + 1, y, LED_RVB(255, 230, 60)); px(x, y + 1, LED_RVB(255, 230, 60)); px(x - 1, y, LED_RVB(255, 230, 60)); px(x, y - 1, LED_RVB(255, 230, 60)); }
  if (hum == HU_AFFAME && ev == EVL_AUCUN) { px(27, 5, LED_RVB(255, 200, 80)); px(28, 4, LED_RVB(255, 200, 80)); px(29, 4, LED_RVB(255, 200, 80)); px(29, 6, LED_RVB(255, 200, 80)); px(28, 7, LED_RVB(255, 200, 80)); px(28, 9, LED_RVB(255, 200, 80)); }
}

// ---------------------------------------------------------------- PNG minimal (RVB 8 bits, zlib en blocs « stockés »)
inline uint32_t crcTab[256]; inline bool crcPret = false;
inline void crcInit() { if (crcPret) return; for (uint32_t n = 0; n < 256; n++) { uint32_t c = n; for (int k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1); crcTab[n] = c; } crcPret = true; }
inline uint32_t crc32(const uint8_t* d, size_t n, uint32_t crc = 0) { crcInit(); crc = ~crc; while (n--) crc = crcTab[(crc ^ *d++) & 255] ^ (crc >> 8); return ~crc; }
inline uint32_t adler32(const uint8_t* d, size_t n) { uint32_t a = 1, b = 0; while (n) { size_t k = n < 5552 ? n : 5552; n -= k; while (k--) { a += *d++; b += a; } a %= 65521u; b %= 65521u; } return (b << 16) | a; }
inline void ecrire32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
inline size_t blocPng(uint8_t* o, const char* type, const uint8_t* d, uint32_t n) {
  ecrire32(o, n); memcpy(o + 4, type, 4); if (n) memcpy(o + 8, d, n);
  ecrire32(o + 8 + n, crc32(o + 4, 4 + n)); return 12 + (size_t)n;
}
#define LED_PNG_TAILLE 3172      // 8 + (12+13) + (12+3115) + 12
// rvb : 3072 octets (32x32) ; sortie : au moins 3200 octets ; rend la taille du PNG
inline size_t pngDepuis(const uint8_t* rvb, uint8_t* out) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  memcpy(out, sig, 8); size_t o = 8;
  uint8_t ih[13]; ecrire32(ih, 32); ecrire32(ih + 4, 32); ih[8] = 8; ih[9] = 2; ih[10] = 0; ih[11] = 0; ih[12] = 0;
  o += blocPng(out + o, "IHDR", ih, 13);
  // données : 32 lignes de (filtre 0 + 96 octets) = 3104 octets, dans un seul bloc non compressé
  const uint32_t brut = 32u * 97u, nz = 2 + 5 + brut + 4;
  ecrire32(out + o, nz); memcpy(out + o + 4, "IDAT", 4);
  uint8_t* z = out + o + 8; size_t q = 0;
  z[q++] = 0x78; z[q++] = 0x01;
  z[q++] = 0x01; z[q++] = (uint8_t)(brut & 255); z[q++] = (uint8_t)(brut >> 8); z[q++] = (uint8_t)(~brut & 255); z[q++] = (uint8_t)((~brut >> 8) & 255);
  uint8_t* d = z + q;
  for (int y = 0; y < 32; y++) { d[y * 97] = 0; memcpy(d + y * 97 + 1, rvb + y * 96, 96); }
  q += brut; ecrire32(z + q, adler32(d, brut)); q += 4;
  ecrire32(out + o + 8 + nz, crc32(out + o + 4, 4 + nz)); o += 12 + nz;
  o += blocPng(out + o, "IEND", nullptr, 0);
  return o;
}
// trame de l'écran : longueur+15 | 02 | 00 00 | longueur | CRC-32 | 00 | 65 | PNG
inline size_t trameDepuis(const uint8_t* png, size_t n, uint8_t* out) {
  uint32_t t = (uint32_t)n + 15u, c = crc32(png, n);
  out[0] = (uint8_t)t; out[1] = (uint8_t)(t >> 8); out[2] = 0x02; out[3] = 0; out[4] = 0;
  out[5] = (uint8_t)n; out[6] = (uint8_t)(n >> 8); out[7] = (uint8_t)(n >> 16); out[8] = (uint8_t)(n >> 24);
  out[9] = (uint8_t)c; out[10] = (uint8_t)(c >> 8); out[11] = (uint8_t)(c >> 16); out[12] = (uint8_t)(c >> 24);
  out[13] = 0x00; out[14] = 0x65; memcpy(out + 15, png, n); return n + 15;
}

// ---------------------------------------------------------------- base64 (RFC 4648), espaces ignorés ; rend la taille ou -1
inline int b64Decode(const char* s, size_t n, uint8_t* out, size_t max) {
  uint32_t acc = 0; int bits = 0; size_t o = 0, rempl = 0;
  for (size_t i = 0; i < n; i++) {
    char c = s[i]; int v;
    if (c >= 'A' && c <= 'Z') v = c - 'A'; else if (c >= 'a' && c <= 'z') v = c - 'a' + 26; else if (c >= '0' && c <= '9') v = c - '0' + 52;
    else if (c == '+' || c == '-') v = 62; else if (c == '/' || c == '_') v = 63;
    else if (c == '=') { rempl++; continue; } else if (c == ' ' || c == '\r' || c == '\n' || c == '\t') continue; else return -1;
    if (rempl) return -1;
    acc = (acc << 6) | (uint32_t)v; bits += 6;
    if (bits >= 8) { bits -= 8; if (o >= max) return -1; out[o++] = (uint8_t)(acc >> bits); acc &= (1u << bits) - 1u; }
  }
  return (int)o;
}

}  // namespace led

// =====================================================================================================
// Deuxième partie : Bluetooth (tâche à part), modes, commandes, page du Core2. Uniquement sur le Core2.
// =====================================================================================================
#ifndef LED_HOTE
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/event_groups.h>
#include <esp_heap_caps.h>

void autoriserCors();      // défini plus loin dans le programme principal

namespace led {

enum { LE_ARRET = 0, LE_CHERCHE, LE_CONNEXION, LE_CONNECTE, LE_INTROUVABLE };
enum { MO_HORLOGE = 0, MO_METEO, MO_COMPAGNON, MO_TEXTE, MO_IMAGE, MO_ETEINT, MO_NB };
inline const char* const NOMS_MODES[MO_NB] = {"horloge", "meteo", "compagnon", "texte", "image", "eteint"};
inline const char* const LIB_MODES[MO_NB] = {"Horloge", "Météo", "Compagnon", "Texte", "Image", "Éteint"};
#define LED_UUID_ECRIT "0000fa02-0000-1000-8000-00805f9b34fb"
#define LED_UUID_NOTIF "0000fa03-0000-1000-8000-00805f9b34fb"
#define LED_TAMPON 16400      // PNG reçu : 16 Ko au plus ; trame = PNG + 15 octets

// ---- état partagé entre la boucle principale et la tâche Bluetooth (valeurs simples, volatiles)
inline volatile int etat = LE_ARRET;
inline volatile bool voulu = false;            // le Bluetooth est demandé (gardé en mémoire permanente)
inline volatile bool chercherVite = false;     // « Chercher l'écran » : on oublie les pauses et on refait une recherche par le nom
inline volatile bool renvoyer = true;          // la tâche demande que l'image courante soit renvoyée (connexion, échec)
inline volatile bool adresseNouvelle = false;  // la tâche a trouvé un écran : la boucle garde son adresse
inline volatile uint32_t nbImages = 0, nbErreurs = 0;
inline volatile int lumVoulue = 80;            // 0..100
inline volatile bool lumAEnvoyer = false;
inline char nomEcran[24] = "", adrEcran[20] = "", erreurTxt[40] = "";
inline volatile uint8_t typeAdr = 0;
inline uint8_t mode = MO_HORLOGE;
inline char texteDefil[130] = "BONJOUR"; inline uint32_t couleurTexte = LED_RVB(0, 255, 120);

// ---- tampons (alloués seulement au premier besoin, de préférence en PSRAM)
inline uint8_t* tampon(size_t n) {
  uint8_t* p = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : (uint8_t*)malloc(n);
}
inline uint8_t *slot = nullptr, *envoi = nullptr, *travail = nullptr;      // slot : image déposée par la boucle ; envoi : copie de travail de la tâche
inline size_t slotN = 0; inline volatile bool slotNouveau = false;
inline SemaphoreHandle_t mtx = nullptr; inline QueueHandle_t file = nullptr; inline EventGroupHandle_t evt = nullptr;
inline TaskHandle_t tache = nullptr;
enum { C_CHERCHER = 1 };
struct Cmd { uint8_t t; int16_t v; };

// ---------------------------------------------------------------- Bluetooth : tout se passe dans la tâche
enum { EV_HS1 = 1, EV_HS2 = 2, EV_IMG = 4, EV_LUM = 8 };
inline NimBLEClient* cli = nullptr;
inline NimBLERemoteCharacteristic *chW = nullptr, *chN = nullptr;
inline bool avecReponse = false;      // repli : morceaux écrits avec réponse, si l'écran rate des images
inline uint16_t taille = 20;          // taille d'un morceau

inline void surNotif(NimBLERemoteCharacteristic*, uint8_t* d, size_t n, bool) {
  if (!evt || n < 4) return;
  if ((d[0] == 0x0C || d[0] == 0x0B) && d[1] == 0 && d[2] == 0x01 && d[3] == 0x80) xEventGroupSetBits(evt, EV_HS1);
  else if (d[0] == 0x08 && d[1] == 0 && d[2] == 0x05 && d[3] == 0x80) xEventGroupSetBits(evt, EV_HS2);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && (d[2] == 0x02 || d[2] == 0x03) && d[3] == 0 && d[4] == 0x03) xEventGroupSetBits(evt, EV_IMG);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x04 && d[3] == 0x80 && d[4] == 0x01) xEventGroupSetBits(evt, EV_LUM);
}
inline bool ecrireBle(const uint8_t* d, size_t n, bool rep) { return chW && cli && cli->isConnected() && chW->writeValue(d, n, rep); }
inline bool attendre(EventBits_t b, uint32_t ms) { return (xEventGroupWaitBits(evt, b, pdTRUE, pdFALSE, pdMS_TO_TICKS(ms)) & b) != 0; }
inline bool poigneeDeMain() {
  static const uint8_t a[8] = {0x08, 0x00, 0x01, 0x80, 0x0E, 0x06, 0x32, 0x00};
  static const uint8_t b[4] = {0x04, 0x00, 0x05, 0x80};
  xEventGroupClearBits(evt, EV_HS1 | EV_HS2);
  if (!ecrireBle(a, 8, false)) return false;
  if (!attendre(EV_HS1, 5000)) return false;
  vTaskDelay(pdMS_TO_TICKS(200));
  if (!ecrireBle(b, 4, false)) return false;
  attendre(EV_HS2, 5000);      // facultatif : certains écrans ne répondent pas
  vTaskDelay(pdMS_TO_TICKS(200));
  return true;
}
inline bool envoyerTrame(const uint8_t* t, size_t n) {
  xEventGroupClearBits(evt, EV_IMG);
  for (size_t o = 0; o < n; o += taille) {
    size_t k = n - o < taille ? n - o : taille;
    if (!ecrireBle(t + o, k, avecReponse)) return false;
    if (o + k < n) vTaskDelay(pdMS_TO_TICKS(20));
  }
  return attendre(EV_IMG, 5000);
}
inline void envoyerLum() {
  int v = lumVoulue; if (v < 0) v = 0; if (v > 100) v = 100;
  uint8_t c[5] = {0x05, 0x00, 0x04, 0x80, (uint8_t)v};
  lumAEnvoyer = false;
  xEventGroupClearBits(evt, EV_LUM);
  if (ecrireBle(c, 5, avecReponse)) { attendre(EV_LUM, 3000); vTaskDelay(pdMS_TO_TICKS(200)); }
}
inline bool nomEcranOk(const std::string& n) { return n.size() > 8 && n.compare(0, 8, "LED_BLE_") == 0; }

inline void traiterCmds(bool bloquer) {
  Cmd c;
  if (xQueueReceive(file, &c, bloquer ? pdMS_TO_TICKS(100) : 0) == pdTRUE) {
    if (c.t == C_CHERCHER) chercherVite = true;
    while (xQueueReceive(file, &c, 0) == pdTRUE) if (c.t == C_CHERCHER) chercherVite = true;
  }
}
// pause découpée en tranches : une demande de recherche l'interrompt
inline void pause(uint32_t ms) { uint32_t fin = millis() + ms; while ((int32_t)(fin - millis()) > 0 && !chercherVite) traiterCmds(true); }

inline bool initBle() {
  static bool ok = false; if (ok) return true;
  if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 40000) { strcpy(erreurTxt, "Mémoire insuffisante"); return false; }
  if (!NimBLEDevice::init("")) { strcpy(erreurTxt, "Bluetooth impossible"); return false; }
  NimBLEDevice::setMTU(512);
  ok = true; erreurTxt[0] = 0; return true;
}

inline bool seConnecter(int& echecsDirects) {
  etat = LE_CHERCHE;
  NimBLEAddress adr; bool trouve = false; std::string nom;
  if (adrEcran[0] && !chercherVite && echecsDirects < 2) {
    adr = NimBLEAddress(std::string(adrEcran), typeAdr); trouve = true; nom = nomEcran;
  } else {
    chercherVite = false;
    NimBLEScan* sc = NimBLEDevice::getScan();
    sc->setActiveScan(true); sc->setInterval(100); sc->setWindow(90);
    NimBLEScanResults r = sc->getResults(7000, false);
    int meilleur = -1000;
    for (int i = 0; i < r.getCount(); i++) {
      const NimBLEAdvertisedDevice* d = r.getDevice(i); if (!d) continue;
      std::string n = d->getName(); if (!nomEcranOk(n)) continue;
      int rssi = d->getRSSI(); if (!trouve || rssi > meilleur) { meilleur = rssi; adr = d->getAddress(); nom = n; trouve = true; }
    }
    sc->clearResults();
    if (!trouve) { strcpy(erreurTxt, "Écran introuvable"); etat = LE_INTROUVABLE; return false; }
    echecsDirects = 0;
  }
  etat = LE_CONNEXION;
  if (!cli) { cli = NimBLEDevice::createClient(); if (!cli) { strcpy(erreurTxt, "Mémoire insuffisante"); etat = LE_INTROUVABLE; return false; } cli->setConnectTimeout(8000); }
  if (cli->isConnected()) cli->disconnect();
  if (!cli->connect(adr)) { echecsDirects++; strcpy(erreurTxt, "Connexion refusée"); etat = LE_INTROUVABLE; return false; }
  chW = chN = nullptr;
  NimBLEUUID uW(LED_UUID_ECRIT), uN(LED_UUID_NOTIF);
  const std::vector<NimBLERemoteService*>& sv = cli->getServices(true);
  for (NimBLERemoteService* s : sv) { if (!chW) chW = s->getCharacteristic(uW); if (!chN) chN = s->getCharacteristic(uN); }
  if (!chW || !chN || !chN->subscribe(true, surNotif, true)) { strcpy(erreurTxt, "Ce n'est pas le bon écran"); cli->disconnect(); chW = chN = nullptr; etat = LE_INTROUVABLE; echecsDirects++; return false; }
  uint16_t mtu = cli->getMTU(); taille = mtu > 23 ? (uint16_t)(mtu - 3) : 20; if (taille > 509) taille = 509;
  if (!poigneeDeMain()) { strcpy(erreurTxt, "Pas de réponse de l'écran"); cli->disconnect(); etat = LE_INTROUVABLE; return false; }
  strncpy(nomEcran, nom.c_str(), sizeof(nomEcran) - 1); nomEcran[sizeof(nomEcran) - 1] = 0;
  std::string as = adr.toString(); strncpy(adrEcran, as.c_str(), sizeof(adrEcran) - 1); adrEcran[sizeof(adrEcran) - 1] = 0;
  typeAdr = adr.getType(); adresseNouvelle = true;
  erreurTxt[0] = 0; echecsDirects = 0; lumAEnvoyer = true; renvoyer = true; etat = LE_CONNECTE;
  return true;
}

inline void tacheBle(void*) {
  int echecsDirects = 0, echecsImg = 0; uint32_t attente = 2000, dernierImg = 0;
  for (;;) {
    traiterCmds(false);
    if (!initBle()) { etat = LE_INTROUVABLE; pause(30000); continue; }
    if (!cli || !cli->isConnected()) {
      if (etat == LE_CONNECTE) { etat = LE_CHERCHE; renvoyer = true; }
      bool force = chercherVite;
      if (seConnecter(echecsDirects)) { attente = 2000; echecsImg = 0; dernierImg = 0; continue; }
      nbErreurs = nbErreurs + 1;
      if (force) attente = 2000;
      pause(attente); if (attente < 300000u) attente *= 2; if (attente > 300000u) attente = 300000u;      // pauses croissantes : 2 s, 4 s ... 5 min
      continue;
    }
    if (lumAEnvoyer) envoyerLum();
    if (slotNouveau && millis() - dernierImg >= 450) {
      size_t n = 0;
      if (xSemaphoreTake(mtx, pdMS_TO_TICKS(50)) == pdTRUE) { n = slotN; if (n && n <= LED_TAMPON) memcpy(envoi, slot, n); slotNouveau = false; xSemaphoreGive(mtx); }
      if (n && n <= LED_TAMPON) {
        bool ok = envoyerTrame(envoi, n);
        if (!ok) { ok = poigneeDeMain() && envoyerTrame(envoi, n); }      // une fois de plus, après une nouvelle poignée de main
        dernierImg = millis();
        if (ok) { nbImages = nbImages + 1; echecsImg = 0; vTaskDelay(pdMS_TO_TICKS(200)); }
        else {
          nbErreurs = nbErreurs + 1; renvoyer = true; echecsImg++;
          if (echecsImg >= 2 && !avecReponse) avecReponse = true;      // repli : écriture avec réponse
          if (echecsImg >= 3) { echecsImg = 0; cli->disconnect(); etat = LE_CHERCHE; }      // trois échecs : déconnexion puis reconnexion
        }
      }
      continue;
    }
    traiterCmds(true);
  }
}

// ---------------------------------------------------------------- côté boucle principale : images, modes, commandes
inline M5Canvas* apercu = nullptr;      // 32x32 : aperçu agrandi sur la page, et décodage des PNG reçus
inline uint8_t* fbRecu = nullptr;       // dernière image reçue (3072 octets)
inline bool recuValide = false;
inline uint32_t crcDepose = 0; inline bool rafraichir = true;
inline uint32_t tImage = 0; inline int decal = 0; inline int cleMinute = -1, cleMeteo = -1000;
inline int evType = EVL_AUCUN; inline uint32_t evFin = 0;
inline uint32_t sauveLe = 0; inline bool initFait = false;
inline int nbRend = 0;

inline bool preparer() {      // réserve ce qu'il faut, une seule fois, au premier besoin
  if (!mtx) mtx = xSemaphoreCreateMutex();
  if (!file) file = xQueueCreate(8, sizeof(Cmd));
  if (!evt) evt = xEventGroupCreate();
  if (!slot) slot = tampon(LED_TAMPON + 16);
  if (!envoi) envoi = tampon(LED_TAMPON + 16);
  if (!travail) travail = tampon(LED_TAMPON + 16);      // décodage base64 (boucle principale seulement)
  if (!fbRecu) { fbRecu = tampon(3072); if (fbRecu) memset(fbRecu, 0, 3072); }
  if (!apercu) { apercu = new M5Canvas(&M5.Display); if (apercu) { apercu->setColorDepth(16); apercu->setPsram(true); if (!apercu->createSprite(32, 32)) { delete apercu; apercu = nullptr; } } }
  return mtx && file && evt && slot && envoi && travail && fbRecu;
}
inline void demarrerTache() {
  if (tache) return;
  if (!preparer()) { strcpy(erreurTxt, "Mémoire insuffisante"); return; }
  xTaskCreatePinnedToCore(tacheBle, "ecranled", 8192, NULL, 1, &tache, 0);
}
inline void activer() { if (!voulu) { voulu = true; prefs.putBool("ledon", true); } demarrerTache(); }
inline void commande(uint8_t t, int v = 0) { if (!file) return; Cmd c = {t, (int16_t)v}; xQueueSend(file, &c, 0); }
inline void chercher() { activer(); chercherVite = true; commande(C_CHERCHER); }

inline void majApercu() {      // recopie l'image courante dans le petit écran du Core2
  if (!apercu) return;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { const uint8_t* p = fb + (y * 32 + x) * 3; apercu->drawPixel(x, y, apercu->color565(p[0], p[1], p[2])); }
}
// l'image du tampon fb est prête : aperçu, puis dépôt pour la tâche (jamais deux fois la même)
inline void publier() {
  majApercu();
  if (!voulu || !slot) return;
  static uint8_t png[3300];
  size_t n = pngDepuis(fb, png); uint32_t c = crc32(png, n);
  if (c == crcDepose && !renvoyer) return;
  renvoyer = false; crcDepose = c;
  if (xSemaphoreTake(mtx, 0) != pdTRUE) { crcDepose = 0; renvoyer = true; return; }      // la tâche copie : on réessaiera au prochain tour
  slotN = trameDepuis(png, n, slot); slotNouveau = true; xSemaphoreGive(mtx);
}
inline void fixerMode(int m) {
  if (m < 0 || m >= MO_NB) return;
  mode = (uint8_t)m; rafraichir = true; decal = 0; cleMinute = -1; cleMeteo = -1000; sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1;
}
inline void fixerLum(int v) { if (v < 0) v = 0; if (v > 100) v = 100; lumVoulue = v; lumAEnvoyer = true; sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1; }
inline void evenement(int e) { evType = e; evFin = millis() + 3000; if (mode == MO_COMPAGNON) rafraichir = true; }
inline int humeurActuelle() {
  int a = (int)P.attitude; if (a < 0 || a > 12) a = 0;
  if (a == HU_NORMALE && P.energie < 12) return HU_SOMMEIL;
  if (a == HU_NORMALE && P.faim > 85) return HU_AFFAME;
  return a;
}

// image reçue (PNG 32x32 de n'importe quel type) : on la décode puis on la renvoie en PNG simple
inline const char* afficherPng(const uint8_t* d, size_t n) {
  if (n < 33 || memcmp(d, "\x89PNG\r\n\x1a\n", 8) != 0) return "Ce n'est pas un PNG";
  uint32_t w = ((uint32_t)d[16] << 24) | ((uint32_t)d[17] << 16) | ((uint32_t)d[18] << 8) | d[19];
  uint32_t h = ((uint32_t)d[20] << 24) | ((uint32_t)d[21] << 16) | ((uint32_t)d[22] << 8) | d[23];
  if (w != 32 || h != 32) return "Le PNG doit faire 32 x 32 points";
  if (!preparer() || !apercu) return "Mémoire insuffisante";
  apercu->fillScreen(0);
  if (!apercu->drawPng(d, (uint32_t)n, 0, 0)) return "PNG illisible";
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    uint16_t c = apercu->readPixel(x, y); uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31, *p = fbRecu + (y * 32 + x) * 3;
    p[0] = (uint8_t)((r << 3) | (r >> 2)); p[1] = (uint8_t)((g << 2) | (g >> 4)); p[2] = (uint8_t)((b << 3) | (b >> 2));
  }
  recuValide = true; activer(); fixerMode(MO_IMAGE); return nullptr;
}
inline const char* afficherRvb(const uint8_t* d, size_t n) {
  if (n != 3072) return "Il faut 3072 octets (32 x 32 x 3)";
  if (!preparer()) return "Mémoire insuffisante";
  memcpy(fbRecu, d, 3072); recuValide = true; activer(); fixerMode(MO_IMAGE); return nullptr;
}

inline void rendre() {      // fabrique l'image du mode courant dans fb ; rend true si on a quelque chose à publier
  const uint32_t m = millis();
  struct tm tm; bool heureOk = getLocalTime(&tm, 0);
  switch (mode) {
    case MO_HORLOGE: {
      int cle = heureOk ? tm.tm_hour * 60 + tm.tm_min : -2;
      if (cle == cleMinute && !rafraichir) return; cleMinute = cle; rafraichir = false;
      rendreHorloge(heureOk ? tm.tm_hour : 0, heureOk ? tm.tm_min : 0, heureOk); break; }
    case MO_METEO: {
      int cle = W.meteoValide ? ((int)lroundf(W.temperature) * 100 + W.codeMeteo + 5000) : -1;
      if (cle == cleMeteo && !rafraichir) return; cleMeteo = cle; rafraichir = false;
      rendreMeteo(W.meteoValide, W.temperature, W.codeMeteo); break; }
    case MO_COMPAGNON: {
      if (m - tImage < 500 && !rafraichir) return; rafraichir = false;
      if (evType != EVL_AUCUN && (int32_t)(m - evFin) > 0) evType = EVL_AUCUN;
      rendreCorbeau(humeurActuelle(), m, evType); break; }
    case MO_TEXTE: {
      int w = largTexte(texteDefil, 2);
      if (w <= 32) { if (!rafraichir) return; rafraichir = false; }
      else { if (m - tImage < 500 && !rafraichir) return; rafraichir = false; decal += 8; if (decal > w + 32) decal = 0; }
      rendreDefil(texteDefil, couleurTexte, decal); break; }
    case MO_IMAGE: {
      if (!rafraichir) return; rafraichir = false;
      if (recuValide && fbRecu) memcpy(fb, fbRecu, 3072); else rendreMot("IMAGE", LED_RVB(160, 160, 200)); break; }
    default: {
      if (!rafraichir) return; rafraichir = false; effacer(0); break; }
  }
  tImage = m; publier();
}

// appelée à chaque tour de la boucle : ne fait rien tant que l'écran LED n'est ni demandé ni affiché sur le Core2
inline void tick() {
  if (!initFait) return;
  const uint32_t m = millis();
  if (adresseNouvelle) { adresseNouvelle = false; prefs.putString("ledad", adrEcran); prefs.putString("ledno", nomEcran); prefs.putUChar("ledat", typeAdr); }
  if (sauveLe && (int32_t)(m - sauveLe) > 0) { sauveLe = 0; prefs.putUChar("ledmo", mode); prefs.putUChar("ledlu", (uint8_t)lumVoulue); }
  if (!voulu && page != 36) return;
  static uint32_t t0 = 0; if (m - t0 < 100) return; t0 = m;
  if (voulu && !apercu) preparer();
  if (!apercu && page == 36) preparer();
  if (renvoyer && voulu) { renvoyer = false; crcDepose = 0; rafraichir = true; }
  rendre();
}

// ---------------------------------------------------------------- commandes (USB série et Wi-Fi)
inline void jsonEtat(char* o, size_t n) {
  const char* e = etat == LE_CONNECTE ? "connecte" : (etat == LE_ARRET ? "arret" : (etat == LE_INTROUVABLE ? "introuvable" : "cherche"));
  snprintf(o, n, "{\"connecte\":%s,\"etat\":\"%s\",\"nom\":\"%s\",\"adresse\":\"%s\",\"taille\":\"32x32\",\"mode\":\"%s\",\"lum\":%d,\"images\":%u,\"erreurs\":%u,\"version\":\"1\"}",
           etat == LE_CONNECTE ? "true" : "false", e, nomEcran, adrEcran, NOMS_MODES[mode], (int)lumVoulue, (unsigned)nbImages, (unsigned)nbErreurs);
}
inline int indexMode(const char* s) {
  char b[16]; size_t i = 0; for (; s[i] && s[i] != ' ' && i < 15; i++) b[i] = (char)tolower((unsigned char)s[i]); b[i] = 0;
  if (!strcmp(b, "meteo") || !strcmp(b, "météo")) return MO_METEO;
  if (!strcmp(b, "eteint") || !strcmp(b, "éteint")) return MO_ETEINT;
  for (int k = 0; k < MO_NB; k++) if (!strcmp(b, NOMS_MODES[k])) return k;
  return -1;
}
inline bool couleurHex(const char* s, uint32_t& c) {
  if (*s == '#') s++;
  for (int i = 0; i < 6; i++) if (!isxdigit((unsigned char)s[i])) return false;
  c = (uint32_t)strtoul(String(s).substring(0, 6).c_str(), nullptr, 16); return true;
}
inline void fixerTexte(const char* t, uint32_t col) {
  strncpy(texteDefil, t, sizeof(texteDefil) - 1); texteDefil[sizeof(texteDefil) - 1] = 0; couleurTexte = col; activer(); fixerMode(MO_TEXTE);
}
// une ligne « LED ... » (sans fin de ligne) ; rend le texte de réponse (sans « LED OK » / « LED ERREUR » devant) et true si réussi
inline bool traiterLigne(char* l, char* rep, size_t nrep) {
  rep[0] = 0;
  while (*l == ' ') l++;
  if (!strcmp(l, "LED?")) { strcpy(rep, ""); return true; }
  if (strncmp(l, "LED ", 4)) { snprintf(rep, nrep, "commande inconnue"); return false; }
  l += 4; while (*l == ' ') l++;
  char* arg = l; while (*arg && *arg != ' ') arg++;
  char mot[10]; size_t k = (size_t)(arg - l); if (k > 9) k = 9; memcpy(mot, l, k); mot[k] = 0; for (size_t i = 0; i < k; i++) mot[i] = (char)toupper((unsigned char)mot[i]);
  while (*arg == ' ') arg++;
  size_t na = strlen(arg); while (na && (arg[na - 1] == '\r' || arg[na - 1] == ' ')) arg[--na] = 0;
  if (!strcmp(mot, "PNG") || !strcmp(mot, "RGB")) {
    if (!preparer()) { snprintf(rep, nrep, "mémoire insuffisante"); return false; }
    int n = b64Decode(arg, na, travail, LED_TAMPON);
    if (n < 0) { snprintf(rep, nrep, "base64 invalide ou trop grand"); return false; }
    const char* e = (mot[0] == 'P') ? afficherPng(travail, (size_t)n) : afficherRvb(travail, (size_t)n);
    if (e) { snprintf(rep, nrep, "%s", e); return false; }
    return true;
  }
  if (!strcmp(mot, "TEXTE")) {
    uint32_t c = LED_RVB(0, 255, 120); const char* t = arg;
    if (couleurHex(arg, c) && (arg[6] == ' ' || arg[7] == ' ' || !arg[6])) { t = arg + (arg[0] == '#' ? 7 : 6); while (*t == ' ') t++; }
    if (!*t) { snprintf(rep, nrep, "texte vide"); return false; }
    fixerTexte(t, c); return true;
  }
  if (!strcmp(mot, "MODE")) { int m = indexMode(arg); if (m < 0) { snprintf(rep, nrep, "mode inconnu"); return false; } activer(); fixerMode(m); snprintf(rep, nrep, "%s", NOMS_MODES[m]); return true; }
  if (!strcmp(mot, "LUM")) { if (!*arg) { snprintf(rep, nrep, "valeur manquante"); return false; } activer(); fixerLum(atoi(arg)); snprintf(rep, nrep, "%d", (int)lumVoulue); return true; }
  if (!strcmp(mot, "CHERCHER")) { chercher(); return true; }
  snprintf(rep, nrep, "commande inconnue"); return false;
}

// lecture non bloquante de l'USB série : seules les lignes qui commencent par « LED » comptent, le reste (traces) est ignoré
inline char* ligneBuf = nullptr; inline size_t ligneN = 0; inline bool ligneIgnore = false, ligneTrop = false;
#define LED_LIGNE_MAX 8192
inline void serie() {
  if (!initFait) return;
  int lus = 0;
  while (lus < 1024 && Serial.available() > 0) {
    int c = Serial.read(); lus++; if (c < 0) break;
    if (c == '\n') {
      if (!ligneIgnore && ligneBuf && ligneN > 0) {
        ligneBuf[ligneN] = 0; static char rep[96];
        if (ligneTrop) Serial.print("LED ERREUR ligne trop longue (8 Ko au plus)\n");
        else if (!strcmp(ligneBuf, "LED?") || !strncmp(ligneBuf, "LED?\r", 5)) { static char j[400]; jsonEtat(j, sizeof(j)); Serial.print("LED ETAT "); Serial.print(j); Serial.print("\n"); }
        else { bool ok = traiterLigne(ligneBuf, rep, sizeof(rep)); Serial.print(ok ? "LED OK" : "LED ERREUR"); if (rep[0]) { Serial.print(" "); Serial.print(rep); } Serial.print("\n"); }
      }
      ligneN = 0; ligneIgnore = false; ligneTrop = false; continue;
    }
    if (ligneIgnore) continue;
    if (!ligneBuf) { ligneBuf = (char*)tampon(LED_LIGNE_MAX + 8); if (!ligneBuf) { ligneIgnore = true; continue; } }
    if (ligneN < 3) { static const char* ent = "LED"; if (c != ent[ligneN]) { ligneIgnore = true; continue; } }
    if (ligneTrop) continue;
    if (ligneN >= LED_LIGNE_MAX) { ligneTrop = true; continue; }
    ligneBuf[ligneN++] = (char)c;
  }
}

// ---------------------------------------------------------------- serveur web (port 80)
inline uint8_t* corps = nullptr; inline size_t corpsN = 0; inline bool corpsTrop = false;
inline void envoiJson(bool ok, const char* err) {
  autoriserCors();
  char b[160]; if (ok) snprintf(b, sizeof(b), "{\"ok\":true}"); else snprintf(b, sizeof(b), "{\"ok\":false,\"erreur\":\"%s\"}", err ? err : "erreur");
  serveur.send(ok ? 200 : 400, "application/json; charset=utf-8", b);
}
inline void recevoirCorps() {      // lit le corps brut (PNG ou texte) au fil de la réception
  HTTPRaw& r = serveur.raw();
  if (r.status == RAW_START) { corpsN = 0; corpsTrop = false; if (!corps) corps = tampon(LED_TAMPON + 8000); }
  else if (r.status == RAW_WRITE) { if (!corps || corpsN + r.currentSize > LED_TAMPON + 8000) corpsTrop = true; else { memcpy(corps + corpsN, r.buf, r.currentSize); corpsN += r.currentSize; } }
  else if (r.status == RAW_ABORTED) corpsTrop = true;
}
inline void webImage(bool rvb) {
  if (corpsTrop) { envoiJson(false, "corps trop grand ou interrompu"); corpsN = 0; return; }
  const uint8_t* d = corps; size_t n = corpsN; String plain;
  if (!n && serveur.hasArg("plain")) { plain = serveur.arg("plain"); d = (const uint8_t*)plain.c_str(); n = plain.length(); }
  if (!n || !d) { envoiJson(false, "corps vide"); return; }
  if (!preparer()) { envoiJson(false, "mémoire insuffisante"); return; }
  const char* e = nullptr;
  if (!rvb && n > 8 && d[0] == 0x89) e = afficherPng(d, n);      // PNG brut
  else {
    int k = b64Decode((const char*)d, n, travail, LED_TAMPON);
    if (k < 0) e = "base64 invalide ou trop grand"; else e = rvb ? afficherRvb(travail, (size_t)k) : afficherPng(travail, (size_t)k);
  }
  corpsN = 0; if (corps) { free(corps); corps = nullptr; }
  envoiJson(e == nullptr, e);
}
inline void routes() {
  serveur.on("/api/led/etat", HTTP_GET, []() { autoriserCors(); char j[400]; jsonEtat(j, sizeof(j)); serveur.send(200, "application/json; charset=utf-8", j); });
  serveur.on("/api/led/png", HTTP_POST, []() { webImage(false); }, recevoirCorps);
  serveur.on("/api/led/rgb", HTTP_POST, []() { webImage(true); }, recevoirCorps);
  serveur.on("/api/led/cmd", HTTP_GET, []() {
    autoriserCors(); String err;
    if (serveur.hasArg("lum")) { activer(); fixerLum(serveur.arg("lum").toInt()); }
    if (serveur.hasArg("texte")) {
      uint32_t c = couleurTexte; if (serveur.hasArg("couleur")) { String h = serveur.arg("couleur"); couleurHex(h.c_str(), c); }
      String t = serveur.arg("texte"); if (t.length()) fixerTexte(t.c_str(), c); else err = "texte vide";
    } else if (serveur.hasArg("couleur")) { uint32_t c; String h = serveur.arg("couleur"); if (couleurHex(h.c_str(), c)) couleurTexte = c; }
    if (serveur.hasArg("mode")) { int m = indexMode(serveur.arg("mode").c_str()); if (m < 0) err = "mode inconnu"; else { activer(); fixerMode(m); } }
    if (serveur.hasArg("chercher") && serveur.arg("chercher") != "0") chercher();
    if (err.length()) envoiJson(false, err.c_str()); else envoiJson(true, nullptr);
  });
  const char* chemins[] = {"/api/led/etat", "/api/led/png", "/api/led/rgb", "/api/led/cmd"};
  for (const char* c : chemins) serveur.on(c, HTTP_OPTIONS, []() { autoriserCors(); serveur.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS"); serveur.sendHeader("Access-Control-Allow-Headers", "*"); serveur.sendHeader("Access-Control-Allow-Private-Network", "true"); serveur.send(204); });
}

// ---------------------------------------------------------------- démarrage
inline void init() {
  voulu = prefs.getBool("ledon", false);
  mode = prefs.getUChar("ledmo", MO_HORLOGE); if (mode >= MO_NB) mode = MO_HORLOGE;
  lumVoulue = prefs.getUChar("ledlu", 80); if (lumVoulue > 100) lumVoulue = 100;
  String a = prefs.getString("ledad", ""), n = prefs.getString("ledno", "");
  strncpy(adrEcran, a.c_str(), sizeof(adrEcran) - 1); strncpy(nomEcran, n.c_str(), sizeof(nomEcran) - 1); typeAdr = prefs.getUChar("ledat", 0);
  Serial.end(); Serial.setRxBufferSize(8192); Serial.begin(115200);      // la liaison série reçoit jusqu'à 8 Ko par ligne : tampon agrandi
  initFait = true;
  if (voulu) demarrerTache();
}

// ---------------------------------------------------------------- page « Écran LED » (page 36)
inline void dessinerPage() {
  cadrePage("Écran LED");
  const uint16_t gris = C(150, 160, 210);
  if (apercu) { cv.fillRect(6, 26, 134, 134, C(20, 22, 40)); apercu->pushRotateZoom(&cv, 73, 93, 0.0f, 4.0f, 4.0f); }
  cv.drawRect(6, 26, 134, 134, C(0, 230, 255));
  cv.setTextDatum(top_left); cv.setFont(&fonts::lgfxJapanGothic_16);
  const char* e; uint16_t ce;
  switch (etat) {
    case LE_CONNECTE: e = "Connecté"; ce = C(120, 255, 150); break;
    case LE_CHERCHE: e = "Je cherche..."; ce = C(255, 210, 110); break;
    case LE_CONNEXION: e = "Connexion..."; ce = C(255, 210, 110); break;
    case LE_INTROUVABLE: e = "Introuvable"; ce = C(255, 130, 110); break;
    default: e = "Pas encore cherché"; ce = gris; break;
  }
  cv.setTextColor(ce); cv.drawString(e, 148, 27);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(gris);
  cv.drawString(nomEcran[0] ? nomEcran : "aucun écran gardé", 148, 46);
  if (erreurTxt[0] && etat != LE_CONNECTE) { cv.setTextColor(C(255, 170, 130)); cv.drawString(erreurTxt, 148, 59); }
  for (int k = 0; k < MO_NB; k++) {
    int x = 148 + (k % 2) * 86, y = 76 + (k / 2) * 34; bool a = (mode == k);
    cv.fillRoundRect(x, y, 80, 30, 8, a ? C(40, 150, 90) : C(52, 56, 96)); if (a) cv.drawRoundRect(x, y, 80, 30, 8, C(255, 255, 255));
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(LIB_MODES[k], x + 40, y + 15);
  }
  cv.setTextDatum(top_left);
  cv.fillRoundRect(6, 166, 38, 34, 8, C(52, 56, 96)); cv.fillRoundRect(102, 166, 38, 34, 8, C(52, 56, 96));
  cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  cv.drawString("-", 25, 183); cv.drawString("+", 121, 183);
  char b[24]; snprintf(b, sizeof(b), "%d %%", (int)lumVoulue); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString(b, 73, 183);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(gris);
  cv.drawString("Luminosité de l'écran", 148, 186);
  snprintf(b, sizeof(b), "Images envoyées : %u", (unsigned)nbImages); cv.drawString(b, 148, 172);
  boutonBas(4, 78, "Retour", C(52, 56, 96)); boutonBas(86, 232, "Chercher l'écran", C(50, 130, 80));
  pousser();
}
inline void toucher(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  const int x = t.x, y = t.y;
  if (y >= 206) { if (x < 84) page = 6; else { chercher(); } bip(700, 40); return; }
  for (int k = 0; k < MO_NB; k++) { int bx = 148 + (k % 2) * 86, by = 76 + (k / 2) * 34; if (x >= bx && x < bx + 80 && y >= by && y < by + 30) { activer(); fixerMode(k); bip(700, 40); return; } }
  if (y >= 166 && y < 200) {
    if (x >= 6 && x < 44) { activer(); fixerLum(lumVoulue - 10); bip(600, 30); }
    else if (x >= 102 && x < 140) { activer(); fixerLum(lumVoulue + 10); bip(800, 30); }
  }
}

}  // namespace led
#endif  // LED_HOTE
