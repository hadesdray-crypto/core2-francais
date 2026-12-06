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
  {'"', "#.#|#.#|...|...|...|...|..."},
  {'*', "...|#.#|.#.|###|.#.|#.#|..."},
  {'_', "....|....|....|....|....|....|####"},
  {'<', "..#|.#.|#..|#..|.#.|..#|..."},
  {'>', "#..|.#.|..#|..#|.#.|#..|..."},
  {';', ".|.|#|.|.|#|#"},
  {'&', ".#..|#.#.|#.#.|.#..|#.#.|#..#|.##."},
  {'#', ".#.#.|#####|.#.#.|.#.#.|#####|.#.#.|.#.#."},
  {'@', ".###.|#...#|#.###|#.#.#|#.###|#....|.###."},
  {'\x02', ".....|.....|.....|.....|.....|.....|#.#.#"},      // points de suspension
  {'\x03', ".####|#.#..|#.#..|#.###|#.#..|#.#..|.####"},      // Œ / œ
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
  if (cp == 0x2019 || cp == 0x2018 || cp == 0x2032) return '\'';
  if (cp == 0x152 || cp == 0x153) return 3;
  if (cp == 0x2026) return 2;
  if (cp == 0xAB || cp == 0xBB || cp == 0x201C || cp == 0x201D || cp == 0x201E || cp == 0x2033) return '"';
  if (cp == 0x2010 || cp == 0x2011 || cp == 0x2012 || cp == 0x2013 || cp == 0x2014 || cp == 0x2015 || cp == 0x2212) return '-';
  if (cp == 0x2022 || cp == 0xD7) return '*';
  if (cp == 0xB7) return '.';
  if (cp == 0xA0 || cp == 0x202F || cp == 0x2009 || cp == 0x200A || cp == 0x2007 || cp == 0x2008) return ' ';
  if (cp == 0x200B || cp == 0xFEFF) return ' ';
  if (cp == 0x2192) return '>';
  if (cp == 0x2190) return '<';
  if (cp == 0x20AC) return 'E';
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
enum { EVL_AUCUN = 0, EVL_NOURRI, EVL_CARESSE, EVL_SECOUSSE, EVL_BRUIT, EVL_COLERE, EVL_VICTOIRE, EVL_BRANCHE };
#if AVEC_CORBEAU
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
#endif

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
inline float vit = 1.0f;      // 3.1.66 : facteur de vitesse (1 = normal) : la vitesse réglée sur le Core2 s'applique à tous les modes animés
inline uint32_t graine = 12345u;
inline uint32_t alea() { graine ^= graine << 13; graine ^= graine >> 17; graine ^= graine << 5; return graine; }
inline float aleaF() { return (alea() & 0xFFFF) / 65535.0f; }
inline void degrade(uint32_t haut, uint32_t bas, int y0 = 0, int y1 = 32) { for (int y = y0; y < y1; y++) { uint32_t c = melange(haut, bas, (float)(y - y0) / (float)(y1 - y0 - 1 > 0 ? y1 - y0 - 1 : 1)); for (int x = 0; x < 32; x++) px(x, y, c); } }

// ---- modes animés (numéros des modes : voir MO_* plus bas, mêmes valeurs)
enum { AN_FEU = 0, AN_PLUIE, AN_COULEURS, AN_ETOILES, AN_PSYCHE, AN_CODE, AN_PLASMA, AN_COEUR, AN_VAGUES, AN_SPIRALE, AN_TUNNEL, AN_KALEIDO, AN_POPART, AN_NEIGE, AN_ARTIFICE, AN_LAVE, AN_AURORE, AN_DAMIER, AN_NB };
inline void animFeu() {
  static uint8_t* ch = nullptr; if (!ch) { ch = (uint8_t*)calloc(32 * 33, 1); if (!ch) return; }      // hors de la mémoire fixe (la DRAM est pleine)
  int np = (int)lroundf(3.0f * vit); if (np < 1) np = 1; if (np > 10) np = 10;
  for (int pas = 0; pas < np; pas++) {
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
    d.y += d.v * vit; if (d.y > 29) { int sx = (int)d.x; px(sx - 1, 28, LED_RVB(140, 200, 255)); px(sx + 1, 28, LED_RVB(140, 200, 255)); d.y = -(aleaF() * 8); d.x = aleaF() * 32; d.v = 3 + aleaF() * 3; }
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
    s.z -= 0.06f * vit; if (s.z <= 0.05f) neuve(s, true);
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
    C& k = c[x]; k.y += k.v * vit; if (k.y - k.l > 32) { k.y = -(aleaF() * 12); k.v = 1 + aleaF() * 2; k.l = 4 + (int)(alea() % 10); }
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
inline void animSpirale(uint32_t ms) {      // spirale hypnotique
  const float t = ms / 1000.0f;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    const float dx = x - 15.5f, dy = y - 15.5f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
    const float v = sinf(a * 3.0f + r * 0.55f - t * 3.0f);
    px(x, y, v > 0 ? teinte(t * 0.12f + r * 0.025f, 1.0f, 1.0f) : teinte(t * 0.12f + 0.5f + r * 0.025f, 1.0f, 0.25f));
  }
}
inline void animTunnel(uint32_t ms) {      // tunnel à damier qui avale l'écran
  const float t = ms / 1000.0f;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    const float dx = x - 15.5f, dy = y - 15.5f, r = sqrtf(dx * dx + dy * dy) + 0.3f, a = atan2f(dy, dx);
    const float u = 14.0f / r + t * 2.5f, v = a * (8.0f / 6.2832f) + t * 0.3f;
    const int ck = ((int)floorf(u + 100.0f) + (int)floorf(v + 100.0f)) & 1;
    float f = r / 12.0f; if (f > 1.0f) f = 1.0f;
    px(x, y, melange(0, teinte(u * 0.04f, 1.0f, ck ? 1.0f : 0.35f), f));
  }
}
inline void animKaleido(uint32_t ms) {      // kaléidoscope : un motif plié en huit
  const float t = ms / 1000.0f;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    float u = fabsf(x - 15.5f), w = fabsf(y - 15.5f); if (w > u) { const float q = u; u = w; w = q; }
    const float v = sinf(u * 0.55f + t) + sinf(w * 0.8f - t * 1.3f) + sinf((u + w) * 0.4f + t * 0.7f) + sinf(sqrtf(u * u + w * w) * 0.5f - t);
    px(x, y, teinte(v * 0.12f + t * 0.06f, 1.0f, 0.55f + 0.45f * sinf(v * 1.5f)));
  }
}
inline void animPopArt(uint32_t ms) {      // pop art : quatre cases de couleurs vives, points de trame, bulle de bande dessinée
  const int ph = (int)((ms / 2000u) % 5u);
  const uint32_t P[5] = {LED_RVB(255, 40, 40), LED_RVB(255, 225, 0), LED_RVB(0, 130, 255), LED_RVB(255, 60, 180), LED_RVB(40, 220, 90)};
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    const uint32_t base = P[((y / 16) * 2 + (x / 16) + ph) % 5];
    const bool trait = (x == 15 || x == 16 || y == 15 || y == 16);
    const bool point = ((x & 3) == 1 && (y & 3) == 1) || ((x & 3) == 3 && (y & 3) == 3);
    px(x, y, trait ? 0u : (point ? melange(base, 0, 0.4f) : base));
  }
  static const char* const MOTS[4] = {"POP", "WOW", "BAM", "ZAP"};
  const char* m = MOTS[(ms / 2000u) % 4u]; const int w = largTexte(m, 1), x0 = (32 - w) / 2;
  rect(x0 - 2, 11, w + 4, 11, 0); rect(x0 - 1, 12, w + 2, 9, LED_RVB(255, 235, 40)); texte(x0, 13, m, 1, 0);
}
inline void animNeige() {
  struct F { float x, y, v, d; }; static F f[36]; static bool init = false;
  if (!init) { for (auto& s : f) { s.x = aleaF() * 32; s.y = aleaF() * 32; s.v = 0.8f + aleaF() * 1.6f; s.d = aleaF() * 6.28f; } init = true; }
  degrade(LED_RVB(6, 12, 40), LED_RVB(30, 50, 90)); rect(0, 30, 32, 2, LED_RVB(232, 240, 255));
  for (auto& s : f) {
    s.y += s.v * vit; s.x += sinf(s.d + s.y * 0.3f) * 0.6f; if (s.y > 30) { s.y = -aleaF() * 4; s.x = aleaF() * 32; }
    const int x = (int)s.x, y = (int)s.y; const uint32_t c = s.v > 1.8f ? 0xFFFFFFu : LED_RVB(190, 210, 255);
    px(x, y, c); if (s.v > 1.8f) { px(x + 1, y, c); px(x, y + 1, c); }
  }
}
inline void animArtifice(uint32_t ms) {      // feux d'artifice (calculés à partir du temps : rien à garder en mémoire)
  effacer(LED_RVB(0, 0, 10));
  for (int b = 0; b < 3; b++) {
    const uint32_t per = 2600u, tt = ms + (uint32_t)b * 870u, cyc = tt / per; const float ph = (tt % per) / (float)per;
    const uint32_t sd = cyc * 2654435761u + (uint32_t)b * 40503u;
    const float cx = 6.0f + (float)((sd >> 8) % 20u), cy = 6.0f + (float)((sd >> 16) % 10u), hue = (float)((sd >> 4) % 100u) / 100.0f;
    if (ph < 0.3f) { const float k = ph / 0.3f; const int y = (int)(31 - k * (31 - cy)); px((int)cx, y, LED_RVB(255, 230, 160)); px((int)cx, y + 1, LED_RVB(120, 90, 40)); }
    else {
      const float k = (ph - 0.3f) / 0.7f, r = k * 12.0f, fade = 1.0f - k;
      for (int i = 0; i < 14; i++) { const float a = i * 0.4488f; px((int)lroundf(cx + cosf(a) * r), (int)lroundf(cy + sinf(a) * r + k * k * 5.0f), melange(0, teinte(hue + (i & 1) * 0.08f), fade)); }
    }
  }
}
inline void animLave(uint32_t ms) {      // lampe à lave
  const float t = ms / 1000.0f; float bx[4], by[4];
  for (int i = 0; i < 4; i++) { bx[i] = 16 + 10 * sinf(t * (0.5f + i * 0.23f) + i * 1.7f); by[i] = 16 + 12 * cosf(t * (0.4f + i * 0.19f) + i * 2.3f); }
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    float s = 0; for (int i = 0; i < 4; i++) { const float dx = x - bx[i], dy = y - by[i]; s += 30.0f / (dx * dx + dy * dy + 4.0f); }
    uint32_t c;
    if (s < 1.0f) c = melange(LED_RVB(20, 0, 40), LED_RVB(90, 0, 60), s);
    else if (s < 1.6f) c = melange(LED_RVB(90, 0, 60), LED_RVB(255, 80, 0), (s - 1.0f) / 0.6f);
    else c = melange(LED_RVB(255, 80, 0), LED_RVB(255, 230, 60), (s - 1.6f) / 1.2f);
    px(x, y, c);
  }
}
inline void animAurore(uint32_t ms) {      // aurore boréale
  const float t = ms / 1000.0f;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    const float h = 10 + 5 * sinf(x * 0.25f + t * 0.8f) + 3 * sinf(x * 0.11f - t * 0.5f), d = y - h;
    const float v = d > 0 ? expf(-d * 0.22f) : expf(d * 0.5f) * 0.6f;
    const uint32_t c = melange(LED_RVB(0, 255, 120), LED_RVB(170, 60, 255), d > 0 ? (d / 14.0f > 1.0f ? 1.0f : d / 14.0f) : 0.0f);
    px(x, y, melange(LED_RVB(0, 4, 14), c, v));
    if (((x * 7 + y * 13) % 41) == 0 && y < 20 && v < 0.2f) px(x, y, LED_RVB(160, 160, 200));
  }
}
inline void animDamier(uint32_t ms) {      // damier qui change de couleurs
  const int ph = (int)((ms / 600u) % 4u); const float h = (ms % 20000u) / 20000.0f;
  const uint32_t a = teinte(h, 1.0f, 1.0f), b = teinte(h + 0.5f, 1.0f, 1.0f);
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) px(x, y, (((x / 8) + (y / 8) + (ph >> 1)) & 1) ? a : b);
}
inline void rendreAnim(int a, uint32_t ms) {
  switch (a) {
    case AN_FEU: animFeu(); break; case AN_PLUIE: animPluie(ms); break; case AN_COULEURS: animCouleurs(ms); break;
    case AN_ETOILES: animEtoiles(); break; case AN_PSYCHE: animPsyche(ms); break; case AN_CODE: animCode(); break;
    case AN_PLASMA: animPlasma(ms); break; case AN_COEUR: animCoeur(ms); break; case AN_VAGUES: animVagues(ms); break;
    case AN_SPIRALE: animSpirale(ms); break; case AN_TUNNEL: animTunnel(ms); break; case AN_KALEIDO: animKaleido(ms); break;
    case AN_POPART: animPopArt(ms); break; case AN_NEIGE: animNeige(); break; case AN_ARTIFICE: animArtifice(ms); break;
    case AN_LAVE: animLave(ms); break; case AN_AURORE: animAurore(ms); break; default: animDamier(ms); break;
  }
}

// ---------------------------------------------------------------- 3.1.66 : texte avancé (lettrages, sens, fonds, couleurs), horloges
inline const int COUL_N = 10;      // 10 couleurs de texte ; la dernière (9) = arc-en-ciel (une teinte par lettre)
inline const uint32_t COUL_TEXTE[COUL_N] = {LED_RVB(0, 255, 120), LED_RVB(255, 50, 50), LED_RVB(60, 120, 255), LED_RVB(255, 220, 0), LED_RVB(255, 255, 255),
                                            LED_RVB(255, 140, 0), LED_RVB(255, 80, 190), LED_RVB(0, 230, 255), LED_RVB(170, 80, 255), LED_RVB(255, 255, 255)};
