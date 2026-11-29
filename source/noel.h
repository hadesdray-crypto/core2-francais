#pragma once
// noel.h (3.1.69) : NOËL. Décor des pièces, de la cafétéria et des Fondateurs (sapin, guirlandes animées, neige, cadeaux), bonnet de Père Noël
// pour tous les personnages, réactions de Noël, traîneau du Père Noël qui livre des objets de Noël dans les sacs, petit jeu « Attraper les cadeaux »,
// compte à rebours jusqu'au 25, petites musiques en bips. Activation : Auto (du 1er au 31 décembre, par l'heure du réseau), Toujours, Jamais.
// Pages : 46 Noël (menu), 47 jeu, 48 sac de Noël. Tout est dessiné par le programme (aucune image en mémoire). Pas de lettre collée ni de tiret long (police).
#include <M5Unified.h>

// ---------------------------------------------------------------- réglage et date
static uint8_t noelReglage = 0;                 // 0 Auto, 1 Toujours, 2 Jamais (clé « noelr »)
static bool noelOn = false; static int noelJ = -1; static uint32_t noelT = 0;
static int noelRet = 6;                         // page où revenir : 0 la pièce, 6 le menu
static const char* const NL_REGL[3] = {"Auto", "Toujours", "Jamais"};

static bool noelDate(struct tm& t) { const time_t n = time(nullptr); if (n < 1700000000) return false; localtime_r(&n, &t); return true; }
int noelJoursAvant() {      // jours restants jusqu'au 25 décembre ; 0 le jour même ; -1 si l'heure n'est pas connue
  struct tm t; if (!noelDate(t)) return -1;
  struct tm j = t; j.tm_hour = 12; j.tm_min = 0; j.tm_sec = 0; j.tm_isdst = -1;
  struct tm c = {}; c.tm_year = t.tm_year; c.tm_mon = 11; c.tm_mday = 25; c.tm_hour = 12; c.tm_isdst = -1;
  const time_t a = mktime(&j); time_t b = mktime(&c);
  if (b < a - 43200) { c.tm_year = t.tm_year + 1; c.tm_isdst = -1; b = mktime(&c); }
  const long d = (long)((b - a + 43200) / 86400);
  return d < 0 ? 0 : (int)d;
}
bool noelActif() {
  const uint32_t m = millis();
  if (!noelT || m - noelT > 1000) {
    noelT = m ? m : 1;
    if (noelReglage == 1) noelOn = true; else if (noelReglage == 2) noelOn = false;
    else { struct tm t; noelOn = noelDate(t) && t.tm_mon == 11; }
    noelJ = noelJoursAvant();
  }
  return noelOn;
}

// ---------------------------------------------------------------- objets de Noël (un sac de Noël par personnage)
#define NL_N 8
struct NlObj { const char* nom; uint8_t type, rar; int8_t faim, joie, ener; };      // type : 0 à manger, 1 décor, 2 cadeau à ouvrir
static const NlObj NL_OBJ[NL_N] = {
  {"Biscuit de Noël", 0, 0, -25, 4, 0}, {"Chocolat chaud", 0, 1, -15, 6, 10}, {"Canne en sucre", 0, 0, -8, 5, 0}, {"Bûche glacée", 0, 2, -35, 9, 5},
  {"Boule du sapin", 1, 0, 0, 5, 0}, {"Étoile dorée", 1, 2, 0, 10, 0}, {"Chaussette de Noël", 1, 1, 0, 6, 0}, {"Cadeau surprise", 2, 1, 0, 8, 0}
};
struct NlSave { uint8_t ver; uint8_t q[NB_PERSOS][NL_N]; uint16_t meilleur; };
static NlSave nlS; static bool nlSale = false;
static char nlToast[60] = ""; static uint32_t nlToastFin = 0;
static char nlMsg[60] = ""; static uint32_t nlMsgFin = 0;
static uint16_t nlCoulRar(int r) { return r >= 2 ? C(255, 210, 80) : (r == 1 ? C(110, 170, 255) : C(205, 210, 225)); }
void noelCharger() {
  noelReglage = prefs.getUChar("noelr", 0); if (noelReglage > 2) noelReglage = 0;
  memset(&nlS, 0, sizeof(nlS)); nlS.ver = 1;
  if (prefs.getBytesLength("noels") == sizeof(nlS)) { NlSave t; prefs.getBytes("noels", &t, sizeof(t)); if (t.ver == 1) nlS = t; }
}
void noelSauver() { if (!nlSale) return; prefs.putBytes("noels", &nlS, sizeof(nlS)); nlSale = false; }
static int nlTotal(int p) { int s = 0; for (int i = 0; i < NL_N; i++) s += nlS.q[p][i]; return s; }
static bool nlAjouter(int p, int i, int n = 1) {
  if (p < 0 || p >= NB_PERSOS || i < 0 || i >= NL_N) return false;
  if (nlTotal(p) + n > 60 || nlS.q[p][i] + n > 30) return false;
  nlS.q[p][i] += n; nlSale = true; return true;
}
static int nlTirer() { static const uint8_t PO[3] = {60, 28, 10}; int tot = 0; for (int i = 0; i < NL_N; i++) tot += PO[NL_OBJ[i].rar]; int r = random(tot); for (int i = 0; i < NL_N; i++) { const int w = PO[NL_OBJ[i].rar]; if (r < w) return i; r -= w; } return 0; }
static void nlDireToast(const char* t) { strncpy(nlToast, t, sizeof(nlToast) - 1); nlToast[sizeof(nlToast) - 1] = 0; nlToastFin = millis() + 4200; }

