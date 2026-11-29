#pragma once
// ======================= CORBEAUX DESACTIVES (AVEC_CORBEAU == 0) =======================
// Version minimale : seuls restent les petits outils de dessin et le stockage de l'oeil cree, utilises par le Dex des yeux (dex.h).
// Tout le mode Corbeaux (corbeau.h, monde.h, famille.h, nature.h, sons_corbeau*.h, oeil_pal.h) est exclu de la compilation :
// pour le remettre, passer AVEC_CORBEAU a 1 en haut de core2_francais.ino.
#include <stdint.h>
#include <math.h>
namespace cb {
static inline int ar(float v) { return (int)lroundf(v); }
static inline float mxf(float a, float b) { return a > b ? a : b; }
static inline float lim(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float pas(float x) { x = lim(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static inline uint16_t CF(float r, float g, float b) { return C((uint8_t)lim(r, 0, 255), (uint8_t)lim(g, 0, 255), (uint8_t)lim(b, 0, 255)); }
static inline bool coordOk(float a, float b) { return fabsf(a) < 6000.0f && fabsf(b) < 6000.0f; }
static inline void tri(M5Canvas& g, float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
  if (!coordOk(x0, y0) || !coordOk(x1, y1) || !coordOk(x2, y2)) return;
  g.fillTriangle(ar(x0), ar(y0), ar(x1), ar(y1), ar(x2), ar(y2), c);
}
static inline void disque(M5Canvas& g, float x, float y, float r, uint16_t c) {
  if (!coordOk(x, y) || !(r < 3000.0f)) return;
  g.fillCircle(ar(x), ar(y), ar(r) < 1 ? 1 : ar(r), c);
}
static inline void ligne(M5Canvas& g, float x0, float y0, float x1, float y1, uint16_t c) {
  if (!coordOk(x0, y0) || !coordOk(x1, y1)) return;
  g.drawLine(ar(x0), ar(y0), ar(x1), ar(y1), c);
}
struct OeilCu { uint8_t ok, teinte, marques, motif; };      // l'oeil que l'on cree soi-meme (Dex)
static OeilCu oCu = {0, 0, 3, 0};
static uint8_t oeilActif = 0;
static void teinteRVB(float h, float& r, float& g, float& b) {      // teinte 0..255 -> couleur vive
  float x = h * 6.0f / 256.0f; int i = (int)x; float f = x - i, q = 1.0f - f;
  switch (i % 6) { case 0: r = 1; g = f; b = 0; break; case 1: r = q; g = 1; b = 0; break; case 2: r = 0; g = 1; b = f; break; case 3: r = 0; g = q; b = 1; break; case 4: r = f; g = 0; b = 1; break; default: r = 1; g = 0; b = q; break; }
  r *= 255; g *= 255; b *= 255;
}
static inline void appliquerOeil() {}
static void chargerOeil() { if (prefs.getBytesLength("dexcr") == sizeof(OeilCu)) prefs.getBytes("dexcr", &oCu, sizeof(OeilCu)); }
static inline void choisirOeil(int) {}
static void sauverOeilCu() { prefs.putBytes("dexcr", &oCu, sizeof(OeilCu)); }
static void vitesseEcran(bool rapide) {      // vitesse d'ecriture du bus de l'ecran : 40 MHz (d'usine) ou 80 MHz
  auto* p = M5.Display.getPanel(); if (!p) return;
  auto* b = p->getBus(); if (!b) return;
  b->setClock(rapide ? 80000000u : 40000000u);
}
// valeurs lues par /api/etat et /api/test (toujours 0 sans corbeaux)
static bool cbAbsent = false; static int fpsMoy10 = 0; static uint32_t emaTot = 0, emaPush = 0, msMax = 0;
static inline uint32_t periodeMs() { return 33u; }
static inline int natEnvoyer(int) { return 3; }
}  // namespace cb
static inline void corbeauDessiner() {}
static inline void corbeauToucher(const m5::touch_detail_t&) {}
static inline bool corbeauChargement() { return false; }
static inline bool corbeauPret() { return true; }
static inline void corbeauQuitterDebut() {}
static inline bool corbeauQuitterEnCours() { return false; }
static inline void corbeauQuitterPas() {}
static inline void corbeauSurveillerCache(bool) {}
static inline bool corbeauOccupe() { return false; }
static inline void corbeauSonVolume() {}