inline int texteCoul(int x, int y, const char* t, int ech, uint32_t col, bool arc, uint32_t ms, bool gras) {
  const char* s = t; uint8_t c; int n = 0;
  while ((c = lireCar(s)) != 0) {
    const Gl* g = glyphe(c); if (!g) g = glyphe('?');
    const uint32_t cc = arc ? teinte(n * 0.11f + ms / 2500.0f, 1.0f, 1.0f) : col;
    const char* r = g->r; const int w = largGl(g);
    for (int j = 0; j < 7; j++) { for (int i = 0; i < w; i++) if (r[i] == '#') rect(x + i * ech, y + j * ech, ech + (gras ? 1 : 0), ech, cc); r += w + 1; }
    x += (w + 1) * ech + (gras ? 1 : 0); n++;
  }
  return x;
}
// lettrages : 0 Grand, 1 Petit, 2 Gras, 3 Ombre, 4 Contour
inline void styleDe(int st, int& ech, bool& gras, bool& ombre, bool& contour) { ech = (st == 1 || st == 2) ? 1 : 2; gras = (st == 2); ombre = (st == 3); contour = (st == 4); }
inline int largTexteSt(const char* t, int st) {
  int ech; bool g, o, c; styleDe(st, ech, g, o, c);
  const char* s = t; uint8_t k; int w = 0;
  while ((k = lireCar(s)) != 0) { const Gl* gl = glyphe(k); if (!gl) gl = glyphe('?'); w += (largGl(gl) + 1) * ech + (g ? 1 : 0); }
  return w > 0 ? w - ech : 0;
}
inline void dessinerTexteSt(int x, int y, const char* t, int st, uint32_t col, bool arc, uint32_t ms) {
  int ech; bool gras, ombre, contour; styleDe(st, ech, gras, ombre, contour);
  if (ombre) texteCoul(x + 1, y + 1, t, ech, LED_RVB(70, 70, 90), false, ms, false);
  if (contour) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) texteCoul(x + dx, y + dy, t, ech, LED_RVB(255, 255, 255), false, ms, false);
  texteCoul(x, y, t, ech, contour ? LED_RVB(20, 20, 20) : col, arc, ms, gras);
  if (contour && col != 0) { /* le cœur des lettres garde la couleur choisie */ texteCoul(x, y, t, ech, col, arc, ms, false); }
}
inline int nbMots(const char* t) { int n = 0; bool dans = false; for (const char* p = t; *p; p++) { if (*p != ' ') { if (!dans) n++; dans = true; } else dans = false; } return n; }
inline void motN(const char* t, int n, char* o, size_t max) {
  o[0] = 0; int k = -1; bool dans = false; size_t l = 0;
  for (const char* p = t; *p; p++) {
    if (*p != ' ') { if (!dans) { k++; dans = true; } if (k == n && l + 1 < max) o[l++] = *p; } else { dans = false; if (k >= n) break; }
  }
  o[l] = 0;
}
// distance de défilement d'un texte (en points) avant de recommencer ; sens : 0 gauche, 1 droite, 2 montée, 3 mot à mot, 4 fixe
inline int plageTexte(const char* t, int st, int sens) {
  int ech; bool g, o, c; styleDe(st, ech, g, o, c);
  if (sens == 2) return nbMots(t) * (ech * 7 + 3) + 32;
  return largTexteSt(t, st) + 32;
}
inline void fondTexte(int f) {
  static const uint32_t F[5] = {0, LED_RVB(0, 0, 40), LED_RVB(40, 0, 0), LED_RVB(0, 34, 0), LED_RVB(34, 0, 44)};
  if (f == 5) degrade(LED_RVB(0, 0, 60), LED_RVB(50, 0, 60)); else effacer(F[(f < 0 || f > 4) ? 0 : f]);
}
inline void rendreTexteAv(const char* t, uint32_t col, bool arc, int decal, int st, int sens, int fond, bool clign, uint32_t ms) {
  fondTexte(fond);
  if (clign && ((ms / 600u) & 1u)) return;
  int ech; bool g, o, c; styleDe(st, ech, g, o, c);
  const int y0 = (32 - ech * 7) / 2, w = largTexteSt(t, st);
  if (sens == 1) dessinerTexteSt(decal - w, y0, t, st, col, arc, ms);
  else if (sens == 2) {
    char mot[40]; const int n = nbMots(t);
    for (int i = 0; i < n; i++) {
      motN(t, i, mot, sizeof(mot)); const int ww = largTexteSt(mot, st), y = 32 - decal + i * (ech * 7 + 3);
      if (y > -ech * 7 - 2 && y < 32) dessinerTexteSt(ww <= 32 ? (32 - ww) / 2 : 0, y, mot, st, col, arc, ms);
    }
  } else if (sens == 3) {
    char mot[40]; int n = nbMots(t); if (n < 1) return;
    motN(t, (int)((ms / 900u) % (uint32_t)n), mot, sizeof(mot)); const int ww = largTexteSt(mot, st);
    dessinerTexteSt(ww <= 32 ? (32 - ww) / 2 : 0, y0, mot, st, col, arc, ms);
  } else if (sens == 4 && w <= 32) dessinerTexteSt((32 - w) / 2, y0, t, st, col, arc, ms);
  else dessinerTexteSt(32 - decal, y0, t, st, col, arc, ms);
}
// horloges : style 0 chiffres, 1 chiffres + barre des secondes, 2 aiguilles, 3 date ; coul : 0 cyan/orange, 1 vert, 2 rose, 3 blanc, 4 rouge/jaune, 5 arc-en-ciel
inline void rendreHorlogeSt(int style, int coul, int h, int m, int s, bool valide, int jour, int mois, int jsem, uint32_t ms) {
  static const uint32_t CA[6] = {LED_RVB(0, 220, 255), LED_RVB(0, 255, 120), LED_RVB(255, 80, 190), LED_RVB(255, 255, 255), LED_RVB(255, 60, 60), 0};
  static const uint32_t CB[6] = {LED_RVB(255, 200, 60), LED_RVB(180, 255, 60), LED_RVB(255, 190, 220), LED_RVB(160, 160, 190), LED_RVB(255, 225, 0), 0};
  if (coul < 0 || coul > 5) coul = 0;
  const uint32_t ca = coul == 5 ? teinte(ms / 6000.0f, 1.0f, 1.0f) : CA[coul], cb = coul == 5 ? teinte(ms / 6000.0f + 0.4f, 1.0f, 1.0f) : CB[coul];
  effacer(0);
  char a[8], b[8];
  if (!valide) { rendreHorloge(0, 0, false); return; }
  if (style == 2) {
    for (int i = 0; i < 360; i += 30) { const float an = i * 0.0174533f; const int r1 = (i % 90 == 0) ? 12 : 13; px((int)lroundf(15.5f + sinf(an) * 14.5f), (int)lroundf(15.5f - cosf(an) * 14.5f), cb); if (i % 90 == 0) px((int)lroundf(15.5f + sinf(an) * r1), (int)lroundf(15.5f - cosf(an) * r1), cb); }
    const float am = (m + s / 60.0f) * 6.0f * 0.0174533f, ah = ((h % 12) + m / 60.0f) * 30.0f * 0.0174533f, as = s * 6.0f * 0.0174533f;
    ligne(16, 16, 16 + (int)lroundf(sinf(ah) * 7), 16 - (int)lroundf(cosf(ah) * 7), ca);
    ligne(16, 16, 16 + (int)lroundf(sinf(am) * 11), 16 - (int)lroundf(cosf(am) * 11), ca);
    ligne(16, 16, 16 + (int)lroundf(sinf(as) * 13), 16 - (int)lroundf(cosf(as) * 13), LED_RVB(255, 40, 40));
    px(16, 16, 0xFFFFFF); return;
  }
  if (style == 3) {
    static const char* const JS[7] = {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"};
    static const char* const MS[12] = {"JAN", "FEV", "MAR", "AVR", "MAI", "JUN", "JUL", "AOU", "SEP", "OCT", "NOV", "DEC"};
    snprintf(a, sizeof(a), "%d", jour % 100);
    texteCentre(1, JS[((jsem % 7) + 7) % 7], 1, cb); texteCentre(10, a, 2, ca); texteCentre(25, MS[((mois % 12) + 12) % 12], 1, cb); return;
  }
  snprintf(a, sizeof(a), "%02d", h % 100); snprintf(b, sizeof(b), "%02d", m % 100);
  if (style == 1) {
    texteCentre(1, a, 2, ca); texteCentre(16, b, 2, cb);
    const int n = (s % 60) * 32 / 60 + 1; rect(0, 30, n, 2, LED_RVB(255, 60, 60)); return;
  }
  texteCentre(2, a, 2, ca); texteCentre(18, b, 2, cb);
}

// 3.1.66 : qualité réduite pour l'envoi de secours : niv 1 = 4 niveaux par couleur (64 couleurs), niv 2 et plus = 2 niveaux (8 couleurs)
inline void quantifier(const uint8_t* in, uint8_t* out, int niv) {
  for (int i = 0; i < 3072; i++) { const int v = in[i]; out[i] = niv == 1 ? (uint8_t)(((v * 3 + 127) / 255) * 85) : (uint8_t)(v >= 96 ? 255 : 0); }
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
  switch (forme) { case 0: rendreBulle(hum, ms, ev, c); break; case 1: rendreEnclume(hum, ms, ev, c); break; case 2: rendreSavant(hum, ms, ev, c); break; case 3: rendreNano(hum, ms, ev, c); break; default:
#if AVEC_CORBEAU
    rendreCorbeau(hum, ms, ev);
#else
    rendreBulle(hum, ms, ev, c);
#endif
    break; }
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
inline size_t trameDepuis(const uint8_t* png, size_t n, uint8_t* out, uint8_t empl = 0x65) {
  uint32_t t = (uint32_t)n + 15u, c = crc32(png, n);
  out[0] = (uint8_t)t; out[1] = (uint8_t)(t >> 8); out[2] = 0x02; out[3] = 0; out[4] = 0;
  out[5] = (uint8_t)n; out[6] = (uint8_t)(n >> 8); out[7] = (uint8_t)(n >> 16); out[8] = (uint8_t)(n >> 24);
  out[9] = (uint8_t)c; out[10] = (uint8_t)(c >> 8); out[11] = (uint8_t)(c >> 16); out[12] = (uint8_t)(c >> 24);
  out[13] = 0x00; out[14] = empl; memcpy(out + 15, png, n); return n + 15;
}
// 3.1.77 : trame « brute » du protocole du téléphone d'origine (go-ipxl, type 0 : longueur+9 | 00 00 | option 0 | 1024 sur 4 octets | 3072 octets RVB, sans CRC)
inline size_t trameBrute(const uint8_t* rvb, uint8_t* out, uint32_t taille = 1024) {
  const uint32_t t = 3072u + 9u;
  out[0] = (uint8_t)t; out[1] = (uint8_t)(t >> 8); out[2] = 0; out[3] = 0; out[4] = 0; out[5] = (uint8_t)taille; out[6] = (uint8_t)(taille >> 8); out[7] = (uint8_t)(taille >> 16); out[8] = (uint8_t)(taille >> 24);
  memcpy(out + 9, rvb, 3072); return 3081;
}

// ---------------------------------------------------------------- 3.1.81 : lecture d'un GIF animé (image par image, avec ses délais), redimensionné en 32 x 32
// Tout est rendu avec des tampons fournis par l'appelant (en mémoire externe sur le Core2). gifInfo : taille du GIF ; gifDecode : nombre d'images (>= 1) ou un nombre négatif.
inline bool gifInfo(const uint8_t* d, size_t n, int& w, int& h) {
  if (n < 13 || memcmp(d, "GIF8", 4) != 0) return false;
  w = d[6] | (d[7] << 8); h = d[8] | (d[9] << 8); return w > 0 && h > 0;
}
// frames : maxF x 3072 octets ; del : maxF délais en ms ; canvas : w*h*3 ; idx : w*h ; lzw : 16384 octets
inline int gifDecode(const uint8_t* d, size_t n, int maxF, uint8_t* frames, uint16_t* del, uint8_t* canvas, uint8_t* idx, uint8_t* lzw) {
  int W, H; if (!gifInfo(d, n, W, H)) return -1;
  size_t p = 13; uint8_t gct[768]; int gctN = 0; const uint8_t fl = d[10];
  if (fl & 0x80) { gctN = 1 << ((fl & 7) + 1); if (p + (size_t)gctN * 3 > n) return -1; memcpy(gct, d + p, (size_t)gctN * 3); p += (size_t)gctN * 3; }
  memset(canvas, 0, (size_t)W * H * 3);
  int nf = 0, disp = 0, transp = -1, dl = 10, pdisp = 0, pl = 0, pt = 0, pw = 0, ph = 0;
  uint16_t* pre = (uint16_t*)lzw; uint8_t* suf = lzw + 8192; uint8_t* stk = lzw + 8192 + 4096;
  while (p < n && nf < maxF) {
    const uint8_t b = d[p++];
    if (b == 0x3B) break;
    if (b == 0x21) {
      if (p >= n) break;
      const uint8_t lab = d[p++];
      if (lab == 0xF9 && p + 5 <= n && d[p] >= 4) { const uint8_t f = d[p + 1]; disp = (f >> 2) & 7; transp = (f & 1) ? d[p + 4] : -1; dl = d[p + 2] | (d[p + 3] << 8); }
      while (p < n) { const uint8_t L = d[p++]; if (!L) break; p += L; }
      continue;
    }
    if (b != 0x2C) break;
    if (p + 9 > n) break;
    const int il = d[p] | (d[p + 1] << 8), it = d[p + 2] | (d[p + 3] << 8), iw = d[p + 4] | (d[p + 5] << 8), ih = d[p + 6] | (d[p + 7] << 8); const uint8_t f = d[p + 8]; p += 9;
    uint8_t lct[768]; const uint8_t* pal = gct; int palN = gctN;
    if (f & 0x80) { palN = 1 << ((f & 7) + 1); if (p + (size_t)palN * 3 > n) break; memcpy(lct, d + p, (size_t)palN * 3); p += (size_t)palN * 3; pal = lct; }
    if (p >= n) break;
    const int mc = d[p++]; const long tot = (long)iw * ih;
    if (mc < 2 || mc > 8 || tot <= 0 || tot > (long)W * H) break;
    // LZW
    const int clr = 1 << mc, eoi = clr + 1; int nxt = clr + 2, cs = mc + 1, mask = (1 << cs) - 1, old = -1, sp = 0; uint8_t first = 0;
    uint32_t bits = 0; int nb = 0; long o = 0; size_t q = p; int blk = 0; bool fin = false;
    memset(idx, 0, (size_t)tot);
    while (o < tot && !fin) {
      while (nb < cs) {
        if (blk == 0) { if (q >= n) { fin = true; break; } blk = d[q++]; if (!blk) { fin = true; break; } }
        if (q >= n) { fin = true; break; }
        bits |= (uint32_t)d[q++] << nb; nb += 8; blk--;
      }
      if (fin) break;
      const int code = (int)(bits & (uint32_t)mask); bits >>= cs; nb -= cs;
      if (code == clr) { cs = mc + 1; mask = (1 << cs) - 1; nxt = clr + 2; old = -1; continue; }
      if (code == eoi) break;
      if (old == -1) { idx[o++] = (uint8_t)code; old = code; first = (uint8_t)code; continue; }
      int c = code;
      if (code >= nxt) { if (sp < 4095) stk[sp++] = first; c = old; }
      while (c >= clr && sp < 4095) { stk[sp++] = suf[c]; c = pre[c]; }
      first = (uint8_t)c; if (sp < 4095) stk[sp++] = first;
      while (sp && o < tot) idx[o++] = stk[--sp];
      sp = 0;
      if (nxt < 4096) { pre[nxt] = (uint16_t)old; suf[nxt] = first; nxt++; if (nxt > mask && cs < 12) { cs++; mask = (1 << cs) - 1; } }
      old = code;
    }
    { size_t q2 = p; while (q2 < n) { const uint8_t L = d[q2++]; if (!L) break; q2 += L; } p = q2; }
    // composition sur le canevas complet (disposition de l'image précédente d'abord)
    if (pdisp == 2 || pdisp == 3) for (int y = pt; y < pt + ph && y < H; y++) for (int x = pl; x < pl + pw && x < W; x++) { uint8_t* c = canvas + ((size_t)y * W + x) * 3; c[0] = c[1] = c[2] = 0; }
    const bool inter = (f & 0x40) != 0;
    for (int r = 0; r < ih; r++) {
      int y = r;
      if (inter) { const int h8 = (ih + 7) / 8, h4 = (ih + 3) / 8 + 0; (void)h4; const int a = h8, b2 = (ih + 3) / 8 + a, c2 = (ih + 1) / 4 + b2; if (r < a) y = r * 8; else if (r < b2) y = (r - a) * 8 + 4; else if (r < c2) y = (r - b2) * 4 + 2; else y = (r - c2) * 2 + 1; }
      const int dy = it + y; if (dy < 0 || dy >= H) continue;
      for (int x = 0; x < iw; x++) {
        const int dx = il + x; if (dx < 0 || dx >= W) continue;
        const int k = idx[(long)r * iw + x]; if (k == transp || k >= palN) continue;
        uint8_t* c = canvas + ((size_t)dy * W + dx) * 3; c[0] = pal[k * 3]; c[1] = pal[k * 3 + 1]; c[2] = pal[k * 3 + 2];
      }
    }
    // réduction en 32 x 32 (moyenne par boîte, image entière visible, centrée, fond noir)
    uint8_t* fr = frames + (size_t)nf * 3072; memset(fr, 0, 3072);
    const float sc = 32.0f / (W > H ? W : H); int dw = (int)(W * sc + 0.5f), dh = (int)(H * sc + 0.5f); if (dw < 1) dw = 1; if (dh < 1) dh = 1; if (dw > 32) dw = 32; if (dh > 32) dh = 32;
    const int ox = (32 - dw) / 2, oy = (32 - dh) / 2;
    for (int y = 0; y < dh; y++) {
      int y0 = (int)((long)y * H / dh), y1 = (int)((long)(y + 1) * H / dh); if (y1 <= y0) y1 = y0 + 1;
      for (int x = 0; x < dw; x++) {
        int x0 = (int)((long)x * W / dw), x1 = (int)((long)(x + 1) * W / dw); if (x1 <= x0) x1 = x0 + 1;
        uint32_t sr = 0, sg = 0, sb = 0, cnt = 0;
        for (int yy = y0; yy < y1 && yy < H; yy++) for (int xx = x0; xx < x1 && xx < W; xx++) { const uint8_t* c = canvas + ((size_t)yy * W + xx) * 3; sr += c[0]; sg += c[1]; sb += c[2]; cnt++; }
        if (cnt) { uint8_t* o2 = fr + ((oy + y) * 32 + ox + x) * 3; o2[0] = (uint8_t)(sr / cnt); o2[1] = (uint8_t)(sg / cnt); o2[2] = (uint8_t)(sb / cnt); }
      }
    }
    int ms = dl * 10; if (dl <= 1) ms = 100; if (ms < 40) ms = 40; if (ms > 10000) ms = 10000; del[nf] = (uint16_t)ms;
    nf++; pdisp = disp; pl = il; pt = it; pw = iw; ph = ih; disp = 0; transp = -1; dl = 10;
  }
  return nf > 0 ? nf : -2;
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

// ---------------------------------------------------------------- 3.1.76 : pages « Infos Core2 » (le 2e écran du Core2) : jauges, score, réactions
inline void jaugeLed(int y, const char* lib, float v, bool bonHaut) {      // une jauge : libellé (7 de haut) puis barre de 28 sur 5 ; bonHaut : vrai si plein = bien (sinon c'est la faim)
  if (v < 0) v = 0; if (v > 100) v = 100;
  const bool alerte = bonHaut ? (v < 22) : (v > 78);
  const uint32_t col = alerte ? LED_RVB(255, 50, 40) : (bonHaut ? LED_RVB(60, 220, 120) : LED_RVB(255, 160, 40));
  texte(2, y, lib, 1, LED_RVB(215, 220, 240));
  rect(2, y + 9, 28, 5, LED_RVB(34, 38, 62));
  const int w = (int)lroundf(v * 28.0f / 100.0f); if (w > 0) rect(2, y + 9, w, 5, col);
  for (int k = 1; k < 4; k++) px(2 + k * 7, y + 9, LED_RVB(10, 10, 20));      // quatre quarts
}
inline void rendreJauges(int numero, float faim, float jeu, float joie, float energie) {      // numero 0 : faim et envie de jouer ; 1 : joie (humeur) et énergie
  effacer(0);
  if (numero == 0) { jaugeLed(1, "FAIM", faim, false); jaugeLed(17, "JOUER", jeu, true); }
  else { jaugeLed(1, "JOIE", joie, true); jaugeLed(17, "FORME", energie, true); }
}
inline const char* nomJeuLed(int id) {      // noms de 5 lettres au plus (l'écran fait 32 points de large)
  static const char* const N[12] = {"ETOIL", "FORGE", "FIOLE", "FORME", "CAFE", "ETINC", "MEMO", "PFC", "JEU", "ATTRA", "ESQUI", "COURS"};
  return N[(id >= 0 && id < 12) ? id : 8];
}
inline void rendreScore(int jeu, int score, bool valide) {
  effacer(0);
  texteCentre(2, "SCORE", 1, LED_RVB(255, 200, 60));
  if (!valide) { texteCentre(13, "--", 2, LED_RVB(120, 125, 160)); return; }
  char b[12]; snprintf(b, sizeof(b), "%d", score < 0 ? 0 : (score > 9999 ? 9999 : score));
  const int ech = largTexte(b, 2) <= 32 ? 2 : 1;
  texteCentre(ech == 2 ? 10 : 15, b, ech, LED_RVB(255, 255, 255));
  texteCentre(25, nomJeuLed(jeu), 1, LED_RVB(110, 200, 255));
}
// 3.1.77 : symbole « connecté » et force du signal en 4 barres (vertes : fort, oranges : moyen, rouges : faible)
inline int barresSignal(int rssi) { return rssi >= 0 ? 0 : (rssi > -55 ? 4 : (rssi > -60 ? 3 : (rssi > -75 ? 2 : 1))); }
inline uint32_t couleurSignal(int rssi) { return rssi >= 0 ? LED_RVB(120, 125, 160) : (rssi > -60 ? LED_RVB(40, 220, 80) : (rssi > -75 ? LED_RVB(255, 160, 20) : LED_RVB(240, 40, 30))); }
inline void rendreSignal(int rssi) {
  effacer(0);
  const uint32_t v = LED_RVB(40, 220, 80), c = couleurSignal(rssi);
  ligne(8, 7, 12, 11, v); ligne(9, 7, 13, 11, v); ligne(13, 11, 23, 2, v); ligne(12, 11, 22, 2, v);      // coche : connecté
  const int nb = barresSignal(rssi);
  for (int i = 0; i < 4; i++) rect(5 + i * 6, 29 - (4 + i * 3) + 1, 4, 4 + i * 3, i < nb ? c : LED_RVB(40, 42, 60));
}
inline void etoileLed(int x, int y, uint32_t c) { px(x, y, c); px(x - 1, y, c); px(x + 1, y, c); px(x, y - 1, c); px(x, y + 1, c); }
inline void surcoucheEvenement(int ev, uint32_t ms) {      // par-dessus le personnage : colère (cadre rouge qui clignote), victoire (étoiles et BRAVO)
  const int seq = (int)((ms / 250u) & 1u);
  if (ev == EVL_BRANCHE) { const uint32_t c = LED_RVB(255, 220, 60); for (int k = 0; k < 2; k++) { ligne(22 + k, 1, 15 + k, 10, c); ligne(15 + k, 10, 21 + k, 10, c); ligne(21 + k, 10, 13 + k, 20, c); } texteCentre(25, "CHARGE", 1, LED_RVB(120, 255, 150)); }
  else if (ev == EVL_COLERE) { const uint32_t c = seq ? LED_RVB(255, 40, 20) : LED_RVB(160, 10, 10); for (int i = 0; i < 32; i++) { px(i, 0, c); px(i, 31, c); px(0, i, c); px(31, i, c); } texte(26, 2, "!", 1, LED_RVB(255, 230, 60)); }
  else if (ev == EVL_VICTOIRE) {
    static const int8_t E[5][2] = {{4, 4}, {27, 6}, {7, 26}, {25, 24}, {16, 3}};
    for (int i = 0; i < 5; i++) if (((int)(ms / 250u) + i) & 1) etoileLed(E[i][0], E[i][1], LED_RVB(255, 220, 60));
    texteCentre(25, "BRAVO", 1, LED_RVB(255, 240, 120));
  }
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
#include <stdarg.h>

void autoriserCors();      // défini plus loin dans le programme principal

namespace led {

enum { LE_ARRET = 0, LE_CHERCHE, LE_CONNEXION, LE_CONNECTE, LE_INTROUVABLE };
// numéros gardés en mémoire : les 6 premiers ne changent jamais (versions 3.1.47 à 3.1.50)
enum { MO_HORLOGE = 0, MO_METEO, MO_COMPAGNON, MO_TEXTE, MO_IMAGE, MO_ETEINT, MO_SON, MO_BILLE, MO_DESSIN,
       MO_FEU, MO_PLUIE, MO_COULEURS, MO_ETOILES, MO_PSYCHE, MO_CODE, MO_PLASMA, MO_COEUR, MO_VAGUES,
       MO_SPIRALE, MO_TUNNEL, MO_KALEIDO, MO_POPART, MO_NEIGE, MO_ARTIFICE, MO_LAVE, MO_AURORE, MO_DAMIER, MO_DIAPO, MO_PERSO,
       MO_N_SAPIN, MO_N_NEIGE, MO_N_PERE, MO_N_FLOCONS, MO_N_TEXTE, MO_N_COMPTE, MO_N_TOUT, MO_INFOS, MO_TELECO, MO_NB };      // MO_N_* : dossier Noël (3.1.69)      // MO_FEU à MO_DAMIER : animations (même ordre que AN_*)
inline const char* const NOMS_MODES[MO_NB] = {"horloge", "meteo", "compagnon", "texte", "image", "eteint", "son", "bille", "dessin",
                                              "feu", "pluie", "couleurs", "etoiles", "psyche", "code", "plasma", "coeur", "vagues",
                                              "spirale", "tunnel", "kaleido", "popart", "neige", "artifice", "lave", "aurore", "damier", "diapo", "perso",
                                              "n_sapin", "n_neige", "n_pere", "n_flocons", "n_texte", "n_compte", "n_tout", "infos", "telecommande"};
inline const char* const LIB_MODES[MO_NB] = {"Horloge", "Météo", "Compagnon", "Texte", "Image", "Éteint", "Son", "Bille", "Dessin",
                                             "Feu", "Pluie", "Couleurs", "Étoiles", "Psyché", "Code", "Plasma", "Cœur", "Vagues",
                                             "Spirale", "Tunnel", "Kaléidoscope", "Pop art", "Neige", "Feux d'artifice", "Lave", "Aurore", "Damier", "Diaporama", "Personnage",
                                             "Sapin animé", "Neige de Noël", "Père Noël", "Flocons", "Joyeux Noël", "Compte à rebours", "Tout Noël", "Infos Core2", "Télécommande"};
#define LED_UUID_ECRIT "0000fa02-0000-1000-8000-00805f9b34fb"
#define LED_UUID_NOTIF "0000fa03-0000-1000-8000-00805f9b34fb"
#define LED_TAMPON 16400      // PNG reçu : 16 Ko au plus ; trame = PNG + 15 octets

// ---- état partagé entre la boucle principale et la tâche Bluetooth (valeurs simples, volatiles)
inline volatile int etat = LE_ARRET;
inline volatile bool voulu = true;             // reconnexion automatique demandée (gardée en mémoire permanente) ; 3.1.76 : vrai par défaut, faux seulement si l'utilisateur a appuyé sur Déconnecté
inline volatile bool libere = false;           // 3.1.76 : le Core2 a lâché l'écran pour que le téléphone s'y connecte en direct
inline uint32_t libereFin = 0;                 // reprise automatique à cet instant (10 minutes sans nouvelles)
inline uint32_t prioAppliFin = 0; inline bool retourInfos = false;      // 3.1.76 : l'appli du téléphone a la priorité 60 s après son dernier envoi, puis on revient aux Infos Core2
inline volatile uint8_t variante = 11;          // 3.1.77 : manière d'envoyer une image : 0 comme la 3.1.76 ; 1 projet Home Assistant (ha-bk-light-panel) ; 2 idem sans compression ; 3 pypixelcolor (emplacement 0) ; 4 idem sans compression ; 5 sortie du mode DIY puis 1 ; 6 trame brute (go-ipxl) ; 7 pixel par pixel (mode DIY)
inline volatile int8_t rssiLiaison = 0; inline volatile uint32_t tRssi = 0; inline volatile bool rssiVeut = false;      // 3.1.77 : force du signal de la liaison (dBm, 0 = inconnu), relue toutes les 30 s
inline uint32_t signalFin = 0, signalT0 = 0; inline bool signalAtt = false;      // 3.1.77 : symbole connecté + barres affichés 3 s
inline void montrerSignal() { signalAtt = true; signalFin = 0; signalT0 = millis(); rssiVeut = true; }
inline volatile bool effacerVeut = false, effacerTout = true, effacePrefs = false, effaceFait = false; inline volatile uint32_t nbEffaces = 0;      // 3.1.78 : effacement de la mémoire de l'écran (programmes et textes gardés)
inline volatile bool envoiSansAccuse = false; inline volatile bool slotRaw = false; inline volatile uint8_t slotTyp = 0, typEnCours = 0; inline volatile bool liveActif = false;      // typEnCours : 0 trame PNG, 1 pixels, 2 image brute
inline volatile uint32_t tFr[32] = {0}; inline volatile uint8_t iFr = 0; inline volatile uint32_t nbFr = 0, msImgEma = 0, octImg = 0; inline volatile bool deltaPix = false; inline volatile uint16_t intervalleX = 0;      // 3.1.80 : mesure de la cadence réelle d'envoi (images brutes)
inline uint8_t* precFr = nullptr; inline volatile bool precOk = false;
inline volatile uint8_t puissanceVeut = 0; inline volatile bool puissanceFaite = false, ecranAllume = true;      // 3.1.79 : 1 allumer, 2 éteindre (routes /api/led/allumer et /eteindre) inline volatile bool envoiSansAccuse = false;
inline volatile uint8_t sortie = 0;            // 3.1.76 : comment faire AFFICHER l'image reçue : 1 mode DIY à la connexion (05 00 04 01 01), 2 liste de lecture 101 après chaque image, 4 liste de lecture 101 à la connexion
inline volatile bool pAuto = false;            // 3.1.76 : la tâche repart de zéro (pas d'attente) pour se reconnecter
inline volatile bool renvoyer = true;          // la tâche demande que l'image courante soit renvoyée (connexion, échec)
inline volatile bool adresseNouvelle = false;  // la tâche a trouvé un écran : la boucle garde son adresse
inline volatile bool oubliFait = false;        // « Oublier » : la boucle efface l'adresse gardée
inline volatile uint32_t nbImages = 0, nbErreurs = 0;      // nbImages : images CONFIRMÉES par l'écran (05 00 02 00 03) ; nbErreurs : images non confirmées
struct NotifLog { uint32_t t; uint8_t n; uint8_t d[16]; };      // 3.1.76 : les dernières notifications de l'écran, octet par octet (route /api/led/essai)
inline NotifLog notifLog[24]; inline volatile uint32_t notifNb = 0;
inline volatile uint32_t nbEnvoyees = 0, tConfirme = 0;    // nbEnvoyees : images écrites ; tConfirme : instant de la dernière confirmation (0 = jamais)
inline volatile uint8_t derNotif[8] = {0}; inline volatile uint8_t derNotifN = 0; inline volatile uint32_t nbNotifs = 0;      // dernière notification reçue de l'écran (diagnostic)
inline volatile uint8_t methEnvoi = 0;         // 0 PNG compressé (comme le téléphone) ; 1 PNG brut (ancien) ; 2 compressé + commande de sortie du texte/animation à la poignée de main
inline volatile bool reMain = false;           // la tâche refait la poignée de main (changement de méthode)
inline volatile bool listeConfirmee = false;
inline volatile int lumVoulue = 60;            // 0..100
// 3.1.81 : réglages de comportement (route /api/led/regles et page « Comportement »)
inline uint8_t defautAff = 0;                  // affichage par défaut : 0 infos Core2, 1 horloge, 2 photo, 3 gif, 4 personnage, 5 diaporama
inline uint8_t reactMasque = 31;               // réactions du Core2 : 1 repas, 2 jeu gagné, 4 colère, 8 branché, 16 message
inline bool nuitFaible = false, nuitEteint = false, nuitActive = false, nuitCoupe = false, defautFait = false;
inline uint8_t nuitDebut = 21, nuitFin = 7, lumNuit = 15; inline int lumJour = 60; inline uint16_t prioAppliS = 60;
inline char phChoisie[48] = "", gifChoisi[48] = "";
inline uint8_t mediaType = 0; inline int mediaN = 0, mediaSel = 0; inline char mediaNom[60][48]; inline char mediaMsg[72] = ""; inline uint32_t mediaMsgFin = 0;
void mediaLister(int type); const char* mediaAfficher(int type, const char* nom, bool retenir); bool mediaSupprimer(int type, const char* nom); void mediaDiaporama(int type); void mediaTick(uint32_t m); void mediaDefaut(int kind);
inline volatile bool lumAEnvoyer = false;
inline char nomEcran[24] = "", adrEcran[20] = "", erreurTxt[80] = "";
inline volatile uint8_t typeAdr = 0;
inline uint8_t mode = MO_HORLOGE;
inline char texteDefil[130] = "BONJOUR"; inline uint32_t couleurTexte = LED_RVB(0, 255, 120);
// 3.1.66 : réglages gardés en mémoire permanente
inline uint8_t vitesse = 5;                                  // 1 à 10, valable pour tous les modes (texte, animations, diaporama...)
inline uint8_t stTexte = 0, sensTexte = 0, fondTexteN = 0, coulTexteN = 0, styleHor = 0, coulHor = 0, formePerso = 0, qualite = 0;
inline bool clignTexte = false, arcTexte = false;
inline volatile int niveauEnvoi = 0;                         // niveau d'envoi utilisé : 0 haute, 1 moyenne, 2 basse, 3 secours
inline volatile int niveauReussi = -1;                       // dernier niveau dont l'écran a confirmé la réception (-1 = aucun)
inline volatile uint8_t okSuite = 0;
inline uint8_t msgChoisi = 0; inline uint8_t diapoIdx = 0; inline uint32_t diapoT0 = 0;
inline float facteurVit() { return powf(1.25f, (float)vitesse - 5.0f); }

// ---- appareils vus pendant la dernière recherche (rangés : écrans LED d'abord, puis par force du signal)
struct Vu { char nom[24]; char adr[20]; uint8_t type; int8_t rssi; bool led; uint8_t via; };      // via : 1 repéré par le nom (LED_BLE_...), 2 par le service annoncé (fa00, non vérifié), 3 les deux
#define LED_NVUS 10
inline Vu vus[LED_NVUS]; inline volatile int nbVus = 0, nbTotal = -1;      // nbTotal : -1 = jamais cherché
inline volatile bool balayage = false;
inline volatile uint32_t nbBalayages = 0;      // 3.1.73 : nombre de recherches terminées (la route /api/led/scan attend qu'il change)

// ---- 3.1.73 : état en direct de la connexion et rapport d'autotest (écrits par la tâche Bluetooth, lus par la page, le web et l'USB)
enum { PH_REPOS = 0, PH_SCAN, PH_TROUVE, PH_CONNEXION, PH_SERVICES, PH_ECRITURE, PH_CONNECTE, PH_ECHEC, PH_TEST };
inline const char* const NOMS_PHASES[9] = {"repos", "scan", "trouve", "connexion", "services", "ecriture_test", "connecte", "echec", "autotest"};
inline volatile uint8_t phaseLive = PH_REPOS;
inline char detailPhase[112] = "";            // ce que fait la tâche en ce moment, ou la raison précise du dernier échec
inline char erreurDetail[112] = "";           // dernière erreur précise de connexion (code NimBLE, délai, étape)
inline char hsDetail[72] = "";                // poignée de main : étape qui a échoué
inline volatile uint8_t envoiErr = 0;         // dernier envoi : 0 réussi, 1 écriture refusée, 2 pas d'accusé de l'écran
inline volatile uint16_t envoiMorceaux = 0, envoiTotal = 0; inline volatile uint32_t envoiMs = 0;
enum { T_MEM = 0, T_BT, T_SCAN, T_CONN, T_SERV, T_ENVOI, T_DECO, T_NB };
enum { TS_ATTENTE = 0, TS_COURS, TS_OK, TS_ECHEC, TS_SAUTE };
inline const char* const NOMS_ETAPES[T_NB] = {"Mémoire libre", "Bluetooth prêt", "Écran vu, signal", "Connexion", "Services, caractéristiques", "Image test, accusé", "Déconnexion propre"};
inline const char* const CLES_ETAPES[T_NB] = {"memoire", "bluetooth", "scan", "connexion", "services", "envoi", "deconnexion"};
struct Etape { uint8_t st; uint32_t ms; char det[104]; };
struct Rapport { Etape e[T_NB]; volatile bool enCours; volatile bool fini; bool ok; bool automatique; uint32_t numero, t0, duree; char resume[112]; };
inline Rapport* rap = nullptr;                // en mémoire externe, créé au premier besoin
inline volatile bool pTest = false;           // un autotest est demandé (lu par la tâche Bluetooth)
inline bool testAutoFait = false;
inline uint32_t crcDepose = 0;      // CRC de la dernière image déposée (déplacé ici en 3.1.73 : l'autotest le remet à zéro)
inline void phaseFixer(uint8_t p, const char* d) { snprintf(detailPhase, sizeof(detailPhase), "%s", d ? d : ""); phaseLive = p; }

// ---- tampons (alloués seulement au premier besoin, de préférence en PSRAM)
inline uint8_t* tampon(size_t n) {
  uint8_t* p = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : (uint8_t*)malloc(n);
}
inline bool rapportPret() { if (!rap) { rap = (Rapport*)tampon(sizeof(Rapport)); if (rap) memset(rap, 0, sizeof(Rapport)); } return rap != nullptr; }
inline uint8_t *slot = nullptr, *envoi = nullptr, *travail = nullptr;      // slot : image déposée par la boucle ; envoi : copie de travail de la tâche
inline size_t slotN = 0; inline volatile bool slotNouveau = false;
inline SemaphoreHandle_t mtx = nullptr; inline QueueHandle_t file = nullptr; inline EventGroupHandle_t evt = nullptr;
inline TaskHandle_t tache = nullptr;
enum { C_CHERCHER = 1, C_CONNECTER, C_DECO, C_OUBLIER, C_RECO, C_TEST, C_AUTO };
struct Cmd { uint8_t t; int16_t v; };

// ---------------------------------------------------------------- Bluetooth : tout se passe dans la tâche
enum { EV_HS1 = 1, EV_HS2 = 2, EV_IMG = 4, EV_LUM = 8, EV_LISTE = 16 };
inline NimBLEClient* cli = nullptr;
inline NimBLERemoteCharacteristic *chW = nullptr, *chN = nullptr;
inline bool avecReponse = true;      // 3.1.73 : morceaux écrits AVEC réponse (comme Bk-Light-AppBypass et pypixelcolor par défaut) ; avant : sans réponse
inline uint16_t taille = 20;          // taille d'un morceau

inline void surNotif(NimBLERemoteCharacteristic*, uint8_t* d, size_t n, bool) {
  if (!evt || n < 1) return;
  { NotifLog& L = notifLog[notifNb % 24]; L.t = millis(); L.n = (uint8_t)(n < 16 ? n : 16); for (size_t i = 0; i < L.n; i++) L.d[i] = d[i]; notifNb = notifNb + 1; }
  { const size_t k = n < 8 ? n : 8; for (size_t i = 0; i < k; i++) derNotif[i] = d[i]; derNotifN = (uint8_t)k; nbNotifs = nbNotifs + 1; }
  if (n < 4) return;
  if ((d[0] == 0x0C || d[0] == 0x0B) && d[1] == 0 && d[2] == 0x01 && d[3] == 0x80) xEventGroupSetBits(evt, EV_HS1);
  else if (d[0] == 0x08 && d[1] == 0 && d[2] == 0x05 && d[3] == 0x80) xEventGroupSetBits(evt, EV_HS2);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && (d[2] == 0x00 || d[2] == 0x02 || d[2] == 0x03) && d[3] == 0 && d[4] == 0x03) xEventGroupSetBits(evt, EV_IMG);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x04 && d[3] == 0x80 && d[4] == 0x01) xEventGroupSetBits(evt, EV_LUM);
  else if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x08 && d[3] == 0x80 && d[4] == 0x01) xEventGroupSetBits(evt, EV_LISTE);
}
inline bool ecrireBle(const uint8_t* d, size_t n, bool rep) { return chW && cli && cli->isConnected() && chW->writeValue(d, n, rep); }
inline bool attendre(EventBits_t b, uint32_t ms) { return (xEventGroupWaitBits(evt, b, pdTRUE, pdFALSE, pdMS_TO_TICKS(ms)) & b) != 0; }
// 3.1.78 : efface ce que l'écran garde en mémoire (le gros texte jaune du programme d'origine) : emplacements 1 à 32 supprimés (ipixel_qt protocol.py delete_slots : len | 02 01 | nombre sur 2 octets | emplacements), puis, si tout : tout le contenu mémorisé (clear_all : 04 00 03 80, pypixelcolor clear.py)
inline void effacerEcran(bool tout) {
  uint8_t del[38]; del[0] = 38; del[1] = 0; del[2] = 0x02; del[3] = 0x01; del[4] = 32; del[5] = 0; for (int i = 0; i < 32; i++) del[6 + i] = (uint8_t)(i + 1);
  ecrireBle(del, 38, true); vTaskDelay(pdMS_TO_TICKS(500));
  if (tout) { static const uint8_t clr[4] = {0x04, 0x00, 0x03, 0x80}; ecrireBle(clr, 4, true); vTaskDelay(pdMS_TO_TICKS(2000)); }
  nbEffaces = nbEffaces + 1; effaceFait = true; effacePrefs = true;
}
// 3.1.79 : allumer l'écran : 05 00 07 01 01 (pypixelcolor set_power.py ; ipixel_qt protocol.py power()), puis la luminosité 05 00 04 80 <0..100> (set_brightness.py ; ipixel_qt brightness() ; ha-bk-light-panel brightness_command)
inline void allumerEcran(int lum) {
  static const uint8_t on[5] = {0x05, 0x00, 0x07, 0x01, 0x01};
  ecrireBle(on, 5, false); vTaskDelay(pdMS_TO_TICKS(250));
  if (lum < 0) lum = 0; if (lum > 100) lum = 100;
  uint8_t c[5] = {0x05, 0x00, 0x04, 0x80, (uint8_t)lum};
  xEventGroupClearBits(evt, EV_LUM); if (ecrireBle(c, 5, false)) { attendre(EV_LUM, 800); vTaskDelay(pdMS_TO_TICKS(200)); }
  ecranAllume = true;
}
inline void eteindreEcran() { static const uint8_t off[5] = {0x05, 0x00, 0x07, 0x01, 0x00}; ecrireBle(off, 5, false); vTaskDelay(pdMS_TO_TICKS(250)); ecranAllume = false; }
inline bool poigneeDeMain() {
  uint8_t a[8] = {0x08, 0x00, 0x01, 0x80, 0x0E, 0x06, 0x32, 0x00};
  { const time_t tt = time(nullptr); struct tm lt; if (tt > 1700000000 && localtime_r(&tt, &lt)) { a[4] = (uint8_t)lt.tm_hour; a[5] = (uint8_t)lt.tm_min; a[6] = (uint8_t)lt.tm_sec; } }      // 3.1.79 : l'heure réelle (pypixelcolor build_get_device_info_command : 08 00 01 80 H M S 00)
  liveActif = false; precOk = false;
  static const uint8_t b[4] = {0x04, 0x00, 0x05, 0x80};
  hsDetail[0] = 0;
  xEventGroupClearBits(evt, EV_HS1 | EV_HS2);
  if (!ecrireBle(a, 8, false)) { snprintf(hsDetail, sizeof(hsDetail), "écriture refusée à la 1re étape"); return false; }
  if (!attendre(EV_HS1, 5000)) { snprintf(hsDetail, sizeof(hsDetail), "pas de réponse à la 1re étape (5 s)"); return false; }
  vTaskDelay(pdMS_TO_TICKS(200));
  if (!ecrireBle(b, 4, false)) { snprintf(hsDetail, sizeof(hsDetail), "écriture refusée à la 2e étape"); return false; }
  if (!attendre(EV_HS2, 5000)) snprintf(hsDetail, sizeof(hsDetail), "2e réponse absente (facultative)");      // facultatif : certains écrans ne répondent pas
  vTaskDelay(pdMS_TO_TICKS(200));
  if (effacerVeut) { effacerVeut = false; effacerEcran(effacerTout); }      // 3.1.79 : seulement sur demande manuelle (/api/led/effacer ou /usine avec confirmer=1)
  allumerEcran(lumVoulue);      // 3.1.79 : à chaque connexion : allumer, luminosité (60 % par défaut) ; l'heure est dans la poignée de main      // 3.1.78 : une fois au premier branchement, puis à la demande (/api/led/effacer)
  if (variante == 11 || variante == 12) { static const uint8_t ent[5] = {0x05, 0x00, 0x04, 0x01, 0x01}; ecrireBle(ent, 5, false); vTaskDelay(pdMS_TO_TICKS(250)); liveActif = true; }      // 3.1.78 : mode « direct » (DIY) : les images brutes y restent affichées (ipixel_qt client.py rgb() : ENTER_CLEAR puis images brutes)
  if (variante == 5 || variante == 8 || variante == 9) { static const uint8_t qdiy0[5] = {0x05, 0x00, 0x04, 0x01, 0x00}; ecrireBle(qdiy0, 5, false); vTaskDelay(pdMS_TO_TICKS(300)); }
  if (variante == 5) { static const uint8_t qdiy[5] = {0x05, 0x00, 0x04, 0x01, 0x00}; ecrireBle(qdiy, 5, false); vTaskDelay(pdMS_TO_TICKS(300)); }      // 3.1.77 : quitter le mode DIY (go-ipxl : SwitchToDiyFunMode(0) = 05 00 04 01 00) : l'écran garde ce mode d'un essai à l'autre
  if (sortie & 1) { static const uint8_t diy[5] = {0x05, 0x00, 0x04, 0x01, 0x01}; ecrireBle(diy, 5, false); vTaskDelay(pdMS_TO_TICKS(250)); }      // 3.1.76 : mode DIY (les images envoyées remplacent le texte ou le programme gardés dans l'écran) ; d'après le protocole des projets publics (go-ipxl : SwitchToDiyFunMode = 05 00 04 01 mode)
  if (methEnvoi == 2 || (sortie & 4)) {      // essai : liste de lecture « emplacement 101 » (l'image directe) pour quitter le texte ou l'animation gardés dans l'écran
    static const uint8_t l[7] = {0x07, 0x00, 0x08, 0x80, 0x01, 0x00, 0x65};
    xEventGroupClearBits(evt, EV_LISTE);
    if (ecrireBle(l, 7, false)) { listeConfirmee = attendre(EV_LISTE, 3000); vTaskDelay(pdMS_TO_TICKS(200)); }
  }
  return true;
}
inline bool envoyerTrame(const uint8_t* t, size_t n) {
  const uint8_t ve = (variante == 9 && typEnCours == 2) ? 11 : variante;      // 3.1.79 : en variante 9, les images qui bougent (animations, infos) passent en mode direct : jamais d'écriture en mémoire flash à chaque image
  if (ve == 11 && !liveActif) { static const uint8_t ent[5] = {0x05, 0x00, 0x04, 0x01, 0x01}; ecrireBle(ent, 5, false); vTaskDelay(pdMS_TO_TICKS(250)); liveActif = true; }
  else if (ve == 9 && liveActif) { static const uint8_t qd[5] = {0x05, 0x00, 0x04, 0x01, 0x00}; ecrireBle(qd, 5, false); vTaskDelay(pdMS_TO_TICKS(250)); liveActif = false; }
  xEventGroupClearBits(evt, EV_IMG);
  nbEnvoyees = nbEnvoyees + 1;
  const int niv = niveauEnvoi;      // 3.1.66 : qualité réduite = paquets plus petits, pause plus longue entre eux
  // 3.1.73 : morceaux de 244 octets au plus, écrits AVEC réponse (protocole public : pypixelcolor 244 octets avec réponse par défaut ; Bk-Light-AppBypass écrit la trame avec réponse)
  uint16_t tl = taille; if (tl > 244 && !(sortie & 8)) tl = 244; if (niv == 1 && tl > 100) tl = 100; else if (niv >= 2 && tl > 20) tl = 20;
  const bool rep = !(ve == 1 || ve == 2 || ve == 5 || ve == 8); const uint32_t pauseMs = (!rep && niv == 0) ? 20 : niv == 0 ? ((sortie & 8) ? 20 : 5) : (niv == 1 ? 35 : 70);      // bit 8 : la découpe de la 3.1.72 (morceaux de la taille de la liaison, 20 ms entre deux)
  envoiErr = 0; envoiMorceaux = 0; envoiTotal = (uint16_t)((n + tl - 1) / tl); const uint32_t t0 = millis();
  if (ve == 12) { static const uint8_t keep[5] = {0x05, 0x00, 0x04, 0x01, 0x03}; ecrireBle(keep, 5, false); vTaskDelay(pdMS_TO_TICKS(60)); }      // 3.1.78 : ENTER_KEEP (ipixel_qt LiveMode 3)
  for (size_t o = 0; o < n; o += tl) {
    size_t k = n - o < tl ? n - o : tl;
    if (!ecrireBle(t + o, k, rep)) { envoiErr = 1; envoiMs = millis() - t0; return false; }
    envoiMorceaux = (uint16_t)(envoiMorceaux + 1);
    if (o + k < n) vTaskDelay(pdMS_TO_TICKS(pauseMs));
  }
  const bool sansAcc = (ve == 6 || ve == 11 || ve == 12);      // image brute : l'écran ne répond pas toujours (non exigé)
  const bool acc = attendre(EV_IMG, sansAcc ? 1500 : 5000);
  const bool ok = acc || sansAcc; envoiSansAccuse = sansAcc && !acc;
  envoiMs = millis() - t0;
  if (ok && ve == 12) { static const uint8_t qk[5] = {0x05, 0x00, 0x04, 0x01, 0x02}; ecrireBle(qk, 5, false); vTaskDelay(pdMS_TO_TICKS(60)); }      // 3.1.78 : QUIT_KEEP_CURRENT : quitte le mode direct en gardant l'image affichée
  if (ok && ve == 8) { static const uint8_t l[7] = {0x07, 0x00, 0x08, 0x80, 0x01, 0x00, 0x65}; xEventGroupClearBits(evt, EV_LISTE); if (ecrireBle(l, 7, false)) listeConfirmee = attendre(EV_LISTE, 600); }      // liste de lecture : l'emplacement 101 seul
  if (ok && ve == 9) { static const uint8_t l[7] = {0x07, 0x00, 0x08, 0x80, 0x01, 0x00, 0x01}; xEventGroupClearBits(evt, EV_LISTE); if (ecrireBle(l, 7, false)) listeConfirmee = attendre(EV_LISTE, 600); }      // liste de lecture : l'emplacement 1 seul (celui où l'image vient d'être enregistrée)
  if (ok && acc && (sortie & 2)) {      // 3.1.76 : l'image est reçue : on dit à l'écran de jouer la liste 101 (l'emplacement où la trame vient d'être rangée)
    static const uint8_t l[7] = {0x07, 0x00, 0x08, 0x80, 0x01, 0x00, 0x65};
    xEventGroupClearBits(evt, EV_LISTE); if (ecrireBle(l, 7, false)) { listeConfirmee = attendre(EV_LISTE, 400); }
  }
  if (ok) {
    uint32_t m = millis(); tConfirme = m ? m : 1;
    if (ve == 0 && (nbEnvoyees % 30u) == 0u) { static const uint8_t v[5] = {0x05, 0x00, 0x00, 0x01, 0x00}; ecrireBle(v, 5, false); }      // validation toutes les 30 images (Bk-Light-AppBypass : FRAME_VALIDATION)
  } else envoiErr = 2;
  return ok;
}
// 3.1.77 : variante 7 : pixel par pixel, comme le protocole « mode DIY » (go-ipxl SendPixels, pypixelcolor set_pixel) : 05 00 04 01 01 puis, par couleur : longueur | 00 | 05 01 | 00 | R G B | x y x y ...
inline bool envoyerPixels(const uint8_t* rvb) {
  static const uint8_t diy[5] = {0x05, 0x00, 0x04, 0x01, 0x01};
  uint8_t* fait = (uint8_t*)heap_caps_calloc(1024, 1, MALLOC_CAP_SPIRAM); if (!fait) return false;
  nbEnvoyees = nbEnvoyees + 1; envoiErr = 0; envoiMorceaux = 0; envoiTotal = 0; envoiSansAccuse = true; const uint32_t t0 = millis();
  bool ok = ecrireBle(diy, 5, false); vTaskDelay(pdMS_TO_TICKS(250));
  uint8_t pq[8 + 240];
  for (int i = 0; ok && i < 1024; i++) {
    if (fait[i]) continue;
    const uint8_t* c = rvb + i * 3; fait[i] = 1;
    if (!c[0] && !c[1] && !c[2]) continue;      // noir : éteint (le mode DIY commence par tout effacer)
    int k = 0; pq[2] = 0x05; pq[3] = 0x01; pq[4] = 0; pq[5] = c[0]; pq[6] = c[1]; pq[7] = c[2];
    for (int j = i; j < 1024; j++) {
      if (fait[j] && j != i) continue;
      const uint8_t* d = rvb + j * 3;
      if (d[0] == c[0] && d[1] == c[1] && d[2] == c[2]) { fait[j] = 1; pq[8 + k * 2] = (uint8_t)(j % 32); pq[9 + k * 2] = (uint8_t)(j / 32); k++; if (k == 120) { pq[0] = (uint8_t)(8 + k * 2); pq[1] = 0; ok = ecrireBle(pq, 8 + k * 2, true); envoiMorceaux = (uint16_t)(envoiMorceaux + 1); vTaskDelay(pdMS_TO_TICKS(15)); k = 0; if (!ok) break; } }
    }
    if (ok && k) { pq[0] = (uint8_t)(8 + k * 2); pq[1] = 0; ok = ecrireBle(pq, 8 + k * 2, true); envoiMorceaux = (uint16_t)(envoiMorceaux + 1); vTaskDelay(pdMS_TO_TICKS(15)); }
  }
  if (ok && variante == 10) { static const uint8_t qk[5] = {0x05, 0x00, 0x04, 0x01, 0x02}; ecrireBle(qk, 5, false); vTaskDelay(pdMS_TO_TICKS(100)); }      // 3.1.78 : QUIT_KEEP_CURRENT
  heap_caps_free(fait);
  envoiMs = millis() - t0; envoiTotal = envoiMorceaux;
  if (ok) tConfirme = millis() ? millis() : 1; else envoiErr = 1;
  return ok;
}
// 3.1.80 : envoi rapide en mode direct (variante 11) : écriture SANS réponse, morceaux de MTU-3 (509 octets avec un MTU de 512), aucune pause ; si la pile Bluetooth est pleine on réessaie 2 ms plus tard (contrôle de flux) ; aucune attente d'accusé
inline bool ecrireSR(const uint8_t* d, size_t k) {
  for (int i = 0; i < 100; i++) { if (ecrireBle(d, k, false)) return true; if (!cli || !cli->isConnected()) return false; vTaskDelay(pdMS_TO_TICKS(2)); }
  return false;
}
// paquets de pixels (mode direct, ipixel_qt/go-ipxl SendPixels) : seulement les pixels qui ont changé depuis l'image précédente, groupés par couleur
inline bool envoyerDeltaPix(const uint8_t* rvb, size_t& octets) {
  uint8_t* dn = (uint8_t*)heap_caps_calloc(1024, 1, MALLOC_CAP_SPIRAM); if (!dn) return false;
  bool ok = true; uint8_t pq[8 + 240];
  for (int i = 0; ok && i < 1024; i++) {
    if (dn[i] || !memcmp(rvb + i * 3, precFr + i * 3, 3)) continue;
    const uint8_t* c = rvb + i * 3; int k = 0; pq[2] = 0x05; pq[3] = 0x01; pq[4] = 0; pq[5] = c[0]; pq[6] = c[1]; pq[7] = c[2];
    for (int j = i; j < 1024 && k < 120; j++) {
      if (dn[j] || !memcmp(rvb + j * 3, precFr + j * 3, 3) || memcmp(rvb + j * 3, c, 3)) continue;
      dn[j] = 1; pq[8 + k * 2] = (uint8_t)(j % 32); pq[9 + k * 2] = (uint8_t)(j / 32); k++;
    }
    pq[0] = (uint8_t)(8 + k * 2); pq[1] = 0; ok = ecrireSR(pq, 8 + (size_t)k * 2); octets += 8 + (size_t)k * 2; envoiMorceaux = (uint16_t)(envoiMorceaux + 1);
  }
  heap_caps_free(dn); return ok;
}
inline bool envoyerRapide(const uint8_t* t, size_t n) {
  const uint32_t t0 = millis(); nbEnvoyees = nbEnvoyees + 1; envoiErr = 0; envoiMorceaux = 0; envoiSansAccuse = true;
  if (!liveActif) { static const uint8_t ent[5] = {0x05, 0x00, 0x04, 0x01, 0x01}; ecrireBle(ent, 5, false); vTaskDelay(pdMS_TO_TICKS(250)); liveActif = true; precOk = false; }
  if (!precFr) precFr = (uint8_t*)heap_caps_malloc(3072, MALLOC_CAP_SPIRAM);
  const uint8_t* rvb = t + 9; size_t octets = 0; bool ok = true, fait = false;
  if (deltaPix && precOk && precFr && n == 3081) {
    int chg = 0; for (int i = 0; i < 1024 && chg <= 80; i++) if (memcmp(rvb + i * 3, precFr + i * 3, 3)) chg++;
    if (chg == 0) { envoiMs = 0; return true; }
    if (chg <= 80) { ok = envoyerDeltaPix(rvb, octets); fait = true; }      // peu de pixels : seulement eux ; sinon l'image complète
  }
  if (!fait) {
    uint16_t tl = taille; if (tl > 509) tl = 509; if (tl < 20) tl = 20;
    for (size_t o = 0; o < n; o += tl) { const size_t k = n - o < tl ? n - o : tl; if (!ecrireSR(t + o, k)) { ok = false; break; } envoiMorceaux = (uint16_t)(envoiMorceaux + 1); octets += k; }
  }
  if (ok && precFr && n == 3081) { memcpy(precFr, rvb, 3072); precOk = true; } else precOk = false;
  envoiMs = millis() - t0; envoiTotal = envoiMorceaux;
  if (ok) { const uint32_t m = millis(); tFr[iFr & 31] = m ? m : 1; iFr = (uint8_t)(iFr + 1); nbFr = nbFr + 1; msImgEma = msImgEma ? (msImgEma * 3 + envoiMs) / 4 : envoiMs; octImg = (uint32_t)octets; tConfirme = m ? m : 1; }
  else envoiErr = 1;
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

// 3.1.69 : mémoire, reconnexion, écran pris. Les demandes de mémoire sont posées par la tâche Bluetooth et exécutées par la boucle principale (ledMemoireTick dans le programme principal).
inline volatile int demandeMem = 0;                  // 0 rien ; 1 serveur web coupé ; 2 serveur web et Wi-Fi coupés (le temps d'initialiser le Bluetooth)
inline volatile bool memPrete = false, memTient = false;      // memPrete : la boucle a fait ce qui était demandé ; memTient : le Wi-Fi est tenu éteint
inline volatile uint32_t memAvant = 0, blocAvant = 0, memBt = 0, nbReco = 0, nbInitOk = 0;      // mémoire rapide libre / plus gros bloc avant l'initialisation, coût du Bluetooth, nombre de reconnexions manuelles et d'initialisations réussies
inline volatile uint8_t essaisInit = 0; inline volatile int dernierCode = 0; inline volatile bool ecranPris = false; inline volatile bool pReco = false;
inline uint32_t memInterne() { return (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
inline uint32_t blocInterne() { return (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
inline volatile bool pauseMaj = false, bleArrete = false;      // 3.1.65 : mise à jour par Wi-Fi en cours : le Bluetooth est coupé pour libérer la mémoire (rien n'est effacé des réglages)
inline bool bleInit = false;
// demandes en attente (posées par la file de commandes, lues seulement par la tâche)
inline bool pScan = false, pDeco = false, pOubli = false; inline int pCo = -2;      // pCo : -2 aucune, -1 le meilleur écran, sinon le numéro dans la liste
inline void traiterCmds(bool bloquer, uint32_t ms = 100) {
  Cmd c; TickType_t w = bloquer ? pdMS_TO_TICKS(ms) : 0;
  while (xQueueReceive(file, &c, w) == pdTRUE) {
    w = 0;
    if (c.t == C_CHERCHER) pScan = true;
    else if (c.t == C_CONNECTER) pCo = c.v;
    else if (c.t == C_DECO) { pDeco = true; pCo = -2; }
    else if (c.t == C_OUBLIER) { pOubli = true; pCo = -2; }
    else if (c.t == C_RECO) { pReco = true; pCo = -2; }
    else if (c.t == C_TEST) pTest = true;
    else if (c.t == C_AUTO) pAuto = true;
  }
}
inline bool enAttente() { return pScan || pDeco || pOubli || pReco || pTest || pAuto || pCo != -2 || pauseMaj; }
// pause découpée en tranches : une demande l'interrompt
inline void pause(uint32_t ms) { uint32_t fin = millis() + ms; while ((int32_t)(fin - millis()) > 0 && !enAttente()) traiterCmds(true); }

// libération propre du client : déconnexion, attente, puis suppression (avant chaque essai, avant une mise à jour ou un redémarrage)
inline void libererClient() {
  if (cli) {
    if (cli->isConnected()) { cli->disconnect(); for (int i = 0; i < 20 && cli->isConnected(); i++) vTaskDelay(pdMS_TO_TICKS(100)); }
    NimBLEDevice::deleteClient(cli); cli = nullptr;
  }
  chW = chN = nullptr; vTaskDelay(pdMS_TO_TICKS(150));
}
// 3.1.69 : initialisation du Bluetooth en trois temps. 1) directement si la mémoire rapide suffit ; 2) serveur web coupé ; 3) Wi-Fi coupé aussi (rendu après).
// Un drapeau « bleinit » est posé pendant l'initialisation : si le Core2 redémarre à cause d'elle, il ne recommence pas tout seul (le bouton Reconnecter permet d'essayer).
inline bool initBle() {
  bool& ok = bleInit; if (ok) return true;
  essaisInit = (uint8_t)(essaisInit + 1);
  memAvant = memInterne(); blocAvant = blocInterne();
  for (int niv = 0; niv <= 2; niv++) {
    if (pauseMaj) { demandeMem = 0; return false; }
    if (niv > 0) {
      memPrete = false; demandeMem = niv;
      for (int i = 0; i < 60 && !memPrete && !pauseMaj; i++) vTaskDelay(pdMS_TO_TICKS(50));
      vTaskDelay(pdMS_TO_TICKS(niv == 2 ? 700 : 250));
    }
    const uint32_t tot = memInterne(), bloc = blocInterne();
    if (niv < 2 && (tot < 60000u || bloc < 20000u)) continue;      // trop juste : on libère davantage
    const uint32_t avant = tot;
    prefs.putBool("bleinit", true);
    const bool bon = NimBLEDevice::init("");
    prefs.putBool("bleinit", false);
    if (bon) {
      NimBLEDevice::setMTU(512);
      const uint32_t apres = memInterne(); memBt = avant > apres ? avant - apres : 0; nbInitOk = nbInitOk + 1;
      ok = true; erreurTxt[0] = 0; demandeMem = 0; return true;
    }
    NimBLEDevice::deinit(true);
  }
  demandeMem = 0; strcpy(erreurTxt, "Mémoire insuffisante"); return false;
}

// 3.1.73 : texte français d'un code d'erreur NimBLE (hôte : 1 à 28 ; 0x100 + x : réponse ATT ; 0x200 + x : erreur de la puce Bluetooth, codes HCI)
inline const char* texteCode(int rc) {
  switch (rc) {
    case 0: return "aucun code";
    case 1: return "Bluetooth occupé, à réessayer";
    case 2: return "connexion déjà en cours (écran déjà pris ?)";
    case 3: return "paramètre refusé";
    case 5: return "introuvable";
    case 6: return "mémoire du Core2 insuffisante";
    case 7: return "plus connecté";
    case 12: return "la puce Bluetooth du Core2 signale une erreur";
    case 13: return "délai dépassé";
    case 15: return "Bluetooth occupé";
    case 16: return "refusé";
    case 19: return "la puce Bluetooth ne répond pas (délai)";
    case 21: return "pas d'adresse Bluetooth";
    case 22: return "Bluetooth pas prêt";
    case 23: case 24: case 25: case 26: return "sécurité ou appairage exigé";
    case 0x200 + 0x05: return "authentification refusée";
    case 0x200 + 0x08: return "liaison perdue : délai dépassé (écran trop loin ou éteint)";
    case 0x200 + 0x0D: case 0x200 + 0x0E: case 0x200 + 0x0F: return "l'écran refuse la connexion (déjà pris par un autre appareil ?)";
    case 0x200 + 0x13: return "l'écran a coupé la liaison";
    case 0x200 + 0x16: return "liaison coupée par le Core2";
    case 0x200 + 0x3E: return "l'écran n'a pas répondu à la connexion (pris par un autre appareil, éteint ou trop loin)";
    case 0x100 + 0x03: return "écriture non permise";
    case 0x100 + 0x05: return "authentification exigée par l'écran";
    case 0x100 + 0x0F: return "chiffrement exigé par l'écran";
  }
  if (rc >= 0x200 && rc < 0x300) return "erreur de la puce Bluetooth";
  if (rc >= 0x100 && rc < 0x200) return "erreur de l'écran (ATT)";
  return "erreur Bluetooth";
}
inline const char* forceSignal(int rssi) { return rssi > -60 ? "fort" : (rssi > -75 ? "moyen" : "faible"); }

// recherche de 6 secondes : tous les appareils vus sont gardés (les 10 premiers)
inline void balayer(uint32_t dureeMs = 6000) {      // 3.1.76 : 6 s à la demande, 3,5 s en recherche automatique (léger)
  balayage = true; phaseFixer(PH_SCAN, dureeMs > 4000 ? "Recherche des appareils Bluetooth (6 s)..." : "Recherche de l'écran (3 s)...");
  NimBLEScan* sc = NimBLEDevice::getScan();
  sc->setActiveScan(true); sc->setInterval(100); sc->setWindow(90);
  NimBLEScanResults r = sc->getResults(dureeMs, false);
  static Vu tmp[LED_NVUS]; int n = 0; const int tot = r.getCount();
  static const NimBLEUUID uSvc("0000fa00-0000-1000-8000-00805f9b34fb");      // service annoncé par ces écrans : HYPOTHÈSE (non vérifié), sert seulement à repérer
  for (int i = 0; i < tot; i++) {
    const NimBLEAdvertisedDevice* d = r.getDevice(i); if (!d) continue;
    Vu v; std::string nm = d->getName(), ad = d->getAddress().toString();
    const bool parNom = nomLed(nm), parSvc = d->isAdvertisingService(uSvc);
    v.via = (uint8_t)((parNom ? 1 : 0) | (parSvc ? 2 : 0)); v.led = parNom || parSvc;
    int rs = d->getRSSI(); v.rssi = (int8_t)(rs < -127 ? -127 : (rs > 0 ? 0 : rs)); v.type = d->getAddress().getType();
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
  char b[112];
  if (n > 0 && vus[0].led) snprintf(b, sizeof(b), "Écran vu : %s, signal %d dBm (%s), %d appareils vus", vus[0].nom, (int)vus[0].rssi, forceSignal(vus[0].rssi), tot);
  else if (tot == 0) snprintf(b, sizeof(b), "Aucun appareil Bluetooth vu en 6 s");
  else snprintf(b, sizeof(b), "%d appareils vus, aucun écran LED", tot);
  phaseFixer(n > 0 && vus[0].led ? PH_TROUVE : PH_REPOS, b);
  nbBalayages = nbBalayages + 1; balayage = false;
}
inline int meilleurEcran() { for (int i = 0; i < nbVus; i++) if (vus[i].led) return i; return -1; }

// 3.1.73 : la connexion est découpée en trois temps (liaison, services, poignée de main) pour que l'autotest et la connexion normale partagent le même code
// et que chaque échec dise précisément où et pourquoi (code NimBLE, délai, caractéristique introuvable...).
inline char infoServ[112] = "";      // résultat de la découverte : service et caractéristiques trouvés
inline uint32_t msLiaison = 0, msServ = 0; inline uint16_t mtuLiaison = 0;
inline bool ouvrirLiaison(const NimBLEAddress& adr) {
  libererClient();      // jamais de vieux client : déconnexion puis suppression avant chaque essai
  cli = NimBLEDevice::createClient();
  if (!cli) { dernierCode = 6; strcpy(erreurTxt, "Mémoire insuffisante"); snprintf(erreurDetail, sizeof(erreurDetail), "Client Bluetooth impossible à créer : mémoire du Core2 insuffisante (code NimBLE 6)"); return false; }
  cli->setConnectTimeout(8000);
  cli->setConnectionParams(6, 12, 0, 200);      // 3.1.80 : intervalle de connexion le plus court demandé : 7,5 à 15 ms (unités de 1,25 ms)
  const uint32_t t0 = millis();
  const bool ok = cli->connect(adr);
  msLiaison = millis() - t0;
  if (!ok) {
    const int rc = cli->getLastError(); dernierCode = rc;
    if (rc == 2 || rc == 0x200 + 0x3E || (rc >= 0x200 + 0x0D && rc <= 0x200 + 0x0F)) ecranPris = true;
    strcpy(erreurTxt, "Connexion refusée par l'appareil");
    snprintf(erreurDetail, sizeof(erreurDetail), "Connexion refusée : %s (code NimBLE %d, %u ms)", texteCode(rc), rc, (unsigned)msLiaison);
    return false;
  }
  mtuLiaison = cli->getMTU();
  cli->updateConnParams(6, 12, 0, 200);
  return true;
}
inline bool trouverCaracs() {
  phaseFixer(PH_SERVICES, "Découverte des services de l'écran...");
  chW = chN = nullptr; infoServ[0] = 0;
  const NimBLEUUID uW(LED_UUID_ECRIT), uN(LED_UUID_NOTIF);
  const uint32_t t0 = millis();
  const std::vector<NimBLERemoteService*>& sv = cli->getServices(true);
  const int ns = (int)sv.size(); std::string svc;
  msServ = millis() - t0;
  if (ns == 0) {
    strcpy(erreurTxt, "Aucun service"); snprintf(erreurDetail, sizeof(erreurDetail), "Découverte des services : aucun service reçu (code NimBLE %d, %u ms)", cli->getLastError(), (unsigned)msServ);
    return false;
  }
  for (NimBLERemoteService* s : sv) {
    if (!chW) { chW = s->getCharacteristic(uW); if (chW) svc = s->getUUID().toString(); }
    if (!chN) chN = s->getCharacteristic(uN);
  }
  msServ = millis() - t0;
  if (!chW || !chN) {
    strcpy(erreurTxt, "Cet appareil n'est pas un écran LED");
    if (!chW && !chN) snprintf(erreurDetail, sizeof(erreurDetail), "Caractéristiques fa02 (écriture) et fa03 (notifications) introuvables parmi %d services : ce n'est pas un écran de ce type", ns);
    else if (!chW) snprintf(erreurDetail, sizeof(erreurDetail), "Caractéristique d'écriture fa02 introuvable (%d services vus)", ns);
    else snprintf(erreurDetail, sizeof(erreurDetail), "Caractéristique de notifications fa03 introuvable (%d services vus)", ns);
    return false;
  }
  if (!chN->subscribe(true, surNotif, true)) {
    strcpy(erreurTxt, "Notifications refusées"); snprintf(erreurDetail, sizeof(erreurDetail), "Abonnement aux notifications (fa03) refusé par l'écran (code NimBLE %d)", cli->getLastError());
    return false;
  }
  snprintf(infoServ, sizeof(infoServ), "%d services, service %s, fa02 écriture %s%s, fa03 notifications, %u ms", ns, svc.c_str(), chW->canWrite() ? "avec réponse" : "", chW->canWriteNoResponse() ? (chW->canWrite() ? " et sans réponse" : "sans réponse") : "", (unsigned)msServ);
  const uint16_t mtu = cli->getMTU(); mtuLiaison = mtu; taille = mtu > 23 ? (uint16_t)(mtu - 3) : 20; if (taille > 509) taille = 509;
  return true;
}
inline bool connecterA(const NimBLEAddress& adr, const char* nom) {
  etat = LE_CONNEXION; phaseFixer(PH_CONNEXION, "Connexion à l'écran...");
  if (!ouvrirLiaison(adr)) { libererClient(); etat = LE_INTROUVABLE; phaseFixer(PH_ECHEC, erreurDetail); return false; }
  chW = chN = nullptr;
  if (!trouverCaracs()) { libererClient(); etat = LE_INTROUVABLE; phaseFixer(PH_ECHEC, erreurDetail); return false; }
  phaseFixer(PH_ECRITURE, "Poignée de main avec l'écran...");
  if (!poigneeDeMain()) { strcpy(erreurTxt, "L'écran ne répond pas"); snprintf(erreurDetail, sizeof(erreurDetail), "Poignée de main ratée : %s", hsDetail); libererClient(); etat = LE_INTROUVABLE; phaseFixer(PH_ECHEC, erreurDetail); return false; }
  strncpy(nomEcran, nom, sizeof(nomEcran) - 1); nomEcran[sizeof(nomEcran) - 1] = 0;
  std::string as = adr.toString(); strncpy(adrEcran, as.c_str(), sizeof(adrEcran) - 1); adrEcran[sizeof(adrEcran) - 1] = 0;
  typeAdr = adr.getType(); adresseNouvelle = true;
  erreurTxt[0] = 0; erreurDetail[0] = 0; ecranPris = false; lumAEnvoyer = true; renvoyer = true; tRssi = 0; etat = LE_CONNECTE;
  phaseFixer(PH_CONNECTE, "Connecté");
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
  balayer(3500); echecsDirects = 0;
  const int k = meilleurEcran();
  if (k < 0) {
    if (adrEcran[0] && nbTotal > 0) { ecranPris = true; strcpy(erreurTxt, "Écran pris"); snprintf(erreurDetail, sizeof(erreurDetail), "Écran mémorisé (%s) absent parmi %d appareils vus : pris par un autre appareil, ou éteint", adrEcran, (int)nbTotal); }      // un écran déjà connu qui n'apparaît plus alors que d'autres appareils sont vus : il est sûrement connecté ailleurs (ou éteint)
    else { strcpy(erreurTxt, "Écran introuvable"); if (nbTotal == 0) snprintf(erreurDetail, sizeof(erreurDetail), "Aucun appareil Bluetooth vu en 6 s : écran éteint, trop loin, ou Bluetooth du Core2 sourd"); else snprintf(erreurDetail, sizeof(erreurDetail), "%d appareils vus, aucun écran LED (nom LED_BLE_...)", (int)nbTotal); }
    etat = LE_INTROUVABLE; phaseFixer(PH_ECHEC, erreurDetail); return false;
  }
  ecranPris = false;
  return connecterVu(k);
}

// ---------------------------------------------------------------- 3.1.73 : autotest de connexion (étape par étape, rapport gardé)
inline void etape(int i, uint8_t st, uint32_t ms, const char* fmt, ...) {
  if (!rap) return;
  va_list a; va_start(a, fmt); vsnprintf(rap->e[i].det, sizeof(rap->e[i].det), fmt, a); va_end(a);
  rap->e[i].ms = ms; rap->e[i].st = st;
}
// Enchaîne : mémoire, Bluetooth, recherche (écran vu, signal), connexion, services et caractéristiques, image test avec accusé, déconnexion propre.
// Si l'écran est déjà connecté, la liaison existante est utilisée puis laissée en place. Tout se passe dans la tâche Bluetooth.
inline void autotest(bool automatique) {
  if (!rapportPret()) return;
  Rapport& R = *rap;
  const uint32_t num = R.numero + 1;
  memset(&R, 0, sizeof(R)); R.numero = num; R.automatique = automatique; R.t0 = millis(); R.enCours = true; R.fini = false;
  phaseFixer(PH_TEST, "Autotest de connexion : mémoire...");
  const bool dejaCo = cli && cli->isConnected() && etat == LE_CONNECTE;
  int echec = -1; bool coupe = false, ouverte = false; Vu v; memset(&v, 0, sizeof(v)); uint32_t t;
  do {
    // 1 mémoire libre
    R.e[T_MEM].st = TS_COURS; t = millis();
    { const uint32_t tot = memInterne(), bloc = blocInterne();
      if (tot < 20000u) { etape(T_MEM, TS_ECHEC, 0, "Mémoire interne trop basse : %u ko libres (bloc %u ko), il en faut 20 ko au moins", (unsigned)(tot / 1024), (unsigned)(bloc / 1024)); echec = T_MEM; break; }
      etape(T_MEM, TS_OK, millis() - t, "%u ko libres, plus gros bloc %u ko%s", (unsigned)(tot / 1024), (unsigned)(bloc / 1024), bleInit ? ", Bluetooth déjà démarré" : ""); }
    if (pauseMaj) { coupe = true; break; }
    // 2 Bluetooth prêt
    R.e[T_BT].st = TS_COURS; t = millis(); phaseFixer(PH_TEST, "Autotest : Bluetooth...");
    { const bool avant = bleInit; const bool bon = avant || initBle();
      if (!bon) { etape(T_BT, TS_ECHEC, millis() - t, "Bluetooth non initialisé : %s (libre %u ko, bloc %u ko, essai %u)", erreurTxt[0] ? erreurTxt : "erreur inconnue", (unsigned)(memInterne() / 1024), (unsigned)(blocInterne() / 1024), (unsigned)essaisInit); echec = T_BT; break; }
      if (avant) etape(T_BT, TS_OK, millis() - t, "Bluetooth déjà prêt"); else etape(T_BT, TS_OK, millis() - t, "Bluetooth initialisé en %u ms (coût mémoire %u ko)", (unsigned)(millis() - t), (unsigned)(memBt / 1024)); }
    if (pauseMaj) { coupe = true; break; }
    // 3 recherche : écran vu et signal
    R.e[T_SCAN].st = TS_COURS; t = millis();
    if (dejaCo) etape(T_SCAN, TS_OK, 0, "Écran déjà connecté (%s) : recherche sautée", nomEcran);
    else {
      phaseFixer(PH_TEST, "Autotest : recherche de l'écran (6 s)...");
      balayer();
      int k = -1;
      if (adrEcran[0]) for (int i = 0; i < nbVus; i++) if (strcasecmp(vus[i].adr, adrEcran) == 0) { k = i; break; }
      if (k < 0) k = meilleurEcran();
      if (k < 0) {
        if (adrEcran[0] && nbTotal > 0) etape(T_SCAN, TS_ECHEC, millis() - t, "Écran mémorisé (%s) absent parmi %d appareils vus : pris par un autre appareil (appli du téléphone) ou éteint", adrEcran, (int)nbTotal);
        else if (nbTotal == 0) etape(T_SCAN, TS_ECHEC, millis() - t, "Aucun appareil Bluetooth vu en 6 s : écran éteint ou trop loin, ou Bluetooth du Core2 sourd");
        else etape(T_SCAN, TS_ECHEC, millis() - t, "%d appareils vus, aucun écran LED (nom LED_BLE_...)", (int)nbTotal);
        echec = T_SCAN; break;
      }
      v = vus[k];
      etape(T_SCAN, TS_OK, millis() - t, "Écran vu : %s, adresse %s, signal %d dBm (%s), repéré par %s, %d appareils vus", v.nom, v.adr, (int)v.rssi, forceSignal(v.rssi), v.via == 3 ? "nom et service" : (v.via == 2 ? "service" : "nom"), (int)nbTotal);
    }
    if (pauseMaj) { coupe = true; break; }
    // 4 connexion
    R.e[T_CONN].st = TS_COURS; t = millis();
    if (dejaCo) etape(T_CONN, TS_OK, 0, "Liaison déjà établie, réutilisée (MTU %u)", (unsigned)cli->getMTU());
    else {
      etat = LE_CONNEXION; phaseFixer(PH_CONNEXION, "Autotest : connexion à l'écran...");
      if (!ouvrirLiaison(NimBLEAddress(std::string(v.adr), v.type))) { etape(T_CONN, TS_ECHEC, millis() - t, "%s", erreurDetail); echec = T_CONN; break; }
      ouverte = true;
      etape(T_CONN, TS_OK, millis() - t, "Connecté en %u ms, MTU %u", (unsigned)msLiaison, (unsigned)mtuLiaison);
    }
    if (pauseMaj) { coupe = true; break; }
    // 5 services et caractéristiques attendus
    R.e[T_SERV].st = TS_COURS; t = millis();
    if (dejaCo && chW && chN) etape(T_SERV, TS_OK, 0, "Caractéristiques fa02 et fa03 déjà trouvées (liaison existante)");
    else if (trouverCaracs()) etape(T_SERV, TS_OK, millis() - t, "%s", infoServ);
    else { etape(T_SERV, TS_ECHEC, millis() - t, "%s", erreurDetail); echec = T_SERV; break; }
    if (pauseMaj) { coupe = true; break; }
    // 6 image test (une couleur pleine) avec accusé de l'écran
    R.e[T_ENVOI].st = TS_COURS; t = millis();
    if (!dejaCo) {
      phaseFixer(PH_ECRITURE, "Autotest : poignée de main...");
      if (!poigneeDeMain()) { etape(T_ENVOI, TS_ECHEC, millis() - t, "Poignée de main ratée : %s", hsDetail); echec = T_ENVOI; break; }
    }
    uint8_t* src = tampon(3072); uint8_t* png = tampon(LED_PNG_TAILLE); uint8_t* trav = tampon(LED_PNG_TRAVAIL);
    if (!src || !png || !trav || !envoi) { if (src) free(src); if (png) free(png); if (trav) free(trav); etape(T_ENVOI, TS_ECHEC, millis() - t, "Mémoire insuffisante pour fabriquer l'image test"); echec = T_ENVOI; break; }
    for (int i = 0; i < 1024; i++) { src[i * 3] = 0; src[i * 3 + 1] = 60; src[i * 3 + 2] = 255; }
    size_t n = pngDepuis(src, png, true, trav); n = trameDepuis(png, n, envoi);
    free(src); free(png); free(trav);
    phaseFixer(PH_ECRITURE, "Autotest : envoi d'une image test (bleu plein)...");
    const bool ok = envoyerTrame(envoi, n);
    if (ok) etape(T_ENVOI, TS_OK, envoiMs, "Image bleue pleine envoyée (%u octets en %u morceaux, avec réponse), accusé de l'écran reçu en %u ms", (unsigned)n, (unsigned)envoiMorceaux, (unsigned)envoiMs);
    else if (envoiErr == 1) { etape(T_ENVOI, TS_ECHEC, envoiMs, "Écriture refusée au morceau %u sur %u (fa02) : liaison perdue ou écran saturé", (unsigned)envoiMorceaux + 1u, (unsigned)envoiTotal); echec = T_ENVOI; }
    else { etape(T_ENVOI, TS_ECHEC, envoiMs, "Image écrite (%u morceaux) mais aucun accusé de l'écran en 5 s : format ou poignée de main non acceptés", (unsigned)envoiMorceaux); echec = T_ENVOI; }
  } while (0);
  // 7 déconnexion propre (toujours : la liaison ouverte par l'autotest ne reste jamais)
  if (dejaCo) { etape(T_DECO, TS_SAUTE, 0, "Liaison existante laissée en place (l'écran était déjà connecté avant le test)"); renvoyer = true; crcDepose = 0; }
  else if (cli && ouverte) {
    R.e[T_DECO].st = TS_COURS; t = millis(); phaseFixer(PH_TEST, "Autotest : déconnexion...");
    if (cli->isConnected()) { cli->disconnect(); for (int i = 0; i < 30 && cli->isConnected(); i++) vTaskDelay(pdMS_TO_TICKS(100)); }
    const bool encore = cli->isConnected();
    libererClient();
    if (encore) { etape(T_DECO, TS_ECHEC, millis() - t, "Liaison encore ouverte 3 s après la demande de coupure"); if (echec < 0) echec = T_DECO; }
    else etape(T_DECO, TS_OK, millis() - t, "Liaison fermée proprement en %u ms", (unsigned)(millis() - t));
  } else { if (cli) libererClient(); etape(T_DECO, TS_SAUTE, 0, "Aucune liaison ouverte : rien à fermer"); }
  for (int i = 0; i < T_NB; i++) if (R.e[i].st == TS_ATTENTE || R.e[i].st == TS_COURS) { R.e[i].st = TS_SAUTE; snprintf(R.e[i].det, sizeof(R.e[i].det), "%s", coupe ? "Interrompu : mise à jour en cours" : "Non fait : une étape précédente a échoué"); }
  R.duree = millis() - R.t0; R.ok = (echec < 0) && !coupe;
  if (R.ok) snprintf(R.resume, sizeof(R.resume), "Autotest réussi en %u ms : %s", (unsigned)R.duree, dejaCo ? "écran connecté, image test confirmée" : "écran vu, connecté, image test confirmée, déconnexion propre");
  else if (coupe) snprintf(R.resume, sizeof(R.resume), "Autotest interrompu par la mise à jour");
  else snprintf(R.resume, sizeof(R.resume), "Échec à l'étape %s : %s", NOMS_ETAPES[echec], R.e[echec].det);
  if (!dejaCo) { etat = voulu ? LE_CHERCHE : (R.ok ? LE_ARRET : LE_INTROUVABLE); renvoyer = true; }
  if (!R.ok && !dejaCo) { strcpy(erreurTxt, "Autotest échoué"); snprintf(erreurDetail, sizeof(erreurDetail), "%s", R.resume); }
  phaseFixer(R.ok ? (etat == LE_CONNECTE ? PH_CONNECTE : PH_REPOS) : PH_ECHEC, R.resume);
  R.fini = true; R.enCours = false;
}

inline void tacheBle(void*) {
  int echecsDirects = 0, echecsImg = 0, echecsSuite = 0, echecsInit = 0; uint32_t dernierImg = 0; uint8_t idxAtt = 0; bool testAuto = false;
  static const uint32_t SEQ_ATT[9] = {2000, 3000, 5000, 8000, 12000, 20000, 30000, 45000, 60000};      // essais espacés : de plus en plus, jamais plus d'une minute
  for (;;) {
    if (pauseMaj) {      // mise à jour Wi-Fi : on rend toute la mémoire du Bluetooth, puis on attend la fin
      if (bleInit) {
        libererClient();
        NimBLEDevice::deinit(true); bleInit = false; etat = LE_ARRET; renvoyer = true;
      }
      bleArrete = true; vTaskDelay(pdMS_TO_TICKS(200)); continue;
    }
    bleArrete = false;
    traiterCmds(false);
    if (pAuto) { pAuto = false; echecsDirects = 0; echecsSuite = 0; idxAtt = 0; }      // 3.1.76 : bouton Connecté/Déconnecté ou écran revenu à portée
    if (pReco) {      // bouton Reconnecter : tout est relâché (client, Bluetooth), puis on repart de zéro
      pReco = false; nbReco = nbReco + 1; erreurTxt[0] = 0; ecranPris = false; etat = LE_CHERCHE; renvoyer = true;
      libererClient(); if (bleInit) { NimBLEDevice::deinit(true); bleInit = false; }
      vTaskDelay(pdMS_TO_TICKS(400)); echecsDirects = 0; echecsSuite = 0; echecsInit = 0; idxAtt = 0; continue;
    }
    if (!testAutoFait && voulu && adrEcran[0]) { testAutoFait = true; pTest = true; testAuto = true; }      // 3.1.73 : autotest au démarrage si un écran est mémorisé
    if (pTest) { pTest = false; const bool au = testAuto; testAuto = false; autotest(au); echecsDirects = 0; echecsSuite = 0; idxAtt = 0; continue; }
    if (!initBle()) {
      etat = LE_INTROUVABLE; echecsInit++; uint32_t d = 4000u * (uint32_t)echecsInit; if (d > 30000u) d = 30000u;
      pause(d); pScan = false; pCo = -2; continue;      // nouvel essai plus tard (la mémoire change : Wi-Fi coupé, caches rendus...)
    }
    echecsInit = 0;
    const bool co = cli && cli->isConnected();
    if (!co && etat == LE_CONNECTE) { etat = voulu ? LE_CHERCHE : LE_ARRET; renvoyer = true; }
    if (pOubli || pDeco) {
      const bool oubli = pOubli; pOubli = pDeco = false;
      if (co) libererClient();
      if (oubli) { adrEcran[0] = 0; nomEcran[0] = 0; oubliFait = true; }
      etat = LE_ARRET; erreurTxt[0] = 0; erreurDetail[0] = 0; phaseFixer(PH_REPOS, oubli ? "Écran oublié" : "Déconnecté"); continue;
    }
    if (pScan) { pScan = false; erreurTxt[0] = 0; erreurDetail[0] = 0; balayer(); continue; }
    if (pCo != -2) {
      int k = pCo; pCo = -2; erreurTxt[0] = 0;
      if (k < 0 || k >= nbVus) { if (meilleurEcran() < 0) { etat = LE_CHERCHE; balayer(); } k = meilleurEcran(); }
      if (k < 0) { strcpy(erreurTxt, "Aucun écran LED trouvé"); snprintf(erreurDetail, sizeof(erreurDetail), "%d appareils vus, aucun écran LED (nom LED_BLE_...)", (int)nbTotal); etat = LE_INTROUVABLE; phaseFixer(PH_ECHEC, erreurDetail); continue; }
      if (connecterVu(k)) { idxAtt = 0; echecsSuite = 0; echecsImg = 0; dernierImg = 0; echecsDirects = 0; }
      continue;
    }
    if (!co) {
      if (!voulu || libere) { if (etat != LE_INTROUVABLE) etat = LE_ARRET; traiterCmds(true); continue; }      // 3.1.76 : lâché pour le téléphone, ou déconnecté par l'utilisateur : aucune reconnexion
      if (seConnecter(echecsDirects)) { idxAtt = 0; echecsSuite = 0; echecsImg = 0; dernierImg = 0; continue; }
      nbErreurs = nbErreurs + 1; echecsSuite++;
      if (echecsSuite % 5 == 0 && echecsSuite <= 10) { libererClient(); NimBLEDevice::deinit(true); bleInit = false; vTaskDelay(pdMS_TO_TICKS(400)); continue; }      // tous les 5 échecs : le Bluetooth entier est relâché puis relancé
      pause(SEQ_ATT[idxAtt]); if (idxAtt < 8) idxAtt++;
      continue;
    }
    if (reMain) { reMain = false; poigneeDeMain(); }
    if (rssiVeut || millis() - tRssi >= 30000u || !tRssi) { rssiVeut = false; tRssi = millis() ? millis() : 1; if (cli && cli->isConnected()) { const int r = cli->getRssi(); if (r < 0 && r > -127) rssiLiaison = (int8_t)r; intervalleX = (uint16_t)cli->getConnInfo().getConnInterval(); } }      // 3.1.77 : force du signal relue toutes les 30 s (et à la demande)
    if (puissanceVeut) { const uint8_t pv = puissanceVeut; puissanceVeut = 0; if (pv == 1) allumerEcran(lumVoulue); else eteindreEcran(); puissanceFaite = true; }
    if (lumAEnvoyer) envoyerLum();
    if (slotNouveau && (variante == 11 || millis() - dernierImg >= 450)) {
      size_t n = 0;
      uint8_t typ = 0; bool slotBrut = false;
      if (xSemaphoreTake(mtx, pdMS_TO_TICKS(50)) == pdTRUE) { n = slotN; typ = slotTyp; slotBrut = slotRaw; if (n && n <= LED_TAMPON) memcpy(envoi, slot, n); slotNouveau = false; xSemaphoreGive(mtx); }
      if (n && n <= LED_TAMPON) {
        envoiSansAccuse = false; typEnCours = (typ == 1) ? 1 : (slotBrut ? 2 : 0);
        const bool rap = (variante == 11 && slotBrut);
        bool ok = typ == 1 ? envoyerPixels(envoi) : (rap ? envoyerRapide(envoi, n) : envoyerTrame(envoi, n));
        if (!ok) { ok = poigneeDeMain() && (typ == 1 ? envoyerPixels(envoi) : (rap ? envoyerRapide(envoi, n) : envoyerTrame(envoi, n))); }      // une fois de plus, après une nouvelle poignée de main
        dernierImg = millis();
        if (ok) {
          nbImages = nbImages + 1; echecsImg = 0; niveauReussi = niveauEnvoi; if (!rap) vTaskDelay(pdMS_TO_TICKS(120));
          if (qualite == 0 && niveauEnvoi > 0 && ++okSuite >= 12) { okSuite = 0; niveauEnvoi = niveauEnvoi - 1; renvoyer = true; }      // auto : on retente une qualité plus haute de temps en temps
        } else {
          nbErreurs = nbErreurs + 1; renvoyer = true; echecsImg++; okSuite = 0;
          if (qualite == 0 && niveauEnvoi < 3) niveauEnvoi = niveauEnvoi + 1;      // auto : renvoi en qualité réduite (l'image est refaite par la boucle principale)
          if (echecsImg >= 2 && !avecReponse) avecReponse = true;      // repli : écriture avec réponse
          if (echecsImg >= 3) { echecsImg = 0; libererClient(); etat = LE_CHERCHE; }      // trois échecs : déconnexion puis reconnexion
        }
      }
      continue;
    }
    traiterCmds(true, variante == 11 ? 3 : 100);
  }
}

// ---------------------------------------------------------------- côté boucle principale : images, modes, commandes
inline M5Canvas* apercu = nullptr;      // 32x32 : aperçu agrandi sur la page, et décodage des images reçues
inline uint8_t* fbRecu = nullptr;       // dernière image reçue (3072 octets)
inline bool recuValide = false;
inline bool rafraichir = true;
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
inline void voulerOui() { if (!voulu) { voulu = true; prefs.putBool("ledon", true); } libere = false; }      // l'utilisateur veut l'écran : mémorisé
inline void reconnecter() {      // bouton « Reconnecter » : relâche tout puis reconnecte l'écran (essais espacés ensuite)
  voulerOui(); erreurTxt[0] = 0; ecranPris = false;
  demarrerTache(); if (!file) return; Cmd c = {C_RECO, 0}; xQueueSend(file, &c, 0); etat = LE_CHERCHE;
}
// avant un redémarrage : le Bluetooth est relâché proprement (l'écran ne reste pas « pris » par une liaison fantôme)
inline void arretPropre() { if (tache && bleInit) pauserPourMaj(true); }
// au démarrage : on laisse le Bluetooth s'initialiser avant que le Wi-Fi ne prenne la mémoire
inline void attendreInitBle(uint32_t ms) { const uint32_t t0 = millis(); while (voulu && tache && !bleInit && essaisInit == 0 && millis() - t0 < ms) { delay(10); esp_task_wdt_reset(); } }
inline void activer() { demarrerTache(); }      // 3.1.76 : ne change plus le souhait de connexion (seul le bouton Connecté/Déconnecté le fait)
inline void commande(uint8_t t, int v = 0) { if (!file) return; Cmd c = {t, (int16_t)v}; xQueueSend(file, &c, 0); }
inline void lancerTest() {      // 3.1.73 : bouton « Tester la connexion », route /api/led/autotest
  if (!rapportPret()) return;
  if (rap->enCours) return;
  demarrerTache(); if (!tache || !file) return;
  rap->enCours = true; rap->fini = false; commande(C_TEST);
}
inline void chercherListe() { demarrerTache(); commande(C_CHERCHER); }                // la liste seulement
inline void connecter(int k = -1) { voulerOui(); activer(); commande(C_CONNECTER, k); }            // l'appareil n° k de la liste, ou le meilleur écran
inline void chercher() { connecter(-1); }                                             // ancienne commande « chercher » (PC, téléphone) : trouve et se connecte
inline void deconnecter() { if (voulu) { voulu = false; prefs.putBool("ledon", false); } if (tache) commande(C_DECO); else etat = LE_ARRET; }
// 3.1.76 : le gros bouton Connecté / Déconnecté : une seule action, mémorisée
inline void basculer() { if (voulu) deconnecter(); else { voulerOui(); demarrerTache(); commande(C_AUTO); } }
// à la demande de l'appli du téléphone : le Core2 lâche l'écran pour qu'elle s'y connecte en direct ; reprise seule après 10 minutes sans nouvelles
inline void liberer() { libere = true; libereFin = millis() + 600000UL; if (!libereFin) libereFin = 1; if (tache) commande(C_DECO); else etat = LE_ARRET; }
inline void reprendre() { libere = false; libereFin = 0; voulerOui(); demarrerTache(); commande(C_AUTO); }      // 3.1.80 : reprendre remet aussi le souhait « connecté »
inline const char* prisPar() { return libere ? "telephone" : (etat == LE_CONNECTE ? "core2" : "aucun"); }
inline void oublier() { if (voulu) { voulu = false; prefs.putBool("ledon", false); } if (tache) commande(C_OUBLIER); else { adrEcran[0] = 0; nomEcran[0] = 0; oubliFait = true; } }

inline void majApercu() {      // recopie l'image courante dans le petit écran du Core2
  if (!apercu) return;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { const uint8_t* p = fb + (y * 32 + x) * 3; apercu->drawPixel(x, y, apercu->color565(p[0], p[1], p[2])); }
}
// 3.1.79 : vrai si l'image affichée ne bouge pas (elle peut alors être enregistrée dans l'emplacement 1 sans user la mémoire flash)
inline bool modeFixe() {
  if (mode == MO_IMAGE || mode == MO_DESSIN || mode == MO_ETEINT || mode == MO_METEO) return true;
  if (mode == MO_TEXTE) return !(sensTexte <= 2 || sensTexte == 3 || clignTexte || arcTexte || (sensTexte == 4 && largTexteSt(texteDefil, stTexte) > 32));
  return false;
}
// l'image du tampon fb est prête : aperçu, puis dépôt pour la tâche (jamais deux fois la même)
inline void publier() {
  majApercu();
  if (!slot || etat != LE_CONNECTE) return;
  static uint8_t* png = nullptr; static uint8_t* trav = nullptr;      // en mémoire externe (jamais en mémoire rapide fixe)
  if (!png) { png = tampon(LED_PNG_TAILLE); trav = tampon(LED_PNG_TRAVAIL); }
  if (!png || !trav) return;
  static uint8_t* tmpQ = nullptr; if (!tmpQ) tmpQ = tampon(3072);
  const int niv = niveauEnvoi; const uint8_t* src = fb;
  if (niv >= 1 && tmpQ) { quantifier(fb, tmpQ, niv); src = tmpQ; }      // qualité réduite : palette réduite, PNG plus petit
  uint8_t va = variante;
  const bool sto = (va == 2 || va == 4); const bool brut = (va == 6 || va == 11 || va == 12), pix = (va == 7 || va == 10);
  size_t n = 0; uint32_t c;
  if (pix || brut) c = crc32(src, 3072);      // 3.1.80 : image brute : pas de compression PNG (économie de temps)
  else { n = pngDepuis(src, png, methEnvoi != 1 && niv < 3 && !sto, trav); c = crc32(png, n); }
  if (c == crcDepose && !renvoyer) return;
  renvoyer = false; crcDepose = c;
  if (xSemaphoreTake(mtx, 0) != pdTRUE) { crcDepose = 0; renvoyer = true; return; }      // la tâche copie : on réessaiera au prochain tour
  if (pix) { memcpy(slot, src, 3072); slotN = 3072; slotTyp = 1; }
  else if (brut) { slotN = trameBrute(src, slot, va == 6 ? 1024u : 12288u); slotTyp = 0; }
  else { slotN = trameDepuis(png, n, slot, (va == 3 || va == 4) ? 0x00 : (va == 9 ? 0x01 : 0x65)); slotTyp = 0; }
  slotRaw = brut; slotNouveau = true; xSemaphoreGive(mtx);
}
inline void fixerMode(int m) {
  if (m < 0 || m >= MO_NB) return;
  retourInfos = false; mode = (uint8_t)m; rafraichir = true; decal = 0; cleMinute = -1; cleMeteo = -1000; dessinSale = true; sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1;
}
inline void planSauve() { sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1; }
inline void fixerVitesse(int v) { if (v < 1) v = 1; if (v > 10) v = 10; vitesse = (uint8_t)v; rafraichir = true; planSauve(); }
inline void fixerQualite(int q) {
  qualite = (uint8_t)(((q % 4) + 4) % 4); niveauEnvoi = qualite == 0 ? 0 : qualite - 1; okSuite = 0; renvoyer = true; crcDepose = 0; planSauve();
}
inline const char* const NOMS_NIVEAUX[4] = {"Haute", "Moyenne", "Basse", "Secours"};
inline void fixerMethode(int m) { methEnvoi = (uint8_t)(((m % 3) + 3) % 3); prefs.putUChar("ledme", methEnvoi); renvoyer = true; crcDepose = 0; reMain = true; }
inline void fixerLum(int v) { if (v < 0) v = 0; if (v > 100) v = 100; lumJour = v; lumVoulue = (nuitFaible && nuitActive) ? (int)lumNuit : v; lumAEnvoyer = true; sauveLe = millis() + 2000; if (!sauveLe) sauveLe = 1; }
inline void evenement(int e) {
  if ((e == EVL_NOURRI && !(reactMasque & 1)) || (e == EVL_VICTOIRE && !(reactMasque & 2)) || (e == EVL_COLERE && !(reactMasque & 4)) || (e == EVL_BRANCHE && !(reactMasque & 8))) return;      // 3.1.81 : réactions coupées dans « Comportement »
  evType = e; evFin = millis() + 3000; if (mode == MO_COMPAGNON || mode == MO_INFOS) rafraichir = true; }
// 3.1.76 : dernier jeu joué (page Score de l'écran LED) ; jeu gagné : réaction tout de suite
inline int dernierJeu = -1, dernierScore = 0;
inline void noterScore(int jeu, int score, bool gagne) { dernierJeu = jeu; dernierScore = score; rafraichir = true; if (gagne) evenement(EVL_VICTOIRE); }
// 3.1.76 : un envoi de l'appli (Wi-Fi) prend la main 60 s ; si les Infos Core2 étaient affichées, elles reviennent ensuite
inline void appliPrend(bool etaitInfos) { retourInfos = etaitInfos || retourInfos; prioAppliFin = millis() + (uint32_t)prioAppliS * 1000UL; if (!prioAppliFin) prioAppliFin = 1; }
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
// 3.1.81 : GIF animé en cours (images en mémoire externe) et diaporama de la carte SD
inline uint8_t* gifF = nullptr; inline uint16_t gifDel[120]; inline int gifN = 0, gifI = 0; inline uint32_t gifProchain = 0; inline bool gifActif = false;
inline bool tcActif = false; inline void telecoRendre(uint32_t m);      // 3.1.82 : mode Télécommande (défini dans telecommande.h)
inline bool ssActif = false; inline uint8_t ssType = 0; inline int ssIdx = 0; inline uint32_t ssProchain = 0;      // diaporama de photos ou de GIF de la carte SD
inline const char* afficherPng(const uint8_t* d, size_t n) {
  if (n < 33 || memcmp(d, "\x89PNG\r\n\x1a\n", 8) != 0) return "Ce n'est pas un PNG";
  uint32_t w = ((uint32_t)d[16] << 24) | ((uint32_t)d[17] << 16) | ((uint32_t)d[18] << 8) | d[19];
  uint32_t h = ((uint32_t)d[20] << 24) | ((uint32_t)d[21] << 16) | ((uint32_t)d[22] << 8) | d[23];
  if (w != 32 || h != 32) return "Le PNG doit faire 32 x 32 points";
  if (!preparer() || !apercu) return "Mémoire insuffisante";
  apercu->fillScreen(0);
  if (!apercu->drawPng(d, (uint32_t)n, 0, 0)) return "PNG illisible";
  gifActif = false; ssActif = false; depuisApercu(); activer(); fixerMode(MO_IMAGE); return nullptr;
}
// ---- 3.1.81 : photos (png, jpg, bmp de n'importe quelle taille, réduites en 32 x 32) et GIF animés (lus image par image, avec leurs délais)
inline bool dimsImage(const uint8_t* d, size_t n, int& w, int& h, int& typ) {
  if (n > 24 && !memcmp(d, "\x89PNG", 4)) { w = (int)(((uint32_t)d[16] << 24) | ((uint32_t)d[17] << 16) | ((uint32_t)d[18] << 8) | d[19]); h = (int)(((uint32_t)d[20] << 24) | ((uint32_t)d[21] << 16) | ((uint32_t)d[22] << 8) | d[23]); typ = 0; return true; }
  if (n > 26 && d[0] == 'B' && d[1] == 'M') { w = (int)(d[18] | (d[19] << 8) | (d[20] << 16) | ((uint32_t)d[21] << 24)); h = (int)(d[22] | (d[23] << 8) | (d[24] << 16) | ((uint32_t)d[25] << 24)); if (h < 0) h = -h; typ = 2; return true; }
  if (n > 4 && d[0] == 0xFF && d[1] == 0xD8) {
    size_t i = 2;
    while (i + 9 < n) {
      if (d[i] != 0xFF) { i++; continue; }
      const uint8_t m = d[i + 1];
      if (m == 0xFF) { i++; continue; }
      if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { i += 2; continue; }
      const int L = (d[i + 2] << 8) | d[i + 3];
      if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) { h = (d[i + 5] << 8) | d[i + 6]; w = (d[i + 7] << 8) | d[i + 8]; typ = 1; return true; }
      i += 2 + (size_t)L;
    }
  }
  return false;
}
inline const char* afficherPhoto(const uint8_t* d, size_t n) {
  int w = 0, h = 0, typ = 0;
  if (!dimsImage(d, n, w, h, typ)) return "format non reconnu (png, jpg ou bmp)";
  if (w <= 0 || h <= 0 || w > 9000 || h > 9000) return "dimensions invalides";
  if (!preparer() || !apercu) return "mémoire insuffisante";
  float sc = 32.0f / (float)w; const float sh = 32.0f / (float)h; if (sh < sc) sc = sh;
  const int ox = (int)((32.0f - (float)w * sc) / 2.0f), oy = (int)((32.0f - (float)h * sc) / 2.0f);
  apercu->fillScreen(0);
  const bool ok = typ == 0 ? apercu->drawPng(d, (uint32_t)n, ox, oy, 0, 0, 0, 0, sc, sc) : (typ == 1 ? apercu->drawJpg(d, (uint32_t)n, ox, oy, 0, 0, 0, 0, sc, sc) : apercu->drawBmp(d, (uint32_t)n, ox, oy, 0, 0, 0, 0, sc, sc));
  if (!ok) return "image illisible ou trop grande pour la mémoire";
  gifActif = false; depuisApercu(); activer(); fixerMode(MO_IMAGE); return nullptr;
}
inline const char* afficherGif(const uint8_t* d, size_t n) {
  int W = 0, H = 0; if (!gifInfo(d, n, W, H)) return "ce n'est pas un GIF";
  if ((long)W * H > 160000L) return "GIF trop grand (400 x 400 au plus) : réduis-le";
  if (!preparer()) return "mémoire insuffisante";
  const int maxF = 120;
  uint8_t* fr = (uint8_t*)heap_caps_malloc((size_t)maxF * 3072, MALLOC_CAP_SPIRAM); uint8_t* cv2 = (uint8_t*)heap_caps_malloc((size_t)W * H * 3, MALLOC_CAP_SPIRAM);
  uint8_t* ix = (uint8_t*)heap_caps_malloc((size_t)W * H, MALLOC_CAP_SPIRAM); uint8_t* lz = (uint8_t*)heap_caps_malloc(16384, MALLOC_CAP_SPIRAM);
  if (!fr || !cv2 || !ix || !lz) { if (fr) heap_caps_free(fr); if (cv2) heap_caps_free(cv2); if (ix) heap_caps_free(ix); if (lz) heap_caps_free(lz); return "mémoire insuffisante pour ce GIF"; }
  const int nf = gifDecode(d, n, maxF, fr, gifDel, cv2, ix, lz);
  heap_caps_free(cv2); heap_caps_free(ix); heap_caps_free(lz);
  if (nf <= 0) { heap_caps_free(fr); return "GIF illisible"; }
  if (gifF) heap_caps_free(gifF);
  gifF = fr; gifN = nf; gifI = 0; gifProchain = millis() + gifDel[0]; gifActif = nf > 1;
  memcpy(fbRecu, gifF, 3072); recuValide = true; activer(); fixerMode(MO_IMAGE); return nullptr;
}
inline const char* afficherRvb(const uint8_t* d, size_t n) {
  if (n != 3072) return "Il faut 3072 octets (32 x 32 x 3)";
  if (!preparer()) return "Mémoire insuffisante";
  memcpy(fbRecu, d, 3072); recuValide = true; gifActif = false; ssActif = false; activer(); fixerMode(MO_IMAGE); return nullptr;
}

inline float niveauMicro() { float v = log10f(1.0f + W.niveauSon) / 3.9f; return v < 0 ? 0 : (v > 1 ? 1 : v); }      // 0 à 1 (environ 8000 = 1)
inline int pasTexte() { int p = (int)lroundf(8.0f * vit); if (p < 1) p = 1; if (p > 20) p = 20; return p; }
inline const uint8_t DIAPO_SEQ[20] = {MO_PSYCHE, MO_COMPAGNON, MO_FEU, MO_TEXTE, MO_SPIRALE, MO_VAGUES, MO_POPART, MO_ETOILES, MO_HORLOGE, MO_TUNNEL,
                                      MO_COEUR, MO_KALEIDO, MO_NEIGE, MO_ARTIFICE, MO_PLASMA, MO_METEO, MO_LAVE, MO_AURORE, MO_DAMIER, MO_PLUIE};
// ---------------------------------------------------------------- 3.1.69 : dossier Noël (sapin animé, neige, Père Noël, flocons, « Joyeux Noël », compte à rebours)
inline void noelCiel(uint32_t haut, uint32_t bas) { for (int y = 0; y < 32; y++) { const uint32_t c = melange(haut, bas, y / 31.0f); for (int x = 0; x < 32; x++) px(x, y, c); } }
inline void noelNeigeLed(uint32_t ms, int n, int h) {
  for (int i = 0; i < n; i++) { const uint32_t v = 70 + (uint32_t)((i % 5) * 25); const int x = (i * 11 + 5 + (int)(1.5f * sinf(ms / 700.0f + i))) & 31; const int y = (int)(((uint64_t)ms / v + (uint32_t)(i * 7)) % (uint32_t)h); px(x, y, (i % 4 == 0) ? LED_RVB(255, 255, 255) : LED_RVB(190, 205, 235)); }
}
inline void ledSapin(uint32_t ms) {
  effacer(LED_RVB(3, 5, 22)); rect(0, 29, 32, 3, LED_RVB(225, 232, 248)); rect(14, 26, 4, 3, LED_RVB(110, 70, 35));
  static const int8_t TOP[4] = {4, 9, 14, 19}, HW[4] = {5, 7, 9, 11};
  for (int t = 0; t < 4; t++) triangle(16, TOP[t], 16 - HW[t], TOP[t] + 8, 16 + HW[t], TOP[t] + 8, (t & 1) ? LED_RVB(25, 140, 55) : LED_RVB(16, 105, 42));
  static const uint32_t LUM[4] = {LED_RVB(255, 50, 50), LED_RVB(255, 225, 60), LED_RVB(80, 255, 120), LED_RVB(90, 150, 255)};
  for (int t = 0; t < 4; t++) for (int k = 0; k < 3; k++) { const int idx = (int)(ms / 350) + t * 2 + k; if ((idx + k) % 3 == 0) continue; px(16 + (k - 1) * (HW[t] * 6 / 10), TOP[t] + 6 - (k == 1 ? 2 : 0), LUM[idx & 3]); }
  const uint32_t et = (ms / 400) % 2 ? LED_RVB(255, 230, 90) : LED_RVB(255, 255, 210); px(16, 1, et); px(15, 2, et); px(16, 2, et); px(17, 2, et); px(16, 3, et);
  noelNeigeLed(ms, 9, 29);
}
inline void ledNeigeNoel(uint32_t ms) {
  noelCiel(LED_RVB(6, 10, 40), LED_RVB(40, 60, 110)); rect(0, 27, 32, 5, LED_RVB(235, 240, 252));
  rect(5, 18, 12, 9, LED_RVB(120, 60, 40)); triangle(3, 19, 19, 19, 11, 11, LED_RVB(190, 40, 50)); rect(9, 22, 3, 5, LED_RVB(60, 35, 25));
  px(7, 21, ((ms / 700) % 3) ? LED_RVB(255, 220, 90) : LED_RVB(160, 120, 40)); px(14, 21, LED_RVB(255, 220, 90)); rect(15, 10, 2, 5, LED_RVB(100, 100, 110));
  for (int k = 0; k < 3; k++) px(16 + k % 2, 8 - k * 2 - (int)((ms / 300) % 2), LED_RVB(170, 175, 190));
  for (int k = 0; k < 4; k++) { rect(24 + (k & 1) * 3, 20 + k * 2, 1, 1, LED_RVB(255, 255, 255)); }
  rect(23, 22, 7, 6, LED_RVB(245, 245, 250)); rect(25, 18, 4, 4, LED_RVB(245, 245, 250)); px(26, 19, 0); px(28, 19, 0); px(27, 20, LED_RVB(255, 130, 20));
  noelNeigeLed(ms, 22, 28);
}
inline void ledPereNoel(uint32_t ms) {
  noelCiel(LED_RVB(2, 4, 24), LED_RVB(24, 34, 80)); for (int i = 0; i < 8; i++) if (((ms / 400) + i) % 3) px((i * 13 + 3) & 31, (i * 7) % 17 + 1, LED_RVB(255, 255, 220)); rect(26, 3, 3, 3, LED_RVB(250, 245, 200));
  const int x = -22 + (int)((ms / 120) % 58), y = 12 + (int)(2.0f * sinf(ms / 500.0f));
  const uint32_t rouge = LED_RVB(220, 30, 40), brun = LED_RVB(130, 80, 40);
  for (int r = 0; r < 2; r++) { const int rx = x + 15 + r * 6; rect(rx, y + 2, 4, 2, brun); px(rx + 4, y + 1, brun); px(rx + 4, y, LED_RVB(210, 180, 110)); px(rx + 3, y, LED_RVB(210, 180, 110)); px(rx + 4 + 1, y + 1, (r && (ms / 200) % 2) ? LED_RVB(255, 60, 60) : brun); px(rx + ((ms / 150) % 2), y + 4, brun); px(rx + 3 - ((ms / 150) % 2), y + 4, brun); }
  rect(x + 1, y + 3, 9, 3, rouge); px(x, y + 2, rouge); px(x + 10, y + 3, rouge); rect(x, y + 7, 12, 1, LED_RVB(240, 200, 90));
  rect(x + 4, y, 3, 3, LED_RVB(250, 215, 190)); rect(x + 4, y + 2, 3, 1, LED_RVB(255, 255, 255)); px(x + 5, y - 1, rouge); px(x + 6, y - 1, rouge); px(x + 4, y - 1, rouge); px(x + 7, y - 2, LED_RVB(255, 255, 255));
  rect(x - 3, y + 1, 4, 4, LED_RVB(190, 130, 60)); px(x - 2, y, LED_RVB(255, 80, 90));
  for (int k = 0; k < 5; k++) px(x - 5 - k * 2, y + 5 + (k & 1), ((ms / 150 + k) % 2) ? LED_RVB(255, 240, 170) : LED_RVB(255, 255, 255));
  const int gx = 6 + (int)((ms / 700) % 4) * 6; const int gy = 20 + (int)(((ms / 110) % 8)); px(gx, gy, LED_RVB(255, 60, 70)); px(gx + 1, gy, LED_RVB(80, 220, 120));
  rect(0, 29, 32, 3, LED_RVB(225, 232, 248));
}
inline void flocon(int cx, int cy, int r, uint32_t c) { px(cx, cy, c); for (int k = 1; k <= r; k++) { px(cx + k, cy, c); px(cx - k, cy, c); px(cx, cy + k, c); px(cx, cy - k, c); } if (r >= 2) for (int k = 1; k <= r - 1; k++) { px(cx + k, cy + k, c); px(cx - k, cy - k, c); px(cx + k, cy - k, c); px(cx - k, cy + k, c); } }
inline void ledFlocons(uint32_t ms) {
  noelCiel(LED_RVB(6, 14, 52), LED_RVB(20, 50, 110));
  for (int i = 0; i < 6; i++) { const int r = (i < 3) ? 3 : 1; const int x = (i * 9 + 4 + (int)(2.0f * sinf(ms / 900.0f + i))) % 32; const int y = (int)(((uint64_t)ms / (110 + (uint32_t)i * 20) + (uint32_t)i * 11) % 40) - 4; flocon(x, y, r, ((ms / 300 + i) % 4) ? LED_RVB(235, 245, 255) : LED_RVB(150, 190, 255)); }
}
inline void ledTexteNoel(uint32_t ms, uint32_t m) {
  static int dN = 0; const char* T = "JOYEUX NOËL"; dN += pasTexte(); if (dN > plageTexte(T, 0, 0)) dN = 0;
  rendreTexteAv(T, LED_RVB(255, 255, 255), false, dN, 0, 0, ((m / 5000) % 2) ? 3 : 2, false, ms);
}
inline void ledCompteNoel(uint32_t ms) {
  const int j = ::noelJoursAvant();
  noelCiel(LED_RVB(110, 10, 20), LED_RVB(30, 4, 10));
  for (int i = 0; i < 7; i++) if (((ms / 350) + i) % 3) px((i * 9 + 2) & 31, (i * 5) % 7, (i & 1) ? LED_RVB(255, 225, 90) : LED_RVB(120, 255, 150));
  if (j < 0) { texteCentre(12, "NOEL ?", 1, LED_RVB(255, 255, 255)); return; }
  if (j == 0) { texteCentre(8, "NOEL", 2, ((ms / 400) % 2) ? LED_RVB(255, 230, 90) : LED_RVB(255, 255, 255)); texteCentre(24, "AUJ.", 1, LED_RVB(120, 255, 150)); return; }
  char b[8]; snprintf(b, sizeof(b), "%d", j); texteCentre(7, b, 2, LED_RVB(255, 230, 90)); texteCentre(24, j == 1 ? "JOUR" : "JOURS", 1, LED_RVB(255, 255, 255));
}

// ---------------------------------------------------------------- 3.1.76 : mode « Infos Core2 » : le 2e écran du Core2 (une petite page à la fois, une image n'est envoyée que si elle change)
inline uint8_t infosMasque = 15, infosDuree = 1;      // pages : 1 jauges (2 pages), 2 heure, 4 météo, 8 score du dernier jeu ; durée d'une page : 3, 5, 8 ou 12 s
inline const uint8_t INFOS_SEC[4] = {3, 5, 8, 12};
inline uint32_t cleInfos = 0xFFFFFFFFu;
inline uint32_t perImg(uint32_t base) { return mode == MO_TELECO ? 40u : ((variante == 11 || variante == 12) ? 70u : base); }      // 3.1.80 : en mode direct, une image toutes les 70 ms (14 par seconde) au lieu de 480 ms
inline int px28(float v) { if (v < 0) v = 0; if (v > 100) v = 100; return (int)lroundf(v * 28.0f / 100.0f); }
inline float envieJouer() { float v = 0.5f * P.joie + 0.5f * P.energie - 0.3f * P.faim; return v < 0 ? 0 : (v > 100 ? 100 : v); }      // pas de jauge « envie de jouer » dans le Core2 : elle est calculée (joie, énergie, faim)
inline bool rendreInfos(uint32_t m, bool heureOk, const struct tm& tm) {      // rend vrai si l'image a changé
  if (evType != EVL_AUCUN && (int32_t)(m - evFin) > 0) { evType = EVL_AUCUN; rafraichir = true; }
  const uint32_t col = LED_RVB(FA.r, FA.g, FA.b);
  if (evType != EVL_AUCUN) {      // réaction immédiate : repas, caresse, secousse, colère, jeu gagné
    if (m - tImage < perImg(480) && !rafraichir) return false; rafraichir = false; cleInfos = 0xFFFFFFFFu;
    const uint32_t ma = (uint32_t)((float)m * vit);
    int hum = humeurActuelle(), ev = evType;
    if (evType == EVL_COLERE) { hum = HU_ENERVE; ev = EVL_AUCUN; } else if (evType == EVL_BRANCHE) { hum = HU_CONTENT; ev = EVL_AUCUN; } else if (evType == EVL_VICTOIRE) { hum = HU_CONTENT; ev = EVL_CARESSE; }
    rendrePerso(FA.forme, (int)phase(), hum, ma, ev, col); surcoucheEvenement(evType, ma); return true;
  }
  uint8_t pg[6]; int np = 0;
  if (infosMasque & 1) { pg[np++] = 0; pg[np++] = 1; }
  if (infosMasque & 2) pg[np++] = 2;
  if (infosMasque & 4) pg[np++] = 3;
  if ((infosMasque & 8) && dernierJeu >= 0) pg[np++] = 4;
  if (!np) pg[np++] = 2;
  const uint32_t dureeMs = (uint32_t)INFOS_SEC[infosDuree & 3] * 1000u;
  const int page = pg[(m / dureeMs) % (uint32_t)np];
  uint32_t cle;
  if (page == 0) cle = (0u << 28) | ((uint32_t)px28(P.faim) << 8) | (uint32_t)px28(envieJouer());
  else if (page == 1) cle = (1u << 28) | ((uint32_t)px28(P.joie) << 8) | (uint32_t)px28(P.energie);
  else if (page == 2) cle = (2u << 28) | (uint32_t)(heureOk ? tm.tm_hour * 60 + tm.tm_min : 5000);
  else if (page == 3) cle = (3u << 28) | (W.meteoValide ? (uint32_t)((int)lroundf(W.temperature) + 100) * 1000u + (uint32_t)(W.codeMeteo + 1) : 1u);
  else cle = (4u << 28) | ((uint32_t)dernierScore << 4) | (uint32_t)(dernierJeu & 15);
  if (cle == cleInfos && !rafraichir) return false;
  cleInfos = cle; rafraichir = false;
  if (page == 0) rendreJauges(0, P.faim, envieJouer(), P.joie, P.energie);
  else if (page == 1) rendreJauges(1, P.faim, envieJouer(), P.joie, P.energie);
  else if (page == 2) rendreHorloge(heureOk ? tm.tm_hour : 0, heureOk ? tm.tm_min : 0, heureOk);
  else if (page == 3) rendreMeteo(W.meteoValide, W.temperature, W.codeMeteo);
  else rendreScore(dernierJeu, dernierScore, true);
  return true;
}
inline void rendre() {      // fabrique l'image du mode courant dans fb, puis la publie
  const uint32_t m = millis();
  vit = facteurVit();
  const uint32_t ma = (uint32_t)((float)m * vit);      // temps accéléré ou ralenti par la vitesse réglée
  struct tm tm; bool heureOk = getLocalTime(&tm, 0);
  if (signalAtt) {      // 3.1.77 : l'écran vient de se connecter (ou demande) : symbole connecté et barres de signal pendant 3 s, puis retour à l'affichage normal
    if (!signalFin) { if (rssiVeut && m - signalT0 < 1500) return; signalFin = m + 3000; if (!signalFin) signalFin = 1; rendreSignal(rssiLiaison); tImage = m; publier(); return; }
    if ((int32_t)(m - signalFin) <= 0) return;
    signalAtt = false; signalFin = 0; rafraichir = true; cleMinute = -1; cleMeteo = -1000; cleInfos = 0xFFFFFFFFu; dessinSale = true;
  }
  int md = mode;
  if (md == MO_DIAPO) {      // diaporama : un mode après l'autre, chacun 20 s à vitesse normale
    if (!diapoT0) diapoT0 = m;
    if (m - diapoT0 > (uint32_t)(20000.0f / vit)) { diapoT0 = m; diapoIdx = (uint8_t)((diapoIdx + 1) % 20); rafraichir = true; decal = 0; cleMinute = -1; cleMeteo = -1000; }
    md = DIAPO_SEQ[diapoIdx % 20];
  }
  if (md == MO_N_TOUT) md = MO_N_SAPIN + (int)((m / 8000UL) % 6);      // tout Noël : un mode après l'autre, 8 s chacun
  switch (md) {
    case MO_HORLOGE: {
      const int sec = heureOk ? tm.tm_sec : 0;
      int cle = heureOk ? tm.tm_hour * 60 + tm.tm_min : -2;
      if (styleHor == 1 || styleHor == 2) cle = cle * 60 + sec;
      else if (styleHor == 3) cle = heureOk ? tm.tm_yday : -2;
      if (coulHor == 5) cle = (int)(m / 500u);
      if (cle == cleMinute && !rafraichir) return; cleMinute = cle; rafraichir = false;
      rendreHorlogeSt(styleHor, coulHor, heureOk ? tm.tm_hour : 0, heureOk ? tm.tm_min : 0, sec, heureOk, tm.tm_mday, tm.tm_mon, tm.tm_wday, m); break; }
    case MO_METEO: {
      int cle = W.meteoValide ? ((int)lroundf(W.temperature) * 100 + W.codeMeteo + 5000) : -1;
      if (cle == cleMeteo && !rafraichir) return; cleMeteo = cle; rafraichir = false;
      rendreMeteo(W.meteoValide, W.temperature, W.codeMeteo); break; }
    case MO_COMPAGNON: {      // le personnage affiché sur le Core2 (Bulle, Enclume, Savant, Nano), avec son humeur et ses réactions
      if (m - tImage < perImg(500) && !rafraichir) return; rafraichir = false;
      if (evType != EVL_AUCUN && (int32_t)(m - evFin) > 0) evType = EVL_AUCUN;
      rendrePerso(FA.forme, (int)phase(), humeurActuelle(), ma, evType, LED_RVB(FA.r, FA.g, FA.b)); break; }
    case MO_TELECO: if (m - tImage < perImg(40) && !rafraichir) return; rafraichir = false; telecoRendre(m); break;      // 3.1.82 : le personnage vit sur l'écran LED, le Core2 est la télécommande
    case MO_PERSO: {      // 3.1.66 : un personnage choisi (0 Bulle, 1 Enclume, 2 Savant, 3 Nano, 4 Corbeau)
      if (m - tImage < perImg(500) && !rafraichir) return; rafraichir = false;
      if (evType != EVL_AUCUN && (int32_t)(m - evFin) > 0) evType = EVL_AUCUN;
      rendrePerso(formePerso, 1, humeurActuelle(), ma, evType, LED_RVB(FA.r, FA.g, FA.b)); break; }
    case MO_TEXTE: {
      const bool defile = sensTexte <= 2 || (sensTexte == 4 && largTexteSt(texteDefil, stTexte) > 32);
      const bool anime = defile || sensTexte == 3 || clignTexte || arcTexte;
      if (!anime) { if (!rafraichir) return; rafraichir = false; }
      else {
        if (m - tImage < perImg(480) && !rafraichir) return; rafraichir = false;
        if (defile) {      // 3.1.80 : le pas dépend du temps écoulé : même vitesse qu'avant, mais en petits pas réguliers quand les images sont rapides
          static float acc = 0; const uint32_t dt = (m - tImage) > 480 ? 480 : (m - tImage); const float pas = (sensTexte == 2) ? (pasTexte() * 2 + 2) / 3 : pasTexte();
          acc += pas * (float)dt / 480.0f; const int d = (int)acc; acc -= (float)d; decal += d; if (decal > plageTexte(texteDefil, stTexte, sensTexte)) decal = 0; }
      }
      rendreTexteAv(texteDefil, couleurTexte, arcTexte, decal, stTexte, sensTexte, fondTexteN, clignTexte, ma); break; }
    case MO_IMAGE: {
      if (gifActif && gifF && gifN > 1) {      // 3.1.81 : GIF animé : chaque image garde son propre délai
        if ((int32_t)(m - gifProchain) >= 0) { gifI = (gifI + 1) % gifN; gifProchain = m + gifDel[gifI]; rafraichir = true; }
        if (!rafraichir) return; rafraichir = false; memcpy(fb, gifF + (size_t)gifI * 3072, 3072); break;
      }
      if (!rafraichir) return; rafraichir = false;
      if (recuValide && fbRecu) memcpy(fb, fbRecu, 3072); else rendreMot("IMAGE", LED_RVB(160, 160, 200)); break; }
    case MO_DESSIN: {
      if (!dessinSale && !rafraichir) return; if (m - tImage < perImg(300) && !rafraichir) return; dessinSale = false; rafraichir = false;
      rendreDessin(); break; }
    case MO_SON: { if (m - tImage < perImg(450) && !rafraichir) return; rafraichir = false; rendreSon(niveauMicro()); break; }
    case MO_BILLE: { if (m - tImage < perImg(450) && !rafraichir) return; rafraichir = false; rendreBille(-ax, -ay, m); break; }
    case MO_ETEINT: { if (!rafraichir) return; rafraichir = false; effacer(0); break; }
    case MO_INFOS: { if (m - tImage < perImg(400) && !rafraichir) return; if (!rendreInfos(m, heureOk, tm)) return; break; }      // 3.1.76 : le 2e écran du Core2
    case MO_N_SAPIN: case MO_N_NEIGE: case MO_N_PERE: case MO_N_FLOCONS: case MO_N_TEXTE: case MO_N_COMPTE: {      // 3.1.69 : dossier Noël
      if (m - tImage < perImg(480) && !rafraichir) return; rafraichir = false;
      if (md == MO_N_SAPIN) ledSapin(ma); else if (md == MO_N_NEIGE) ledNeigeNoel(ma); else if (md == MO_N_PERE) ledPereNoel(ma);
      else if (md == MO_N_FLOCONS) ledFlocons(ma); else if (md == MO_N_TEXTE) ledTexteNoel(ma, m); else ledCompteNoel(ma);
      break; }
    default: { if (m - tImage < perImg(480) && !rafraichir) return; rafraichir = false; rendreAnim(md - MO_FEU, ma); break; }      // animations
  }
  tImage = m; publier();
}

static int8_t dessinVu[8] = {-1, -1, -1, -1, -1, -1, -1, -1};      // 3.1.74 : -1 pas encore regardé, 0 absent, 1 gardé (pas de fichier ouvert à chaque image)
inline void sauverDessin(int s) { uint8_t b[512]; paquer(b); char k[8]; snprintf(k, sizeof(k), "ledd%d", s); memEcrire(k, b, 512); if (s >= 0 && s < 8) dessinVu[s] = 1; }
inline bool chargerDessin(int s) { uint8_t b[512]; char k[8]; snprintf(k, sizeof(k), "ledd%d", s); if (memLire(k, b, 512) != 512) return false; depaquer(b); dessinSale = true; return true; }
inline bool dessinGarde(int s) { if (s < 0 || s >= 8) return false; if (dessinVu[s] < 0) { char k[8]; snprintf(k, sizeof(k), "ledd%d", s); dessinVu[s] = memExiste(k) ? 1 : 0; } return dessinVu[s] == 1; }
bool sdGarderBmp(const uint8_t* rvb);      // carte_sd.h : copie du dessin sur la carte SD (si elle est là)


// ---------------------------------------------------------------- 3.1.81 : comportement de l'écran (réglages gardés, nuit, affichage par défaut)
inline const char* const NOMS_DEF[6] = {"infos", "horloge", "photo", "gif", "personnage", "diaporama"};
inline const char* const LIB_DEF[6] = {"Infos Core2", "Horloge", "Photo", "GIF", "Personnage", "Diaporama"};
inline void appliquerDefaut() {
  if (tcActif) return;      // 3.1.82 : pendant la télécommande, rien ne change l'écran LED      // l'affichage choisi dans « Comportement » (au démarrage, et quand l'appli du téléphone a fini)
  switch (defautAff) {
    case 1: activer(); fixerMode(MO_HORLOGE); break;
    case 2: mediaDefaut(2); break;
    case 3: mediaDefaut(3); break;
    case 4: activer(); fixerMode(MO_COMPAGNON); break;
    case 5: mediaDefaut(5); break;
    default: fixerMode(MO_INFOS);
  }
}
inline void sauverRegles() {
  prefs.putUChar("rgdf", defautAff); prefs.putUChar("rgrm", reactMasque); prefs.putBool("rgnf", nuitFaible); prefs.putBool("rgne", nuitEteint);
  prefs.putUChar("rgnd", nuitDebut); prefs.putUChar("rgnh", nuitFin); prefs.putUChar("rgln", lumNuit); prefs.putUShort("rgpa", prioAppliS);
  prefs.putString("rgph", phChoisie); prefs.putString("rggf", gifChoisi); prefs.putUChar("ledlu", (uint8_t)lumJour); prefs.putUChar("ledid", infosDuree);
}
inline void chargerRegles() {
  defautAff = prefs.getUChar("rgdf", 0); if (defautAff > 5) defautAff = 0;
  reactMasque = prefs.getUChar("rgrm", 31) & 31; nuitFaible = prefs.getBool("rgnf", false); nuitEteint = prefs.getBool("rgne", false);
  nuitDebut = prefs.getUChar("rgnd", 21); if (nuitDebut > 23) nuitDebut = 21; nuitFin = prefs.getUChar("rgnh", 7); if (nuitFin > 23) nuitFin = 7;
  lumNuit = prefs.getUChar("rgln", 15); if (lumNuit > 100) lumNuit = 15; prioAppliS = prefs.getUShort("rgpa", 60); if (prioAppliS < 5 || prioAppliS > 600) prioAppliS = 60;
  String a = prefs.getString("rgph", ""), b = prefs.getString("rggf", ""); strncpy(phChoisie, a.c_str(), sizeof(phChoisie) - 1); strncpy(gifChoisi, b.c_str(), sizeof(gifChoisi) - 1);
  lumJour = lumVoulue;
}
inline void majNuit() {      // toutes les 5 s : nuit ou jour, luminosité du moment, extinction de la nuit
  struct tm tm; if (!getLocalTime(&tm, 0)) return;
  const int h = tm.tm_hour;
  nuitActive = nuitDebut > nuitFin ? (h >= nuitDebut || h < nuitFin) : (h >= nuitDebut && h < nuitFin);
  if (nuitEteint && nuitActive) { if (!nuitCoupe || ecranAllume) { nuitCoupe = true; puissanceVeut = 2; } }
  else if (nuitCoupe) { nuitCoupe = false; puissanceVeut = 1; }
  const int voulue = (nuitFaible && nuitActive) ? (int)lumNuit : lumJour;
  if (voulue != lumVoulue) { lumVoulue = voulue; lumAEnvoyer = true; }
}
inline int dureeRotationS() { return INFOS_SEC[infosDuree & 3]; }
// appelée à chaque tour de la boucle : ne fait rien tant que l'écran LED n'est ni demandé ni affiché sur le Core2
inline void tick() {
  if (!initFait) return;
  const uint32_t m = millis();
  if (adresseNouvelle) { adresseNouvelle = false; prefs.putString("ledad", adrEcran); prefs.putString("ledno", nomEcran); prefs.putUChar("ledat", typeAdr); }
  if (oubliFait) { oubliFait = false; prefs.remove("ledad"); prefs.remove("ledno"); prefs.remove("ledat"); }
  { static uint32_t tN = 0; if (m - tN >= 5000) { tN = m; majNuit(); } }
  { static uint32_t tB = 0; static bool bPrec = false; if (m - tB >= 2000) { tB = m; const bool b = M5.Power.getVBUSVoltage() > 4000; if (b && !bPrec && etat == LE_CONNECTE) evenement(EVL_BRANCHE); bPrec = b; } }      // 3.1.81 : branché sur USB : réaction
  if (!defautFait && etat == LE_CONNECTE && m > 6000) { defautFait = true; if (defautAff != 0) appliquerDefaut(); }      // affichage par défaut, une fois au démarrage
  if (ssActif) mediaTick(m);
  if (retourInfos && prioAppliFin && (int32_t)(m - prioAppliFin) > 0) { retourInfos = false; prioAppliFin = 0; appliquerDefaut(); }      // 60 s sans envoi de l'appli : retour aux Infos Core2
  if (libere && libereFin && (int32_t)(m - libereFin) > 0) reprendre();      // 10 minutes sans nouvelles du téléphone : le Core2 reprend l'écran
  if (sauveLe && (int32_t)(m - sauveLe) > 0) {
    sauveLe = 0; prefs.putUChar("ledmo", retourInfos ? (uint8_t)MO_INFOS : mode); prefs.putUChar("ledim", infosMasque); prefs.putUChar("ledid", infosDuree); prefs.putUChar("ledso", sortie); prefs.putUChar("ledva", variante); prefs.putBool("ledde", deltaPix); prefs.putUChar("ledlu", (uint8_t)lumJour); if (mode == MO_DESSIN) sauverDessin(0);
    prefs.putUChar("ledvi", vitesse); prefs.putUChar("ledst", stTexte); prefs.putUChar("ledse", sensTexte); prefs.putUChar("ledfo", fondTexteN); prefs.putUChar("ledco", coulTexteN);
    prefs.putBool("ledcl", clignTexte); prefs.putUChar("ledhs", styleHor); prefs.putUChar("ledhc", coulHor); prefs.putUChar("ledfp", formePerso); prefs.putUChar("ledqu", qualite);
  }
  if (effacePrefs) { effacePrefs = false; prefs.putBool("led78", true); }
  { static uint8_t etatPrec = 0; if (etat == LE_CONNECTE && etatPrec != LE_CONNECTE) montrerSignal(); etatPrec = (uint8_t)etat; }
  if (etat != LE_CONNECTE && page != 36) return;
  static uint32_t t0 = 0; if (m - t0 < ((variante == 11 || variante == 12) ? 20u : 100u)) return; t0 = m;
  if (!apercu) preparer();
  if (renvoyer && etat == LE_CONNECTE) { renvoyer = false; crcDepose = 0; rafraichir = true; }
  rendre();
}

// ---------------------------------------------------------------- commandes (USB série et Wi-Fi)
inline void jsonEtat(char* o, size_t n) {
  char hexNotif[28]; hexNotif[0] = 0; { const uint8_t k = derNotifN; for (uint8_t i = 0; i < k && i < 8; i++) snprintf(hexNotif + strlen(hexNotif), sizeof(hexNotif) - strlen(hexNotif), "%s%02x", i ? " " : "", (unsigned)derNotif[i]); }
  const char* e = etat == LE_CONNECTE ? "connecte" : (etat == LE_ARRET ? "arret" : (etat == LE_INTROUVABLE ? "introuvable" : "cherche"));
  snprintf(o, n, "{\"connecte\":%s,\"etat\":\"%s\",\"nom\":\"%s\",\"adresse\":\"%s\",\"taille\":\"32x32\",\"mode\":\"%s\",\"lum\":%d,\"images\":%u,\"envoyees\":%u,\"erreurs\":%u,\"confirme_il_y_a_ms\":%ld,\"methode\":%d,\"liste_confirmee\":%s,\"derniere_notif\":\"%s\",\"vitesse\":%d,\"qualite\":%d,\"niveau_envoi\":%d,\"niveau_reussi\":%d,\"memoire\":%u,\"bloc\":%u,\"mem_avant_bt\":%u,\"bloc_avant_bt\":%u,\"bt_cout\":%u,\"essais_init\":%u,\"init_ok\":%u,\"reco\":%u,\"pris\":%s,\"code\":%d,\"bt_actif\":%s,\"variante\":%d,\"rssi_dbm\":%d,\"version\":\"3\"}",
           etat == LE_CONNECTE ? "true" : "false", e, nomEcran, adrEcran, NOMS_MODES[mode], (int)lumVoulue, (unsigned)nbImages, (unsigned)nbEnvoyees, (unsigned)nbErreurs,
           tConfirme ? (long)(millis() - tConfirme) : -1L, (int)methEnvoi, listeConfirmee ? "true" : "false", hexNotif, (int)vitesse, (int)qualite, (int)niveauEnvoi, (int)niveauReussi,
           (unsigned)memInterne(), (unsigned)blocInterne(), (unsigned)memAvant, (unsigned)blocAvant, (unsigned)memBt, (unsigned)essaisInit, (unsigned)nbInitOk, (unsigned)nbReco, ecranPris ? "true" : "false", dernierCode, bleInit ? "true" : "false", (int)variante, (int)rssiLiaison);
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
inline void fixerTexte(const char* t, uint32_t col, bool arc = false) {
  strncpy(texteDefil, t, sizeof(texteDefil) - 1); texteDefil[sizeof(texteDefil) - 1] = 0; couleurTexte = col; arcTexte = arc; activer(); fixerMode(MO_TEXTE);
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
  if (!strcmp(mot, "VITESSE")) { if (!*arg) { snprintf(rep, nrep, "valeur manquante"); return false; } fixerVitesse(atoi(arg)); snprintf(rep, nrep, "%d", (int)vitesse); return true; }
  if (!strcmp(mot, "QUALITE")) { if (!*arg) { snprintf(rep, nrep, "valeur manquante (0 auto, 1 haute, 2 moyenne, 3 basse)"); return false; } fixerQualite(atoi(arg)); snprintf(rep, nrep, "%d", (int)qualite); return true; }
  if (!strcmp(mot, "CHERCHER")) { chercher(); return true; }
  if (!strcmp(mot, "RECO")) { reconnecter(); return true; }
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
        else if (!strcmp(ligneBuf, "LED?") || !strncmp(ligneBuf, "LED?\r", 5)) { static char j[900]; jsonEtat(j, sizeof(j)); Serial.print("LED ETAT "); Serial.print(j); Serial.print("\n"); }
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
  const char* e = nullptr; const bool etaitInfos = (mode == MO_INFOS) || retourInfos;
  if (rvb && n == 3072) e = afficherRvb(d, n);      // 3.1.81 : 3072 octets RVB bruts (en plus du base64)
  else if (!rvb && n > 8 && d[0] == 0x89) e = afficherPng(d, n);      // PNG brut
  else {
    int k = b64Decode((const char*)d, n, travail, LED_TAMPON);
    if (k < 0) e = "base64 invalide ou trop grand"; else e = rvb ? afficherRvb(travail, (size_t)k) : afficherPng(travail, (size_t)k);
  }
  corpsN = 0; if (corps) { free(corps); corps = nullptr; }
  if (!e) appliPrend(etaitInfos);      // 3.1.76 : priorité à l'appli pendant 60 s
  envoiJson(e == nullptr, e);
}
// 3.1.73 : rapport d'autotest et liste des appareils en JSON (lus à distance)
inline void echapJson(String& o, const char* t) { for (; *t; t++) { const char c = *t; if (c == '"' || c == '\\') { o += '\\'; o += c; } else if ((uint8_t)c < 32) o += ' '; else o += c; } }
inline const char* nomEtatEtape(uint8_t st) { return st == TS_OK ? "ok" : (st == TS_ECHEC ? "echec" : (st == TS_COURS ? "en_cours" : (st == TS_SAUTE ? "saute" : "attente"))); }
inline void jsonRapport(String& o) {
  if (!rap || (rap->numero == 0 && !rap->enCours)) { o += "{\"disponible\":false,\"en_cours\":"; o += (rap && rap->enCours) ? "true" : "false"; o += "}"; return; }
  const Rapport& R = *rap; char b[160];
  const uint32_t d = R.enCours ? millis() - R.t0 : R.duree;
  snprintf(b, sizeof(b), "{\"disponible\":true,\"numero\":%u,\"en_cours\":%s,\"termine\":%s,\"ok\":%s,\"automatique\":%s,\"duree_ms\":%u,\"resume\":\"", (unsigned)R.numero,
           R.enCours ? "true" : "false", R.fini ? "true" : "false", (R.fini && R.ok) ? "true" : "false", R.automatique ? "true" : "false", (unsigned)d);
  o += b; echapJson(o, R.resume); o += "\",\"etapes\":[";
  for (int i = 0; i < T_NB; i++) {
    snprintf(b, sizeof(b), "%s{\"cle\":\"%s\",\"etat\":\"%s\",\"ok\":%s,\"ms\":%u,\"detail\":\"", i ? "," : "", CLES_ETAPES[i], nomEtatEtape(R.e[i].st), R.e[i].st == TS_OK ? "true" : "false", (unsigned)R.e[i].ms);
    o += b; echapJson(o, R.e[i].det); o += "\"}";
  }
  o += "]}";
}
inline const char* statFps(char* b, size_t n) {      // 3.1.80 : cadence réelle d'envoi (mode direct)
  const uint32_t m = millis(); int c = 0; uint32_t plus = m;
  for (int i = 0; i < 32; i++) { const uint32_t t = tFr[i]; if (t && m - t <= 5000) { c++; if (t < plus) plus = t; } }
  const uint32_t span = m - plus; const float fps = (c >= 2 && span) ? (float)c * 1000.0f / (float)span : 0.0f;
  snprintf(b, n, "\"fps_reel\":%.1f,\"ms_par_image\":%u,\"octets_par_image\":%u,\"fps_max_liaison\":%.1f,\"images_brutes\":%u,\"delta\":%s,\"intervalle_ms\":%.2f,", fps, (unsigned)msImgEma, (unsigned)octImg, msImgEma ? 1000.0f / (float)msImgEma : 0.0f, (unsigned)nbFr, deltaPix ? "true" : "false", (float)intervalleX * 1.25f);
  return b;
}
inline void jsonEtatPlus(String& o) {      // /api/led/etat : l'état d'avant, plus la phase en direct, l'erreur précise et le dernier autotest
  char j[900]; jsonEtat(j, sizeof(j)); o += j; if (o.endsWith("}")) o.remove(o.length() - 1);
  char b[64]; snprintf(b, sizeof(b), ",\"phase\":\"%s\",\"code_ble\":%d,\"detail\":\"", NOMS_PHASES[phaseLive % 9], dernierCode); o += b; echapJson(o, detailPhase);
  o += "\",\"erreur\":\""; echapJson(o, erreurDetail);
  { char fp[200]; char c[400]; snprintf(c, sizeof(c), "\",\"pris_par\":\"%s\",\"souhait_connecte\":%s,\"libere_reste_s\":%ld,\"priorite_appli_reste_s\":%ld,\"sortie\":%d,%s\"autotest\":", prisPar(), voulu ? "true" : "false",
             (libere && libereFin) ? (long)((int32_t)(libereFin - millis()) / 1000) : 0L, (retourInfos && prioAppliFin) ? (long)((int32_t)(prioAppliFin - millis()) / 1000) : 0L, (int)sortie, statFps(fp, sizeof(fp))); o += c; }
  jsonRapport(o); o += "}";
}
inline void jsonScan(String& o) {
  Vu l[LED_NVUS]; int n = 0, tot = -1;
  if (mtx && xSemaphoreTake(mtx, pdMS_TO_TICKS(300)) == pdTRUE) { n = nbVus; tot = nbTotal; memcpy(l, vus, sizeof(Vu) * LED_NVUS); xSemaphoreGive(mtx); }
  char b[96]; snprintf(b, sizeof(b), "{\"balayage\":%s,\"cherche_depuis_demarrage\":%s,\"total_vus\":%d,\"gardes\":%d,\"memorise\":{\"nom\":\"", balayage ? "true" : "false", tot >= 0 ? "true" : "false", tot, n);
  o += b; echapJson(o, nomEcran); o += "\",\"adresse\":\""; echapJson(o, adrEcran); o += "\"},\"appareils\":[";
  for (int i = 0; i < n; i++) {
    o += i ? ",{\"nom\":\"" : "{\"nom\":\""; echapJson(o, l[i].nom);
    snprintf(b, sizeof(b), "\",\"adresse\":\"%s\",\"type\":%d,\"rssi\":%d,\"signal\":\"%s\",\"ecran\":%s,\"repere_par\":\"%s\"}", l[i].adr, (int)l[i].type, (int)l[i].rssi, forceSignal(l[i].rssi), l[i].led ? "true" : "false", l[i].via == 3 ? "nom+service" : (l[i].via == 2 ? "service" : (l[i].via == 1 ? "nom" : "aucun")));
    o += b;
  }
  o += "]}";
}
inline void attendreLed(volatile bool& cond, uint32_t maxMs) { const uint32_t t0 = millis(); while (cond && millis() - t0 < maxMs) { delay(50); esp_task_wdt_reset(); } }
// 3.1.76 : /api/led/essai?type=image|texte|anim[&sortie=0..15][&methode=0..2] : envoie un motif connu et rend, octet par octet, ce que l'écran a répondu
inline const char* sensNotif(const uint8_t* d, int n) {
  if (n >= 4 && (d[0] == 0x0C || d[0] == 0x0B) && d[1] == 0 && d[2] == 0x01 && d[3] == 0x80) return "poignée de main, étape 1 acceptée";
  if (n >= 4 && d[0] == 0x08 && d[1] == 0 && d[2] == 0x05 && d[3] == 0x80) return "poignée de main, étape 2 acceptée";
  if (n == 5 && d[0] == 0x05 && d[1] == 0 && (d[2] == 0x02 || d[2] == 0x03) && d[3] == 0 && d[4] == 0x03) return "accusé : image complète REÇUE (l'écran ne dit jamais s'il l'affiche)";
  if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x04 && d[3] == 0x80) return "luminosité reçue";
  if (n == 5 && d[0] == 0x05 && d[1] == 0 && d[2] == 0x08 && d[3] == 0x80) return "liste de lecture 101 reçue";
  if (n == 5 && d[0] == 0x05 && d[1] == 0) return "accusé partiel (morceau reçu, il en attend d'autres)";
  return "notification inconnue";
}
inline void essaiWeb() {
  autoriserCors();
  if (serveur.hasArg("sortie")) { sortie = (uint8_t)(serveur.arg("sortie").toInt() & 15); planSauve(); }
  if (serveur.hasArg("delta")) { deltaPix = serveur.arg("delta") != "0"; precOk = false; planSauve(); }
  if (serveur.hasArg("methode")) fixerMethode(serveur.arg("methode").toInt());
  if (serveur.hasArg("variante")) { int va = serveur.arg("variante").toInt(); if (va < 0 || va > 12) va = 11; if (va != variante) { variante = (uint8_t)va; renvoyer = true; crcDepose = 0; reMain = true; planSauve(); } }
  String type = serveur.hasArg("type") ? serveur.arg("type") : String("image");
  String o; o.reserve(2600); char b[360];
  auto fin = [&](bool ok, const char* err) { String r = String("{\"ok\":") + (ok ? "true" : "false") + ",\"erreur\":\""; echapJson(r, err ? err : ""); r += "\""; if (o.length()) r += o; r += "}"; serveur.send(200, "application/json; charset=utf-8", r); };
  if (type != "image" && type != "texte" && type != "anim") { fin(false, "type inconnu : image, texte ou anim"); return; }
  if (!preparer()) { fin(false, "mémoire insuffisante"); return; }
  if (libere) { fin(false, "l'écran est lâché pour le téléphone : GET /api/led/reprendre d'abord"); return; }
  if (!voulu) { fin(false, "l'écran est déconnecté (bouton Déconnecté du Core2) : appuie sur le bouton pour le reconnecter"); return; }
  demarrerTache();
  if (etat != LE_CONNECTE) { commande(C_AUTO); const uint32_t t0 = millis(); while (etat != LE_CONNECTE && millis() - t0 < 30000) { delay(50); esp_task_wdt_reset(); } }
  if (etat != LE_CONNECTE) { snprintf(b, sizeof(b), "écran non connecté après 30 s : %s", erreurDetail[0] ? erreurDetail : (erreurTxt[0] ? erreurTxt : "aucune raison donnée")); fin(false, b); return; }
  reMain = true;      // 3.1.79 : poignée de main, allumer, luminosité et heure avant chaque essai
  const uint32_t n0 = notifNb, im0 = nbImages, en0 = nbEnvoyees, tDebut = millis();
  if (type == "image") {      // quatre carrés : rouge en haut à gauche, vert en haut à droite, bleu en bas à gauche, blanc en bas à droite, cadre jaune
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
      uint32_t c = (y < 16) ? (x < 16 ? LED_RVB(255, 0, 0) : LED_RVB(0, 255, 0)) : (x < 16 ? LED_RVB(0, 0, 255) : LED_RVB(255, 255, 255));
      if (x == 0 || y == 0 || x == 31 || y == 31) c = LED_RVB(255, 220, 0);
      uint8_t* q = fbRecu + (y * 32 + x) * 3; q[0] = (uint8_t)(c >> 16); q[1] = (uint8_t)(c >> 8); q[2] = (uint8_t)c;
    }
    recuValide = true; fixerMode(MO_IMAGE);
  } else if (type == "texte") fixerTexte("ESSAI", LED_RVB(0, 255, 120));
  else fixerMode(MO_PLASMA);
  renvoyer = true; crcDepose = 0; rafraichir = true;
  const uint32_t duree = type == "anim" ? 5000 : 9000; const uint32_t cible = type == "anim" ? 3 : 1;
  while (millis() - tDebut < duree && (nbImages - im0) < cible && etat == LE_CONNECTE) { tick(); delay(20); esp_task_wdt_reset(); }
  if (type == "anim") { const uint32_t t1 = millis(); while (millis() - t1 < 1500) { tick(); delay(20); esp_task_wdt_reset(); } }
  const uint32_t dn = nbImages - im0;
  // 3.1.78 : &tenir=S : on surveille S secondes (120 au plus) : chaque notification de l'écran est notée, l'image est renvoyée toutes les 5 s, une liaison perdue est signalée
  uint32_t tenirS = serveur.hasArg("tenir") ? (uint32_t)serveur.arg("tenir").toInt() : 0; if (tenirS > 120) tenirS = 120;
  String evts; int nEv = 0; uint32_t renvois = 0; bool perdue = false; const uint32_t th = millis();
  auto evt1 = [&](const char* txt) { if (nEv >= 40) return; char q[64]; snprintf(q, sizeof(q), "{\"t_s\":%.1f,\"action\":\"", (millis() - th) / 1000.0f); if (nEv) evts += ","; evts += q; evts += txt; evts += "\"}"; nEv++; };
  if (tenirS) {
    uint32_t nl = notifNb, last = millis(); rssiVeut = true;
    while (millis() - th < tenirS * 1000UL) {
      tick(); delay(20); esp_task_wdt_reset();
      while (nl < notifNb) { const NotifLog& L = notifLog[nl % 24]; char hx[64]; hx[0] = 0; for (int k = 0; k < L.n && k < 12; k++) snprintf(hx + strlen(hx), sizeof(hx) - strlen(hx), "%s%02X", k ? " " : "", (unsigned)L.d[k]); char q[96]; snprintf(q, sizeof(q), "notification de l'ecran : %s", hx); evt1(q); nl++; }
      if (etat != LE_CONNECTE) { if (!perdue) { perdue = true; evt1("liaison perdue (le Core2 se reconnecte tout seul)"); } continue; }
      if (millis() - last >= 5000) { last = millis(); renvoyer = true; crcDepose = 0; rafraichir = true; renvois++; evt1("image renvoyee (relecture de l'etat puis nouvel envoi)"); }
    }
  }
  snprintf(b, sizeof(b), ",\"type\":\"%s\",\"sortie\":%d,\"variante\":%d,\"methode\":%d,\"connecte\":%s,\"images_envoyees\":%u,\"images_confirmees\":%u,\"erreur_envoi\":%d,\"morceaux\":%u,\"duree_envoi_ms\":%u,\"niveau_envoi\":%d,", type.c_str(), (int)sortie, (int)variante, (int)methEnvoi,
           etat == LE_CONNECTE ? "true" : "false", (unsigned)(nbEnvoyees - en0), (unsigned)dn, (int)envoiErr, (unsigned)envoiTotal, (unsigned)envoiMs, (int)niveauEnvoi);
  o += b;
  { static const char* const VD[13] = {
      "0 : comme la 3.1.76 (PNG compresse, emplacement 101, ecritures avec reponse, validation 05 00 00 01 00 toutes les 30 images)",
      "1 : projet Home Assistant ha-bk-light-panel : poignee de main, puis UNE trame 'longueur+15, 02, 00 00, taille PNG, CRC32, 00, 65, PNG' (PNG compresse), ecritures sans reponse par morceaux de 244 octets (20 ms), rien d'autre, jamais de validation",
      "2 : comme 1 mais PNG non compresse (zlib en blocs stockes, 3172 octets)",
      "3 : projet pypixelcolor : trame 02 00 00 + taille + CRC32 + 00 + emplacement 00 (au lieu de 65), PNG compresse, ecritures avec reponse par morceaux de 244 octets",
      "4 : comme 3 mais PNG non compresse",
      "5 : commande de sortie du mode DIY 05 00 04 01 00 apres la poignee de main (l'ecran garde le mode DIY d'un essai a l'autre), puis comme 1",
      "6 : trame brute du telephone d'origine (go-ipxl, type 0) : longueur+9, 00 00, 00, 00 04 00 00, 3072 octets RVB, sans CRC ni PNG",
      "7 : pixel par pixel (mode DIY : 05 00 04 01 01 puis, par couleur, 'longueur 00 05 01 00 R V B x y x y ...') : l'ecran ne repond pas a ces paquets",
      "8 : comme 1, puis apres chaque image la liste de lecture 101 seule : 07 00 08 80 01 00 65 (pypixelcolor show_slot, ha-bk-light-panel playlist_command) ; avant : sortie du mode DIY 05 00 04 01 00",
      "9 : l'image est ENREGISTREE dans l'emplacement 1 (trame ... 00 01 au lieu de 00 65) puis liste de lecture 1 seule : 07 00 08 80 01 00 01 : l'ecran ne revient plus a son programme (pypixelcolor save_slot + show_slot). ATTENTION : ecriture en memoire flash a chaque image, a garder pour les images fixes : par defaut les images qui bougent (animations, infos, texte defilant) passent toutes seules en mode direct 11",
      "10 : pixels en mode DIY (comme 7) puis QUIT_KEEP_CURRENT 05 00 04 01 02 : l'ecran quitte le mode direct en gardant l'image (ipixel_qt LiveMode 2)",
      "11 (defaut, confirme sur l'ecran) : mode direct comme l'appli d'origine et ipixel_qt : a la connexion 05 00 04 01 01 (ENTER_CLEAR), puis chaque image en RVB brut : 09 0C 00 00 00 00 30 00 00 + 3072 octets (longueur+9, 00 00, option 0, 12288 sur 4 octets, pixels) ; aucun enregistrement, aucune liste ; l'accuse n'est pas exige",
      "12 : comme 11 mais, pour chaque image : ENTER_KEEP 05 00 04 01 03, image brute, QUIT_KEEP_CURRENT 05 00 04 01 02"};
    o += "\"variante_detail\":\""; o += VD[variante > 12 ? 11 : variante]; o += "\",\"variantes\":[";
    for (int i = 0; i < 13; i++) { if (i) o += ","; o += "\""; o += VD[i]; o += "\""; }
    o += "],\"sans_accuse_prevu\":"; o += (variante == 7 || variante == 10 || variante == 6 || variante == 11 || variante == 12) ? "true" : "false"; o += ","; }
  o += "\"sortie_detail\":[";
  { bool prem = true; auto ajoute = [&](const char* t) { if (!prem) o += ","; prem = false; o += "\""; o += t; o += "\""; };
    if (sortie & 1) ajoute("mode DIY 05 00 04 01 01 a la connexion"); if (sortie & 2) ajoute("liste de lecture 101 (07 00 08 80 01 00 65) apres chaque image"); if (sortie & 4) ajoute("liste de lecture 101 a la connexion");
    if (sortie & 8) ajoute("decoupe de la 3.1.72 (morceaux de la taille de la liaison, 20 ms)"); if (!(sortie & 15)) ajoute("aucune commande d'affichage : seulement la trame image"); }
  o += "],\"erreur_envoi_texte\":\""; o += envoiErr == 0 ? "aucune" : (envoiErr == 1 ? "ecriture Bluetooth refusee pendant l'envoi" : "pas d'accuse de l'ecran apres l'envoi (5 s)"); o += "\",\"notifications\":[";
  uint32_t dep = notifNb - n0; if (dep > 24) dep = 24; bool prem = true;
  for (uint32_t i = notifNb - dep; i < notifNb; i++) {
    const NotifLog& L = notifLog[i % 24]; if (!prem) o += ","; prem = false;
    snprintf(b, sizeof(b), "{\"t_ms\":%ld,\"longueur\":%d,\"hex\":\"", (long)(L.t - tDebut), (int)L.n); o += b;
    for (int k = 0; k < L.n; k++) { snprintf(b, sizeof(b), "%s%02X", k ? " " : "", (unsigned)L.d[k]); o += b; }
    o += "\",\"octets\":["; for (int k = 0; k < L.n; k++) { snprintf(b, sizeof(b), "%s%u", k ? "," : "", (unsigned)L.d[k]); o += b; }
    o += "],\"sens\":\""; o += sensNotif(L.d, L.n); o += "\"}";
  }
  o += "],\"a_voir_sur_l_ecran\":\"";
  o += type == "image" ? "quatre carres : rouge en haut a gauche, vert en haut a droite, bleu en bas a gauche, blanc en bas a droite, cadre jaune" : (type == "texte" ? "le mot ESSAI en vert" : "une animation de couleurs qui bouge (plasma)");
  o += "\",\"note\":\"images_confirmees = l'ecran a repondu 05 00 02 00 03 (trame recue en entier). L'ecran ne confirme jamais l'affichage : regarde-le, puis essaie les variantes 1 a 7 : /api/led/essai?type=image&variante=N (la variante reste choisie ensuite, apres redemarrage aussi). Si l'ecran a deja ete mis en mode DIY par un essai de la 3.1.76, eteins-le et rallume-le d'abord. Les textes et les animations du Core2 sont des suites d'images envoyees de la meme facon.\"";
  { char fp[220]; statFps(fp, sizeof(fp)); o += ","; o += fp; o.remove(o.length() - 1); }
  if (tenirS) { snprintf(b, sizeof(b), ",\"tenir\":{\"secondes\":%u,\"renvois\":%u,\"liaison_perdue\":%s,\"rssi_dbm\":%d,\"evenements\":[", (unsigned)tenirS, (unsigned)renvois, perdue ? "true" : "false", (int)rssiLiaison); o += b; o += evts; o += "]}"; }
  fin(dn >= cible, dn >= cible ? nullptr : (envoiErr == 1 ? "ecriture Bluetooth refusee" : "aucun accuse de l'ecran pour l'image"));
}
inline void jsonRegles(String& o) {
  char b[480];
  snprintf(b, sizeof(b), "{\"ok\":true,\"defaut\":\"%s\",\"rotation_s\":%d,\"reactions\":{\"repas\":%s,\"jeu\":%s,\"colere\":%s,\"branche\":%s,\"message\":%s},\"luminosite\":{\"jour\":%d,\"nuit\":%d,\"nuit_plus_faible\":%s,\"debut_nuit\":%d,\"fin_nuit\":%d,\"actuelle\":%d},\"extinction_nuit\":%s,\"nuit_en_cours\":%s,\"priorite_appli_s\":%d,\"photo_par_defaut\":\"",
           NOMS_DEF[defautAff % 6], dureeRotationS(), (reactMasque & 1) ? "true" : "false", (reactMasque & 2) ? "true" : "false", (reactMasque & 4) ? "true" : "false", (reactMasque & 8) ? "true" : "false", (reactMasque & 16) ? "true" : "false",
           lumJour, (int)lumNuit, nuitFaible ? "true" : "false", (int)nuitDebut, (int)nuitFin, (int)lumVoulue, nuitEteint ? "true" : "false", nuitActive ? "true" : "false", (int)prioAppliS);
  o += b; echapJson(o, phChoisie); o += "\",\"gif_par_defaut\":\""; echapJson(o, gifChoisi); o += "\"}";
}
inline bool boolJ(JsonVariantConst v, bool def) { if (v.is<bool>()) return v.as<bool>(); if (v.is<int>()) return v.as<int>() != 0; if (v.is<const char*>()) { const String t = v.as<const char*>(); return t == "true" || t == "1" || t == "oui"; } return def; }
inline void appliquerRegles(JsonVariantConst o) {
  if (o["defaut"].is<const char*>()) { const String d = o["defaut"].as<const char*>(); for (int i = 0; i < 6; i++) if (d == NOMS_DEF[i]) defautAff = (uint8_t)i; }
  if (!o["rotation_s"].isNull()) { const int r = o["rotation_s"].as<int>(); int best = 0; for (int i = 1; i < 4; i++) if (abs(INFOS_SEC[i] - r) < abs(INFOS_SEC[best] - r)) best = i; infosDuree = (uint8_t)best; cleInfos = 0xFFFFFFFFu; rafraichir = true; }
  JsonVariantConst re = o["reactions"];
  if (!re.isNull()) {
    static const char* const K[5] = {"repas", "jeu", "colere", "branche", "message"};
    for (int i = 0; i < 5; i++) if (!re[K[i]].isNull()) { if (boolJ(re[K[i]], true)) reactMasque |= (uint8_t)(1 << i); else reactMasque &= (uint8_t)~(1 << i); }
  }
  JsonVariantConst lu = o["luminosite"];
  if (!lu.isNull()) {
    if (!lu["jour"].isNull()) { int v = lu["jour"].as<int>(); if (v < 0) v = 0; if (v > 100) v = 100; lumJour = v; }
    if (!lu["nuit"].isNull()) { int v = lu["nuit"].as<int>(); if (v < 0) v = 0; if (v > 100) v = 100; lumNuit = (uint8_t)v; }
    if (!lu["nuit_plus_faible"].isNull()) nuitFaible = boolJ(lu["nuit_plus_faible"], nuitFaible);
    if (!lu["debut_nuit"].isNull()) { int v = lu["debut_nuit"].as<int>(); if (v >= 0 && v <= 23) nuitDebut = (uint8_t)v; }
    if (!lu["fin_nuit"].isNull()) { int v = lu["fin_nuit"].as<int>(); if (v >= 0 && v <= 23) nuitFin = (uint8_t)v; }
  }
  if (!o["extinction_nuit"].isNull()) nuitEteint = boolJ(o["extinction_nuit"], nuitEteint);
  if (!o["priorite_appli_s"].isNull()) { int v = o["priorite_appli_s"].as<int>(); if (v < 5) v = 5; if (v > 600) v = 600; prioAppliS = (uint16_t)v; }
  majNuit(); sauverRegles();
}
inline void reglesWeb() {
  autoriserCors();
  String body = serveur.hasArg("plain") ? serveur.arg("plain") : String("");
  JsonDocument doc;
  if (body.length()) { const DeserializationError er = deserializeJson(doc, body); if (er) { envoiJson(false, "JSON invalide"); return; } }
  else if (serveur.args() > 0) {      // GET avec des paramètres : ?defaut=horloge&rotation_s=8&repas=0 ...
    for (int i = 0; i < serveur.args(); i++) {
      const String k = serveur.argName(i), v = serveur.arg(i);
      if (k == "defaut") doc["defaut"] = v; else if (k == "rotation_s") doc["rotation_s"] = v.toInt(); else if (k == "extinction_nuit") doc["extinction_nuit"] = v; else if (k == "priorite_appli_s") doc["priorite_appli_s"] = v.toInt();
      else if (k == "repas" || k == "jeu" || k == "colere" || k == "branche" || k == "message") doc["reactions"][k] = v;
      else if (k == "lum_jour") doc["luminosite"]["jour"] = v.toInt(); else if (k == "lum_nuit") doc["luminosite"]["nuit"] = v.toInt(); else if (k == "nuit_plus_faible") doc["luminosite"]["nuit_plus_faible"] = v;
      else if (k == "debut_nuit") doc["luminosite"]["debut_nuit"] = v.toInt(); else if (k == "fin_nuit") doc["luminosite"]["fin_nuit"] = v.toInt();
    }
  }
  if (!doc.isNull()) { appliquerRegles(doc.as<JsonVariantConst>()); if (doc["defaut"].is<const char*>() && etat == LE_CONNECTE) { activer(); appliquerDefaut(); } }
  String o; o.reserve(700); jsonRegles(o); serveur.send(200, "application/json; charset=utf-8", o);
}

inline void routes() {
  serveur.on("/api/led/etat", HTTP_GET, []() { autoriserCors(); String o; o.reserve(2600); jsonEtatPlus(o); serveur.send(200, "application/json; charset=utf-8", o); });
  // 3.1.73 : lance l'autotest de connexion et rend le rapport (attend la fin, 70 s au plus) ; ?async=1 : rend tout de suite ; ?lire=1 : lit seulement le dernier rapport
  serveur.on("/api/led/autotest", HTTP_GET, []() {
    autoriserCors();
    if (!rapportPret()) { envoiJson(false, "mémoire insuffisante"); return; }
    const bool lire = serveur.hasArg("lire") && serveur.arg("lire") != "0", asy = serveur.hasArg("async") && serveur.arg("async") != "0";
    if (!lire && !rap->enCours) lancerTest();
    if (!asy && !lire) attendreLed(rap->enCours, 70000);
    String o; o.reserve(1800); jsonRapport(o); serveur.send(200, "application/json; charset=utf-8", o);
  });
  // 3.1.73 : fait une recherche de 6 s et rend la liste des appareils vus (nom, adresse, signal) ; ?cache=1 : rend la dernière liste sans chercher
  serveur.on("/api/led/scan", HTTP_GET, []() {
    autoriserCors();
    const bool cache = serveur.hasArg("cache") && serveur.arg("cache") != "0";
    if (!cache) {
      const uint32_t n0 = nbBalayages; chercherListe();
      const uint32_t t0 = millis(); while (nbBalayages == n0 && millis() - t0 < 30000) { delay(50); esp_task_wdt_reset(); }
    }
    String o; o.reserve(1800); jsonScan(o); serveur.send(200, "application/json; charset=utf-8", o);
  });
  // 3.1.76 : le Core2 lâche l'écran (le téléphone s'y connecte en direct) ; reprise seule après 10 minutes sans nouvelles (ou GET /api/led/reprendre)
  serveur.on("/api/led/liberer", HTTP_GET, []() {
    autoriserCors(); liberer();
    const uint32_t t0 = millis(); while (etat == LE_CONNECTE && millis() - t0 < 4000) { delay(50); esp_task_wdt_reset(); }      // on attend que la liaison soit bien coupée
    char b[160]; snprintf(b, sizeof(b), "{\"ok\":true,\"pris_par\":\"%s\",\"reprise_dans_s\":600,\"liaison_coupee\":%s}", prisPar(), etat != LE_CONNECTE ? "true" : "false");
    serveur.send(200, "application/json; charset=utf-8", b);
  });
  serveur.on("/api/led/reprendre", HTTP_GET, []() {
    autoriserCors(); reprendre();
    char b[96]; snprintf(b, sizeof(b), "{\"ok\":true,\"pris_par\":\"%s\",\"souhait_connecte\":%s}", prisPar(), voulu ? "true" : "false");
    serveur.send(200, "application/json; charset=utf-8", b);
  });
  serveur.on("/api/led/essai", HTTP_GET, []() { essaiWeb(); });
  serveur.on("/api/led/regles", HTTP_GET, []() { reglesWeb(); });      // 3.1.81 : comportement (JSON) ; GET sans paramètre : lit ; avec paramètres : règle
  serveur.on("/api/led/regles", HTTP_POST, []() { reglesWeb(); });
  serveur.on("/api/led/regles", HTTP_OPTIONS, []() { autoriserCors(); serveur.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS"); serveur.sendHeader("Access-Control-Allow-Headers", "*"); serveur.send(204); });
  // 3.1.79 : allumer / éteindre la dalle (05 00 07 01 01 / 05 00 07 01 00) ; allumer envoie aussi la luminosité 05 00 04 80 <lum> (?lum=0..100, 60 par défaut)
  static auto puissance = [](bool on) {
    autoriserCors();
    if (etat != LE_CONNECTE) { serveur.send(200, "application/json; charset=utf-8", "{\"ok\":false,\"connecte\":false,\"erreur\":\"écran non connecté\"}"); return; }
    if (on && serveur.hasArg("lum")) fixerLum(serveur.arg("lum").toInt());
    const uint32_t n0 = notifNb; puissanceFaite = false; puissanceVeut = on ? 1 : 2;
    const uint32_t t0 = millis(); while (!puissanceFaite && millis() - t0 < 6000) { delay(50); esp_task_wdt_reset(); }
    if (on) { renvoyer = true; crcDepose = 0; rafraichir = true; }
    String o; o.reserve(600); char b[200];
    snprintf(b, sizeof(b), "{\"ok\":%s,\"allume\":%s,\"lum\":%d,\"octets_envoyes\":[\"%s\"%s],\"notifications\":[", puissanceFaite ? "true" : "false", ecranAllume ? "true" : "false", (int)lumVoulue,
             on ? "05 00 07 01 01 (allumer)" : "05 00 07 01 00 (eteindre)", on ? ",\"05 00 04 80 xx (luminosite en pour cent)\"" : "");
    o += b; uint32_t dep = notifNb - n0; if (dep > 24) dep = 24; bool prem = true;
    for (uint32_t i = notifNb - dep; i < notifNb; i++) { const NotifLog& L = notifLog[i % 24]; if (!prem) o += ","; prem = false; o += "\""; for (int k = 0; k < L.n; k++) { snprintf(b, sizeof(b), "%s%02X", k ? " " : "", (unsigned)L.d[k]); o += b; } o += "\""; }
    o += "]}";
    serveur.send(200, "application/json; charset=utf-8", o);
  };
  serveur.on("/api/led/allumer", HTTP_GET, []() { puissance(true); });
  serveur.on("/api/led/eteindre", HTTP_GET, []() { puissance(false); });
  // 3.1.79 : remise à zéro complète (la seule commande de ce genre dans pypixelcolor clear.py et ipixel_qt clear_all : 04 00 03 80, il n'y a pas d'autre « réglages d'usine ») ; ?confirmer=1 obligatoire ; l'écran est ensuite rallumé
  serveur.on("/api/led/usine", HTTP_GET, []() {
    autoriserCors();
    if (!(serveur.hasArg("confirmer") && serveur.arg("confirmer") == "1")) { serveur.send(200, "application/json; charset=utf-8", "{\"ok\":false,\"erreur\":\"ajoute ?confirmer=1 : remet l'ecran a zero (04 00 03 80) : programmes, textes et reglages memorises sont perdus\"}"); return; }
    if (etat != LE_CONNECTE) { serveur.send(200, "application/json; charset=utf-8", "{\"ok\":false,\"erreur\":\"écran non connecté\"}"); return; }
    effaceFait = false; effacerTout = true; effacerVeut = true; reMain = true;
    const uint32_t t0 = millis(); while (!effaceFait && millis() - t0 < 15000) { delay(50); esp_task_wdt_reset(); }
    delay(500); renvoyer = true; crcDepose = 0; rafraichir = true;
    serveur.send(200, "application/json; charset=utf-8", effaceFait ? "{\"ok\":true,\"octets_envoyes\":[\"26 00 02 01 20 00 01 .. 20\",\"04 00 03 80\",\"05 00 07 01 01\",\"05 00 04 80 xx\"],\"note\":\"ecran remis a zero puis rallume (luminosite redemandee)\"}" : "{\"ok\":false,\"erreur\":\"pas de reponse du Core2 en 15 s\"}");
  });
  // 3.1.78 : efface ce que l'écran garde en mémoire (programmes, gros texte jaune). ?tout=0 : seulement les emplacements 1 à 32 ; sinon aussi tout le contenu mémorisé (04 00 03 80)
  serveur.on("/api/led/effacer", HTTP_GET, []() {
    autoriserCors();
    if (etat != LE_CONNECTE) { serveur.send(200, "application/json; charset=utf-8", "{\"ok\":false,\"erreur\":\"écran non connecté\"}"); return; }
    if (!(serveur.hasArg("confirmer") && serveur.arg("confirmer") == "1")) { serveur.send(200, "application/json; charset=utf-8", "{\"ok\":false,\"erreur\":\"ajoute ?confirmer=1 : l'effacement complet (04 00 03 80) peut remettre les reglages de l'ecran a zero\"}"); return; }
    const bool tout = !(serveur.hasArg("tout") && serveur.arg("tout") == "0"); const uint32_t n0 = notifNb;
    effaceFait = false; effacerTout = tout; effacerVeut = true; reMain = true;
    const uint32_t t0 = millis(); while (!effaceFait && millis() - t0 < 15000) { delay(50); esp_task_wdt_reset(); }
    renvoyer = true; crcDepose = 0; rafraichir = true;
    String o; o.reserve(900); char b[160];
    snprintf(b, sizeof(b), "{\"ok\":%s,\"efface\":\"%s\",\"octets_envoyes\":[\"26 00 02 01 20 00 01 02 ... 20 (supprime les emplacements 1 a 32)\"%s],\"notifications\":[", effaceFait ? "true" : "false", tout ? "tout" : "emplacements_1_a_32", tout ? ",\"04 00 03 80 (efface tout le contenu memorise)\"" : "");
    o += b; uint32_t dep = notifNb - n0; if (dep > 24) dep = 24; bool prem = true;
    for (uint32_t i = notifNb - dep; i < notifNb; i++) { const NotifLog& L = notifLog[i % 24]; if (!prem) o += ","; prem = false; o += "\""; for (int k = 0; k < L.n; k++) { snprintf(b, sizeof(b), "%s%02X", k ? " " : "", (unsigned)L.d[k]); o += b; } o += "\""; }
    o += "],\"note\":\"l'image courante est renvoyee ensuite\"}";
    serveur.send(200, "application/json; charset=utf-8", o);
  });
  // 3.1.77 : affiche 3 s le symbole connecté et la force du signal (4 barres), rend le signal en dBm
  serveur.on("/api/led/signal", HTTP_GET, []() {
    autoriserCors();
    char b[200];
    if (etat != LE_CONNECTE) { serveur.send(200, "application/json; charset=utf-8", "{\"ok\":false,\"connecte\":false,\"erreur\":\"écran non connecté\"}"); return; }
    montrerSignal(); const uint32_t t0 = millis(); while (rssiVeut && millis() - t0 < 1500) { delay(30); esp_task_wdt_reset(); }
    const int r = rssiLiaison;
    snprintf(b, sizeof(b), "{\"ok\":true,\"connecte\":true,\"rssi_dbm\":%d,\"barres\":%d,\"force\":\"%s\",\"couleur\":\"%s\",\"affiche_s\":3}", r, barresSignal(r), forceSignal(r), r >= 0 ? "gris" : (r > -60 ? "vert" : (r > -75 ? "orange" : "rouge")));
    serveur.send(200, "application/json; charset=utf-8", b);
  });
  serveur.on("/api/led/png", HTTP_POST, []() { webImage(false); }, recevoirCorps);
  serveur.on("/api/led/rgb", HTTP_POST, []() { webImage(true); }, recevoirCorps);
  serveur.on("/api/led/cmd", HTTP_GET, []() {
    autoriserCors(); String err; const bool etaitInfos = (mode == MO_INFOS) || retourInfos;
    if (serveur.hasArg("lum")) { activer(); fixerLum(serveur.arg("lum").toInt()); }
    if (serveur.hasArg("vitesse")) fixerVitesse(serveur.arg("vitesse").toInt());
    if (serveur.hasArg("qualite")) fixerQualite(serveur.arg("qualite").toInt());
    if (serveur.hasArg("texte")) {
      uint32_t c = couleurTexte; if (serveur.hasArg("couleur")) { String h = serveur.arg("couleur"); couleurHex(h.c_str(), c); }
      String t = serveur.arg("texte"); if (t.length()) fixerTexte(t.c_str(), c); else err = "texte vide";
    } else if (serveur.hasArg("couleur")) { uint32_t c; String h = serveur.arg("couleur"); if (couleurHex(h.c_str(), c)) couleurTexte = c; }
    if (serveur.hasArg("mode")) { int m = indexMode(serveur.arg("mode").c_str()); if (m < 0) err = "mode inconnu"; else { activer(); fixerMode(m); } }
    if (!err.length() && (serveur.hasArg("texte") || serveur.hasArg("mode")) && mode != MO_INFOS) appliPrend(etaitInfos);      // 3.1.76 : priorité à l'appli pendant 60 s
    if (serveur.hasArg("chercher") && serveur.arg("chercher") != "0") chercher();
    if (serveur.hasArg("reco") && serveur.arg("reco") != "0") reconnecter();
    if (err.length()) envoiJson(false, err.c_str()); else envoiJson(true, nullptr);
  });
  const char* chemins[] = {"/api/led/etat", "/api/led/png", "/api/led/rgb", "/api/led/cmd", "/api/led/autotest", "/api/led/scan", "/api/led/liberer", "/api/led/reprendre", "/api/led/essai"};
  for (const char* c : chemins) serveur.on(c, HTTP_OPTIONS, []() { autoriserCors(); serveur.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS"); serveur.sendHeader("Access-Control-Allow-Headers", "*"); serveur.sendHeader("Access-Control-Allow-Private-Network", "true"); serveur.send(204); });
}

// ---------------------------------------------------------------- démarrage
inline void init() {
  if (!prefs.getBool("led76", false)) { prefs.putBool("led76", true); prefs.putBool("ledon", true); }      // 3.1.76 : l'écran se relie tout seul (une seule fois : on remet le souhait à « connecté »)
  voulu = prefs.getBool("ledon", true);
  if (prefs.getBool("bleinit", false)) { prefs.putBool("bleinit", false); voulu = false; strcpy(erreurTxt, "Le Bluetooth a fait redémarrer le Core2 (mémoire) : essai suivant au prochain démarrage"); }      // 3.1.76 : pas d'essai pour ce démarrage-ci seulement (le souhait mémorisé reste « connecté »)
  mode = prefs.getUChar("ledmo", MO_INFOS); if (mode >= MO_NB || mode == MO_TELECO) mode = MO_INFOS;
  infosMasque = prefs.getUChar("ledim", 15); if (infosMasque > 15) infosMasque = 15; infosDuree = prefs.getUChar("ledid", 1); if (infosDuree > 3) infosDuree = 1;
  if (!prefs.getBool("led77", false)) { prefs.putBool("led77", true); prefs.putUChar("ledso", 0); }      // 3.1.77 : les commandes d'essai de la 3.1.76 (mode DIY gardé par l'écran) ne restent pas par défaut
  sortie = prefs.getUChar("ledso", 0); if (sortie > 15) sortie = 0;
  if (!prefs.getBool("led80", false)) { prefs.putBool("led80", true); prefs.putUChar("ledva", 11); }      // 3.1.80 : variante 11 (mode direct, confirmée sur l'écran) partout et par défaut
  if (!prefs.getBool("led79", false)) { prefs.putBool("led79", true); prefs.putUChar("ledlu", 60); }      // 3.1.79 : plus jamais d'effacement automatique ; variante 9 (image enregistrée, emplacement 1) et luminosité 60 % par défaut
  variante = prefs.getUChar("ledva", 11); if (variante > 12) variante = 11;
  deltaPix = prefs.getBool("ledde", false);
  lumVoulue = prefs.getUChar("ledlu", 60); if (lumVoulue > 100) lumVoulue = 100;
  methEnvoi = prefs.getUChar("ledme", 0); if (methEnvoi > 2) methEnvoi = 0;
  vitesse = prefs.getUChar("ledvi", 5); if (vitesse < 1 || vitesse > 10) vitesse = 5;
  stTexte = prefs.getUChar("ledst", 0); if (stTexte > 4) stTexte = 0;
  sensTexte = prefs.getUChar("ledse", 0); if (sensTexte > 4) sensTexte = 0;
  fondTexteN = prefs.getUChar("ledfo", 0); if (fondTexteN > 5) fondTexteN = 0;
  coulTexteN = prefs.getUChar("ledco", 0); if (coulTexteN >= COUL_N) coulTexteN = 0;
  couleurTexte = COUL_TEXTE[coulTexteN]; arcTexte = (coulTexteN == COUL_N - 1);
  clignTexte = prefs.getBool("ledcl", false);
  styleHor = prefs.getUChar("ledhs", 0); if (styleHor > 3) styleHor = 0;
  coulHor = prefs.getUChar("ledhc", 0); if (coulHor > 5) coulHor = 0;
  formePerso = prefs.getUChar("ledfp", 0); if (formePerso > (AVEC_CORBEAU ? 4 : 3)) formePerso = 0;
  qualite = prefs.getUChar("ledqu", 0); if (qualite > 3) qualite = 0; niveauEnvoi = qualite == 0 ? 0 : qualite - 1;
  String a = prefs.getString("ledad", ""), n = prefs.getString("ledno", "");
  strncpy(adrEcran, a.c_str(), sizeof(adrEcran) - 1); strncpy(nomEcran, n.c_str(), sizeof(nomEcran) - 1); typeAdr = prefs.getUChar("ledat", 0);
  Serial.end(); Serial.setRxBufferSize(8192); Serial.begin(115200);      // la liaison série reçoit jusqu'à 8 Ko par ligne : tampon agrandi
  { uint8_t b[512]; if (memLire("ledd0", b, 512) == 512) depaquer(b); }      // le dessin en cours (gardé tout seul)
  chargerRegles();
  initFait = true;
  if (voulu) demarrerTache();
}

// ---------------------------------------------------------------- page « Écran LED » (page 36) : dossiers, tuiles, vitesse toujours visible en bas
inline Vu vusUI[LED_NVUS]; inline int nbVusUI = 0, nbTotalUI = -1, selUI = -1;
inline uint8_t coulDessin = 1; inline bool gomme = false, remplir = false, garder = false;
inline const int NB_MSG = 18;
inline const char* const MESSAGES[NB_MSG] = {"BONJOUR", "SALUT !", "BIENVENUE", "MERCI", "BRAVO", "JE T'AIME", "BONNE NUIT", "À TABLE !", "OCCUPÉ",
                                             "SILENCE SVP", "NE PAS DÉRANGER", "EN LIGNE", "PAUSE CAFÉ", "JOYEUX ANNIVERSAIRE", "BONNE ANNÉE", "JOYEUX NOËL", "BONNE JOURNÉE", "À BIENTÔT"};
inline const char* const NOMS_COUL[COUL_N] = {"Vert", "Rouge", "Bleu", "Jaune", "Blanc", "Orange", "Rose", "Cyan", "Violet", "Arc-en-ciel"};

enum { S_ACCUEIL = 0, S_TEXTE, S_MESSAGES, S_COULEURS, S_ANIM, S_EFFETS, S_PERSOS, S_HORLOGE, S_REGLAGES, S_LIAISON, S_DESSIN, S_NOEL, S_RAPPORT, S_INFOS, S_PHOTOS, S_GIFS, S_FICHIER, S_COMPORT, S_NB };      // S_LIAISON = menu « Connexion » (3.1.73) ; S_RAPPORT = rapport de l'autotest
inline uint8_t ecr = 255; inline uint8_t pageListe = 0;      // ecr : écran affiché (255 = pas encore choisi) ; pageListe : page d'une longue liste
inline const uint8_t PARENT[S_NB] = {255, S_ACCUEIL, S_TEXTE, S_TEXTE, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_LIAISON, S_ACCUEIL, S_ACCUEIL, S_ACCUEIL, S_PHOTOS, S_ACCUEIL};
inline const char* const TITRES[S_NB] = {"Écran LED", "Écran LED > Texte", "Texte > Messages", "Texte > Couleur", "Animations", "Effets", "Personnages", "Horloge et météo", "Réglages", "Connexion", "Dessin", "Noël", "Test de connexion", "Infos Core2", "Photos", "GIF", "Fichier", "Comportement"};
enum { I_MODE = 0, I_SOUS, I_CYC, I_MSG, I_COUL, I_ACT };
enum { C_STYLE = 1, C_SENS, C_FOND, C_CLIGN, C_COULH, C_QUAL, C_METH, C_ROT, C_PJ, C_PH, C_PM, C_PS, C_SORTIE, C_DEF, C_RPAS, C_RJEU, C_RCOL, C_RBRA, C_RMSG, C_NUITF, C_LUMN, C_NUITH, C_NUITE, C_PRIO };
enum { A_DATE = 1, A_H0 = 10, A_H1, A_H2, A_H3, A_LUMM = 20, A_LUMP, A_VIT5, A_RECO, A_BASC = 30, A_MAFF = 40, A_MSUP, A_MDIA, A_TELE, A_PERSO = 100 };
struct Item { const char* lib; uint8_t t; int16_t v; };
inline const Item IT_ACCUEIL[] = {{"Écran LED", I_ACT, A_BASC}, {"Infos Core2", I_SOUS, S_INFOS}, {"Texte", I_SOUS, S_TEXTE}, {"Animations", I_SOUS, S_ANIM}, {"Effets", I_SOUS, S_EFFETS}, {"Personnages", I_SOUS, S_PERSOS},
                                  {"Horloge, météo", I_SOUS, S_HORLOGE}, {"Noël", I_SOUS, S_NOEL}, {"Diaporama", I_MODE, MO_DIAPO}, {"Dessin", I_SOUS, S_DESSIN}, {"Réglages", I_SOUS, S_REGLAGES},
                                  {"Photos", I_SOUS, S_PHOTOS}, {"GIF", I_SOUS, S_GIFS}, {"Comportement", I_SOUS, S_COMPORT}, {"Télécommande", I_ACT, A_TELE}};
inline const Item IT_FICHIER[] = {{"Afficher", I_ACT, A_MAFF}, {"Supprimer", I_ACT, A_MSUP}, {"Diaporama", I_ACT, A_MDIA}};
inline const Item IT_COMPORT[] = {{"Affichage par défaut", I_CYC, C_DEF}, {"Durée d'une page", I_CYC, C_ROT}, {"Réaction repas", I_CYC, C_RPAS}, {"Réaction jeu gagné", I_CYC, C_RJEU}, {"Réaction colère", I_CYC, C_RCOL},
                                  {"Réaction branché", I_CYC, C_RBRA}, {"Réaction message", I_CYC, C_RMSG}, {"Luminosité de nuit", I_CYC, C_NUITF}, {"Luminosité nuit %", I_CYC, C_LUMN}, {"Heures de nuit", I_CYC, C_NUITH},
                                  {"Éteindre la nuit", I_CYC, C_NUITE}, {"Priorité du téléphone", I_CYC, C_PRIO}};
inline const Item IT_INFOS[] = {{"Afficher les infos", I_MODE, MO_INFOS}, {"Durée d'une page", I_CYC, C_ROT}, {"Jauges", I_CYC, C_PJ}, {"Heure", I_CYC, C_PH}, {"Météo", I_CYC, C_PM}, {"Score du jeu", I_CYC, C_PS}};
inline const Item IT_NOEL[] = {{"Sapin animé", I_MODE, MO_N_SAPIN}, {"Neige", I_MODE, MO_N_NEIGE}, {"Père Noël", I_MODE, MO_N_PERE}, {"Flocons", I_MODE, MO_N_FLOCONS},
                               {"Joyeux Noël", I_MODE, MO_N_TEXTE}, {"Compte à rebours", I_MODE, MO_N_COMPTE}, {"Tout Noël", I_MODE, MO_N_TOUT}};
inline const Item IT_TEXTE[] = {{"Messages", I_SOUS, S_MESSAGES}, {"Couleur", I_SOUS, S_COULEURS}, {"Lettrage", I_CYC, C_STYLE}, {"Sens", I_CYC, C_SENS},
                                {"Fond", I_CYC, C_FOND}, {"Clignotant", I_CYC, C_CLIGN}, {"Date du jour", I_ACT, A_DATE}, {"Texte actuel", I_MODE, MO_TEXTE}};
inline const Item IT_ANIM[] = {{"Feu", I_MODE, MO_FEU}, {"Pluie", I_MODE, MO_PLUIE}, {"Étoiles", I_MODE, MO_ETOILES}, {"Vagues", I_MODE, MO_VAGUES}, {"Neige", I_MODE, MO_NEIGE},
                               {"Feux d'artifice", I_MODE, MO_ARTIFICE}, {"Lave", I_MODE, MO_LAVE}, {"Aurore", I_MODE, MO_AURORE}, {"Cœur", I_MODE, MO_COEUR}, {"Code", I_MODE, MO_CODE},
                               {"Son (micro)", I_MODE, MO_SON}, {"Bille (penche)", I_MODE, MO_BILLE}};
inline const Item IT_EFFETS[] = {{"Psyché", I_MODE, MO_PSYCHE}, {"Plasma", I_MODE, MO_PLASMA}, {"Couleurs", I_MODE, MO_COULEURS}, {"Spirale", I_MODE, MO_SPIRALE},
                                 {"Tunnel", I_MODE, MO_TUNNEL}, {"Kaléidoscope", I_MODE, MO_KALEIDO}, {"Pop art", I_MODE, MO_POPART}, {"Damier", I_MODE, MO_DAMIER}};
inline const Item IT_PERSOS[] = {{"Compagnon", I_MODE, MO_COMPAGNON},
#if AVEC_CORBEAU
                                 {"Corbeau", I_ACT, A_PERSO + 4},
#endif
                                 {"Bulle", I_ACT, A_PERSO}, {"Enclume", I_ACT, A_PERSO + 1},
                                 {"Savant fou", I_ACT, A_PERSO + 2}, {"Nano", I_ACT, A_PERSO + 3}, {"Image reçue", I_MODE, MO_IMAGE}};
inline const Item IT_HORLOGE[] = {{"Chiffres", I_ACT, A_H0}, {"Avec secondes", I_ACT, A_H1}, {"Aiguilles", I_ACT, A_H2}, {"Date", I_ACT, A_H3}, {"Météo", I_MODE, MO_METEO}, {"Couleur", I_CYC, C_COULH}};
inline const Item IT_REGLAGES[] = {{"Connexion", I_SOUS, S_LIAISON}, {"Luminosité -", I_ACT, A_LUMM}, {"Luminosité +", I_ACT, A_LUMP}, {"Qualité d'envoi", I_CYC, C_QUAL},
                                   {"Méthode d'envoi", I_CYC, C_METH}, {"Sortie écran", I_CYC, C_SORTIE}, {"Vitesse normale", I_ACT, A_VIT5}, {"Éteindre l'écran", I_MODE, MO_ETEINT}, {"Reconnecter", I_ACT, A_RECO}};
inline const Item* itemsDe(int e, int& n) {
  switch (e) {
    case S_ACCUEIL: n = 15; return IT_ACCUEIL;
    case S_PHOTOS: case S_GIFS: n = mediaN; return nullptr;
    case S_FICHIER: n = 3; return IT_FICHIER;
    case S_COMPORT: n = 12; return IT_COMPORT;
    case S_INFOS: n = 6; return IT_INFOS;
    case S_NOEL: n = 7; return IT_NOEL;
    case S_TEXTE: n = 8; return IT_TEXTE;
    case S_ANIM: n = 12; return IT_ANIM;
    case S_EFFETS: n = 8; return IT_EFFETS;
    case S_PERSOS: n = (int)(sizeof(IT_PERSOS) / sizeof(IT_PERSOS[0])); return IT_PERSOS;
    case S_HORLOGE: n = 6; return IT_HORLOGE;
    case S_REGLAGES: n = 9; return IT_REGLAGES;
    case S_MESSAGES: n = NB_MSG; return nullptr;
    case S_COULEURS: n = COUL_N; return nullptr;
    default: n = 0; return nullptr;
  }
}
inline const char* valeurCycle(int c, char* b, size_t nb) {
  static const char* const ST[5] = {"Grand", "Petit", "Gras", "Ombre", "Contour"};
  static const char* const SE[5] = {"Gauche", "Droite", "Montée", "Mot à mot", "Fixe"};
  static const char* const FO[6] = {"Noir", "Bleu nuit", "Rouge", "Vert", "Violet", "Dégradé"};
  static const char* const CH[6] = {"Cyan", "Vert", "Rose", "Blanc", "Rouge", "Arc-en-ciel"};
  static const char* const QU[4] = {"Auto", "Haute", "Moyenne", "Basse"};
  static const char* const ME[3] = {"Compressé", "Brut", "Compr. + sortie"};
  switch (c) {
    case C_STYLE: return ST[stTexte % 5];
    case C_SENS: return SE[sensTexte % 5];
    case C_FOND: return FO[fondTexteN % 6];
    case C_CLIGN: return clignTexte ? "Oui" : "Non";
    case C_COULH: return CH[coulHor % 6];
    case C_QUAL: if (qualite == 0) { snprintf(b, nb, "Auto (%s)", NOMS_NIVEAUX[niveauEnvoi & 3]); return b; } return QU[qualite % 4];
    case C_METH: return ME[methEnvoi % 3];
    case C_ROT: snprintf(b, nb, "%d s", (int)INFOS_SEC[infosDuree & 3]); return b;
    case C_PJ: return (infosMasque & 1) ? "Oui" : "Non";
    case C_PH: return (infosMasque & 2) ? "Oui" : "Non";
    case C_PM: return (infosMasque & 4) ? "Oui" : "Non";
    case C_PS: return (infosMasque & 8) ? "Oui" : "Non";
    case C_SORTIE: snprintf(b, nb, "Sortie %d", (int)sortie); return b;
    case C_DEF: return LIB_DEF[defautAff % 6];
    case C_RPAS: return (reactMasque & 1) ? "Oui" : "Non";
    case C_RJEU: return (reactMasque & 2) ? "Oui" : "Non";
    case C_RCOL: return (reactMasque & 4) ? "Oui" : "Non";
    case C_RBRA: return (reactMasque & 8) ? "Oui" : "Non";
    case C_RMSG: return (reactMasque & 16) ? "Oui" : "Non";
    case C_NUITF: return nuitFaible ? "Plus faible" : "Fixe";
    case C_LUMN: snprintf(b, nb, "%d %%", (int)lumNuit); return b;
    case C_NUITH: snprintf(b, nb, "%d h - %d h", (int)nuitDebut, (int)nuitFin); return b;
    case C_NUITE: return nuitEteint ? "Oui" : "Non";
    case C_PRIO: snprintf(b, nb, "%d s", (int)prioAppliS); return b;
  }
  return "";
}
inline const char* valeurItem(const Item& it, char* b, size_t nb) {
  if (it.t == I_CYC) return valeurCycle(it.v, b, nb);
  if (it.t == I_ACT && (it.v == A_LUMM || it.v == A_LUMP)) { snprintf(b, nb, "%d %%", (int)lumVoulue); return b; }
  if (it.t == I_ACT && it.v == A_VIT5) { snprintf(b, nb, "Actuelle : %d", (int)vitesse); return b; }
  return nullptr;
}
// ---- dessin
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
// grande tuile : libellé seul (16 ou 12 points, sur deux lignes si besoin) ou libellé + valeur
inline void tuile(int x, int y, int w, int h, const char* lib, const char* val, uint16_t fond, bool actif, uint16_t texte = 0xFFFF) {
  cv.fillRoundRect(x, y, w, h, 8, fond); if (actif) { cv.drawRoundRect(x, y, w, h, 8, C(255, 255, 255)); cv.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, C(255, 255, 255)); }
  cv.setTextDatum(middle_center); cv.setTextColor(texte);
  if (val) {
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(actif ? texte : C(200, 210, 240)); cv.drawString(lib, x + w / 2, y + 13);
    cv.setTextColor(texte);
    cv.setFont(&fonts::lgfxJapanGothic_16); if (cv.textWidth(val) > w - 8) cv.setFont(&fonts::lgfxJapanGothic_12);
    cv.drawString(val, x + w / 2, y + h - 18);
  } else {
    cv.setFont(&fonts::lgfxJapanGothic_16);
    if (cv.textWidth(lib) <= w - 8) cv.drawString(lib, x + w / 2, y + h / 2);
    else {
      cv.setFont(&fonts::lgfxJapanGothic_12);
      if (cv.textWidth(lib) <= w - 8) cv.drawString(lib, x + w / 2, y + h / 2);
      else {      // deux lignes : on coupe à l'espace le plus proche du milieu
        String s(lib); int best = -1, mid = s.length() / 2;
        for (int i = 1; i < (int)s.length() - 1; i++) if (s[i] == ' ' && (best < 0 || abs(i - mid) < abs(best - mid))) best = i;
        if (best < 0) best = mid;
        cv.drawString(s.substring(0, best), x + w / 2, y + h / 2 - 8); cv.drawString(s.substring(best + 1), x + w / 2, y + h / 2 + 8);
      }
    }
  }
  cv.setTextDatum(top_left);
}
inline int tuileX(int k) { return 4 + (k % 3) * 107; }
inline int tuileY(int k) { return 26 + (k / 3) * 54; }
inline bool modeActif(const Item& it) { return it.t == I_MODE && mode == it.v; }
inline bool itemActif(const Item& it) {
  if (it.t == I_MODE) return mode == it.v;
  if (it.t == I_ACT && it.v >= A_PERSO) return mode == MO_PERSO && formePerso == it.v - A_PERSO;
  if (it.t == I_ACT && it.v >= A_H0 && it.v <= A_H3) return mode == MO_HORLOGE && styleHor == it.v - A_H0;
  return false;
}
inline void pageTuiles() {
  int n; const Item* it = itemsDe(ecr, n);
  const int parPage = (n <= 8) ? 8 : 7, pages = (n + parPage - 1) / parPage;
  if (pageListe >= pages) pageListe = 0;
  char b[32];
  for (int k = 0; k < 9; k++) {
    const int x = tuileX(k), y = tuileY(k);
    if (k == 8) { tuile(x, y, 102, 50, ecr == S_ACCUEIL ? "Retour au menu" : "Retour", nullptr, C(110, 50, 60), false); continue; }
    if (k == 7 && n > 8) { snprintf(b, sizeof(b), "%d / %d", pageListe + 1, pages); tuile(x, y, 102, 50, "Suite >", b, C(60, 70, 120), false); continue; }
    if (k >= parPage) continue;
    const int i = pageListe * parPage + k; if (i >= n) continue;
    if (ecr == S_PHOTOS || ecr == S_GIFS) { tuile(x, y, 102, 50, mediaNom[i], nullptr, C(52, 56, 96), !strcmp(mediaNom[i], mediaType ? gifChoisi : phChoisie)); continue; }
    if (ecr == S_MESSAGES) { tuile(x, y, 102, 50, MESSAGES[i], nullptr, C(52, 56, 96), mode == MO_TEXTE && !strcmp(texteDefil, MESSAGES[i])); continue; }
    if (ecr == S_COULEURS) {
      const uint32_t c = COUL_TEXTE[i]; const bool arc = (i == COUL_N - 1);
      const uint16_t f = arc ? C(120, 60, 160) : cv.color565((c >> 16) & 255, (c >> 8) & 255, c & 255);
      const bool clair = !arc && (((c >> 16) & 255) + ((c >> 8) & 255) > 300);
      tuile(x, y, 102, 50, NOMS_COUL[i], nullptr, f, coulTexteN == i, clair ? C(0, 0, 0) : C(255, 255, 255));
      if (arc) for (int j = 0; j < 90; j++) { uint32_t cc = teinte(j / 90.0f, 1.0f, 1.0f); cv.drawFastVLine(x + 6 + j, y + 40, 6, cv.color565((cc >> 16) & 255, (cc >> 8) & 255, cc & 255)); }
      continue;
    }
    const Item& e = it[i];
    if (e.t == I_ACT && e.v == A_BASC) {      // 3.1.76 : le gros bouton Connecté / Déconnecté
      const bool co = etat == LE_CONNECTE; const char* v = co ? "Connecté" : (!voulu ? "Déconnecté" : "Recherche...");
      tuile(x, y, 102, 50, "Écran LED", v, co ? C(30, 140, 70) : (!voulu ? C(150, 45, 50) : C(190, 120, 30)), false); continue;
    }
    uint16_t f = C(52, 56, 96);
    if (e.t == I_SOUS) f = C(36, 78, 120); else if (e.t == I_CYC) f = C(60, 62, 110); else if (e.t == I_MODE && e.v >= MO_FEU && e.v != MO_ETEINT) f = C(70, 50, 100);
    const bool act = itemActif(e);
    if (act) f = C(40, 150, 90);
    const char* v = valeurItem(e, b, sizeof(b));
    tuile(x, y, 102, 50, e.lib, v, f, act);
    if (e.t == I_SOUS) cv.fillTriangle(x + 90, y + 6, x + 90, y + 16, x + 97, y + 11, C(255, 255, 255));
  }
}
inline void infoLigne() {      // une ligne sous les tuiles : liaison, mode, dernier envoi réussi
  if (mediaMsgFin && (int32_t)(millis() - mediaMsgFin) < 0) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.drawString(mediaMsg, 6, 188); return; }
  if (ecr == S_FICHIER) { char f[96]; snprintf(f, sizeof(f), "%s : %s", mediaType ? "GIF" : "Photo", mediaNom[mediaSel]); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(180, 220, 255)); cv.drawString(f, 6, 188); return; }
  if ((ecr == S_PHOTOS || ecr == S_GIFS) && mediaN == 0) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 190, 140)); cv.drawString("Aucun fichier : envoie-en avec l'appli (Wi-Fi)", 6, 188); return; }
  char b[96], q[24];
  if (niveauReussi >= 0) snprintf(q, sizeof(q), "%s", NOMS_NIVEAUX[niveauReussi & 3]); else snprintf(q, sizeof(q), "aucun");
  const char* ec = etat == LE_CONNECTE ? "Connecté" : (balayage || etat == LE_CHERCHE || etat == LE_CONNEXION ? "Recherche..." : "Pas connecté");
  snprintf(b, sizeof(b), "%s - %s - accusé de l'écran : %s", ec, LIB_MODES[mode < MO_NB ? mode : 0], q);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(etat == LE_CONNECTE ? C(120, 255, 150) : C(255, 170, 130)); cv.drawString(b, 6, 188);
}
inline void infoDiag() {      // 3.1.69 : diagnostic Bluetooth sous les tuiles des réglages : mémoire rapide libre, plus gros bloc, coût du Bluetooth, essais d'initialisation
  char b[96]; snprintf(b, sizeof(b), "Libre %u ko (bloc %u), BT %u ko, essais %u%s", (unsigned)(memInterne() / 1024), (unsigned)(blocInterne() / 1024), (unsigned)(memBt / 1024), (unsigned)essaisInit, ecranPris ? " - PRIS ?" : "");
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(etat == LE_CONNECTE ? C(120, 255, 150) : C(255, 190, 140)); cv.drawString(b, 6, 188);
}
inline uint32_t envoiDemande = 0, imagesAvant = 0;
inline void envoyerAffichage() {      // 3.1.76 : le gros bouton « Envoyer » : renvoie l'affichage choisi (se reconnecte d'abord si besoin)
  if (!voulu) voulerOui();
  demarrerTache(); if (etat != LE_CONNECTE) commande(C_AUTO);
  renvoyer = true; crcDepose = 0; rafraichir = true; cleInfos = 0xFFFFFFFFu; cleMinute = -1; cleMeteo = -1000;
  envoiDemande = millis() | 1; imagesAvant = nbImages;
}
inline void barreVitesse() {      // toujours visible : - / +, 10 barres (toucher une barre règle directement) et le gros bouton Envoyer
  cv.fillRect(0, 203, 320, 37, C(10, 12, 26)); cv.drawFastHLine(0, 203, 320, C(60, 70, 120));
  bouton(4, 206, 40, 30, "-", C(52, 56, 96), false, &fonts::lgfxJapanGothic_24); bouton(172, 206, 40, 30, "+", C(52, 56, 96), false, &fonts::lgfxJapanGothic_24);
  for (int i = 0; i < 10; i++) cv.fillRect(48 + i * 12, 208, 10, 14, i < vitesse ? C(0, 110 + i * 14, 255 - i * 16) : C(40, 44, 70));
  char b[32]; snprintf(b, sizeof(b), "Vitesse %d / 10", (int)vitesse);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(b, 108, 229); cv.setTextDatum(top_left);
  const bool recent = envoiDemande && millis() - envoiDemande < 4000;
  const char* lib = "Envoyer"; uint16_t f = (etat == LE_CONNECTE) ? C(30, 130, 80) : C(190, 120, 30);
  if (recent) { if (nbImages > imagesAvant) { lib = "Reçu"; f = C(30, 160, 90); } else { lib = "Envoi..."; f = C(190, 120, 30); } }
  bouton(218, 206, 98, 30, lib, f, recent, &fonts::lgfxJapanGothic_16);
}
inline uint8_t vueLiaison = 0, decalVus = 0, selRap = 255;      // vueLiaison : 0 état, 1 appareils vus ; decalVus : première ligne de la liste ; selRap : étape choisie dans le rapport (255 = automatique)
inline const char* texteEtatLive(char* b, size_t nb, uint16_t& ce) {      // l'état en direct, en une ligne
  ce = C(150, 160, 210);
  if (rap && rap->enCours) { ce = C(255, 210, 110); return "Autotest en cours..."; }
  if (etat == LE_CONNECTE) { snprintf(b, nb, "Connecté : %s", nomEcran); ce = C(120, 255, 150); return b; }
  if (balayage) { ce = C(255, 210, 110); return "Recherche en cours..."; }
  if (etat == LE_CONNEXION) {
    ce = C(255, 210, 110);
    if (phaseLive == PH_SERVICES) return "Découverte des services...";
    if (phaseLive == PH_ECRITURE) return "Écriture test...";
    return "Connexion en cours...";
  }
  if (etat == LE_CHERCHE) { ce = C(255, 210, 110); return "Recherche de l'écran..."; }
  if (etat == LE_INTROUVABLE) { ce = C(255, 130, 110); return "Échec"; }
  if (phaseLive == PH_TROUVE) { ce = C(140, 255, 170); return "Écran trouvé"; }
  return adrEcran[0] ? "Déconnecté" : "Aucun écran choisi";
}
inline void pageLiaison() {
  const uint16_t gris = C(150, 160, 210);
  if (mtx && xSemaphoreTake(mtx, 0) == pdTRUE) { memcpy(vusUI, vus, sizeof(vus)); nbVusUI = nbVus; nbTotalUI = nbTotal; xSemaphoreGive(mtx); }
  if (selUI >= nbVusUI) selUI = -1;
  if (decalVus >= nbVusUI) decalVus = 0;
  // gros boutons : deux rangées de trois
  tuile(4, 28, 102, 44, "Chercher", nullptr, C(36, 78, 120), balayage);
  tuile(107, 28, 102, 44, "Se connecter", nullptr, C(40, 140, 80), etat == LE_CONNEXION);
  tuile(210, 28, 102, 44, "Déconnecter", nullptr, C(90, 70, 50), false);
  tuile(4, 76, 102, 44, "Oublier", nullptr, C(100, 45, 55), false);
  tuile(107, 76, 102, 44, "Tester la connexion", nullptr, C(100, 60, 140), rap && rap->enCours);
  tuile(210, 76, 102, 44, "Rapport du test", nullptr, C(52, 56, 96), false);
  cv.drawFastHLine(4, 123, 312, C(60, 70, 120));
  bouton(258, 126, 58, 18, vueLiaison ? "État" : "Liste", C(52, 56, 96), false, &fonts::lgfxJapanGothic_12);
  cv.setFont(&fonts::lgfxJapanGothic_12);
  if (vueLiaison == 1) {
    char b[48]; if (nbTotalUI < 0) snprintf(b, sizeof(b), "Pas encore de recherche"); else snprintf(b, sizeof(b), "%d appareils vus", (int)nbTotalUI);
    cv.setTextColor(gris); cv.drawString(b, 6, 128);
    if (!nbVusUI) { cv.setTextColor(C(110, 115, 150)); cv.drawString(nbTotalUI < 0 ? "Touche Chercher : la liste apparaît ici" : "Rien de trouvé", 8, 156); }
    for (int r = 0; r < 3 && decalVus + r < nbVusUI; r++) {
      const int i = decalVus + r; const Vu& v = vusUI[i]; const int y = 147 + r * 18; const bool s = (i == selUI) || (selUI < 0 && v.led && i == 0);
      if (s) cv.fillRoundRect(4, y, 282, 17, 4, C(40, 110, 80));
      cv.setTextColor(v.led ? C(140, 255, 170) : C(220, 225, 240)); String n = v.nom; if (n.length() > 12) n = n.substring(0, 12); cv.drawString(n, 8, y + 3);
      cv.setTextColor(gris); cv.drawString(v.adr, 100, y + 3);
      snprintf(b, sizeof(b), "%d", (int)v.rssi); cv.setTextColor(C(120, 230, 255)); cv.drawString(b, 214, y + 3);
      const int barres = v.rssi > -60 ? 4 : (v.rssi > -70 ? 3 : (v.rssi > -80 ? 2 : 1));
      for (int k = 0; k < 4; k++) cv.fillRect(250 + k * 7, y + 14 - k * 3 - 3, 5, k * 3 + 3, k < barres ? C(120, 230, 255) : C(50, 55, 80));
    }
    if (nbVusUI > 3) { bouton(290, 147, 26, 25, "^", C(52, 56, 96), false, &fonts::lgfxJapanGothic_12); bouton(290, 175, 26, 25, "v", C(52, 56, 96), false, &fonts::lgfxJapanGothic_12); }
    return;
  }
  char b[80]; uint16_t ce; const char* e = texteEtatLive(b, sizeof(b), ce);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(ce); cv.drawString(e, 6, 126);
  cv.setFont(&fonts::lgfxJapanGothic_12);
  String msg;
  if (rap && rap->enCours) msg = detailPhase;
  else if (etat == LE_CONNECTE) msg = "C'est bon ! Retour, puis choisis ce qui s'affiche.";
  else if (etat == LE_INTROUVABLE && erreurDetail[0]) msg = erreurDetail;
  else if (balayage || etat == LE_CONNEXION || etat == LE_CHERCHE) msg = detailPhase[0] ? String(detailPhase) : String("Garde l'écran LED allumé, près du Core2.");
  else if (ecranPris) msg = "Écran pris par un autre appareil ? Ferme son appli sur le téléphone, ou éteins-le puis rallume-le.";
  else if (nbTotalUI == 0) msg = "Le Core2 ne voit aucun appareil Bluetooth. Redémarre-le, puis Chercher.";
  else if (nbTotalUI > 0 && (nbVusUI == 0 || !vusUI[0].led)) { snprintf(b, sizeof(b), "Je vois %d appareils, aucun écran LED.", (int)nbTotalUI); msg = String(b) + " Ferme les applis Écran LED du téléphone, puis Chercher."; }
  else if (nbVusUI > 0) msg = detailPhase[0] ? String(detailPhase) : String("Écran vu. Se connecter, ou Tester la connexion.");
  else msg = adrEcran[0] ? String("Écran gardé : ") + nomEcran + ". Se connecter pour le reprendre." : String("Touche Chercher : je liste tout ce que je vois.");
  cv.setTextColor(etat == LE_INTROUVABLE ? C(255, 170, 130) : gris); ecrireLignes(msg.c_str(), 6, 146, 308, 3);
  cv.setTextColor(gris); cv.drawString(String("Libre ") + String((unsigned)(memInterne() / 1024)) + " ko", 252, 190);
  if (rap && rap->fini && !rap->enCours) { cv.setTextColor(rap->ok ? C(120, 255, 150) : C(255, 150, 120)); cv.drawString(rap->ok ? "Dernier autotest : réussi" : "Dernier autotest : échec (voir le rapport)", 6, 190); }
}
inline void pageRapport() {
  const uint16_t gris = C(150, 160, 210);
  if (!rap || (rap->numero == 0 && !rap->enCours)) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(gris); ecrireLignes("Aucun test fait pour l'instant. Touche Relancer : je teste la mémoire, le Bluetooth, la recherche, la connexion, les services, l'envoi d'une image et la déconnexion.", 8, 40, 304, 6); return; }
  const Rapport& R = *rap; int sel = selRap;
  if (sel == 255) { sel = 254; for (int i = 0; i < T_NB; i++) if (R.e[i].st == TS_ECHEC) { sel = i; break; } if (R.enCours) for (int i = 0; i < T_NB; i++) if (R.e[i].st == TS_COURS) sel = i; }
  cv.setFont(&fonts::lgfxJapanGothic_12);
  for (int i = 0; i < T_NB; i++) {
    const int y = 28 + i * 15; const uint8_t st = R.e[i].st;
    const char* tag = st == TS_OK ? "OK" : (st == TS_ECHEC ? "ÉCHEC" : (st == TS_COURS ? "..." : (st == TS_SAUTE ? "-" : "")));
    const uint16_t col = st == TS_OK ? C(120, 255, 150) : (st == TS_ECHEC ? C(255, 130, 110) : (st == TS_COURS ? C(255, 210, 110) : C(120, 125, 160)));
    if (i == sel) cv.fillRoundRect(3, y - 1, 314, 15, 3, C(40, 44, 84));
    cv.setTextColor(col); cv.drawString(tag, 8, y); cv.setTextColor(st == TS_ATTENTE || st == TS_SAUTE ? C(120, 125, 160) : C(230, 235, 250)); cv.drawString(NOMS_ETAPES[i], 56, y);
    if (st == TS_OK || st == TS_ECHEC) { char b[16]; snprintf(b, sizeof(b), "%u ms", (unsigned)R.e[i].ms); cv.setTextColor(gris); cv.drawString(b, 262, y); }
  }
  cv.drawFastHLine(4, 134, 312, C(60, 70, 120));
  const char* txt = (sel >= 0 && sel < T_NB) ? R.e[sel].det : R.resume;
  cv.setTextColor(sel >= 0 && sel < T_NB ? (R.e[sel].st == TS_ECHEC ? C(255, 170, 130) : C(210, 215, 240)) : (R.ok ? C(120, 255, 150) : (R.enCours ? C(255, 210, 110) : C(255, 170, 130))));
  ecrireLignes(R.enCours && !(sel >= 0 && sel < T_NB) ? "Autotest en cours..." : txt, 6, 138, 308, 4);
}
inline void pageDessin() {
  for (int i = 0; i < 1024; i++) { uint32_t c = PAL16[dessin[i] & 15]; cv.fillRect(4 + (i % 32) * 5, 28 + (i / 32) * 5, 5, 5, cv.color565((c >> 16) & 255, (c >> 8) & 255, c & 255)); }
  cv.drawRect(3, 27, 162, 162, C(0, 230, 255));
  for (int k = 0; k < 16; k++) {
    const int x = 170 + (k % 4) * 37, y = 28 + (k / 4) * 22; uint32_t c = PAL16[k];
    cv.fillRoundRect(x, y, 34, 20, 4, cv.color565((c >> 16) & 255, (c >> 8) & 255, c & 255));
    if (k == coulDessin && !gomme) { cv.drawRoundRect(x - 1, y - 1, 36, 22, 4, C(255, 255, 255)); cv.drawRoundRect(x, y, 34, 20, 4, C(0, 0, 0)); }
  }
  bouton(170, 120, 70, 26, "Gomme", gomme ? C(40, 150, 90) : C(52, 56, 96), gomme, &fonts::lgfxJapanGothic_12);
  bouton(244, 120, 70, 26, "Effacer", C(100, 45, 55), false, &fonts::lgfxJapanGothic_12);
  bouton(170, 148, 70, 26, "Remplir", remplir ? C(40, 150, 90) : C(52, 56, 96), remplir, &fonts::lgfxJapanGothic_12);
  bouton(244, 148, 70, 26, "Garder", garder ? C(200, 140, 40) : C(52, 56, 96), garder, &fonts::lgfxJapanGothic_12);
  for (int s = 1; s <= 4; s++) { char b[4]; snprintf(b, sizeof(b), "%d", s); bouton(170 + (s - 1) * 37, 176, 34, 24, b, dessinGarde(s) ? C(40, 110, 140) : C(36, 38, 60), false, &fonts::lgfxJapanGothic_16); }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); cv.drawString(garder ? "Touche 1 à 4 : garder" : "1 à 4 : ouvrir", 6, 190);
}
inline void dessinerPage() {
  if (ecr == 255) ecr = S_ACCUEIL;
  cadrePage(TITRES[ecr < S_NB ? ecr : 0]);
  if (ecr == S_LIAISON) pageLiaison(); else if (ecr == S_RAPPORT) pageRapport(); else if (ecr == S_DESSIN) pageDessin(); else { pageTuiles(); if (ecr == S_REGLAGES) infoDiag(); else infoLigne(); }
  if (ecr == S_LIAISON || ecr == S_DESSIN || ecr == S_RAPPORT) bouton(198, 2, 62, 19, "Retour", C(110, 50, 60), false, &fonts::lgfxJapanGothic_12);      // 3.1.76 : le bouton Menu occupe le coin en haut à droite
  if (ecr == S_RAPPORT) bouton(136, 2, 58, 19, "Relancer", C(100, 60, 140), false, &fonts::lgfxJapanGothic_12);
  barreVitesse();
  pousser();
}
inline void ouvrirNoel() { ecr = S_NOEL; pageListe = 0; page = 36; }      // appelé depuis la page Noël du Core2
inline void retour() { if (ecr == S_ACCUEIL || ecr >= S_NB) { page = 6; return; } if (ecr == S_FICHIER) { ecr = mediaType ? S_GIFS : S_PHOTOS; pageListe = 0; return; } ecr = PARENT[ecr]; pageListe = 0; }
inline void toucherDessin(const m5::touch_detail_t& t) {
  const int x = t.x, y = t.y;
  if (x >= 4 && x < 164 && y >= 28 && y < 188 && (t.isPressed() || t.wasPressed())) {
    const int gx = (x - 4) / 5, gy = (y - 28) / 5; const uint8_t c = gomme ? 0 : coulDessin;
    if (remplir) { if (t.wasPressed()) remplirDessin(gx, gy, c); }
    else { dessin[gy * 32 + gx] = c; }
    dessinSale = true; if (mode != MO_DESSIN) fixerMode(MO_DESSIN); sauveLe = millis() + 3000; if (!sauveLe) sauveLe = 1;
    return;
  }
  if (!t.wasPressed()) return;
  if (x >= 170 && y >= 28 && y < 116) { int k = ((x - 170) / 37) + ((y - 28) / 22) * 4; if (k >= 0 && k < 16) { coulDessin = (uint8_t)k; gomme = false; bip(800, 20); } return; }
  if (y >= 120 && y < 146) { if (x >= 170 && x < 240) gomme = !gomme; else if (x >= 244) { memset(dessin, 0, sizeof(dessin)); dessinSale = true; } bip(700, 30); return; }
  if (y >= 148 && y < 174) { if (x >= 170 && x < 240) remplir = !remplir; else if (x >= 244) garder = !garder; bip(700, 30); return; }
  if (y >= 176 && y < 200 && x >= 170) {
    int s = (x - 170) / 37 + 1; if (s < 1 || s > 4) return;
    if (garder) { sauverDessin(s); rendreDessin(); sdGarderBmp(fb); garder = false; bip(1200, 60); }
    else if (chargerDessin(s)) { if (mode != MO_DESSIN) fixerMode(MO_DESSIN); bip(900, 40); } else bip(300, 60);
  }
}
inline void montrerTexte() { if (etat == LE_CONNECTE || adrEcran[0]) activer(); if (mode != MO_TEXTE) fixerMode(MO_TEXTE); else { rafraichir = true; decal = 0; } }
inline void actionItem(const Item& e) {
  switch (e.t) {
    case I_SOUS: ecr = (uint8_t)e.v; pageListe = 0; if (ecr == S_PHOTOS || ecr == S_GIFS) { mediaType = (uint8_t)(ecr == S_GIFS); mediaLister(mediaType); } break;
    case I_MODE: if (etat == LE_CONNECTE || adrEcran[0]) activer(); if (e.v == MO_DIAPO) { diapoT0 = 0; diapoIdx = 0; } fixerMode(e.v); break;
    case I_CYC:
      switch (e.v) {
        case C_STYLE: stTexte = (uint8_t)((stTexte + 1) % 5); planSauve(); montrerTexte(); break;
        case C_SENS: sensTexte = (uint8_t)((sensTexte + 1) % 5); planSauve(); montrerTexte(); break;
        case C_FOND: fondTexteN = (uint8_t)((fondTexteN + 1) % 6); planSauve(); montrerTexte(); break;
        case C_CLIGN: clignTexte = !clignTexte; planSauve(); montrerTexte(); break;
        case C_COULH: coulHor = (uint8_t)((coulHor + 1) % 6); planSauve(); if (etat == LE_CONNECTE || adrEcran[0]) activer(); if (mode != MO_HORLOGE) fixerMode(MO_HORLOGE); else rafraichir = true; break;
        case C_QUAL: fixerQualite(qualite + 1); break;
        case C_METH: fixerMethode(methEnvoi + 1); break;
        case C_ROT: infosDuree = (uint8_t)((infosDuree + 1) % 4); rafraichir = true; cleInfos = 0xFFFFFFFFu; planSauve(); break;
        case C_PJ: infosMasque ^= 1; rafraichir = true; planSauve(); break;
        case C_PH: infosMasque ^= 2; rafraichir = true; planSauve(); break;
        case C_PM: infosMasque ^= 4; rafraichir = true; planSauve(); break;
        case C_PS: infosMasque ^= 8; rafraichir = true; planSauve(); break;
        case C_DEF: defautAff = (uint8_t)((defautAff + 1) % 6); sauverRegles(); break;
        case C_RPAS: reactMasque ^= 1; sauverRegles(); break;
        case C_RJEU: reactMasque ^= 2; sauverRegles(); break;
        case C_RCOL: reactMasque ^= 4; sauverRegles(); break;
        case C_RBRA: reactMasque ^= 8; sauverRegles(); break;
        case C_RMSG: reactMasque ^= 16; sauverRegles(); break;
        case C_NUITF: nuitFaible = !nuitFaible; majNuit(); sauverRegles(); break;
        case C_LUMN: { static const uint8_t L[5] = {5, 10, 15, 25, 40}; int k = 0; for (int i = 0; i < 5; i++) if (L[i] == lumNuit) k = i; lumNuit = L[(k + 1) % 5]; majNuit(); sauverRegles(); break; }
        case C_NUITH: { static const uint8_t H[5][2] = {{21, 7}, {20, 7}, {22, 6}, {22, 8}, {19, 7}}; int k = 0; for (int i = 0; i < 5; i++) if (H[i][0] == nuitDebut && H[i][1] == nuitFin) k = i; k = (k + 1) % 5; nuitDebut = H[k][0]; nuitFin = H[k][1]; majNuit(); sauverRegles(); break; }
        case C_NUITE: nuitEteint = !nuitEteint; majNuit(); sauverRegles(); break;
        case C_PRIO: { static const uint16_t P[5] = {15, 30, 60, 120, 300}; int k = 2; for (int i = 0; i < 5; i++) if (P[i] == prioAppliS) k = i; prioAppliS = P[(k + 1) % 5]; sauverRegles(); break; }
        case C_SORTIE: sortie = (uint8_t)((sortie + 1) & 15); renvoyer = true; crcDepose = 0; reMain = true; planSauve(); break;      // 3.1.76 : essai à la main des 16 façons de faire afficher l'image
      }
      break;
    case I_ACT:
      if (e.v == A_DATE) {
        struct tm tm; char b[64];
        if (getLocalTime(&tm, 0)) {
          static const char* const J[7] = {"DIMANCHE", "LUNDI", "MARDI", "MERCREDI", "JEUDI", "VENDREDI", "SAMEDI"};
          static const char* const M[12] = {"JANVIER", "FÉVRIER", "MARS", "AVRIL", "MAI", "JUIN", "JUILLET", "AOÛT", "SEPTEMBRE", "OCTOBRE", "NOVEMBRE", "DÉCEMBRE"};
          snprintf(b, sizeof(b), "%s %d %s", J[tm.tm_wday % 7], tm.tm_mday, M[tm.tm_mon % 12]);
        } else snprintf(b, sizeof(b), "DATE INCONNUE");
        fixerTexte(b, couleurTexte, arcTexte);
      } else if (e.v >= A_H0 && e.v <= A_H3) { styleHor = (uint8_t)(e.v - A_H0); planSauve(); if (etat == LE_CONNECTE || adrEcran[0]) activer(); fixerMode(MO_HORLOGE); }
      else if (e.v == A_LUMM) fixerLum(lumVoulue - 10);
      else if (e.v == A_LUMP) fixerLum(lumVoulue + 10);
      else if (e.v == A_VIT5) fixerVitesse(5);
      else if (e.v == A_RECO) { reconnecter(); bip(900, 40); }
      else if (e.v == A_BASC) { basculer(); bip(voulu ? 880 : 440, 60); }
      else if (e.v == A_TELE) { telecoOuvrir(); }
      else if (e.v == A_MAFF) { const char* er = mediaAfficher(mediaType, mediaNom[mediaSel], true); snprintf(mediaMsg, sizeof(mediaMsg), "%s", er ? er : "Affiché sur l'écran LED"); mediaMsgFin = millis() + 4000; }
      else if (e.v == A_MSUP) { const bool ok = mediaSupprimer(mediaType, mediaNom[mediaSel]); mediaLister(mediaType); snprintf(mediaMsg, sizeof(mediaMsg), "%s", ok ? "Supprimé" : "Suppression impossible"); mediaMsgFin = millis() + 4000; ecr = mediaType ? S_GIFS : S_PHOTOS; pageListe = 0; }
      else if (e.v == A_MDIA) { mediaDiaporama(mediaType); snprintf(mediaMsg, sizeof(mediaMsg), "Diaporama lancé"); mediaMsgFin = millis() + 3000; }
      else if (e.v >= A_PERSO) { formePerso = (uint8_t)(e.v - A_PERSO); planSauve(); if (etat == LE_CONNECTE || adrEcran[0]) activer(); fixerMode(MO_PERSO); }
      break;
  }
}
inline void toucher(const m5::touch_detail_t& t) {
  if (ecr == 255) ecr = S_ACCUEIL;
  const int x = t.x, y = t.y;
  if (ecr == S_DESSIN && y >= 26 && y < 203) { toucherDessin(t); return; }
  if (!t.wasPressed()) return;
  if (y >= 203) {      // barre de vitesse
    if (x >= 216) { envoyerAffichage(); bip(1000, 40); return; }
    if (x < 46) fixerVitesse(vitesse - 1); else if (x >= 170) fixerVitesse(vitesse + 1); else fixerVitesse((x - 48) / 12 + 1);
    bip(500 + vitesse * 60, 30); return;
  }
  if (y < 26) {
    if ((ecr == S_LIAISON || ecr == S_DESSIN || ecr == S_RAPPORT) && x >= 196 && x < 262) { retour(); bip(700, 30); }
    else if (ecr == S_RAPPORT && x >= 132 && x < 196) { selRap = 255; lancerTest(); bip(900, 40); }
    return;
  }
  if (ecr == S_RAPPORT) {
    if (y >= 28 && y < 28 + T_NB * 15) { selRap = (uint8_t)((y - 28) / 15); bip(800, 20); }
    return;
  }
  if (ecr == S_LIAISON) {
    if (y >= 28 && y < 120) {      // deux rangées de trois gros boutons
      if (x < 4 || x >= 312 || (x - 4) % 103 >= 102) return;
      const int col = (x - 4) / 103, row = (y < 72) ? 0 : ((y >= 76) ? 1 : -1); if (row < 0) return;
      const int k = row * 3 + col;
      if (k == 0) { selUI = -1; decalVus = 0; vueLiaison = 1; chercherListe(); }
      else if (k == 1) { int s = selUI; if (s < 0 && nbVusUI > 0 && vusUI[0].led) s = 0; vueLiaison = 0; connecter(s); }
      else if (k == 2) { vueLiaison = 0; deconnecter(); }
      else if (k == 3) { oublier(); selUI = -1; vueLiaison = 0; }
      else if (k == 4) { selRap = 255; lancerTest(); ecr = S_RAPPORT; }
      else if (k == 5) { selRap = 255; ecr = S_RAPPORT; }
      bip(700, 40); return;
    }
    if (y >= 124 && y < 146 && x >= 254) { vueLiaison = vueLiaison ? 0 : 1; bip(700, 30); return; }
    if (vueLiaison == 1 && y >= 147 && y < 201) {
      if (x >= 288) { if (y < 173) { if (decalVus > 0) decalVus--; } else if (decalVus + 3 < nbVusUI) decalVus++; bip(700, 20); return; }
      const int i = decalVus + (y - 147) / 18; if (i < nbVusUI) { selUI = i; bip(800, 20); }
    }
    return;
  }
  if (ecr == S_DESSIN) return;
  if (x < 4 || y < 26 || (x - 4) % 107 >= 102 || (y - 26) % 54 >= 50) return;
  const int col = (x - 4) / 107, row = (y - 26) / 54, k = row * 3 + col; if (k > 8) return;
  int n; const Item* it = itemsDe(ecr, n);
  const int parPage = (n <= 8) ? 8 : 7, pages = (n + parPage - 1) / parPage;
  if (k == 8) { retour(); bip(700, 30); return; }
  if (k == 7 && n > 8) { pageListe = (uint8_t)((pageListe + 1) % pages); bip(700, 30); return; }
  if (k >= parPage) return;
  const int i = pageListe * parPage + k; if (i >= n) return;
  if (ecr == S_PHOTOS || ecr == S_GIFS) { mediaSel = i; ecr = S_FICHIER; pageListe = 0; bip(800, 30); return; }
  if (ecr == S_MESSAGES) { msgChoisi = (uint8_t)i; fixerTexte(MESSAGES[i], couleurTexte, arcTexte); bip(800, 30); return; }
  if (ecr == S_COULEURS) { coulTexteN = (uint8_t)i; couleurTexte = COUL_TEXTE[i]; arcTexte = (i == COUL_N - 1); planSauve(); montrerTexte(); bip(800, 30); return; }
  actionItem(it[i]); bip(700, 40);
}

}  // namespace led
#endif  // LED_HOTE