// ---------------------------------------------------------------- phrases de Noël
static const char* const NL_PH[NB_PERSOS][4] = {
  {"Des guirlandes... Pff. C'est joli, quand même.", "Un bonnet. J'ai l'air d'un lutin. Pff.", "Le Père Noël passe au-dessus de mon Velux.", "Joyeux Noël... voilà, je l'ai dit."},
  {"Grr ! Un sapin dans ma forge ?!", "Hmpf. Mon bonnet est rouge comme moi. Normal.", "Les cadeaux ? Posez-les là. Doucement.", "Bon... joyeux Noël. Ne le répète pas !"},
  {"Fascinant ! Un conifère couvert de lumières !", "Eurêka : le bonnet augmente mon génie !", "Traîneau, neuf rennes : je note tout !", "Joyeux Noël ! Hypothèse : le Père Noël existe."},
  {"Ça brille ! Des flocons ! Je fais pareil !", "Un bonnet pour moi ? Plop !", "Le Père Noël ! Il passe ! Il passe !", "Joyeux Noël ! Glou !"}
};
static const char* const NL_PERE[NB_PERSOS] = {"Le traîneau ! Pff... il va trop vite.", "Grr ! Il survole ma forge !", "Le traîneau ! Je calcule sa vitesse !", "Il passe ! Plop plop !"};
static const char* const NL_MERCI[NB_PERSOS] = {"Pff... merci. C'est mignon.", "Hmpf. Pas mal, ce truc de Noël.", "Fascinant ! Je le note !", "Ça brille ! Merci !"};
static void noelParle(int p, bool tree) {
  p = constrain(p, 0, NB_PERSOS - 1);
  dire(NL_PH[p][random(4)], 4200); attitude(CONTENT, 2600);
  if (tree) vibrer(40);
}

// ---------------------------------------------------------------- petites musiques en bips (non bloquantes)
struct NlNote { int16_t f, d; };
#define N_D4 294
#define N_E4 330
#define N_FD4 370
#define N_G4 392
#define N_A4 440
#define N_B4 494
#define N_C5 523
#define N_D5 587
#define N_E5 659
#define N_F5 698
#define N_G5 784
static const NlNote NM_JB[] = {{N_E5, 200}, {N_E5, 200}, {N_E5, 400}, {N_E5, 200}, {N_E5, 200}, {N_E5, 400}, {N_E5, 200}, {N_G5, 200}, {N_C5, 300}, {N_D5, 100}, {N_E5, 600}, {0, 150},
  {N_F5, 200}, {N_F5, 200}, {N_F5, 300}, {N_F5, 100}, {N_F5, 200}, {N_E5, 200}, {N_E5, 200}, {N_E5, 100}, {N_E5, 100}, {N_E5, 200}, {N_D5, 200}, {N_D5, 200}, {N_E5, 200}, {N_D5, 400}, {N_G5, 400}};
static const NlNote NM_DN[] = {{N_G4, 330}, {N_A4, 110}, {N_G4, 220}, {N_E4, 660}, {N_G4, 330}, {N_A4, 110}, {N_G4, 220}, {N_E4, 660}, {N_D5, 440}, {N_D5, 220}, {N_B4, 660},
  {N_C5, 440}, {N_C5, 220}, {N_G4, 660}, {N_A4, 440}, {N_A4, 220}, {N_C5, 330}, {N_B4, 110}, {N_A4, 220}, {N_G4, 330}, {N_A4, 110}, {N_G4, 220}, {N_E4, 660}};
static const NlNote NM_SAPIN[] = {{N_D4, 200}, {N_G4, 300}, {N_G4, 150}, {N_G4, 400}, {N_A4, 300}, {N_B4, 150}, {N_B4, 400}, {N_B4, 200}, {N_B4, 300}, {N_A4, 150}, {N_B4, 300},
  {N_C5, 150}, {N_G4, 400}, {N_E5, 200}, {N_E5, 300}, {N_D5, 150}, {N_D5, 400}, {N_C5, 200}, {N_B4, 300}, {N_A4, 150}, {N_G4, 600}};
static const NlNote NM_FETES[] = {{N_D4, 200}, {N_G4, 200}, {N_G4, 100}, {N_A4, 100}, {N_G4, 100}, {N_FD4, 100}, {N_E4, 200}, {N_E4, 200}, {N_E4, 200}, {N_A4, 200}, {N_A4, 100}, {N_B4, 100},
  {N_A4, 100}, {N_G4, 100}, {N_FD4, 200}, {N_D4, 200}, {N_D4, 200}, {N_B4, 200}, {N_B4, 100}, {N_C5, 100}, {N_B4, 100}, {N_A4, 100}, {N_G4, 200}, {N_E4, 200}, {N_D4, 100}, {N_D4, 100},
  {N_E4, 200}, {N_A4, 200}, {N_FD4, 200}, {N_G4, 500}};
