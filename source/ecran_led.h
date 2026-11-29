#pragma once
// Module « Écran LED » (3.1.47) : pilote un écran B.K.Light ACT1026 32x32 par Bluetooth basse énergie (NimBLE).
// Modes : horloge, météo, compagnon (le personnage du Core2), texte, image, dessin, son, bille, 9 animations, éteint (3.1.54).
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

// ---------------------------------------------------------------- 3.1.54 : couleurs, animations, personnages du Core2
inline uint32_t teinte(float h, float s = 1.0f, float v = 1.0f) {      // h, s, v de 0 à 1
  h -= floorf(h); const int i = (int)(h * 6.0f); const float f = h * 6.0f - i, p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
  float r, g, b;
  switch (i % 6) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break; case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; }
  return LED_RVB((int)(r * 255), (int)(g * 255), (int)(b * 255));
}
inline uint32_t melange(uint32_t a, uint32_t b, float k) {
  if (k < 0) k = 0;
  if (k > 1) k = 1;
  int r = (int)(((a >> 16) & 255) * (1 - k) + ((b >> 16) & 255) * k), g = (int)(((a >> 8) & 255) * (1 - k) + ((b >> 8) & 255) * k), bl = (int)((a & 255) * (1 - k) + (b & 255) * k);
  return LED_RVB(r, g, bl);
}
inline uint32_t lirePx(int x, int y) { if ((unsigned)x >= 32u || (unsigned)y >= 32u) return 0; const uint8_t* p = fb + (y * 32 + x) * 3; return LED_RVB(p[0], p[1], p[2]); }
inline void assombrir(float k) { for (int i = 0; i < 3072; i++) fb[i] = (uint8_t)(fb[i] * k); }
inline uint32_t graine = 12345u;
inline uint32_t alea() { graine ^= graine << 13; graine ^= graine >> 17; graine ^= graine << 5; return graine; }
inline float aleaF() { return (alea() & 0xFFFF) / 65535.0f; }
inline void degrade(uint32_t haut, uint32_t bas, int y0 = 0, int y1 = 32) { for (int y = y0; y < y1; y++) { uint32_t c = melange(haut, bas, (float)(y - y0) / (float)(y1 - y0 - 1 > 0 ? y1 - y0 - 1 : 1)); for (int x = 0; x < 32; x++) px(x, y, c); } }

// ---- modes animés (numéros des modes : voir MO_* plus bas, mêmes valeurs)
enum { AN_FEU = 0, AN_PLUIE, AN_COULEURS, AN_ETOILES, AN_PSYCHE, AN_CODE, AN_PLASMA, AN_COEUR, AN_VAGUES, AN_NB };
inline void animFeu() {
  static uint8_t* ch = nullptr; if (!ch) { ch = (uint8_t*)calloc(32 * 33, 1); if (!ch) return; }      // hors de la mémoire fixe (la DRAM est pleine)
  for (int pas = 0; pas < 3; pas++) {
    for (int x = 0; x < 32; x++) ch[32 * 32 + x] = (uint8_t)(150 + (alea() % 106));
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {      // flammes : chaque point monte d'une ligne, se décale un peu et refroidit au hasard
      const uint32_t r = alea() % 4; const int v = ch[(y + 1) * 32 + x] - (int)((r & 1) * 16 + (alea() % 6));
      const int dx = (x - (int)r + 1 + 32) % 32; ch[y * 32 + dx] = (uint8_t)(v < 0 ? 0 : v);
    }
  }
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    float v = ch[y * 32 + x] / 255.0f; uint32_t c;
    if (v < 0.30f) c = melange(0, LED_RVB(160, 0, 0), v / 0.30f);
    else if (v < 0.60f) c = melange(LED_RVB(160, 0, 0), LED_RVB(255, 120, 0), (v - 0.30f) / 0.30f);
    else if (v < 0.85f) c = melange(LED_RVB(255, 120, 0), LED_RVB(255, 230, 40), (v - 0.60f) / 0.25f);
    else c = melange(LED_RVB(255, 230, 40), LED_RVB(255, 255, 220), (v - 0.85f) / 0.15f);
    px(x, y, c);
  }
}
inline void animPluie(uint32_t ms) {
  struct G { float x, y, v; }; static G g[22]; static bool init = false;
  if (!init) { for (auto& d : g) { d.x = aleaF() * 32; d.y = aleaF() * 30; d.v = 3 + aleaF() * 3; } init = true; }
  degrade(LED_RVB(6, 10, 34), LED_RVB(14, 28, 70), 0, 29); rect(0, 29, 32, 3, LED_RVB(10, 40, 80));
  for (auto& d : g) {
    d.y += d.v; if (d.y > 29) { int sx = (int)d.x; px(sx - 1, 28, LED_RVB(140, 200, 255)); px(sx + 1, 28, LED_RVB(140, 200, 255)); d.y = -(aleaF() * 8); d.x = aleaF() * 32; d.v = 3 + aleaF() * 3; }
    int x = (int)d.x, y = (int)d.y; px(x, y, LED_RVB(150, 210, 255)); px(x, y - 1, LED_RVB(70, 130, 220)); px(x, y - 2, LED_RVB(30, 70, 150));
  }
  if (((ms / 500u) % 23u) == 0u) for (int x = 0; x < 32; x++) for (int y = 0; y < 29; y++) px(x, y, melange(lirePx(x, y), LED_RVB(200, 210, 255), 0.5f));      // un éclair de temps en temps
}
inline void animCouleurs(uint32_t ms) { const float t = ms / 1000.0f; for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) px(x, y, teinte((x + y) / 64.0f + t * 0.15f, 1.0f, 0.9f)); }
inline void animEtoiles() {
  struct E { float x, y, z; }; static E e[44]; static bool init = false;
  auto neuve = [](E& s, bool loin) { s.x = aleaF() * 2 - 1; s.y = aleaF() * 2 - 1; s.z = loin ? 1.0f : 0.1f + aleaF() * 0.9f; };
  if (!init) { for (auto& s : e) neuve(s, false); init = true; }
  effacer(LED_RVB(0, 0, 8));
  for (auto& s : e) {
    s.z -= 0.06f; if (s.z <= 0.05f) neuve(s, true);
    int x = (int)(16 + s.x / s.z * 16), y = (int)(16 + s.y / s.z * 16);
    if ((unsigned)x >= 32u || (unsigned)y >= 32u) { neuve(s, true); continue; }
    int v = (int)(255 * (1.0f - s.z)); if (v < 40) v = 40; px(x, y, LED_RVB(v, v, v > 200 ? 255 : v + 40));
    if (s.z < 0.35f) { px(x + 1, y, LED_RVB(v / 2, v / 2, v / 2)); px(x, y + 1, LED_RVB(v / 2, v / 2, v / 2)); }
  }
}
inline void animPsyche(uint32_t ms) {
  const float t = ms / 1000.0f;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    float dx = x - 15.5f, dy = y - 15.5f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
    float h = r * 0.05f + a / 6.2832f * 2.0f + t * 0.35f, v = 0.55f + 0.45f * sinf(r * 0.9f - t * 5.0f);
    px(x, y, teinte(h, 1.0f, v));
  }
}
inline void animCode() {
  struct C { float y, v; int l; }; static C c[32]; static bool init = false;
  if (!init) { for (auto& k : c) { k.y = -(aleaF() * 30); k.v = 1 + aleaF() * 2; k.l = 4 + (int)(alea() % 10); } init = true; }
  assombrir(0.62f);
  for (int x = 0; x < 32; x++) {
    C& k = c[x]; k.y += k.v; if (k.y - k.l > 32) { k.y = -(aleaF() * 12); k.v = 1 + aleaF() * 2; k.l = 4 + (int)(alea() % 10); }
    int y = (int)k.y; px(x, y, LED_RVB(200, 255, 200)); px(x, y - 1, LED_RVB(40, 255, 80));
    if (alea() % 9 == 0) px(x, (int)(alea() % 32), LED_RVB(0, 120, 30));
  }
}
inline void animPlasma(uint32_t ms) {
  const float t = ms / 1000.0f;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    float dx = x - 16 + 8 * sinf(t * 0.7f), dy = y - 16 + 8 * cosf(t * 0.5f);
    float v = sinf(x * 0.30f + t) + sinf(y * 0.25f + t * 1.3f) + sinf((x + y) * 0.18f + t * 0.8f) + sinf(sqrtf(dx * dx + dy * dy) * 0.35f);
    px(x, y, teinte(v * 0.125f + t * 0.05f, 0.9f, 0.85f));
  }
}
inline void animCoeur(uint32_t ms) {
  const int bat = (int)((ms / 250u) % 4u); const float k = (bat == 0 || bat == 2) ? 1.12f : 0.96f;
  effacer(LED_RVB(18, 0, 10));
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    float u = (x - 15.5f) / (11.5f * k), v = -(y - 14.5f) / (11.0f * k), a = u * u + v * v - 1.0f;
    if (a * a * a - u * u * v * v * v <= 0.0f) px(x, y, ((u + 0.45f) * (u + 0.45f) + (v - 0.45f) * (v - 0.45f) < 0.04f) ? LED_RVB(255, 170, 190) : LED_RVB(235, 20, 60));
  }
  for (int i = 0; i < 5; i++) px((int)(alea() % 32), (int)(alea() % 32), LED_RVB(255, 120, 160));
}
inline void animVagues(uint32_t ms) {
  const float t = ms / 1000.0f;
  degrade(LED_RVB(255, 120, 60), LED_RVB(255, 200, 120), 0, 16);
  ellipse(22, 11, 4, 4, LED_RVB(255, 245, 180));
  const uint32_t mer[3] = {LED_RVB(20, 90, 170), LED_RVB(10, 60, 140), LED_RVB(5, 35, 100)};
  for (int c = 0; c < 3; c++) for (int x = 0; x < 32; x++) {
    int h = (int)(15 + c * 5 + 2.2f * sinf(x * (0.35f - c * 0.07f) + t * (1.6f + c * 0.6f) + c));
    for (int y = h; y < 32; y++) px(x, y, (y == h) ? melange(mer[c], 0xFFFFFF, 0.55f) : mer[c]);
  }
}
inline void rendreAnim(int a, uint32_t ms) {
  switch (a) {
    case AN_FEU: animFeu(); break; case AN_PLUIE: animPluie(ms); break; case AN_COULEURS: animCouleurs(ms); break;
    case AN_ETOILES: animEtoiles(); break; case AN_PSYCHE: animPsyche(ms); break; case AN_CODE: animCode(); break;
    case AN_PLASMA: animPlasma(ms); break; case AN_COEUR: animCoeur(ms); break; default: animVagues(ms); break;
  }
}