static const NlNote* const NM_TAB[4] = {NM_JB, NM_DN, NM_SAPIN, NM_FETES};
static const uint8_t NM_LEN[4] = {sizeof(NM_JB) / sizeof(NlNote), sizeof(NM_DN) / sizeof(NlNote), sizeof(NM_SAPIN) / sizeof(NlNote), sizeof(NM_FETES) / sizeof(NlNote)};
static const char* const NM_NOM[4] = {"Vive le vent", "Douce nuit", "Mon beau sapin", "Joyeuses fêtes"};
static struct { const NlNote* n; uint8_t len, i; uint32_t t; bool actif; } nlMus = {nullptr, 0, 0, 0, false};
static uint8_t nlMusSuiv = 0;
static void noelJouer(int k, int nbMax = 0) {      // lance la musique k (les nbMax premières notes si nbMax > 0)
  if (!R.actif[M_SON] || lectureEnCours || page == 32 || veille) return;
  k = constrain(k, 0, 3); nlMus.n = NM_TAB[k]; nlMus.len = (nbMax > 0 && nbMax < NM_LEN[k]) ? (uint8_t)nbMax : NM_LEN[k]; nlMus.i = 0; nlMus.t = millis(); nlMus.actif = true;
}
static void noelMusiqueTick() {
  if (!nlMus.actif) return;
  if (SQ.actif || page == 32 || lectureEnCours) { nlMus.actif = false; return; }
  const uint32_t m = millis(); if ((int32_t)(m - nlMus.t) < 0) return;
  if (nlMus.i == 0) { M5.Mic.end(); M5.Speaker.begin(); M5.Speaker.setVolume(R.volume); }
  if (nlMus.i < nlMus.len) {
    const NlNote& nt = nlMus.n[nlMus.i++];
    if (nt.f > 0) M5.Speaker.tone(nt.f, nt.d > 30 ? nt.d - 20 : nt.d);
    nlMus.t = m + nt.d; return;
  }
  nlMus.actif = false;
  if (M5.Speaker.isPlaying()) return;
  M5.Speaker.end(); if (!(veille && !brancheUsb)) M5.Mic.begin();
}

// ---------------------------------------------------------------- dessins
static uint16_t nlLum(int k) { static const uint8_t T[4][3] = {{255, 60, 60}, {255, 225, 70}, {90, 255, 130}, {100, 160, 255}}; return C(T[k & 3][0], T[k & 3][1], T[k & 3][2]); }
static uint32_t nlFete = 0;      // le sapin touché clignote plus vite jusqu'à cet instant
static void noelEtoile(int x, int y, int r, uint16_t c) { cv.fillTriangle(x, y - r, x - r, y + r / 2, x + r, y + r / 2, c); cv.fillTriangle(x, y + r, x - r, y - r / 2, x + r, y - r / 2, c); }
static void noelPaquet(int x, int y, int w, int h, uint16_t a, uint16_t b) {      // un cadeau : boîte, ruban en croix, noeud
  cv.fillRect(x, y, w, h, a); cv.drawRect(x, y, w, h, C(40, 20, 20));
  cv.fillRect(x + w / 2 - 1, y, 3, h, b); cv.fillRect(x, y + h / 2 - 1, w, 3, b);
  cv.fillCircle(x + w / 2 - 3, y - 2, 3, b); cv.fillCircle(x + w / 2 + 3, y - 2, 3, b);
}
static void noelSapin(int cx, int base, int h, uint32_t m) {
  const int w = h * 3 / 5; const bool fete = m < nlFete; const uint32_t pas = fete ? 120 : 330;
  cv.fillRect(cx - h / 14 - 1, base - h / 8, h / 7 + 2, h / 8, C(110, 70, 35));
  static const uint8_t CV[3][3] = {{18, 100, 46}, {28, 132, 58}, {40, 160, 70}};
  const int hw[3] = {w * 28 / 100, w * 40 / 100, w * 50 / 100};
  for (int t = 0; t < 3; t++) {
    const int top = base - h * 92 / 100 + t * h * 27 / 100, bot = top + h * 40 / 100;
    cv.fillTriangle(cx, top, cx - hw[t], bot, cx + hw[t], bot, C(CV[t][0], CV[t][1], CV[t][2]));
    cv.drawLine(cx, top, cx - hw[t], bot, C(14, 80, 36)); cv.drawLine(cx, top, cx + hw[t], bot, C(14, 80, 36));
    for (int k = 0; k < 3; k++) {      // les lumières de chaque étage, en alternance
      const int lx = cx + (k - 1) * hw[t] * 60 / 100, ly = bot - 3 - ((k & 1) ? hw[t] / 5 : 0) - (k == 1 ? 3 : 0);
      const int idx = (int)(m / pas) + t * 2 + k; const bool allume = ((idx + k) % 3) != 0 || fete;
      cv.fillCircle(lx, ly, 2, allume ? nlLum(idx) : C(70, 70, 70));
    }
  }
  noelEtoile(cx, base - h * 92 / 100 - 2, max(3, h / 14), (m / 400) % 2 ? C(255, 230, 90) : C(255, 255, 200));
}
static void noelGuirlande(int y, int amp, uint32_t m, int pas) {      // une guirlande lumineuse en festons, d'un bord à l'autre
  int xo = 0, yo = y;
  for (int x = 0; x <= 320; x += 8) {
    const int yy = y + (int)(amp * fabsf(sinf(x * 3.14159f / pas)));
    if (x > 0) { cv.drawLine(xo, yo, x, yy, C(20, 110, 50)); cv.drawLine(xo, yo + 1, x, yy + 1, C(20, 110, 50)); }
    xo = x; yo = yy;
  }
  const bool fete = m < nlFete; const uint32_t cad = fete ? 130 : 380;
  for (int k = 0, x = 6; x < 320; x += 14, k++) {
    const int yy = y + (int)(amp * fabsf(sinf(x * 3.14159f / pas))) + 3; const int idx = (int)(m / cad) + k;
    const bool allume = (idx % 4) != 0 || fete;
    cv.fillCircle(x, yy + 1, 2, allume ? nlLum(idx) : C(60, 60, 60));
    if (allume && (idx & 1)) cv.drawPixel(x, yy - 1, C(255, 255, 255));
  }
}
static void noelNeige(int y0, int y1, uint32_t m, int n) {      // des flocons qui tombent (calculés d'après l'heure : aucun état à garder)
  const int h = y1 - y0; if (h < 8) return;
  for (int i = 0; i < n; i++) {
    const uint32_t v = 14 + (uint32_t)((i * 7) % 19);
    const int x = (i * 53 + 17) % 320 + (int)(6 * sinf(m / 900.0f + i));
    const int y = y0 + (int)((((uint64_t)m * v) / 1000 + (uint32_t)(i * 37)) % (uint32_t)h);
    if (i % 6 == 0) { cv.drawFastHLine(x - 2, y, 5, C(245, 250, 255)); cv.drawFastVLine(x, y - 2, 5, C(245, 250, 255)); }
    else cv.fillRect(x, y, (i % 3 == 0) ? 2 : 1, (i % 3 == 0) ? 2 : 1, C(240, 246, 255));
  }
}
static void noelTraineau(int x, int y, uint32_t m) {      // le Père Noël, son traîneau et deux rennes, qui vont vers la droite
  const uint16_t brun = C(120, 76, 40), rouge = C(215, 30, 40);
  const int tr = (int)((m / 140) % 2);
  for (int r = 0; r < 2; r++) {      // les rennes devant
    const int rx = x + 52 + r * 26, ry = y + 8 + (r ? tr : 1 - tr);
    cv.fillEllipse(rx, ry, 9, 5, brun); cv.fillCircle(rx + 9, ry - 4, 4, brun);
    cv.drawLine(rx + 8, ry - 8, rx + 6, ry - 12, C(200, 170, 110)); cv.drawLine(rx + 10, ry - 8, rx + 12, ry - 12, C(200, 170, 110));
    cv.drawLine(rx - 5, ry + 4, rx - 7 + 3 * tr, ry + 10, brun); cv.drawLine(rx + 4, ry + 4, rx + 6 - 3 * tr, ry + 10, brun);
    if (r == 1) cv.fillCircle(rx + 13, ry - 3, 2, (m / 200) % 2 ? C(255, 40, 40) : C(255, 140, 140));
    if (r == 0) cv.drawLine(x + 36, y + 9, rx - 8, ry, C(210, 190, 90));
  }
  cv.drawLine(x + 38, y + 9, x + 26, y + 9, C(210, 190, 90));
  cv.fillRoundRect(x + 4, y + 6, 34, 11, 4, rouge); cv.drawFastHLine(x + 6, y + 10, 30, C(255, 215, 90));
  cv.drawLine(x + 2, y + 22, x + 40, y + 22, C(230, 200, 100)); cv.drawLine(x + 2, y + 22, x + 4, y + 16, C(230, 200, 100)); cv.drawLine(x + 40, y + 22, x + 42, y + 14, C(230, 200, 100));
  cv.drawLine(x + 10, y + 17, x + 10, y + 22, C(230, 200, 100)); cv.drawLine(x + 32, y + 17, x + 32, y + 22, C(230, 200, 100));
  cv.fillCircle(x + 22, y + 1, 5, C(250, 215, 190)); cv.fillRect(x + 16, y + 3, 12, 5, C(250, 250, 250));      // la tête et la barbe
  cv.fillTriangle(x + 17, y - 2, x + 27, y - 2, x + 21, y - 12, rouge); cv.fillCircle(x + 21, y - 12, 2, C(255, 255, 255));
  cv.fillCircle(x + 10, y + 3, 6, C(190, 130, 60)); cv.fillCircle(x + 7, y - 2, 2, C(255, 70, 80)); cv.fillCircle(x + 12, y - 3, 2, C(80, 220, 120));      // le sac plein de cadeaux
  for (int k = 0; k < 6; k++) { const int sx = x - 4 - k * 6, sy = y + 12 + (int)(3 * sinf(m / 120.0f + k)); cv.fillCircle(sx, sy, 1, (k & 1) ? C(255, 240, 160) : C(255, 255, 255)); }
}
static int nlSleighX(uint32_t m, int& y) {      // -1 : le traîneau ne passe pas ; sinon sa position (un passage de 9 s toutes les 90 s)
  const uint32_t ph = (m + 40000UL) % 90000UL; if (ph >= 9000UL) return -9999;
  y = 30 + (int)(8 * sinf(ph / 600.0f)); return -100 + (int)((ph * 460UL) / 9000UL);
}
static void noelPetitBonnet(int px, int yTop, int w) {      // le bonnet de Père Noël d'un personnage
  const uint16_t rouge = C(215, 30, 40), blanc = C(250, 250, 250); const int hw = max(6, w * 2 / 3);
  cv.fillTriangle(px - hw, yTop + 1, px + hw, yTop + 1, px + hw / 2, yTop - w, rouge);
  cv.fillTriangle(px - hw, yTop + 1, px + hw / 2, yTop - w, px - hw / 4, yTop - w * 2 / 3, rouge);
  cv.fillRect(px - hw - 1, yTop - 2, hw * 2 + 2, 5, blanc);
  cv.fillCircle(px + hw / 2, yTop - w, max(3, w / 6), blanc);
}
void noelChapeau(int px, int yTop, int w) { noelPetitBonnet(px, yTop, w); }