// ---- son : le niveau du micro (0 à 1) dessine une courbe de barres qui défile
inline void rendreSon(float niv) {
  static float hist[32]; memmove(hist, hist + 1, sizeof(float) * 31); hist[31] = niv < 0 ? 0 : (niv > 1 ? 1 : niv);
  effacer(0);
  for (int x = 0; x < 32; x++) { int h = (int)(hist[x] * 30 + 0.5f); if (h < 1) h = 1; for (int j = 0; j < h; j++) px(x, 31 - j, teinte(0.33f - 0.33f * j / 30.0f, 1.0f, 0.95f)); }
}
// ---- bille : elle roule selon l'inclinaison du Core2 (ax, ay en g) et laisse une traînée
inline void rendreBille(float ax, float ay, uint32_t ms) {
  static float x = 16, y = 16, vx = 0, vy = 0;
  vx += ax * 3.0f; vy += ay * 3.0f; vx *= 0.92f; vy *= 0.92f; x += vx; y += vy;
  if (x < 1) { x = 1; vx = -vx * 0.6f; } if (x > 30) { x = 30; vx = -vx * 0.6f; }
  if (y < 1) { y = 1; vy = -vy * 0.6f; } if (y > 30) { y = 30; vy = -vy * 0.6f; }
  assombrir(0.6f);
  const uint32_t c = teinte(ms / 6000.0f, 0.8f, 1.0f);
  rect((int)x - 1, (int)y - 1, 3, 3, c); px((int)x - 1, (int)y - 1, 0xFFFFFF);
}

// ---- personnages du Core2 en petit (32x32) : formes 0 Bulle, 1 Enclume, 2 Savant fou, 3 Nano ; phase 0 = œuf
inline void yeux(int x1, int x2, int y, int type, uint32_t blanc = 0xFFFFFF) {      // 0 ouvert, 1 fermé, 2 content, 3 triste, 4 grand, 5 en colère
  const int xs[2] = {x1, x2};
  for (int k = 0; k < 2; k++) {
    int ex = xs[k];
    switch (type) {
      case 1: px(ex, y + 1, blanc); px(ex + 1, y + 1, blanc); break;
      case 2: px(ex, y + 1, blanc); px(ex + 1, y, blanc); px(ex + 2, y + 1, blanc); break;
      case 3: rect(ex, y, 2, 2, blanc); px(ex + (k ? 0 : 1), y + 1, 0); px(ex + 1, y + 3, LED_RVB(90, 170, 255)); break;
      case 4: rect(ex, y - 1, 3, 3, blanc); px(ex + 1, y, 0); break;
      case 5: rect(ex, y, 2, 2, LED_RVB(255, 230, 80)); px(k ? ex + 1 : ex, y - 1, 0); break;
      default: rect(ex, y, 2, 2, blanc); px(ex + 1, y + 1, 0); break;
    }
  }
}
inline int oeilDe(int hum, int ev, uint32_t ms) {
  int o = 0;
  switch (hum) { case HU_CONTENT: o = 2; break; case HU_TRISTE: o = 3; break; case HU_PEUR: case HU_SURPRIS: case HU_ETOURDI: o = 4; break; case HU_SOMMEIL: o = 1; break; case HU_ENERVE: o = 5; break; default: break; }
  if (ev == EVL_NOURRI || ev == EVL_CARESSE) o = 2; else if (ev == EVL_SECOUSSE || ev == EVL_BRUIT) o = 4;
  if (o == 0 && ((ms / 500u) % 9u) == 8u) o = 1;      // clignement
  return o;
}
inline void decorsHumeur(int hum, int ev, int seq) {      // cœurs, nourriture, sommeil, surprise : communs à tous
  static const char* const coeur[4] = {".#.#.", "#####", ".###.", "..#.."};
  static const char* const zz[3] = {"###", ".#.", "###"};
  if (ev == EVL_CARESSE || ev == EVL_NOURRI || (hum == HU_CONTENT && ev == EVL_AUCUN)) { motif(26, 1 + seq, coeur, 4, LED_RVB(255, 90, 150)); if (ev != EVL_AUCUN) motif(1, 2 - seq, coeur, 4, LED_RVB(255, 90, 150)); }
  if (ev == EVL_NOURRI) { rect(25, 26, 3, 2, LED_RVB(230, 190, 60)); px(26, 25, LED_RVB(230, 190, 60)); }
  if (hum == HU_SOMMEIL && ev == EVL_AUCUN) { motif(26, 2 + seq, zz, 3, LED_RVB(150, 180, 255)); motif(29, 0 + seq, zz, 3, LED_RVB(110, 140, 230)); }
  if (hum == HU_SURPRIS || hum == HU_PEUR || ev == EVL_SECOUSSE || ev == EVL_BRUIT) { rect(29, 1, 2, 5, LED_RVB(255, 220, 60)); rect(29, 7, 2, 2, LED_RVB(255, 220, 60)); }
  if (hum == HU_PLUIE) for (int i = 0; i < 6; i++) { int x = (i * 6 + 2 + seq * 3) % 32, y = (i * 5 + seq * 4) % 14; px(x, y, LED_RVB(80, 160, 255)); }
  if (hum == HU_FROID) for (int i = 0; i < 5; i++) px((i * 7 + 3 + seq * 2) % 32, (i * 5 + seq * 3) % 14, 0xFFFFFF);
}
inline void rendreOeuf(uint32_t ms, uint32_t c) {
  effacer(LED_RVB(8, 8, 20)); rect(0, 27, 32, 5, LED_RVB(30, 30, 50));
  const int bal = ((ms / 500u) % 6u == 0u) ? 1 : 0;
  ellipse(16.0f + bal, 18.0f, 7.0f, 9.0f, LED_RVB(235, 230, 215)); ellipse(14.0f + bal, 14.0f, 2.0f, 3.0f, 0xFFFFFF);
  px(18 + bal, 20, c); px(19 + bal, 20, c); px(13 + bal, 22, c); px(17 + bal, 15, c);
}
inline void rendreBulle(int hum, uint32_t ms, int ev, uint32_t c) {
  const int seq = (int)((ms / 500u) & 1u);
  degrade(LED_RVB(16, 0, 34), LED_RVB(50, 10, 70), 0, 32);
  static const int8_t IMM[8][2] = {{0, 7}, {4, 12}, {9, 5}, {13, 9}, {18, 6}, {22, 11}, {26, 4}, {29, 8}};      // ville néon : immeubles et fenêtres
  for (int i = 0; i < 8; i++) { int x = IMM[i][0], h = IMM[i][1]; rect(x, 32 - h, 4, h, LED_RVB(20, 14, 40)); for (int j = 32 - h + 1; j < 31; j += 3) px(x + 1 + (j & 1), j, ((j + i + seq) % 3) ? LED_RVB(255, 60, 200) : LED_RVB(0, 230, 255)); }
  const float bob = (hum == HU_SOMMEIL) ? 2.0f : sinf(ms / 400.0f) * 1.6f;
  const float cy = 14.0f + bob; uint32_t clair = melange(c, 0xFFFFFF, 0.45f);
  ellipse(16, cy, 8.0f, 7.5f, c); ellipse(13.5f, cy - 3.0f, 3.0f, 2.0f, clair);
  const int mh = (ev == EVL_CARESSE || hum == HU_CONTENT) ? -3 + seq : 1;      // mains carrées : elles se lèvent quand il est content
  rect(5, (int)cy + mh, 3, 3, c); rect(24, (int)cy + mh, 3, 3, c);
  yeux(12, 18, (int)cy - 1, oeilDe(hum, ev, ms));
  if (hum == HU_CONTENT || ev != EVL_AUCUN) { px(14, (int)cy + 3, 0xFFFFFF); px(15, (int)cy + 4, 0xFFFFFF); px(16, (int)cy + 4, 0xFFFFFF); px(17, (int)cy + 3, 0xFFFFFF); }
  decorsHumeur(hum, ev, seq);
}
inline void rendreEnclume(int hum, uint32_t ms, int ev, uint32_t c) {
  const int seq = (int)((ms / 500u) & 1u); const bool rage = (hum == HU_ENERVE);
  effacer(LED_RVB(30, 12, 8));
  for (int y = 1; y < 25; y += 4) for (int x = ((y / 4) & 1) * 3; x < 32; x += 6) rect(x, y, 5, 3, LED_RVB(52, 22, 14));      // briques de la forge
  rect(0, 26, 32, 6, LED_RVB(40, 36, 40)); rect(0, 26, 32, 1, LED_RVB(70, 64, 70));
  rect(26, 18, 5, 8, LED_RVB(60, 60, 64)); rect(27, 20, 3, 4, seq ? LED_RVB(255, 120, 20) : LED_RVB(255, 170, 40));      // le four
  const uint32_t corps = rage ? LED_RVB(230, 30, 10) : c, fente = rage ? LED_RVB(255, 230, 60) : LED_RVB(255, 140, 20);
  const int sx = (rage && seq) ? 1 : 0;      // il tape du pied
  if (rage) for (int i = 0; i < 9; i++) { int fx = 9 + (int)(alea() % 14), fh = 3 + (int)(alea() % 6); for (int j = 0; j < fh; j++) px(fx, 11 - j, j < 2 ? LED_RVB(255, 230, 60) : (j < 4 ? LED_RVB(255, 120, 0) : LED_RVB(200, 30, 0))); }      // le dos prend feu
  rect(9 + sx, 12, 14, 14, corps); rect(10 + sx, 11, 12, 1, corps);
  rect(6 + sx, 16 - seq * (ev == EVL_CARESSE), 3, 5, corps); rect(23 + sx, 16, 3, 5, corps);      // bras courts et costauds
  ligne(12 + sx, 21, 14 + sx, 24, fente); ligne(19 + sx, 14, 21 + sx, 18, fente); px(11 + sx, 15, fente);      // fissures rougeoyantes
  rect(11 + sx, 13, 4, 1, 0); rect(17 + sx, 13, 4, 1, 0); if (rage) { px(14 + sx, 14, 0); px(17 + sx, 14, 0); }      // gros sourcils
  yeux(12 + sx, 18 + sx, 15, oeilDe(hum, ev, ms), rage ? LED_RVB(255, 240, 120) : 0xFFFFFF);
  rect(10 + sx, 26, 4, 1, LED_RVB(60, 20, 10)); rect(18 + sx, 26, 4, 1, LED_RVB(60, 20, 10));
  if (rage && seq) { px(8, 9, LED_RVB(120, 120, 120)); px(24, 8, LED_RVB(120, 120, 120)); }      // il fume
  decorsHumeur(hum, ev, seq);
}
inline void rendreSavant(int hum, uint32_t ms, int ev, uint32_t c) {
  const int seq = (int)((ms / 500u) & 1u); (void)c;
  effacer(LED_RVB(24, 34, 32));
  for (int x = 0; x < 32; x += 4) for (int y = 0; y < 26; y++) px(x, y, LED_RVB(34, 48, 46));
  for (int y = 0; y < 26; y += 4) for (int x = 0; x < 32; x++) px(x, y, LED_RVB(34, 48, 46));
  rect(0, 26, 32, 6, LED_RVB(70, 70, 80));
  const float t = ms / 1000.0f;      // le portail temporel, toujours là
  for (int y = 2; y < 18; y++) for (int x = 18; x < 32; x++) { float dx = x - 25.0f, dy = y - 10.0f, r = sqrtf(dx * dx + dy * dy); if (r < 6.5f && r > 3.5f) px(x, y, teinte(0.33f + 0.1f * sinf(atan2f(dy, dx) * 3 + t * 4), 0.8f, 0.9f)); else if (r <= 3.5f) px(x, y, LED_RVB(10, 60 + (int)(40 * sinf(t * 3 + r)), 40)); }
  rect(4, 18, 12, 9, LED_RVB(235, 235, 240)); rect(9, 18, 2, 9, LED_RVB(190, 190, 200));      // blouse blanche
  ellipse(10, 12, 4.5f, 5.0f, LED_RVB(235, 190, 160));
  for (int i = 0; i < 5; i++) { int hx = 5 + i * 2 + seq * (i & 1); ligne(hx, 7, hx + (i < 2 ? -2 : 2), 4 - (i & 1), LED_RVB(240, 240, 250)); }      // cheveux en bataille
  const int o = oeilDe(hum, ev, ms);
  rect(6, 11, 3, 3, LED_RVB(255, 200, 40)); rect(11, 11, 3, 3, LED_RVB(255, 200, 40)); yeux(7, 12, 11, o == 0 ? 0 : o, LED_RVB(255, 255, 255));      // lunettes
  if (hum == HU_CONTENT || ev != EVL_AUCUN) ligne(8, 15, 12, 15, LED_RVB(120, 40, 40));
  rect(16, 20 - seq, 2, 4, LED_RVB(200, 230, 255)); rect(15, 23 - seq, 4, 3, teinte(t * 0.2f, 1.0f, 1.0f));      // la fiole qui change de couleur
  decorsHumeur(hum, ev, seq);
}
inline void rendreNano(int hum, uint32_t ms, int ev, uint32_t c) {
  const int seq = (int)((ms / 500u) & 1u); const float t = ms / 1000.0f;
  effacer(LED_RVB(14, 18, 24)); rect(0, 27, 32, 5, LED_RVB(30, 36, 44));
  for (int x = 0; x < 32; x += 8) for (int y = 0; y < 27; y++) px(x, y, LED_RVB(24, 30, 38));
  px(3, 3, seq ? LED_RVB(255, 60, 60) : LED_RVB(60, 255, 90)); px(28, 3, LED_RVB(255, 200, 40));      // voyants
  const uint32_t clair = melange(c, 0xFFFFFF, 0.5f);
  for (int i = 0; i < 70; i++) {      // les grains : la forme dépend de l'humeur
    float a = i * 2.39996f, r = 7.5f * sqrtf((i + 0.5f) / 70.0f), x, y;
    if (hum == HU_ENERVE) r *= 1.0f + 0.45f * fabsf(sinf(a * 4 + t * 6));      // pointes
    x = 16 + cosf(a + t * 0.8f) * r; y = 15 + sinf(a + t * 0.8f) * r;
    if (hum == HU_TRISTE || hum == HU_SOMMEIL) { y = 25 - fabsf(sinf(a)) * r * 0.45f; x = 16 + cosf(a) * r * 1.6f; }      // flaque
    else if (hum == HU_PEUR || ev == EVL_SECOUSSE) { x += sinf(i * 7.1f + t * 9) * 4; y += cosf(i * 5.3f + t * 8) * 4; }      // nuage
    else if (hum == HU_CONTENT || ev == EVL_CARESSE) { x = 3 + (i % 26) + 0.0f; y = 15 + sinf(x * 0.5f - t * 5) * 4 + ((i / 26) - 1) * 1.5f; }      // serpent qui ondule
    px((int)x, (int)y, (i % 5) ? c : clair);
  }
  if (hum != HU_TRISTE && hum != HU_SOMMEIL && hum != HU_CONTENT && ev != EVL_CARESSE) yeux(13, 18, 13, oeilDe(hum, ev, ms));
  decorsHumeur(hum, ev, seq);
}
inline void rendrePerso(int forme, int phase, int hum, uint32_t ms, int ev, uint32_t c) {
  if (phase == 0) { rendreOeuf(ms, c); return; }
  switch (forme) { case 0: rendreBulle(hum, ms, ev, c); break; case 1: rendreEnclume(hum, ms, ev, c); break; case 2: rendreSavant(hum, ms, ev, c); break; case 3: rendreNano(hum, ms, ev, c); break; default: rendreCorbeau(hum, ms, ev); break; }
}