// décor d'une pièce (fond) : guirlandes, sapin, cadeaux. dessus : vue de dessus (rien au sol)
void noelDecorPiece(bool dessus) {
  const uint32_t m = millis();
  noelGuirlande(5, 7, m, 80);
  if (dessus) return;
  noelSapin(274, 158, 54, m);
  noelPaquet(246, 148, 14, 10, C(220, 50, 60), C(255, 220, 90)); noelPaquet(292, 150, 12, 8, C(60, 120, 220), C(240, 240, 250)); noelPaquet(254, 153, 10, 7, C(50, 170, 90), C(255, 120, 150));
}
void noelDecorCafe() {
  const uint32_t m = millis();
  noelGuirlande(2, 8, m, 64);
  noelSapin(26, 170, 50, m);
  noelPaquet(40, 162, 13, 9, C(220, 50, 60), C(255, 220, 90)); noelPaquet(8, 164, 11, 8, C(60, 120, 220), C(240, 240, 250));
  for (int k = 0; k < 3; k++) { const int lx = 130 + k * 22; cv.fillCircle(lx, 30, 3, nlLum((int)(m / 350) + k)); }
}
void noelAvant() {      // par-dessus tout : le traîneau, la neige, les messages
  const uint32_t m = millis();
  int sy = 0; const int sx = nlSleighX(m, sy); if (sx > -100) noelTraineau(sx, sy, m);
  noelNeige(22, 196, m, 26);
  if (nlToast[0] && m < nlToastFin) {
    cv.setFont(&fonts::lgfxJapanGothic_12); const int w = cv.textWidth(nlToast) + 16;
    cv.fillRoundRect(160 - w / 2, 36, w, 20, 8, C(150, 20, 30)); cv.drawRoundRect(160 - w / 2, 36, w, 20, 8, C(255, 230, 120));
    cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(nlToast, 160, 46); cv.setTextDatum(top_left);
  }
}
void noelBoutonPiece() {
  cv.fillRoundRect(6, 66, 54, 22, 8, C(150, 25, 35)); cv.drawRoundRect(6, 66, 54, 22, 8, C(255, 230, 120));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Noël", 33, 77); cv.setTextDatum(top_left);
}
void noelOuvrir() { page = 46; bip(800, 40); }
bool noelToucherPiece(int x, int y) {      // toucher le sapin : il clignote vite, une musique, une réaction
  if (!noelActif() || x < 244 || x > 306 || y < 100 || y > 162) return false;
  nlFete = millis() + 3500; noelJouer(nlMusSuiv, 14); nlMusSuiv = (uint8_t)((nlMusSuiv + 1) % 4); noelParle(R.perso, true); return true;
}
// Fondateurs : le sapin du village au centre, des lumières sur les maisons, la neige
void noelLumieresToit(int sx, int sy, int z, uint32_t m, int i) { for (int k = 0; k < 3; k++) cv.fillRect(sx + 2 + k * (z / 2), sy - 1, 2, 2, nlLum((int)(m / 400) + i + k)); }
void noelFondateursDessiner(int z, int camX, int camY, uint32_t m) {
  if (z >= 3) { const int sx = 56 * z - camX + z / 2, sy = 22 + 36 * z - camY + z; noelSapin(sx, sy, max(14, z * 7), m); }
  int sy2 = 0; const int tx = nlSleighX(m, sy2); if (tx > -100) noelTraineau(tx, sy2 + 24, m);
  noelNeige(22, 196, m, 30);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(bottom_left); cv.setTextColor(C(255, 90, 90)); cv.drawString("Joyeux Noël au village !", 164, 196); cv.setTextDatum(top_left);
}

// ---------------------------------------------------------------- livraison des cadeaux par le traîneau, et vie de Noël
void noelLivrer() {      // chaque personnage reçoit un ou deux objets de Noël dans son sac
  char b[60]; b[0] = 0;
  for (int p = 0; p < NB_PERSOS; p++) {
    if (!arrive(p)) continue;
    const int n = 1 + (random(3) == 0 ? 1 : 0);
    for (int k = 0; k < n; k++) { const int i = nlTirer(); if (nlAjouter(p, i) && p == R.perso && !b[0]) snprintf(b, sizeof(b), "Le Père Noël a laissé : %s", NL_OBJ[i].nom); }
  }
  if (b[0] && page == 0 && !veille) nlDireToast(b);
  if (page == 0 && !veille && !cafe) { dire(NL_PERE[constrain(R.perso, 0, NB_PERSOS - 1)], 3500); attitude(SURPRIS, 1500); }
  noelSauver();
}
void noelTick() {      // à chaque tour de la boucle
  noelMusiqueTick();
  static int pp = -1; if (page != pp) { if (page == 46 && pp != 47 && pp != 48) noelRet = (pp == 0) ? 0 : 6; pp = page; }
  if (!noelActif()) return;
  const uint32_t m = millis();
  static uint32_t fenetre = 0xFFFFFFFFu, prochaineParole = 0, debutNoel = 0;
  if (!debutNoel) { debutNoel = m; prochaineParole = m + 45000UL; }
  const uint32_t ph = (m + 40000UL) % 90000UL, fen = (m + 40000UL) / 90000UL;
  if (fenetre == 0xFFFFFFFFu) fenetre = fen;      // pas de livraison au démarrage
  if (fen != fenetre && ph >= 4500UL && ph < 8500UL) { fenetre = fen; noelLivrer(); if (page == 0 && !veille) noelJouer(0, 12); }
  if (!veille && m > prochaineParole) {
    prochaineParole = m + 70000UL + (uint32_t)random(60000);
    if (page == 0 && !cafe && millis() >= finParole && pr::persoVisible()) noelParle(R.perso, false);
    else if (page == 0 && cafe && !fonde) { int c[NMAX_PERSOS], n = 0; for (int j = 0; j < NB_PERSOS; j++) if (CF[j].etat >= CF_ENTRE && CF[j].etat <= CF_PARLE) c[n++] = j; if (n) { const int j = c[random(n)]; cafeDit(j, String(NL_PH[j][random(4)]), false); } }
  }
}

// ---------------------------------------------------------------- page 46 : menu de Noël
static void nlBtn(int x, int y, int w, int h, const char* l, uint16_t f) {
  cv.fillRoundRect(x, y, w, h, 8, f); cv.drawRoundRect(x, y, w, h, 8, C(255, 230, 120));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  if (cv.textWidth(l) > w - 6) cv.setFont(&fonts::lgfxJapanGothic_12);
  cv.drawString(l, x + w / 2, y + h / 2); cv.setTextDatum(top_left);
}
void noelDessinerPage() {
  const uint32_t m = millis(); noelActif();
  cadrePage("Noël");
  noelGuirlande(24, 5, m, 80);
  noelSapin(46, 100, 64, m); noelPaquet(76, 90, 14, 10, C(220, 50, 60), C(255, 220, 90)); noelPaquet(16, 92, 12, 8, C(60, 120, 220), C(240, 240, 250));
  cv.setTextDatum(top_left);
  if (noelJ < 0) { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 210, 120)); cv.drawString("Heure inconnue", 110, 44); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(180, 190, 230)); cv.drawString("Connecte le Wi-Fi une fois.", 110, 66); }
  else if (noelJ == 0) { cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextColor(C(255, 90, 90)); cv.drawString("Joyeux Noël !", 110, 42); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 150)); cv.drawString("C'est aujourd'hui le 25.", 110, 74); }
  else {
    char b[40]; cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextColor(C(255, 230, 90)); snprintf(b, sizeof(b), "%d", noelJ); cv.drawString(b, 110, 36);
    const int w = cv.textWidth(b); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255)); cv.drawString(noelJ == 1 ? "jour" : "jours", 118 + w, 44);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 150, 150)); cv.drawString("avant le 25 décembre", 110, 70);
  }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(noelOn ? C(120, 255, 150) : C(180, 190, 230));
  cv.drawString(noelOn ? "Décor de Noël : actif" : "Décor de Noël : inactif (décembre)", 110, 88);
  char b[48]; snprintf(b, sizeof(b), "Noël : %s", NL_REGL[noelReglage % 3]);
  nlBtn(6, 112, 150, 40, b, C(110, 30, 40)); nlBtn(164, 112, 150, 40, "Attraper les cadeaux", C(30, 110, 60));
  nlBtn(6, 158, 100, 40, "Sac de Noël", C(40, 70, 130)); nlBtn(110, 158, 100, 40, NM_NOM[nlMusSuiv % 4], C(110, 70, 140)); nlBtn(214, 158, 100, 40, "Écran LED", C(20, 90, 110));
  boutonBas(4, 100, "Retour", C(52, 56, 96)); boutonBas(108, 100, "Père Noël", C(150, 25, 35));
  if (nlMsg[0] && m < nlMsgFin) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.setTextDatum(middle_left); cv.drawString(nlMsg, 214, 221); cv.setTextDatum(top_left); }
  noelNeige(23, 108, m, 12);
  { int sy = 0; const int sx = nlSleighX(m, sy); if (sx > -100) noelTraineau(sx, 30 + (sy - 22) / 2, m); }
  pousser();
}
namespace led { inline void ouvrirNoel(); }
void noelToucherMenu(int x, int y) {
  if (y >= 206) {
    if (x < 104) { page = noelRet; bip(700, 40); }
    else if (x >= 108 && x < 212) { nlFete = millis() + 4000; noelParle(R.perso, false); noelLivrer(); noelJouer(0, 12); }
    return;
  }
  if (y >= 112 && y < 152) {
    if (x < 160) { noelReglage = (uint8_t)((noelReglage + 1) % 3); prefs.putUChar("noelr", noelReglage); noelT = 0; noelActif(); bip(noelReglage == 2 ? 440 : 880, 60); }
    else { page = 47; bip(900, 40); }
  } else if (y >= 158 && y < 198) {
    if (x < 106) { page = 48; bip(900, 40); }
    else if (x < 212) { noelJouer(nlMusSuiv); strncpy(nlMsg, NM_NOM[nlMusSuiv % 4], sizeof(nlMsg) - 1); nlMsgFin = millis() + 3000; nlMusSuiv = (uint8_t)((nlMusSuiv + 1) % 4); }
    else { led::ouvrirNoel(); bip(900, 40); }
  }
}