// ---- dessin au doigt : 16 couleurs (indices), gardé en 4 bits (512 octets)
inline const uint32_t PAL16[16] = {0x000000, 0xFFFFFF, 0xFF2020, 0xFF8C00, 0xFFE020, 0x40E040, 0x00A060, 0x00E0FF,
                                   0x2060FF, 0x8040FF, 0xFF40C0, 0xFFB0C0, 0x8B4513, 0x808080, 0x404040, 0x203040};
inline uint8_t dessin[1024];
inline void rendreDessin() { for (int i = 0; i < 1024; i++) px(i % 32, i / 32, PAL16[dessin[i] & 15]); }
inline void remplirDessin(int x, int y, uint8_t c) {      // remplissage de la zone de même couleur (pile simple)
  if ((unsigned)x >= 32u || (unsigned)y >= 32u) return;
  const uint8_t a = dessin[y * 32 + x];
  if (a == c) return;
  uint16_t* pile = (uint16_t*)malloc(1024 * sizeof(uint16_t)); if (!pile) return; int n = 0; pile[n++] = (uint16_t)(y * 32 + x);
  while (n) { int p = pile[--n]; if (dessin[p] != a) continue; dessin[p] = c; int px_ = p % 32, py = p / 32;
    if (px_ > 0 && n < 1024) pile[n++] = (uint16_t)(p - 1);
    if (px_ < 31 && n < 1024) pile[n++] = (uint16_t)(p + 1);
    if (py > 0 && n < 1024) pile[n++] = (uint16_t)(p - 32);
    if (py < 31 && n < 1024) pile[n++] = (uint16_t)(p + 32);
  }
  free(pile);
}
inline void paquer(uint8_t* o) { for (int i = 0; i < 512; i++) o[i] = (uint8_t)((dessin[2 * i] & 15) | ((dessin[2 * i + 1] & 15) << 4)); }
inline void depaquer(const uint8_t* o) { for (int i = 0; i < 512; i++) { dessin[2 * i] = o[i] & 15; dessin[2 * i + 1] = o[i] >> 4; } }
// BMP 24 bits 32x32 de l'image courante (pour la carte SD) : 3126 octets
#define LED_BMP_TAILLE 3126
inline size_t bmpDepuis(const uint8_t* rvb, uint8_t* o) {
  memset(o, 0, 54); o[0] = 'B'; o[1] = 'M'; uint32_t t = LED_BMP_TAILLE; memcpy(o + 2, &t, 4); o[10] = 54; o[14] = 40; o[18] = 32; o[22] = 32; o[26] = 1; o[28] = 24; uint32_t im = 3072; memcpy(o + 34, &im, 4);
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { const uint8_t* p = rvb + ((31 - y) * 32 + x) * 3; uint8_t* q = o + 54 + (y * 32 + x) * 3; q[0] = p[2]; q[1] = p[1]; q[2] = p[0]; }
  return LED_BMP_TAILLE;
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
#define LED_PNG_TRAVAIL 14000      // zone de travail de la compression (table 4096 + chaînes 6400 + brut 3104), prise en mémoire à part
#define LED_PNG_TAILLE 4000      // taille du tampon de sortie (compressé : au plus ~3560 octets ; brut : 3172)
// compression deflate « Huffman fixe » avec recherche de répétitions (LZ77) : c'est ce que fait aussi le téléphone (zlib)
struct SortieBits { uint8_t* o; size_t pos; uint32_t acc; int nb; };
inline void bitsEcrire(SortieBits& b, uint32_t v, int n) { b.acc |= v << b.nb; b.nb += n; while (b.nb >= 8) { b.o[b.pos++] = (uint8_t)(b.acc & 255); b.acc >>= 8; b.nb -= 8; } }
inline void codeHuff(SortieBits& b, uint32_t code, int n) { uint32_t r = 0; for (int i = 0; i < n; i++) r |= ((code >> i) & 1u) << (n - 1 - i); bitsEcrire(b, r, n); }
inline void symboleFixe(SortieBits& b, int s) {
  if (s < 144) codeHuff(b, 0x30 + s, 8); else if (s < 256) codeHuff(b, 0x190 + (s - 144), 9);
  else if (s < 280) codeHuff(b, s - 256, 7); else codeHuff(b, 0xC0 + (s - 280), 8);
}
inline size_t deflateFixe(const uint8_t* d, size_t n, uint8_t* out, uint8_t* trav) {      // trav : LED_PNG_TRAVAIL octets (pas de grosse variable fixe : la mémoire rapide est comptée)
  static const uint16_t LB[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t LE[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t DB[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
  static const uint8_t DE[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
  int16_t* tete = (int16_t*)trav; int16_t* prec = tete + 2048;      // tete : 2048 entrées ; prec : une par octet (n <= 3200)
  for (int i = 0; i < 2048; i++) tete[i] = -1;
  SortieBits b = {out, 0, 0, 0};
  bitsEcrire(b, 1, 1); bitsEcrire(b, 1, 2);      // dernier bloc, Huffman fixe
  size_t i = 0;
  while (i < n) {
    int lg = 0, dist = 0;
    if (i + 3 <= n) {
      const uint32_t h = ((d[i] << 8) ^ (d[i + 1] << 4) ^ d[i + 2]) & 2047;
      int c = tete[h], essais = 24;
      while (c >= 0 && essais--) {
        int l = 0; const size_t max = (n - i < 258) ? n - i : 258;
        while ((size_t)l < max && d[c + l] == d[i + l]) l++;
        if (l > lg) { lg = l; dist = (int)i - c; if (l >= 258) break; }
        c = prec[c];
      }
      prec[i] = tete[h]; tete[h] = (int16_t)i;
    }
    if (lg >= 3) {
      int k = 28; while (LB[k] > lg) k--;
      symboleFixe(b, 257 + k); if (LE[k]) bitsEcrire(b, (uint32_t)(lg - LB[k]), LE[k]);
      int q = 29; while (DB[q] > dist) q--;
      codeHuff(b, (uint32_t)q, 5); if (DE[q]) bitsEcrire(b, (uint32_t)(dist - DB[q]), DE[q]);
      for (int j = 1; j < lg; j++) {      // les positions couvertes entrent aussi dans la recherche
        const size_t t = i + j;
        if (t + 3 <= n) { const uint32_t h = ((d[t] << 8) ^ (d[t + 1] << 4) ^ d[t + 2]) & 2047; prec[t] = tete[h]; tete[h] = (int16_t)t; }
      }
      i += lg;
    } else { symboleFixe(b, d[i]); i++; }
  }
  symboleFixe(b, 256);
  if (b.nb > 0) { b.o[b.pos++] = (uint8_t)(b.acc & 255); }
  return b.pos;
}
// rvb : 3072 octets (32x32) ; sortie : au moins LED_PNG_TAILLE octets ; rend la taille du PNG
// compresse = vrai : zlib compressé (comme un PNG de téléphone) ; faux : zlib « stocké » (sans compression)
inline size_t pngDepuis(const uint8_t* rvb, uint8_t* out, bool compresse, uint8_t* trav) {      // trav : LED_PNG_TRAVAIL octets
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  memcpy(out, sig, 8); size_t o = 8;
  uint8_t ih[13]; ecrire32(ih, 32); ecrire32(ih + 4, 32); ih[8] = 8; ih[9] = 2; ih[10] = 0; ih[11] = 0; ih[12] = 0;
  o += blocPng(out + o, "IHDR", ih, 13);
  // données : 32 lignes de (filtre 0 + 96 octets) = 3104 octets
  uint8_t* brutD = trav + 10496;      // après la table (4096) et les chaînes (6400)
  for (int y = 0; y < 32; y++) { brutD[y * 97] = 0; memcpy(brutD + y * 97 + 1, rvb + y * 96, 96); }
  const uint32_t brut = 32u * 97u;
  uint8_t* z = out + o + 8; size_t q = 0;
  z[q++] = 0x78; z[q++] = 0x01;
  size_t dn = 0;
  if (compresse) { dn = deflateFixe(brutD, brut, z + q, trav); if (dn >= brut + 5) dn = 0; }
  if (dn) q += dn;
  else {
    z[q++] = 0x01; z[q++] = (uint8_t)(brut & 255); z[q++] = (uint8_t)(brut >> 8); z[q++] = (uint8_t)(~brut & 255); z[q++] = (uint8_t)((~brut >> 8) & 255);
    memcpy(z + q, brutD, brut); q += brut;
  }
  ecrire32(z + q, adler32(brutD, brut)); q += 4;
  const uint32_t nz = (uint32_t)q;
  ecrire32(out + o, nz); memcpy(out + o + 4, "IDAT", 4);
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
// numéros gardés en mémoire : les 6 premiers ne changent jamais (versions 3.1.47 à 3.1.50)
enum { MO_HORLOGE = 0, MO_METEO, MO_COMPAGNON, MO_TEXTE, MO_IMAGE, MO_ETEINT, MO_SON, MO_BILLE, MO_DESSIN,
       MO_FEU, MO_PLUIE, MO_COULEURS, MO_ETOILES, MO_PSYCHE, MO_CODE, MO_PLASMA, MO_COEUR, MO_VAGUES, MO_NB };
inline const char* const NOMS_MODES[MO_NB] = {"horloge", "meteo", "compagnon", "texte", "image", "eteint", "son", "bille", "dessin",
                                              "feu", "pluie", "couleurs", "etoiles", "psyche", "code", "plasma", "coeur", "vagues"};
inline const char* const LIB_MODES[MO_NB] = {"Horloge", "Météo", "Compagnon", "Texte", "Image", "Éteint", "Son", "Bille", "Dessin",
                                             "Feu", "Pluie", "Couleurs", "Étoiles", "Psyché", "Code", "Plasma", "Cœur", "Vagues"};
inline const uint8_t ORDRE_MODES[MO_NB] = {MO_HORLOGE, MO_METEO, MO_COMPAGNON, MO_TEXTE, MO_IMAGE, MO_DESSIN, MO_SON, MO_BILLE, MO_FEU,
                                           MO_PLUIE, MO_COULEURS, MO_ETOILES, MO_PSYCHE, MO_CODE, MO_PLASMA, MO_COEUR, MO_VAGUES, MO_ETEINT};
#define LED_UUID_ECRIT "0000fa02-0000-1000-8000-00805f9b34fb"
#define LED_UUID_NOTIF "0000fa03-0000-1000-8000-00805f9b34fb"
#define LED_TAMPON 16400      // PNG reçu : 16 Ko au plus ; trame = PNG + 15 octets

// ---- état partagé entre la boucle principale et la tâche Bluetooth (valeurs simples, volatiles)
inline volatile int etat = LE_ARRET;
inline volatile bool voulu = false;            // reconnexion automatique demandée (gardée en mémoire permanente)
inline volatile bool renvoyer = true;          // la tâche demande que l'image courante soit renvoyée (connexion, échec)
inline volatile bool adresseNouvelle = false;  // la tâche a trouvé un écran : la boucle garde son adresse
inline volatile bool oubliFait = false;        // « Oublier » : la boucle efface l'adresse gardée
inline volatile uint32_t nbImages = 0, nbErreurs = 0;      // nbImages : images CONFIRMÉES par l'écran (05 00 02 00 03) ; nbErreurs : images non confirmées
inline volatile uint32_t nbEnvoyees = 0, tConfirme = 0;    // nbEnvoyees : images écrites ; tConfirme : instant de la dernière confirmation (0 = jamais)
inline volatile uint8_t derNotif[8] = {0}; inline volatile uint8_t derNotifN = 0; inline volatile uint32_t nbNotifs = 0;      // dernière notification reçue de l'écran (diagnostic)
inline volatile uint8_t methEnvoi = 0;         // 0 PNG compressé (comme le téléphone) ; 1 PNG brut (ancien) ; 2 compressé + commande de sortie du texte/animation à la poignée de main
inline volatile bool reMain = false;           // la tâche refait la poignée de main (changement de méthode)
inline volatile bool listeConfirmee = false;
inline volatile int lumVoulue = 80;            // 0..100
inline volatile bool lumAEnvoyer = false;
inline char nomEcran[24] = "", adrEcran[20] = "", erreurTxt[48] = "";
inline volatile uint8_t typeAdr = 0;
inline uint8_t mode = MO_HORLOGE;
inline char texteDefil[130] = "BONJOUR"; inline uint32_t couleurTexte = LED_RVB(0, 255, 120);

// ---- appareils vus pendant la dernière recherche (rangés : écrans LED d'abord, puis par force du signal)
struct Vu { char nom[24]; char adr[20]; uint8_t type; int8_t rssi; bool led; };
#define LED_NVUS 10
inline Vu vus[LED_NVUS]; inline volatile int nbVus = 0, nbTotal = -1;      // nbTotal : -1 = jamais cherché
inline volatile bool balayage = false;

// ---- tampons (alloués seulement au premier besoin, de préférence en PSRAM)
inline uint8_t* tampon(size_t n) {
  uint8_t* p = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : (uint8_t*)malloc(n);
}
inline uint8_t *slot = nullptr, *envoi = nullptr, *travail = nullptr;      // slot : image déposée par la boucle ; envoi : copie de travail de la tâche
inline size_t slotN = 0; inline volatile bool slotNouveau = false;
inline SemaphoreHandle_t mtx = nullptr; inline QueueHandle_t file = nullptr; inline EventGroupHandle_t evt = nullptr;
inline TaskHandle_t tache = nullptr;
enum { C_CHERCHER = 1, C_CONNECTER, C_DECO, C_OUBLIER };
struct Cmd { uint8_t t; int16_t v; };

// ---------------------------------------------------------------- Bluetooth : tout se passe dans la tâche
enum { EV_HS1 = 1, EV_HS2 = 2, EV_IMG = 4, EV_LUM = 8, EV_LISTE = 16 };
inline NimBLEClient* cli = nullptr;
inline NimBLERemoteCharacteristic *chW = nullptr, *chN = nullptr;
inline bool avecReponse = false;      // repli : morceaux écrits avec réponse, si l'écran rate des images
inline uint16_t taille = 20;          // taille d'un morceau

inline void surNotif(NimBLERemoteCharacteristic*, uint8_t* d, size_t n, bool) {
  if (!evt || n < 1) return;
  { const size_t k = n < 8 ? n : 8; for (size_t i = 0; i < k; i++) derNotif[i] = d[i]; derNotifN = (uint8_t)k; nbNotifs = nbNotifs + 1; }
  if (n < 4) return;
  if ((d[0] == 0x0C || d[0] == 0x0B) && d[1] == 0 && d[2] == 0x01 && d[3] == 0x80) xEventGroupSetBits(evt, EV_HS1);
  else if (d[0] == 0x08 && d[1] == 0 && d[2] == 0x05 && d[3] == 0x80) xEventGroupSetBits(evt, EV_HS2);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && (d[2] == 0x02 || d[2] == 0x03) && d[3] == 0 && d[4] == 0x03) xEventGroupSetBits(evt, EV_IMG);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x04 && d[3] == 0x80 && d[4] == 0x01) xEventGroupSetBits(evt, EV_LUM);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x08 && d[3] == 0x80 && d[4] == 0x01) xEventGroupSetBits(evt, EV_LISTE);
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
  if (methEnvoi == 2) {      // essai : liste de lecture « emplacement 101 » (l'image directe) pour quitter le texte ou l'animation gardés dans l'écran
    static const uint8_t l[7] = {0x07, 0x00, 0x08, 0x80, 0x01, 0x00, 0x65};
    xEventGroupClearBits(evt, EV_LISTE);
    if (ecrireBle(l, 7, false)) { listeConfirmee = attendre(EV_LISTE, 3000); vTaskDelay(pdMS_TO_TICKS(200)); }
  }
  return true;
}
inline bool envoyerTrame(const uint8_t* t, size_t n) {
  xEventGroupClearBits(evt, EV_IMG);
  nbEnvoyees = nbEnvoyees + 1;
  for (size_t o = 0; o < n; o += taille) {
    size_t k = n - o < taille ? n - o : taille;
    if (!ecrireBle(t + o, k, avecReponse)) return false;
    if (o + k < n) vTaskDelay(pdMS_TO_TICKS(20));
  }
  const bool ok = attendre(EV_IMG, 5000);
  if (ok) { uint32_t m = millis(); tConfirme = m ? m : 1; }
  return ok;
}
inline void envoyerLum() {
  int v = lumVoulue; if (v < 0) v = 0; if (v > 100) v = 100;
  uint8_t c[5] = {0x05, 0x00, 0x04, 0x80, (uint8_t)v};
  lumAEnvoyer = false;
  xEventGroupClearBits(evt, EV_LUM);
  if (ecrireBle(c, 5, avecReponse)) { attendre(EV_LUM, 3000); vTaskDelay(pdMS_TO_TICKS(200)); }
}
inline bool nomEcranOk(const std::string& n) { return n.size() > 8 && n.compare(0, 8, "LED_BLE_") == 0; }
inline bool nomLed(const std::string& n) {      // LED_BLE_..., ou un nom qui contient « LED »
  if (nomEcranOk(n)) return true;
  for (size_t i = 0; i + 2 < n.size(); i++) if ((n[i] | 32) == 'l' && (n[i + 1] | 32) == 'e' && (n[i + 2] | 32) == 'd') return true;
  return false;
}

// demandes en attente (posées par la file de commandes, lues seulement par la tâche)
inline bool pScan = false, pDeco = false, pOubli = false; inline int pCo = -2;      // pCo : -2 aucune, -1 le meilleur écran, sinon le numéro dans la liste
inline void traiterCmds(bool bloquer) {
  Cmd c; TickType_t w = bloquer ? pdMS_TO_TICKS(100) : 0;
  while (xQueueReceive(file, &c, w) == pdTRUE) {
    w = 0;
    if (c.t == C_CHERCHER) pScan = true;
    else if (c.t == C_CONNECTER) pCo = c.v;
    else if (c.t == C_DECO) { pDeco = true; pCo = -2; }
    else if (c.t == C_OUBLIER) { pOubli = true; pCo = -2; }
  }
}
inline bool enAttente() { return pScan || pDeco || pOubli || pCo != -2 || pauseMaj; }
// pause découpée en tranches : une demande l'interrompt
inline void pause(uint32_t ms) { uint32_t fin = millis() + ms; while ((int32_t)(fin - millis()) > 0 && !enAttente()) traiterCmds(true); }

inline volatile bool pauseMaj = false, bleArrete = false;      // 3.1.65 : mise à jour par Wi-Fi en cours : le Bluetooth est coupé pour libérer la mémoire (rien n'est effacé des réglages)
inline bool bleInit = false;
inline bool initBle() {
  bool& ok = bleInit; if (ok) return true;
  if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 40000) { strcpy(erreurTxt, "Mémoire insuffisante"); return false; }
  if (!NimBLEDevice::init("")) { strcpy(erreurTxt, "Bluetooth impossible"); return false; }
  NimBLEDevice::setMTU(512);
  ok = true; erreurTxt[0] = 0; return true;
}

// recherche de 6 secondes : tous les appareils vus sont gardés (les 10 premiers)
inline void balayer() {
  balayage = true;
  NimBLEScan* sc = NimBLEDevice::getScan();
  sc->setActiveScan(true); sc->setInterval(100); sc->setWindow(90);
  NimBLEScanResults r = sc->getResults(6000, false);
  static Vu tmp[LED_NVUS]; int n = 0; const int tot = r.getCount();
  for (int i = 0; i < tot; i++) {
    const NimBLEAdvertisedDevice* d = r.getDevice(i); if (!d) continue;
    Vu v; std::string nm = d->getName(), ad = d->getAddress().toString();
    v.led = nomLed(nm); int rs = d->getRSSI(); v.rssi = (int8_t)(rs < -127 ? -127 : (rs > 0 ? 0 : rs)); v.type = d->getAddress().getType();
    if (nm.empty()) snprintf(v.nom, sizeof(v.nom), "sans nom %s", ad.size() > 9 ? ad.c_str() + 9 : ad.c_str()); else { strncpy(v.nom, nm.c_str(), sizeof(v.nom) - 1); v.nom[sizeof(v.nom) - 1] = 0; }
    strncpy(v.adr, ad.c_str(), sizeof(v.adr) - 1); v.adr[sizeof(v.adr) - 1] = 0;
    const int note = (v.led ? 1000 : 0) + v.rssi;
    int pos = n; while (pos > 0 && ((tmp[pos - 1].led ? 1000 : 0) + tmp[pos - 1].rssi) < note) pos--;
    if (pos >= LED_NVUS) continue;
    int fin = n < LED_NVUS ? n : LED_NVUS - 1; for (int j = fin; j > pos; j--) tmp[j] = tmp[j - 1];
    tmp[pos] = v; if (n < LED_NVUS) n++;
  }
  sc->clearResults();
  if (xSemaphoreTake(mtx, pdMS_TO_TICKS(500)) == pdTRUE) { memcpy(vus, tmp, sizeof(Vu) * n); nbVus = n; nbTotal = tot; xSemaphoreGive(mtx); }
  balayage = false;
}
inline int meilleurEcran() { for (int i = 0; i < nbVus; i++) if (vus[i].led) return i; return -1; }

inline bool connecterA(const NimBLEAddress& adr, const char* nom) {
  etat = LE_CONNEXION;
  if (!cli) { cli = NimBLEDevice::createClient(); if (!cli) { strcpy(erreurTxt, "Mémoire insuffisante"); etat = LE_INTROUVABLE; return false; } cli->setConnectTimeout(8000); }
  if (cli->isConnected()) cli->disconnect();
  if (!cli->connect(adr)) { strcpy(erreurTxt, "Connexion refusée par l'appareil"); etat = LE_INTROUVABLE; return false; }
  chW = chN = nullptr;
  NimBLEUUID uW(LED_UUID_ECRIT), uN(LED_UUID_NOTIF);
  const std::vector<NimBLERemoteService*>& sv = cli->getServices(true);
  for (NimBLERemoteService* s : sv) { if (!chW) chW = s->getCharacteristic(uW); if (!chN) chN = s->getCharacteristic(uN); }
  if (!chW || !chN || !chN->subscribe(true, surNotif, true)) { strcpy(erreurTxt, "Cet appareil n'est pas un écran LED"); cli->disconnect(); chW = chN = nullptr; etat = LE_INTROUVABLE; return false; }
  uint16_t mtu = cli->getMTU(); taille = mtu > 23 ? (uint16_t)(mtu - 3) : 20; if (taille > 509) taille = 509;
  if (!poigneeDeMain()) { strcpy(erreurTxt, "L'écran ne répond pas"); cli->disconnect(); etat = LE_INTROUVABLE; return false; }
  strncpy(nomEcran, nom, sizeof(nomEcran) - 1); nomEcran[sizeof(nomEcran) - 1] = 0;
  std::string as = adr.toString(); strncpy(adrEcran, as.c_str(), sizeof(adrEcran) - 1); adrEcran[sizeof(adrEcran) - 1] = 0;
  typeAdr = adr.getType(); adresseNouvelle = true;
  erreurTxt[0] = 0; lumAEnvoyer = true; renvoyer = true; etat = LE_CONNECTE;
  return true;
}
inline bool connecterVu(int k) { if (k < 0 || k >= nbVus) return false; Vu v = vus[k]; return connecterA(NimBLEAddress(std::string(v.adr), v.type), v.nom); }
// reconnexion automatique : l'écran gardé (deux essais), sinon une recherche d'écran par le nom
inline bool seConnecter(int& echecsDirects) {
  etat = LE_CHERCHE;
  if (adrEcran[0] && echecsDirects < 2) {
    char nom[24]; strncpy(nom, nomEcran, sizeof(nom)); nom[sizeof(nom) - 1] = 0;
    if (connecterA(NimBLEAddress(std::string(adrEcran), typeAdr), nom)) { echecsDirects = 0; return true; }
    echecsDirects++; return false;
  }
  balayer(); echecsDirects = 0;
  const int k = meilleurEcran();
  if (k < 0) { strcpy(erreurTxt, "Écran introuvable"); etat = LE_INTROUVABLE; return false; }
  return connecterVu(k);
}

inline void tacheBle(void*) {
  int echecsDirects = 0, echecsImg = 0; uint32_t attente = 2000, dernierImg = 0;
  for (;;) {
    if (pauseMaj) {      // mise à jour Wi-Fi : on rend toute la mémoire du Bluetooth, puis on attend la fin
      if (bleInit) {
        if (cli && cli->isConnected()) { cli->disconnect(); vTaskDelay(pdMS_TO_TICKS(300)); }
        NimBLEDevice::deinit(true); bleInit = false; cli = nullptr; chW = chN = nullptr; etat = LE_ARRET; renvoyer = true;
      }
      bleArrete = true; vTaskDelay(pdMS_TO_TICKS(200)); continue;
    }
    bleArrete = false;
    traiterCmds(false);
    if (!initBle()) { etat = LE_INTROUVABLE; pause(30000); pScan = false; pCo = -2; continue; }
    const bool co = cli && cli->isConnected();
    if (!co && etat == LE_CONNECTE) { etat = voulu ? LE_CHERCHE : LE_ARRET; renvoyer = true; }
    if (pOubli || pDeco) {
      const bool oubli = pOubli; pOubli = pDeco = false;
      if (co) cli->disconnect();
      if (oubli) { adrEcran[0] = 0; nomEcran[0] = 0; oubliFait = true; }
      etat = LE_ARRET; erreurTxt[0] = 0; continue;
    }
    if (pScan) { pScan = false; erreurTxt[0] = 0; balayer(); continue; }
    if (pCo != -2) {
      int k = pCo; pCo = -2; erreurTxt[0] = 0;
      if (k < 0 || k >= nbVus) { if (meilleurEcran() < 0) { etat = LE_CHERCHE; balayer(); } k = meilleurEcran(); }
      if (k < 0) { strcpy(erreurTxt, "Aucun écran LED trouvé"); etat = LE_INTROUVABLE; continue; }
      if (connecterVu(k)) { attente = 2000; echecsImg = 0; dernierImg = 0; echecsDirects = 0; }
      continue;
    }
    if (!co) {
      if (!voulu) { if (etat != LE_INTROUVABLE) etat = LE_ARRET; traiterCmds(true); continue; }
      if (seConnecter(echecsDirects)) { attente = 2000; echecsImg = 0; dernierImg = 0; continue; }
      nbErreurs = nbErreurs + 1;
      pause(attente); if (attente < 300000u) attente *= 2; if (attente > 300000u) attente = 300000u;      // pauses croissantes : 2 s, 4 s ... 5 min
      continue;
    }
    if (reMain) { reMain = false; poigneeDeMain(); }
    if (lumAEnvoyer) envoyerLum();
    if (slotNouveau && millis() - dernierImg >= 450) {
      size_t n = 0;
      if (xSemaphoreTake(mtx, pdMS_TO_TICKS(50)) == pdTRUE) { n = slotN; if (n && n <= LED_TAMPON) memcpy(envoi, slot, n); slotNouveau = false; xSemaphoreGive(mtx); }
      if (n && n <= LED_TAMPON) {
        bool ok = envoyerTrame(envoi, n);
        if (!ok) { ok = poigneeDeMain() && envoyerTrame(envoi, n); }      // une fois de plus, après une nouvelle poignée de main
        dernierImg = millis();
        if (ok) { nbImages = nbImages + 1; echecsImg = 0; vTaskDelay(pdMS_TO_TICKS(120)); }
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
inline M5Canvas* apercu = nullptr;      // 32x32 : aperçu agrandi sur la page, et décodage des images reçues
inline uint8_t* fbRecu = nullptr;       // dernière image reçue (3072 octets)
inline bool recuValide = false;
inline uint32_t crcDepose = 0; inline bool rafraichir = true;
inline uint32_t tImage = 0; inline int decal = 0; inline int cleMinute = -1, cleMeteo = -1000;
inline int evType = EVL_AUCUN; inline uint32_t evFin = 0;
inline uint32_t sauveLe = 0; inline bool initFait = false;
inline bool dessinSale = true;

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
// 3.1.65 : coupe (on = true) ou relance (on = false) le Bluetooth pendant une mise à jour par Wi-Fi ; attend au plus 12 s que ce soit fait
inline void pauserPourMaj(bool on) {
  pauseMaj = on;
  if (!on) { bleArrete = false; return; }
  if (!tache) { bleArrete = true; return; }
  for (int i = 0; i < 120 && !bleArrete; i++) vTaskDelay(pdMS_TO_TICKS(100));
}
inline void activer() { if (!voulu) { voulu = true; prefs.putBool("ledon", true); } demarrerTache(); }
inline void commande(uint8_t t, int v = 0) { if (!file) return; Cmd c = {t, (int16_t)v}; xQueueSend(file, &c, 0); }
inline void chercherListe() { demarrerTache(); commande(C_CHERCHER); }                // la liste seulement
inline void connecter(int k = -1) { activer(); commande(C_CONNECTER, k); }            // l'appareil n° k de la liste, ou le meilleur écran
inline void chercher() { connecter(-1); }                                             // ancienne commande « chercher » (PC, téléphone) : trouve et se connecte
inline void deconnecter() { if (voulu) { voulu = false; prefs.putBool("ledon", false); } if (tache) commande(C_DECO); else etat = LE_ARRET; }
inline void oublier() { if (voulu) { voulu = false; prefs.putBool("ledon", false); } if (tache) commande(C_OUBLIER); else { adrEcran[0] = 0; nomEcran[0] = 0; oubliFait = true; } }

inline void majApercu() {      // recopie l'image courante dans le petit écran du Core2
  if (!apercu) return;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { const uint8_t* p = fb + (y * 32 + x) * 3; apercu->drawPixel(x, y, apercu->color565(p[0], p[1], p[2])); }
}
// l'image du tampon fb est prête : aperçu, puis dépôt pour la tâche (jamais deux fois la même)
inline void publier() {
  majApercu();
  if (!slot || etat != LE_CONNECTE) return;
  static uint8_t* png = nullptr; static uint8_t* trav = nullptr;      // en mémoire externe (jamais en mémoire rapide fixe)
  if (!png) { png = tampon(LED_PNG_TAILLE); trav = tampon(LED_PNG_TRAVAIL); }
  if (!png || !trav) return;
  size_t n = pngDepuis(fb, png, methEnvoi != 1, trav); uint32_t c = crc32(png, n);
  if (c == crcDepose && !renvoyer) return;
  renvoyer = false; crcDepose = c;
  if (xSemaphoreTake(mtx, 0) != pdTRUE) { crcDepose = 0; renvoyer = true; return; }      // la tâche copie : on réessaiera au prochain tour
  slotN = trameDepuis(png, n, slot); slotNouveau = true; xSemaphoreGive(mtx);
}
inline void fixerMode(int m) {
  if (m < 0 || m >= MO_NB) return;
  mode = (uint8_t)m; rafraichir = true; decal = 0; cleMinute = -1; cleMeteo = -1000; dessinSale = true; sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1;
}
inline void fixerMethode(int m) { methEnvoi = (uint8_t)(((m % 3) + 3) % 3); prefs.putUChar("ledme", methEnvoi); renvoyer = true; crcDepose = 0; reMain = true; }
inline void fixerLum(int v) { if (v < 0) v = 0; if (v > 100) v = 100; lumVoulue = v; lumAEnvoyer = true; sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1; }
inline void evenement(int e) { evType = e; evFin = millis() + 3000; if (mode == MO_COMPAGNON) rafraichir = true; }
inline int humeurActuelle() {
  int a = (int)P.attitude; if (a < 0 || a > 12) a = 0;
  if (a == HU_NORMALE && P.energie < 12) return HU_SOMMEIL;
  if (a == HU_NORMALE && P.faim > 85) return HU_AFFAME;
  return a;
}

// image reçue (PNG 32x32 de n'importe quel type) : on la décode puis on la renvoie en PNG simple
inline void depuisApercu() {      // l'aperçu 32x32 (où l'on vient de dessiner une image) devient l'image reçue
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    uint16_t c = apercu->readPixel(x, y); uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31, *p = fbRecu + (y * 32 + x) * 3;
    p[0] = (uint8_t)((r << 3) | (r >> 2)); p[1] = (uint8_t)((g << 2) | (g >> 4)); p[2] = (uint8_t)((b << 3) | (b >> 2));
  }
  recuValide = true;
}
inline const char* afficherPng(const uint8_t* d, size_t n) {
  if (n < 33 || memcmp(d, "\x89PNG\r\n\x1a\n", 8) != 0) return "Ce n'est pas un PNG";
  uint32_t w = ((uint32_t)d[16] << 24) | ((uint32_t)d[17] << 16) | ((uint32_t)d[18] << 8) | d[19];
  uint32_t h = ((uint32_t)d[20] << 24) | ((uint32_t)d[21] << 16) | ((uint32_t)d[22] << 8) | d[23];
  if (w != 32 || h != 32) return "Le PNG doit faire 32 x 32 points";
  if (!preparer() || !apercu) return "Mémoire insuffisante";
  apercu->fillScreen(0);
  if (!apercu->drawPng(d, (uint32_t)n, 0, 0)) return "PNG illisible";
  depuisApercu(); activer(); fixerMode(MO_IMAGE); return nullptr;
}
inline const char* afficherRvb(const uint8_t* d, size_t n) {
  if (n != 3072) return "Il faut 3072 octets (32 x 32 x 3)";
  if (!preparer()) return "Mémoire insuffisante";
  memcpy(fbRecu, d, 3072); recuValide = true; activer(); fixerMode(MO_IMAGE); return nullptr;
}

inline float niveauMicro() { float v = log10f(1.0f + W.niveauSon) / 3.9f; return v < 0 ? 0 : (v > 1 ? 1 : v); }      // 0 à 1 (environ 8000 = 1)
inline void rendre() {      // fabrique l'image du mode courant dans fb, puis la publie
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
    case MO_COMPAGNON: {      // le personnage affiché sur le Core2 (Bulle, Enclume, Savant, Nano), avec son humeur et ses réactions
      if (m - tImage < 500 && !rafraichir) return; rafraichir = false;
      if (evType != EVL_AUCUN && (int32_t)(m - evFin) > 0) evType = EVL_AUCUN;
      rendrePerso(FA.forme, (int)phase(), humeurActuelle(), m, evType, LED_RVB(FA.r, FA.g, FA.b)); break; }
    case MO_TEXTE: {
      int w = largTexte(texteDefil, 2);
      if (w <= 32) { if (!rafraichir) return; rafraichir = false; }
      else { if (m - tImage < 500 && !rafraichir) return; rafraichir = false; decal += 8; if (decal > w + 32) decal = 0; }
      rendreDefil(texteDefil, couleurTexte, decal); break; }
    case MO_IMAGE: {
      if (!rafraichir) return; rafraichir = false;
      if (recuValide && fbRecu) memcpy(fb, fbRecu, 3072); else rendreMot("IMAGE", LED_RVB(160, 160, 200)); break; }
    case MO_DESSIN: {
      if (!dessinSale && !rafraichir) return; if (m - tImage < 300 && !rafraichir) return; dessinSale = false; rafraichir = false;
      rendreDessin(); break; }
    case MO_SON: { if (m - tImage < 450 && !rafraichir) return; rafraichir = false; rendreSon(niveauMicro()); break; }
    case MO_BILLE: { if (m - tImage < 450 && !rafraichir) return; rafraichir = false; rendreBille(-ax, -ay, m); break; }
    case MO_ETEINT: { if (!rafraichir) return; rafraichir = false; effacer(0); break; }
    default: { if (m - tImage < 480 && !rafraichir) return; rafraichir = false; rendreAnim(mode - MO_FEU, m); break; }      // animations
  }
  tImage = m; publier();
}

inline void sauverDessin(int s) { uint8_t b[512]; paquer(b); char k[8]; snprintf(k, sizeof(k), "ledd%d", s); prefs.putBytes(k, b, 512); }
inline bool chargerDessin(int s) { uint8_t b[512]; char k[8]; snprintf(k, sizeof(k), "ledd%d", s); if (prefs.getBytes(k, b, 512) != 512) return false; depaquer(b); dessinSale = true; return true; }
inline bool dessinGarde(int s) { char k[8]; snprintf(k, sizeof(k), "ledd%d", s); return prefs.isKey(k); }
bool sdGarderBmp(const uint8_t* rvb);      // carte_sd.h : copie du dessin sur la carte SD (si elle est là)

inline uint8_t onglet = 255;      // page « Écran LED » : 0 Liaison, 1 Modes, 2 Dessin (255 = pas encore choisi)
// appelée à chaque tour de la boucle : ne fait rien tant que l'écran LED n'est ni demandé ni affiché sur le Core2
inline void tick() {
  if (!initFait) return;
  const uint32_t m = millis();
  if (adresseNouvelle) { adresseNouvelle = false; prefs.putString("ledad", adrEcran); prefs.putString("ledno", nomEcran); prefs.putUChar("ledat", typeAdr); }
  if (oubliFait) { oubliFait = false; prefs.remove("ledad"); prefs.remove("ledno"); prefs.remove("ledat"); }
  if (sauveLe && (int32_t)(m - sauveLe) > 0) { sauveLe = 0; prefs.putUChar("ledmo", mode); prefs.putUChar("ledlu", (uint8_t)lumVoulue); if (mode == MO_DESSIN) sauverDessin(0); }
  if (etat != LE_CONNECTE && page != 36) return;
  static uint32_t t0 = 0; if (m - t0 < 100) return; t0 = m;
  if (!apercu) preparer();
  if (renvoyer && etat == LE_CONNECTE) { renvoyer = false; crcDepose = 0; rafraichir = true; }
  rendre();
}

// ---------------------------------------------------------------- commandes (USB série et Wi-Fi)
inline void jsonEtat(char* o, size_t n) {
  char hexNotif[28]; hexNotif[0] = 0; { const uint8_t k = derNotifN; for (uint8_t i = 0; i < k && i < 8; i++) snprintf(hexNotif + strlen(hexNotif), sizeof(hexNotif) - strlen(hexNotif), "%s%02x", i ? " " : "", (unsigned)derNotif[i]); }
  const char* e = etat == LE_CONNECTE ? "connecte" : (etat == LE_ARRET ? "arret" : (etat == LE_INTROUVABLE ? "introuvable" : "cherche"));
  snprintf(o, n, "{\"connecte\":%s,\"etat\":\"%s\",\"nom\":\"%s\",\"adresse\":\"%s\",\"taille\":\"32x32\",\"mode\":\"%s\",\"lum\":%d,\"images\":%u,\"envoyees\":%u,\"erreurs\":%u,\"confirme_il_y_a_ms\":%ld,\"methode\":%d,\"liste_confirmee\":%s,\"derniere_notif\":\"%s\",\"version\":\"3\"}",
           etat == LE_CONNECTE ? "true" : "false", e, nomEcran, adrEcran, NOMS_MODES[mode], (int)lumVoulue, (unsigned)nbImages, (unsigned)nbEnvoyees, (unsigned)nbErreurs,
           tConfirme ? (long)(millis() - tConfirme) : -1L, (int)methEnvoi, listeConfirmee ? "true" : "false", hexNotif);
}
inline int indexMode(const char* s) {
  char b[16]; size_t i = 0; for (; s[i] && s[i] != ' ' && i < 15; i++) b[i] = (char)tolower((unsigned char)s[i]); b[i] = 0;
  if (!strcmp(b, "météo")) return MO_METEO;
  if (!strcmp(b, "éteint")) return MO_ETEINT;
  if (!strcmp(b, "étoiles")) return MO_ETOILES;
  if (!strcmp(b, "psyché")) return MO_PSYCHE;
  if (!strcmp(b, "cœur")) return MO_COEUR;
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
  if (!strcmp(mot, "DECO")) { deconnecter(); return true; }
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
  methEnvoi = prefs.getUChar("ledme", 0); if (methEnvoi > 2) methEnvoi = 0;
  String a = prefs.getString("ledad", ""), n = prefs.getString("ledno", "");
  strncpy(adrEcran, a.c_str(), sizeof(adrEcran) - 1); strncpy(nomEcran, n.c_str(), sizeof(nomEcran) - 1); typeAdr = prefs.getUChar("ledat", 0);
  Serial.end(); Serial.setRxBufferSize(8192); Serial.begin(115200);      // la liaison série reçoit jusqu'à 8 Ko par ligne : tampon agrandi
  { uint8_t b[512]; if (prefs.getBytes("ledd0", b, 512) == 512) depaquer(b); }      // le dessin en cours (gardé tout seul)
  initFait = true;
  if (voulu) demarrerTache();
}

// ---------------------------------------------------------------- page « Écran LED » (page 36) : onglets Liaison, Modes, Dessin
inline Vu vusUI[LED_NVUS]; inline int nbVusUI = 0, nbTotalUI = -1, selUI = -1;
inline uint8_t coulDessin = 1; inline bool gomme = false, remplir = false, garder = false;
inline const char* const TEXTES_PRETS[6] = {"BONJOUR", "BIENVENUE", "JE T'AIME", "SILENCE SVP", "OCCUPÉ", "BONNE NUIT"};
inline uint8_t texteChoisi = 0;
inline void ecrireLignes(const char* t, int x, int y, int w, int maxL) {      // texte coupé en lignes (police 12)
  String s(t); int l = 0;
  while (s.length() && l < maxL) {
    int fin = s.length();
    if (cv.textWidth(s) > w) { fin = 0; for (int i = 1; i <= (int)s.length(); i++) { if (i == (int)s.length() || s[i] == ' ') { if (cv.textWidth(s.substring(0, i)) <= w) fin = i; else break; } } if (fin == 0) fin = s.length() / 2; }
    cv.drawString(s.substring(0, fin), x, y + l * 15); s = s.substring(fin); s.trim(); l++;
  }
}
inline void bouton(int x, int y, int w, int h, const char* lib, uint16_t fond, bool actif = false, const lgfx::IFont* f = &fonts::lgfxJapanGothic_16) {
  cv.fillRoundRect(x, y, w, h, 7, fond); if (actif) cv.drawRoundRect(x, y, w, h, 7, C(255, 255, 255));
  cv.setFont(f); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(lib, x + w / 2, y + h / 2 + 1); cv.setTextDatum(top_left);
}
inline const char* const ONGLETS[4] = {"Liaison", "Modes", "Dessin", "Retour"};
inline void pageLiaison() {
  const uint16_t gris = C(150, 160, 210);
  if (mtx && xSemaphoreTake(mtx, 0) == pdTRUE) { memcpy(vusUI, vus, sizeof(vus)); nbVusUI = nbVus; nbTotalUI = nbTotal; xSemaphoreGive(mtx); }
  if (selUI >= nbVusUI) selUI = -1;
  const char* e; uint16_t ce; char b[80];
  if (balayage) { e = "Je cherche autour (6 s)..."; ce = C(255, 210, 110); }
  else switch (etat) {
    case LE_CONNECTE: snprintf(b, sizeof(b), "Connecté : %s", nomEcran); e = b; ce = C(120, 255, 150); break;
    case LE_CHERCHE: e = "Je cherche l'écran..."; ce = C(255, 210, 110); break;
    case LE_CONNEXION: e = "Connexion en cours..."; ce = C(255, 210, 110); break;
    case LE_INTROUVABLE: e = "Pas connecté"; ce = C(255, 130, 110); break;
    default: e = adrEcran[0] ? "Déconnecté" : "Aucun écran choisi"; ce = gris; break;
  }
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(ce); cv.drawString(e, 6, 50);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(gris);
  String msg;
  if (balayage) msg = "Garde l'écran LED allumé, près du Core2.";
  else if (etat == LE_CONNECTE) msg = "C'est bon ! Va dans Modes pour choisir ce qui s'affiche.";
  else if (erreurTxt[0] && etat == LE_INTROUVABLE) msg = String(erreurTxt) + ". Ferme les applis de l'écran sur le téléphone, puis réessaie.";
  else if (nbTotalUI == 0) msg = "Le Core2 ne voit aucun appareil Bluetooth. Redémarre-le, puis Chercher.";
  else if (nbTotalUI > 0 && (nbVusUI == 0 || !vusUI[0].led)) { snprintf(b, sizeof(b), "Je vois %d appareils, aucun écran LED.", (int)nbTotalUI); msg = String(b) + " Ferme les applis Écran LED et d'origine du téléphone (elles le gardent), débranche et rebranche l'écran, puis Chercher."; }
  else if (nbVusUI > 0) msg = "Touche ton écran dans la liste, puis Se connecter.";
  else msg = adrEcran[0] ? String("Écran gardé : ") + nomEcran + ". Se connecter pour le reprendre." : String("Touche Chercher : je liste tout ce que je vois.");
  cv.setTextColor(etat == LE_INTROUVABLE ? C(255, 170, 130) : gris); ecrireLignes(msg.c_str(), 6, 70, 308, 2);
  cv.drawRect(4, 102, 202, 134, C(60, 70, 120));
  if (!nbVusUI) { cv.setTextColor(C(110, 115, 150)); cv.drawString(nbTotalUI < 0 ? "La liste apparaît ici" : "Rien de trouvé", 12, 112); }
  for (int i = 0; i < nbVusUI && i < 6; i++) {
    const Vu& v = vusUI[i]; const int y = 104 + i * 22; const bool s = (i == selUI) || (selUI < 0 && v.led && i == 0);
    if (s) cv.fillRoundRect(6, y, 198, 20, 5, C(40, 110, 80));
    cv.setTextColor(v.led ? C(140, 255, 170) : C(220, 225, 240)); String n = v.nom; if (n.length() > 20) n = n.substring(0, 20); cv.drawString(n, 10, y + 4);
    const int barres = v.rssi > -60 ? 4 : (v.rssi > -70 ? 3 : (v.rssi > -80 ? 2 : 1));
    for (int k = 0; k < 4; k++) cv.fillRect(178 + k * 6, y + 15 - k * 3 - 3, 4, k * 3 + 3, k < barres ? C(120, 230, 255) : C(50, 55, 80));
  }
  bouton(212, 102, 104, 30, "Chercher", C(52, 56, 96));
  bouton(212, 136, 104, 30, "Se connecter", C(40, 140, 80));
  bouton(212, 170, 104, 30, "Déconnecter", C(90, 70, 50));
  bouton(212, 204, 104, 30, "Oublier", C(100, 45, 55));
}
inline void pageModes() {
  const uint16_t gris = C(150, 160, 210);
  if (apercu) { cv.fillRect(4, 48, 98, 98, C(20, 22, 40)); apercu->pushRotateZoom(&cv, 53, 97, 0.0f, 3.0f, 3.0f); }
  cv.drawRect(4, 48, 98, 98, C(0, 230, 255));
  bouton(4, 150, 30, 28, "-", C(52, 56, 96), false, &fonts::lgfxJapanGothic_24); bouton(72, 150, 30, 28, "+", C(52, 56, 96), false, &fonts::lgfxJapanGothic_24);
  char b[40]; snprintf(b, sizeof(b), "Lum. %d %%", (int)lumVoulue); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(b, 53, 164); cv.setTextDatum(top_left);
  { static const char* const LM[3] = {"Envoi compressé", "Envoi brut", "Envoi + sortie"}; bouton(4, 181, 98, 20, LM[methEnvoi > 2 ? 0 : methEnvoi], C(80, 60, 120), false, &fonts::lgfxJapanGothic_12); }
  cv.setFont(&fonts::lgfxJapanGothic_12);
  if (etat == LE_CONNECTE) {
    snprintf(b, sizeof(b), "Confirmées %u / %u", (unsigned)nbImages, (unsigned)nbEnvoyees); cv.setTextColor(gris); cv.drawString(b, 6, 205);
    const uint32_t tc = tConfirme;
    if (tc) { const uint32_t s = (millis() - tc) / 1000; if (s < 100) snprintf(b, sizeof(b), "Dernière : il y a %u s", (unsigned)s); else snprintf(b, sizeof(b), "Dernière : il y a %u min", (unsigned)(s / 60)); cv.setTextColor(C(120, 255, 150)); }
    else { snprintf(b, sizeof(b), "AUCUNE confirmation"); cv.setTextColor(C(255, 130, 110)); }
    cv.drawString(b, 6, 220);
  } else { cv.setTextColor(C(255, 150, 120)); cv.drawString("Pas connecté :", 6, 205); cv.drawString("onglet Liaison", 6, 220); }
  for (int k = 0; k < MO_NB; k++) {
    const int md = ORDRE_MODES[k], x = 106 + (k % 3) * 70, y = 48 + (k / 3) * 31;
    const char* lib = (md == MO_TEXTE && mode == MO_TEXTE) ? "Texte >" : LIB_MODES[md];
    bouton(x, y, 66, 28, lib, mode == md ? C(40, 150, 90) : (md >= MO_FEU && md != MO_ETEINT ? C(70, 50, 100) : C(52, 56, 96)), mode == md, &fonts::lgfxJapanGothic_12);
  }
}
inline void pageDessin() {
  for (int i = 0; i < 1024; i++) { uint32_t c = PAL16[dessin[i] & 15]; cv.fillRect(4 + (i % 32) * 5, 48 + (i / 32) * 5, 5, 5, cv.color565((c >> 16) & 255, (c >> 8) & 255, c & 255)); }
  cv.drawRect(3, 47, 162, 162, C(0, 230, 255));
  for (int k = 0; k < 16; k++) {
    const int x = 170 + (k % 4) * 37, y = 48 + (k / 4) * 22; uint32_t c = PAL16[k];
    cv.fillRoundRect(x, y, 34, 20, 4, cv.color565((c >> 16) & 255, (c >> 8) & 255, c & 255));
    if (k == coulDessin && !gomme) { cv.drawRoundRect(x - 1, y - 1, 36, 22, 4, C(255, 255, 255)); cv.drawRoundRect(x, y, 34, 20, 4, C(0, 0, 0)); }
  }
  bouton(170, 140, 70, 26, "Gomme", gomme ? C(40, 150, 90) : C(52, 56, 96), gomme, &fonts::lgfxJapanGothic_12);
  bouton(244, 140, 70, 26, "Effacer", C(100, 45, 55), false, &fonts::lgfxJapanGothic_12);
  bouton(170, 170, 70, 26, "Remplir", remplir ? C(40, 150, 90) : C(52, 56, 96), remplir, &fonts::lgfxJapanGothic_12);
  bouton(244, 170, 70, 26, "Garder", garder ? C(200, 140, 40) : C(52, 56, 96), garder, &fonts::lgfxJapanGothic_12);
  for (int s = 1; s <= 4; s++) { char b[4]; snprintf(b, sizeof(b), "%d", s); bouton(170 + (s - 1) * 37, 200, 34, 24, b, dessinGarde(s) ? C(40, 110, 140) : C(36, 38, 60), false, &fonts::lgfxJapanGothic_16); }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210));
  cv.drawString(garder ? "Touche 1 à 4 pour garder" : "1 à 4 : ouvrir un dessin", 170, 226);
}
inline void dessinerPage() {
  if (onglet == 255) onglet = (etat == LE_CONNECTE || adrEcran[0]) ? 1 : 0;
  cadrePage("Écran LED");
  for (int k = 0; k < 4; k++) bouton(4 + k * 79, 25, 75, 20, ONGLETS[k], (k == onglet) ? C(0, 120, 160) : (k == 3 ? C(70, 40, 60) : C(36, 40, 76)), k == onglet, &fonts::lgfxJapanGothic_12);
  if (onglet == 0) pageLiaison(); else if (onglet == 1) pageModes(); else pageDessin();
  pousser();
}
inline void toucherDessin(const m5::touch_detail_t& t) {
  const int x = t.x, y = t.y;
  if (x >= 4 && x < 164 && y >= 48 && y < 208 && (t.isPressed() || t.wasPressed())) {
    const int gx = (x - 4) / 5, gy = (y - 48) / 5; const uint8_t c = gomme ? 0 : coulDessin;
    if (remplir) { if (t.wasPressed()) remplirDessin(gx, gy, c); }
    else { dessin[gy * 32 + gx] = c; }
    dessinSale = true; if (mode != MO_DESSIN) fixerMode(MO_DESSIN); sauveLe = millis() + 3000; if (!sauveLe) sauveLe = 1;
    return;
  }
  if (!t.wasPressed()) return;
  if (x >= 170 && y >= 48 && y < 136) { int k = ((x - 170) / 37) + ((y - 48) / 22) * 4; if (k >= 0 && k < 16) { coulDessin = (uint8_t)k; gomme = false; bip(800, 20); } return; }
  if (y >= 140 && y < 166) { if (x >= 170 && x < 240) gomme = !gomme; else if (x >= 244) { memset(dessin, 0, sizeof(dessin)); dessinSale = true; } bip(700, 30); return; }
  if (y >= 170 && y < 196) { if (x >= 170 && x < 240) remplir = !remplir; else if (x >= 244) garder = !garder; bip(700, 30); return; }
  if (y >= 200 && y < 224 && x >= 170) {
    int s = (x - 170) / 37 + 1; if (s < 1 || s > 4) return;
    if (garder) { sauverDessin(s); rendreDessin(); sdGarderBmp(fb); garder = false; bip(1200, 60); }
    else if (chargerDessin(s)) { if (mode != MO_DESSIN) fixerMode(MO_DESSIN); bip(900, 40); } else bip(300, 60);
  }
}
inline void toucher(const m5::touch_detail_t& t) {
  if (onglet == 2 && t.y >= 46) { toucherDessin(t); return; }
  if (!t.wasPressed()) return;
  const int x = t.x, y = t.y;
  if (y >= 22 && y < 46) { int k = (x - 4) / 79; if (k < 0) k = 0; if (k > 3) k = 3; if (k == 3) page = 6; else onglet = (uint8_t)k; bip(700, 30); return; }
  if (onglet == 0) {
    if (x >= 212) {
      if (y >= 102 && y < 132) { selUI = -1; chercherListe(); }
      else if (y >= 136 && y < 166) { int k = selUI; if (k < 0 && nbVusUI > 0 && vusUI[0].led) k = 0; connecter(k); }
      else if (y >= 170 && y < 200) deconnecter();
      else if (y >= 204) { oublier(); selUI = -1; }
      bip(700, 40); return;
    }
    if (x < 206 && y >= 104 && y < 236) { int i = (y - 104) / 22; if (i < nbVusUI) { selUI = i; bip(800, 20); } }
    return;
  }
  // onglet Modes
  if (y >= 150 && y < 178) {
    if (x >= 4 && x < 34) { fixerLum(lumVoulue - 10); bip(600, 30); }
    else if (x >= 72 && x < 102) { fixerLum(lumVoulue + 10); bip(800, 30); }
    if (x < 104) return;
  }
  if (x < 104 && y >= 181 && y < 202) { fixerMethode(methEnvoi + 1); bip(900, 40); return; }
  if (x >= 106 && y >= 48) {
    int k = ((x - 106) / 70) + ((y - 48) / 31) * 3; if (k < 0 || k >= MO_NB || (x - 106) % 70 > 66) return;
    const int md = ORDRE_MODES[k];
    if (md == MO_TEXTE && mode == MO_TEXTE) { texteChoisi = (uint8_t)((texteChoisi + 1) % 6); fixerTexte(TEXTES_PRETS[texteChoisi], teinte(texteChoisi / 6.0f, 0.9f, 1.0f)); }
    else { if (etat == LE_CONNECTE || adrEcran[0]) activer(); fixerMode(md); }
    bip(700, 40);
  }
}

}  // namespace led
#endif  // LED_HOTE