// ---------------------------------------------------------------- page 47 : Attraper les cadeaux
struct NlChute { float x, y, v; uint8_t type; bool on; };      // type 0 cadeau, 1 cadeau doré (+3), 2 charbon (à éviter)
static NlChute nlCh[7]; static int nlScore = 0, nlVies = 3, nlEtat = 0; static uint32_t nlPrec = 0, nlProch = 0; static float nlX = 160; static bool nlNouv = false; static char nlFin[60] = "";
void gagner(int n);
static void nlDepart() { memset(nlCh, 0, sizeof(nlCh)); nlScore = 0; nlVies = 3; nlEtat = 1; nlX = 160; nlPrec = millis(); nlProch = millis() + 600; nlFin[0] = 0; nlNouv = false; }
static void nlFinJeu() {
  nlEtat = 2; gagner(nlScore); snprintf(nlFin, sizeof(nlFin), "Fini ! +%d points", nlScore);
  if (nlScore > (int)nlS.meilleur) { nlS.meilleur = (uint16_t)nlScore; nlSale = true; nlNouv = true; }
  if (nlScore >= 6 && nlAjouter(R.perso, (nlScore >= 15) ? 7 : nlTirer())) { strncat(nlFin, "  + un cadeau dans le sac", sizeof(nlFin) - strlen(nlFin) - 1); }
  noelSauver(); jouer(S_PILE); noelJouer(3, 10); attitude(CONTENT, 2500);
}
void noelDessinerJeu() {
  const uint32_t m = millis(); float dt = constrain((m - nlPrec) / 1000.0f, 0.0f, 0.05f); nlPrec = m;
  cadrePage("Attraper les cadeaux");
  for (int i = 0; i < 18; i++) cv.fillRect((i * 61 + 13) % 320, 30 + (i * 47) % 110, 2, 2, C(230, 235, 255));      // ciel étoilé
  cv.fillRect(0, 186, 320, 14, C(235, 240, 250));      // la neige au sol
  if (nlEtat == 1) {
    auto t = M5.Touch.getDetail();
    if (t.isPressed() && t.y < 200) nlX += (t.x - nlX) * 0.35f; else nlX += (-gxL) * 180.0f * dt;
    nlX = constrain(nlX, 28.0f, 292.0f);
    if (m > nlProch) {
      for (int i = 0; i < 7; i++) if (!nlCh[i].on) {
        nlCh[i].x = (float)random(22, 298); nlCh[i].y = 30; nlCh[i].v = 60.0f + nlScore * 3 + random(40);
        const int r = random(100); nlCh[i].type = r < 22 ? 2 : (r < 34 ? 1 : 0); nlCh[i].on = true; break;
      }
      nlProch = m + (uint32_t)max(330, 880 - nlScore * 14);
    }
    for (int i = 0; i < 7; i++) if (nlCh[i].on) {
      NlChute& c = nlCh[i]; c.y += c.v * dt;
      if (c.y > 150 && c.y < 190 && fabsf(c.x - nlX) < 30) {
        if (c.type == 2) { nlVies--; attitude(ETOURDI, 700); jouer(S_CHOC); vibrer(80); }
        else { nlScore += (c.type == 1) ? 3 : 1; attitude(CONTENT, 600); bip(c.type == 1 ? 1320 : 990, 40); }
        c.on = false;
      } else if (c.y > 196) { if (c.type != 2) nlVies--; c.on = false; }
    }
    if (nlVies <= 0) nlFinJeu();
  }
  for (int i = 0; i < 7; i++) if (nlCh[i].on) {
    const NlChute& c = nlCh[i]; const int cx = (int)c.x, cy = (int)c.y;
    if (c.type == 2) { cv.fillCircle(cx, cy, 7, C(30, 30, 34)); cv.fillCircle(cx - 2, cy - 2, 2, C(90, 90, 100)); }
    else if (c.type == 1) noelPaquet(cx - 7, cy - 6, 14, 12, C(255, 200, 40), C(220, 40, 50));
    else noelPaquet(cx - 6, cy - 5, 12, 10, ((int)(c.x) % 2) ? C(220, 50, 60) : C(50, 150, 220), C(250, 250, 250));
  }
  modeApercu = true; dessinerPersonnage((int)nlX, 164, 0.5f); modeApercu = false;
  cv.fillRoundRect((int)nlX - 26, 178, 52, 14, 5, C(150, 25, 35)); cv.fillRect((int)nlX - 26, 178, 52, 4, C(250, 250, 250));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(top_right); cv.drawString("Score " + String(nlScore), 314, 28);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.drawString("Record " + String((int)nlS.meilleur), 314, 48); cv.setTextDatum(top_left);
  for (int i = 0; i < 3; i++) cv.fillRoundRect(8 + i * 18, 30, 14, 12, 3, i < nlVies ? C(255, 60, 120) : C(60, 40, 60));
  if (nlEtat != 1) {
    cv.fillRoundRect(30, 68, 260, 74, 10, C(24, 28, 70)); cv.drawRoundRect(30, 68, 260, 74, 10, C(255, 230, 120));
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
    if (nlEtat == 0) { cv.drawString("Attrape les cadeaux (dorés : 3 points).", 160, 86); cv.drawString("Évite le charbon noir !", 160, 104); }
    else { cv.drawString(nlFin, 160, 86); if (nlNouv) { cv.setTextColor(C(255, 230, 90)); cv.drawString("Nouveau record !", 160, 104); } }
    cv.setTextColor(C(255, 255, 255)); cv.drawString("Touche l'écran pour jouer", 160, 126); cv.setTextDatum(top_left);
  }
  noelNeige(23, 196, m, 14);
  boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void noelToucherJeu(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  if (t.y >= 206) { if (t.x < 104) { page = 46; nlEtat = 0; bip(700, 40); } return; }
  if (nlEtat != 1) { nlDepart(); bip(800, 40); }
}

// ---------------------------------------------------------------- page 48 : sac de Noël
static void nlUtiliser(int p, int i) {
  if (p < 0 || p >= NB_PERSOS || i < 0 || i >= NL_N) return;
  if (nlS.q[p][i] == 0) { strncpy(nlMsg, "Il n'y en a plus.", sizeof(nlMsg) - 1); nlMsgFin = millis() + 2500; bip(300, 60); return; }
  const NlObj& o = NL_OBJ[i]; char b[60];
  nlS.q[p][i]--; nlSale = true;
  P.faim = max(0.0f, min(100.0f, P.faim + o.faim)); P.joie = max(0.0f, min(100.0f, P.joie + o.joie)); P.energie = max(0.0f, min(100.0f, P.energie + o.ener));
  if (o.type == 2) {      // le cadeau surprise : des points, et parfois un autre objet
    const int pts = 4 + random(8); gagner(pts); const int k = nlTirer(); nlAjouter(p, k);
    snprintf(b, sizeof(b), "Cadeau ouvert : +%d points, et %s !", pts, NL_OBJ[k].nom);
  } else snprintf(b, sizeof(b), o.type == 0 ? "Miam : %s" : "Joli : %s", o.nom);
  strncpy(nlMsg, b, sizeof(nlMsg) - 1); nlMsg[sizeof(nlMsg) - 1] = 0; nlMsgFin = millis() + 3500;
  attitude(CONTENT, 2500); dire(NL_MERCI[p], 3200); bip(1000 + o.rar * 200, 50);
  noelSauver();
}
void noelDessinerSac() {
  const int p = constrain(R.perso, 0, NB_PERSOS - 1); char b[70];
  snprintf(b, sizeof(b), "Sac de Noël de %s", FI[p].nom); cadrePage(b);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_right); cv.setTextColor(C(255, 230, 120)); snprintf(b, sizeof(b), "%d objets", nlTotal(p)); cv.drawString(b, 314, 11); cv.setTextDatum(top_left);
  for (int i = 0; i < NL_N; i++) {
    const int y = 26 + i * 22; const NlObj& o = NL_OBJ[i]; const bool a = nlS.q[p][i] > 0;
    cv.fillRoundRect(6, y, 308, 20, 6, a ? C(40, 30, 60) : C(24, 24, 40)); cv.drawRoundRect(6, y, 308, 20, 6, a ? nlCoulRar(o.rar) : C(50, 50, 80));
    if (o.type == 0) { cv.fillCircle(20, y + 10, 6, C(205, 150, 80)); cv.fillCircle(18, y + 8, 1, C(90, 50, 20)); cv.fillCircle(23, y + 12, 1, C(90, 50, 20)); }
    else if (o.type == 1) noelEtoile(20, y + 10, 6, C(255, 215, 80));
    else noelPaquet(14, y + 6, 12, 10, C(220, 50, 60), C(255, 220, 90));
    cv.setTextDatum(middle_left); cv.setTextColor(a ? nlCoulRar(o.rar) : C(110, 112, 140)); cv.drawString(o.nom, 36, y + 10);
    cv.setTextDatum(middle_right); cv.setTextColor(a ? C(255, 230, 120) : C(90, 90, 120)); snprintf(b, sizeof(b), "x%d", (int)nlS.q[p][i]); cv.drawString(b, 262, y + 10);
    cv.setTextColor(a ? C(120, 255, 160) : C(80, 80, 110)); cv.drawString(o.type == 0 ? "Manger" : (o.type == 1 ? "Admirer" : "Ouvrir"), 308, y + 10); cv.setTextDatum(top_left);
  }
  boutonBas(4, 100, "Retour", C(52, 56, 96));
  if (nlMsg[0] && millis() < nlMsgFin) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.setTextDatum(middle_left); cv.drawString(nlMsg, 112, 221); cv.setTextDatum(top_left); }
  pousser();
}
void noelToucherSac(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  if (t.y >= 206) { if (t.x < 104) { page = 46; bip(700, 40); } return; }
  const int i = (t.y - 26) / 22; if (i >= 0 && i < NL_N) nlUtiliser(constrain(R.perso, 0, NB_PERSOS - 1), i);
}
void noelToucherPage(const m5::touch_detail_t& t) {
  if (page == 46) { if (t.wasPressed()) noelToucherMenu(t.x, t.y); }
  else if (page == 47) noelToucherJeu(t);
  else if (page == 48) noelToucherSac(t);
}
void noelDessinerToutesPages() { if (page == 46) noelDessinerPage(); else if (page == 47) noelDessinerJeu(); else noelDessinerSac(); }
String noelApi() {
  noelActif(); String s = "{\"actif\":"; s += noelOn ? "true" : "false"; s += ",\"reglage\":\""; s += NL_REGL[noelReglage % 3]; s += "\",\"jours\":"; s += String(noelJ); s += ",\"sacs\":[";
  for (int p = 0; p < NB_PERSOS; p++) { if (p) s += ","; s += "["; for (int i = 0; i < NL_N; i++) { if (i) s += ","; s += String((int)nlS.q[p][i]); } s += "]"; }
  s += "],\"record\":"; s += String((int)nlS.meilleur); s += "}"; return s;
}
