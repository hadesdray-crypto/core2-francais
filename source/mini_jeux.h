// mini_jeux.h (3.1.53) : un petit jeu par personnage + un jeu à la cafétéria. Inclus dans le programme principal après la cafétéria (utilise cafeDessinerQui, cafeNourr, REL, journal).
// Bulle : Attrape-étoiles (incliner) / Enclume : Forge express (taper en rythme, secouer) / Savant : Potion folle (mémoire) / Nano : Forme mystère / Cafétéria : Service
static const char* const JX_NOM[8] = {"Attrape-étoiles", "Forge express", "Potion folle", "Forme mystère", "Service à la cafétéria", "Attraper les étincelles", "Mémoire (la suite)", "Pierre, feuille, ciseaux"};
static const int JX_PERSO[8] = {0, 1, 2, 3, -1, -1, -1, -1};
static int jxId = 0, jxEt = 0, jxSc = 0, jxVies = 3, jxRetour = 39, jxNv = 0; static bool jxGagne = false; static uint32_t jxPrec = 0, jxProch = 0, jxT0 = 0, jxDern = 0;
static int jxTraceInit = -1; static int jxBest[8] = {0, 0, 0, 0, 0, 0, 0, 0}; static int jxMode = 0, jxMain = 0, jxOpp = 0, jxMyW = 0, jxOppW = 0, jxRes = 0, jxDernMoi = -1; static bool jxTrain = false, jxIndice = false; static uint32_t jxRevT = 0;
static int jxCmd = 0, jxDif = 1, jxCombo = 0, jxNiveau = 1; static bool jxPause = false; static uint32_t jxCompte = 0, jxMoodT = 0, jxMagnetFin = 0, jxPauseT0 = 0; static int jxMoodA = 0;      // commande (0 inclinaison, 1 barre, 2 flèches), niveau (0 facile, 1 normal, 2 difficile)
static const float JX_VIT[3] = {0.75f, 1.0f, 1.3f};
static void jxMood(int a, int ms) { jxMoodA = a; jxMoodT = millis() + ms; }
// Bulle
static float jxBx = 160, jxSx[8], jxSy[8], jxSv[8]; static int8_t jxSt[8]; static bool jxSa[8];
// Enclume
static float jxMarq = 0; static int jxCoups = 0, jxChaud = 0; static uint32_t jxCoupT = 0, jxFroidT = 0, jxRateT = 0, jxBonT = 0;
// Savant
static uint8_t jxSeq[24]; static int jxLen = 2, jxPos = 0, jxPh = 0; static uint32_t jxFlashT = 0; static int jxFlashV = -1; static uint32_t jxExplT = 0;
// Nano
static int jxCible = 0, jxOpt[3], jxManche = 0; static uint32_t jxMancheT = 0;
// Service
static int8_t jxQui[4]; static float jxPat[4]; static int jxAtt = -1, jxDrag = -1, jxDx = 0, jxDy = 0; static uint32_t jxArrT = 0;
static const uint16_t JX_COUL[4] = {0xF800, 0x07E0, 0x041F, 0xFFE0};

static void jeuCharger() { jxCmd = constrain(prefs.getInt("jcmd", 0), 0, 2); jxDif = constrain(prefs.getInt("jdif", 1), 0, 2); for (int i = 0; i < 8; i++) { char k[8]; snprintf(k, sizeof(k), "jb%d", i); jxBest[i] = prefs.getInt(k, 0); } }
static void jxFin(bool gagne) {
  jxEt = 2; jxGagne = gagne; jxDern = millis();
  const bool rec = jxSc > jxBest[jxId];
  if (rec) { jxBest[jxId] = jxSc; char k[8]; snprintf(k, sizeof(k), "jb%d", jxId); prefs.putInt(k, jxSc); }
  const int ow = JX_PERSO[jxId] < 0 ? R.perso : JX_PERSO[jxId];
  if (jxSc > 0 || gagne) noterJournal(ow, String(JX_NOM[jxId]) + " : " + jxSc + (rec ? " (record !)" : (gagne ? " (gagné)" : "")));
  gagner(max(1, jxSc / 2));
  led::noterScore(jxId, jxSc, gagne);      // 3.1.76 : le dernier score s'affiche sur l'écran LED
  invGainTxt[0] = 0; if (jxSc > 0 || gagne) invRecompense(ow, 0, gagne ? 2 : (jxSc >= 6 ? 1 : 0));      // 3.1.67 : un objet du sac du personnage peut se gagner
  Perso& q = (ow == R.perso) ? P : PSL[ow];
  if (gagne) { q.joie = min(100.0f, q.joie + 15); if (ow == R.perso) { attitude(CONTENT, 6000); dire("Youpi ! J'ai gagné !", 3500); } if (!veille) jouer(S_RIRE); vibrer(200); }
  else { q.joie = max(0.0f, q.joie - 6); if (ow == R.perso) { if (R.perso == 1) { attitude(ENERVE, 4500); dire("Grrr ! Revanche !", 3500); if (!veille) jouer(S_COLERE); } else { attitude(TRISTE, 3500); dire("Snif... on recommence ?", 3500); } } vibrer(120); }
}
static void jxForme(int f, int cx, int cy, int r, uint16_t c) {
  switch (f) {
    case 0: cv.fillCircle(cx, cy, r, c); break;
    case 1: cv.fillRect(cx - r, cy - r, 2 * r, 2 * r, c); break;
    case 2: cv.fillTriangle(cx - r, cy + r, cx + r, cy + r, cx, cy - r, c); break;
    case 3: cv.fillTriangle(cx - r, cy - r / 3, cx + r, cy - r / 3, cx, cy + r, c); cv.fillTriangle(cx - r, cy + r / 2, cx + r, cy + r / 2, cx, cy - r, c); break;
    case 4: cv.fillTriangle(cx - r, cy, cx + r, cy, cx, cy - r, c); cv.fillTriangle(cx - r, cy, cx + r, cy, cx, cy + r, c); break;
    default: cv.fillRect(cx - r / 3, cy - r, 2 * r / 3 + 1, 2 * r, c); cv.fillRect(cx - r, cy - r / 3, 2 * r, 2 * r / 3 + 1, c); break;
  }
}
static void jxManchePrep() {
  jxIndice = false; jxCible = random(6); int a = jxCible, b = (jxCible + 1 + random(5)) % 6, c2 = (b + 1 + random(4)) % 6; if (c2 == jxCible) c2 = (c2 + 1) % 6; if (c2 == b) c2 = (c2 + 1) % 6; if (c2 == jxCible) c2 = (c2 + 1) % 6;
  int o[3] = {a, b, c2}; for (int i = 2; i > 0; i--) { int j = random(i + 1); int t = o[i]; o[i] = o[j]; o[j] = t; } for (int i = 0; i < 3; i++) jxOpt[i] = o[i]; jxMancheT = millis();
}
static void jxDepart() {
  jxTraceInit = -1; jxEt = 1; jxSc = 0; jxVies = (jxDif == 0) ? 4 : (jxDif == 1 ? 3 : 2); jxNv = 0; invGainTxt[0] = 0; if (jxId != 7) jxVies += invBonusJeu(JX_PERSO[jxId] < 0 ? R.perso : JX_PERSO[jxId]);      // 3.1.67 : l'objet de jeu équipé donne des vies en plus
   jxCombo = 0; jxNiveau = 1; jxMagnetFin = 0; jxPause = false; jxMoodT = 0; jxPrec = millis(); jxProch = millis() + 600; jxT0 = millis();
  if (jxId == 0 || jxId == 5) { jxBx = 160; for (int i = 0; i < 8; i++) jxSa[i] = false; }
  else if (jxId == 7) { jxMyW = jxOppW = 0; jxPh = 0; jxRes = 0; jxDernMoi = -1; }
  else if (jxId == 1) { jxMarq = 0; jxCoups = 0; jxChaud = 0; jxCoupT = 0; jxFroidT = 0; jxRateT = 0; jxBonT = 0; }
  else if (jxId == 2 || jxId == 6) { jxLen = (jxDif == 2) ? 3 : 2; for (int i = 0; i < 24; i++) jxSeq[i] = random(4); jxPh = 0; jxPos = 0; jxProch = millis() + 800; jxFlashV = -1; jxExplT = 0; }
  else if (jxId == 3) { jxManche = 0; jxManchePrep(); }
  else { for (int i = 0; i < 4; i++) { jxQui[i] = -1; jxPat[i] = 1; } jxAtt = -1; jxDrag = -1; jxArrT = millis() + 1200; }
}
void jeuOuvrir(int g, int retour) { if (g < 4 && !arrive(g)) { bip(300, 60); return; } jxId = constrain(g, 0, 7); jxRetour = retour; jxEt = 0; page = 40; bip(700, 40); }
static void jxEntete() {
  cadrePage(JX_NOM[jxId]); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_right); cv.setTextColor(C(255, 230, 120));
  cv.drawString(String(jxSc) + " (rec. " + jxBest[jxId] + ")", 262, 6); cv.setTextDatum(top_left);
  if (jxEt == 1 && jxId != 7) for (int i = 0; i < jxVies; i++) cv.fillCircle(200 + i * 12, 30, 4, C(255, 70, 90));
}
static void jxBouton(int x, int y, int w, int h, const char* l, bool on) { cv.fillRoundRect(x, y, w, h, 8, on ? C(0, 120, 160) : C(30, 34, 72)); cv.drawRoundRect(x, y, w, h, 8, on ? C(255, 230, 120) : C(70, 75, 120)); cv.setFont(h >= 40 ? &fonts::lgfxJapanGothic_16 : &fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(l, x + w / 2, y + h / 2); }
static bool jxEcranTitre() {      // écran de départ commun (choix de la commande et du niveau), compte à rebours, pause, écran de fin
  const uint32_t m = millis();
  if (jxEt == 3) { cv.fillScreen(C(10, 12, 26)); jxEntete(); cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 230, 120)); const int n = (int)((jxCompte - m) / 1000) + 1; cv.drawString(String(n), 160, 110); { const char* eq = (jxId != 7) ? invJeuApercu(JX_PERSO[jxId] < 0 ? R.perso : JX_PERSO[jxId]) : ""; if (eq[0]) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(80, 220, 255)); cv.drawString(String("Objet de jeu : ") + eq, 160, 150); } } cv.setTextDatum(top_left); if (JX_PERSO[jxId] >= 0) cafeDessinerQui(JX_PERSO[jxId], 160, 170, CONTENT, false); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser(); if (m >= jxCompte) { jxDepart(); jxPrec = millis(); } return true; }
  if (jxEt == 1 && jxPause) { jxEntete(); cv.fillRect(60, 60, 200, 90, C(10, 12, 26)); cv.drawRect(60, 60, 200, 90, C(255, 230, 120)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Pause", 160, 85); cv.drawString("Touche pour reprendre", 160, 120); cv.setTextDatum(top_left); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser(); return true; }
  if (jxEt == 1) return false;
  jxEntete(); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center);
  if (jxEt == 2) { cv.setTextColor(jxGagne ? C(120, 255, 150) : C(255, 140, 120)); cv.drawString(jxGagne ? "Gagné !" : "Perdu...", 160, 70); cv.setTextColor(C(255, 255, 255)); cv.drawString(String("Score : ") + jxSc, 160, 100); cv.drawString("Touche pour rejouer", 160, 140); if (invGainTxt[0]) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.drawString(invGainTxt, 160, 120); cv.setFont(&fonts::lgfxJapanGothic_16); } if (JX_PERSO[jxId] >= 0) cafeDessinerQui(JX_PERSO[jxId], 270, 120, jxGagne ? CONTENT : (JX_PERSO[jxId] == 1 ? ENERVE : TRISTE), false); }
  else {
    static const char* const AID[8] = {"Attrape les étoiles et les bonus, évite les gouttes et les éclairs !", "Tape quand le repère est dans le vert. Trop vite = colère. Secoue pour refroidir !", "Regarde la suite de fioles, puis refais-la.", "Devine la forme à moitié cachée.", "Place chacun, puis glisse son plat. Pas d'ennemis côte à côte !", "Déplace ton personnage : étincelles dorées, aimant, combos ; évite gouttes et éclairs !", "Refais la suite de touches couleur + note. Modes miroir et rapide.", "Bats le personnage aux manches. Chacun a ses habitudes !"};
    cv.setTextColor(C(255, 255, 255)); String sa = AID[jxId]; cv.setFont(&fonts::lgfxJapanGothic_12); int y = 30; while (sa.length()) { int c = sa.length() > 40 ? sa.lastIndexOf(' ', 40) : -1; if (c < 5) c = sa.length() > 40 ? 40 : sa.length(); cv.drawString(sa.substring(0, c), 160, y); sa = sa.substring(min((int)sa.length(), c + 1)); y += 15; }
    if (jxId == 0 || jxId == 5) { static const char* const CM[3] = {"Incliner", "Doigt", "Manette"}; for (int i = 0; i < 3; i++) jxBouton(8 + i * 104, 72, 96, 48, CM[i], jxCmd == i); }
    else if (jxId == 6) { static const char* const MD[3] = {"Normal", "Miroir", "Rapide"}; for (int i = 0; i < 3; i++) jxBouton(8 + i * 104, 72, 96, 48, MD[i], jxMode == i); }
    else if (jxId == 7) { static const char* const MD[2] = {"Classique", "Lézard + Spock"}; for (int i = 0; i < 2; i++) jxBouton(8 + i * 156, 72, 148, 48, MD[i], jxMode == i); }
    { static const char* const DF[3] = {"Facile", "Normal", "Difficile"}, *const MA[3] = {"3 manches", "5 manches", "7 manches"}; for (int i = 0; i < 3; i++) jxBouton(8 + i * 104, 122, 96, 48, jxId == 7 ? MA[i] : DF[i], jxDif == i); }
    if (jxId == 2) jxBouton(112, 174, 98, 48, jxTrain ? "Entraîn. : oui" : "Entraîn. : non", jxTrain);
    cv.fillRoundRect(jxId == 2 ? 214 : 112, 174, jxId == 2 ? 102 : 204, 48, 12, C(40, 140, 80)); cv.drawRoundRect(jxId == 2 ? 214 : 112, 174, jxId == 2 ? 102 : 204, 48, 12, C(255, 230, 120)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255)); cv.drawString("Jouer", jxId == 2 ? 265 : 214, 198);
  }
  cv.setTextDatum(top_left); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser(); return true;
}
void dessinerMenuJeuxPerso() {
  cadrePage("Jeux des personnages"); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left);
  for (int i = 0; i < 5; i++) { const int y = 28 + i * 34; cv.fillRoundRect(8, y, 304, 30, 8, C(30, 34, 72)); cv.drawRoundRect(8, y, 304, 30, 8, C(0, 230, 255));
    cv.setTextColor(C(255, 255, 255)); cv.drawString(JX_NOM[i], 16, y + 15); cv.setTextDatum(middle_right); cv.setTextColor(C(255, 230, 120)); cv.drawString(String(jxBest[i]), 304, y + 15); cv.setTextDatum(middle_left); }
  cv.setTextDatum(top_left); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
static float jxTx[8], jxTy[8]; static bool jxTok[8];
static void jxPoly(int f, float* ox, float* oy) {      // 8 points régulièrement répartis sur le contour de la forme (pour la tracer au doigt)
  float vx[16], vy[16]; int n = 0; const float r = 42, cx = 160, cy = 92, w = r / 3;
  if (f == 0) { n = 16; for (int i = 0; i < 16; i++) { vx[i] = cx + cosf(i * 0.3927f) * r; vy[i] = cy + sinf(i * 0.3927f) * r; } }
  else if (f == 1) { n = 4; const float a[8] = {-r, -r, r, -r, r, r, -r, r}; for (int i = 0; i < 4; i++) { vx[i] = cx + a[i * 2]; vy[i] = cy + a[i * 2 + 1]; } }
  else if (f == 2) { n = 3; const float a[6] = {0, -r, r, r, -r, r}; for (int i = 0; i < 3; i++) { vx[i] = cx + a[i * 2]; vy[i] = cy + a[i * 2 + 1]; } }
  else if (f == 3) { n = 10; for (int i = 0; i < 10; i++) { const float ra = (i & 1) ? r * 0.45f : r, an = -1.5708f + i * 0.6283f; vx[i] = cx + cosf(an) * ra; vy[i] = cy + sinf(an) * ra; } }
  else if (f == 4) { n = 4; const float a[8] = {0, -r, r, 0, 0, r, -r, 0}; for (int i = 0; i < 4; i++) { vx[i] = cx + a[i * 2]; vy[i] = cy + a[i * 2 + 1]; } }
  else { n = 12; const float a[24] = {-w, -r, w, -r, w, -w, r, -w, r, w, w, w, w, r, -w, r, -w, w, -r, w, -r, -w, -w, -w}; for (int i = 0; i < 12; i++) { vx[i] = cx + a[i * 2]; vy[i] = cy + a[i * 2 + 1]; } }
  float L = 0; for (int i = 0; i < n; i++) { const int j = (i + 1) % n; L += hypotf(vx[j] - vx[i], vy[j] - vy[i]); }
  for (int k = 0; k < 8; k++) { float cible = L * k / 8.0f; int i = 0; for (; i < n; i++) { const int j = (i + 1) % n; const float d = hypotf(vx[j] - vx[i], vy[j] - vy[i]); if (cible <= d || i == n - 1) { const float q = d > 0 ? constrain(cible / d, 0.0f, 1.0f) : 0; ox[k] = vx[i] + (vx[j] - vx[i]) * q; oy[k] = vy[i] + (vy[j] - vy[i]) * q; break; } cible -= d; } }
}
static void jxTrace(uint32_t m) {      // variante : la forme s'efface, on la trace de mémoire au doigt
  static uint32_t tr0 = 0;
  if (jxTraceInit != jxManche) { jxTraceInit = jxManche; jxPoly(jxCible, jxTx, jxTy); for (int k = 0; k < 8; k++) jxTok[k] = false; tr0 = m; }
  const uint32_t el = m - tr0; const bool montre = el < 2200;
  if (montre) jxForme(jxCible, 160, 92, 42, C(40, 90, 120));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.setTextDatum(top_center); cv.drawString(montre ? "Regarde la forme..." : "Trace-la du doigt !", 160, 28); cv.setTextDatum(top_left);
  const auto t = M5.Touch.getDetail(); if (!montre && t.isPressed() && t.y < 204) { cv.fillCircle(t.x, t.y, 5, C(255, 230, 120)); for (int k = 0; k < 8; k++) if (hypotf(t.x - jxTx[k], t.y - jxTy[k]) < 24) jxTok[k] = true; }
  int n = 0; for (int k = 0; k < 8; k++) { if (jxTok[k]) n++; cv.fillCircle((int)jxTx[k], (int)jxTy[k], jxTok[k] ? 5 : 3, jxTok[k] ? C(120, 255, 150) : (montre ? C(255, 255, 255) : C(90, 95, 130))); }
  cv.fillRect(20, 150, (int)(280 * max(0.0f, 1.0f - el / 9000.0f)), 4, C(120, 230, 255));
  const bool ok = n >= 7, fin = el > 9000;
  if (ok || fin) { if (ok) { jxSc++; bip(1200, 60); jxMood(CONTENT, 600); } else { jxVies--; bip(220, 150); vibrer(100); jxMood(TRISTE, 900); } jxManche++; if (jxVies <= 0 || jxManche >= 8) jxFin(jxSc >= 6); else jxManchePrep(); }
}
static void jxMainDessin(int g, int cx, int cy, int s, bool gauche) {      // grosses mains : pierre, feuille, ciseaux, lézard, Spock
  const uint16_t pe = C(255, 214, 170), ct = C(150, 100, 70); const int d = gauche ? -1 : 1;
  if (g == 0) { cv.fillCircle(cx, cy, s, pe); cv.drawCircle(cx, cy, s, ct); for (int k = -1; k <= 1; k++) cv.fillCircle(cx + k * s / 2, cy - s / 2, s / 5, ct); }
  else if (g == 1) { cv.fillRoundRect(cx - s * 7 / 10, cy - s / 5, s * 14 / 10, s, s / 4, pe); for (int k = 0; k < 4; k++) cv.fillRoundRect(cx - s * 7 / 10 + k * s * 37 / 100, cy - s * 11 / 10, s * 3 / 10, s, s / 6, pe); cv.drawRoundRect(cx - s * 7 / 10, cy - s / 5, s * 14 / 10, s, s / 4, ct); }
  else if (g == 2) { cv.fillCircle(cx, cy + s * 4 / 10, s * 7 / 10, pe); epais(cx - s / 8, cy, cx - s * 45 / 100, cy - s * 11 / 10, s * 28 / 100, pe); epais(cx + s / 8, cy, cx + s * 45 / 100, cy - s * 11 / 10, s * 28 / 100, pe); }
  else if (g == 3) { cv.fillCircle(cx, cy + s * 3 / 10, s * 7 / 10, pe); cv.fillTriangle(cx - s * 8 / 10, cy, cx + s * 8 / 10, cy, cx, cy - s, pe); cv.fillCircle(cx + d * s / 4, cy - s / 4, s / 8, C(20, 20, 30)); cv.fillCircle(cx, cy + s / 2, s / 5, C(200, 90, 90)); }
  else { cv.fillCircle(cx, cy + s * 4 / 10, s * 7 / 10, pe); epais(cx - s / 5, cy + s / 10, cx - s * 7 / 10, cy - s, s / 4, pe); epais(cx - s / 12, cy + s / 10, cx - s * 3 / 10, cy - s * 11 / 10, s / 4, pe); epais(cx + s / 12, cy + s / 10, cx + s * 3 / 10, cy - s * 11 / 10, s / 4, pe); epais(cx + s / 5, cy + s / 10, cx + s * 7 / 10, cy - s, s / 4, pe); }
}
static int jxAdv(int oc, int nb) {      // l'adversaire joue selon ses habitudes
  static const uint8_t W[4][5] = {{20, 45, 25, 5, 5}, {55, 10, 20, 10, 5}, {20, 20, 35, 5, 20}, {30, 30, 30, 5, 5}};
  if (oc == 3 && jxDernMoi >= 0 && jxDernMoi < nb && random(100) < 70) return jxDernMoi;      // Nano copie ton dernier coup
  const int o = constrain(oc, 0, 3); int tot = 0; for (int k = 0; k < nb; k++) tot += W[o][k]; int r = random(max(1, tot)); for (int k = 0; k < nb; k++) { if (r < W[o][k]) return k; r -= W[o][k]; } return 0;
}
static void jxPfc(uint32_t m) {
  static const char* const NM[5] = {"Pierre", "Feuille", "Ciseaux", "Lézard", "Spock"}; static const uint8_t BT[5][2] = {{2, 3}, {0, 4}, {1, 3}, {4, 1}, {2, 0}};
  const int nm = 3 + 2 * jxDif, cible = nm / 2 + 1, nb = jxMode ? 5 : 3, oc = R.perso < 4 ? R.perso : 0;
  cafeDessinerQui(oc, 262, 70, jxRes == 1 ? CONTENT : (jxRes == 2 ? TRISTE : NORMALE), false);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(top_left); cv.drawString(String("Toi ") + jxMyW + "  -  " + jxOppW + " " + FI[oc].nom + "   (premier à " + cible + ")", 8, 28);
  const auto t = M5.Touch.getDetail();
  if (jxPh == 0) {
    jxMainDessin(0, 80, 90, 26, true); cv.setTextColor(C(200, 205, 240)); cv.drawString("Choisis !", 8, 40);
    const int w = 304 / nb; for (int k = 0; k < nb; k++) { const int x = 8 + k * w; cv.fillRoundRect(x, 142, w - 4, 58, 10, C(30, 34, 72)); cv.drawRoundRect(x, 142, w - 4, 58, 10, C(0, 230, 255)); jxMainDessin(k, x + (w - 4) / 2, 176, 12, false); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(top_center); cv.drawString(NM[k], x + (w - 4) / 2, 145); cv.setTextDatum(top_left); }
    if (t.wasPressed() && t.y >= 142 && t.y < 202) { jxMain = constrain((t.x - 8) / w, 0, nb - 1); jxOpp = jxAdv(oc, nb); jxPh = 1; jxRevT = m + 1100; bip(600, 40); }
  } else {
    const bool devoile = m > jxRevT - 400; const int sh = (int)(sinf(m / 60.0f) * 10);
    jxMainDessin(devoile ? jxMain : 0, 90, 96 + (devoile ? 0 : sh), 34, true); jxMainDessin(devoile ? jxOpp : 0, 200, 96 + (devoile ? 0 : -sh), 34, false);
    if (jxPh == 1 && m >= jxRevT) { jxPh = 2; jxRevT = m + 1400; jxDernMoi = jxMain; if (jxMain == jxOpp) jxRes = 0; else if (BT[jxMain][0] == jxOpp || BT[jxMain][1] == jxOpp) { jxRes = 2; jxMyW++; bip(1200, 80); vibrer(40); } else { jxRes = 1; jxOppW++; bip(240, 140); vibrer(80); } }
    if (jxPh == 2) { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(jxRes == 2 ? C(120, 255, 150) : (jxRes == 1 ? C(255, 140, 120) : C(255, 230, 120))); cv.drawString(jxRes == 2 ? "Manche gagnée !" : (jxRes == 1 ? "Manche perdue" : "Égalité"), 160, 150); cv.setTextDatum(top_left);
      if (m >= jxRevT) { if (jxMyW >= cible || jxOppW >= cible) { jxSc = jxMyW; jxFin(jxMyW > jxOppW); } else { jxPh = 0; jxRes = 0; } } }
  }
}
void dessinerJeuPerso() {
  const uint32_t m = millis(); const float dt = constrain((m - jxPrec) / 1000.0f, 0.0f, 0.05f); jxPrec = m;
  if (jxEcranTitre()) return;
  cv.fillScreen(C(10, 12, 26)); jxEntete();
  if (jxId == 0 || jxId == 5) {      // Attrape-étoiles / Attraper les étincelles : commande au choix (inclinaison, barre en bas, deux flèches), bonus, combos, aimant, niveaux
    jxNiveau = 1 + jxSc / 20; const float vit = JX_VIT[jxDif] * (1.0f + 0.12f * (jxNiveau - 1));
    static const uint16_t FOND[4] = {0x0881, 0x0105, 0x1005, 0x0820}; cv.fillRect(0, 23, 320, 177, FOND[(jxNiveau - 1) % 4]);      // le fond change à chaque niveau
    const auto t = M5.Touch.getDetail(); const int by = (jxCmd == 0) ? 184 : 164;
    if (jxCmd == 0) { if (t.isPressed() && t.y < 200) jxBx += (t.x - jxBx) * 0.35f; else jxBx += (-gxL) * 240.0f * dt; }
    else if (jxCmd == 1) { if (t.isPressed() && t.y >= 90 && t.y < 206) jxBx += (t.x - jxBx) * 0.5f; cv.fillRoundRect(10, 188, 300, 12, 6, C(40, 44, 90)); cv.fillRoundRect((int)jxBx - 16, 186, 32, 16, 7, C(0, 200, 230)); }      // 3.1.76 : le doigt guide depuis toute la moitié basse de l'écran
    else { const bool g = t.isPressed() && t.y >= 190 && t.x < 108, d2 = t.isPressed() && t.y >= 190 && t.x > 212; if (g) jxBx -= 260 * dt; if (d2) jxBx += 260 * dt;      // 3.1.76 : manette à l'écran, deux gros boutons de 100 x 48 en bas
      cv.fillRoundRect(4, 190, 100, 48, 10, g ? C(0, 160, 200) : C(40, 44, 90)); cv.drawRoundRect(4, 190, 100, 48, 10, C(120, 130, 190)); cv.fillTriangle(68, 200, 68, 228, 38, 214, C(255, 255, 255)); cv.fillRoundRect(216, 190, 100, 48, 10, d2 ? C(0, 160, 200) : C(40, 44, 90)); cv.drawRoundRect(216, 190, 100, 48, 10, C(120, 130, 190)); cv.fillTriangle(252, 200, 252, 228, 282, 214, C(255, 255, 255)); }
    jxBx = constrain(jxBx, 28.0f, 292.0f);
    if (m > jxProch) { for (int i = 0; i < 8; i++) if (!jxSa[i]) { jxSa[i] = true; jxSx[i] = random(16, 304); jxSy[i] = 34; jxSv[i] = (70 + jxSc * 2 + random(30)) * vit; const int r = random(100); jxSt[i] = r < 55 ? 0 : (r < 70 ? 1 : (r < 80 ? (jxNiveau >= 2 ? 4 : 1) : (r < 90 ? 2 : 3))); break; } jxProch = m + (uint32_t)max(260.0f, (850 - jxSc * 8) / vit); }
    const bool aimant = m < jxMagnetFin;
    for (int i = 0; i < 8; i++) if (jxSa[i]) { jxSy[i] += jxSv[i] * dt; if (aimant && (jxSt[i] == 0 || jxSt[i] == 2)) jxSx[i] += constrain(jxBx - jxSx[i], -1.0f, 1.0f) * 140 * dt; const int x = (int)jxSx[i], y = (int)jxSy[i];
      if (jxSt[i] == 0) { cv.fillCircle(x, y, 7, C(255, 230, 60)); cv.fillTriangle(x - 8, y - 2, x + 8, y - 2, x, y + 9, C(255, 230, 60)); cv.fillTriangle(x - 8, y + 4, x + 8, y + 4, x, y - 9, C(255, 230, 60)); }
      else if (jxSt[i] == 1) { cv.fillCircle(x, y + 3, 6, C(70, 150, 255)); cv.fillTriangle(x - 5, y + 1, x + 5, y + 1, x, y - 9, C(70, 150, 255)); }
      else if (jxSt[i] == 2) { cv.fillCircle(x, y, 9, C(255, 170, 30)); cv.fillCircle(x, y, 6, C(255, 245, 140)); cv.drawCircle(x, y, 11, C(255, 255, 255)); }
      else if (jxSt[i] == 3) { cv.fillCircle(x, y, 8, C(220, 40, 60)); cv.fillRect(x - 8, y - 2, 6, 5, C(230, 230, 240)); cv.fillRect(x + 3, y - 2, 6, 5, C(230, 230, 240)); }
      else { epais(x + 3, y - 10, x - 4, y, 3, C(255, 255, 80)); epais(x - 4, y, x + 4, y + 2, 3, C(255, 255, 80)); epais(x + 4, y + 2, x - 3, y + 11, 3, C(255, 255, 80)); }
      if (jxSy[i] > by - 8 && jxSy[i] < by + 16 && fabsf(jxSx[i] - jxBx) < 30) { jxSa[i] = false;
        if (jxSt[i] == 0 || jxSt[i] == 2) { jxCombo++; const int mult = jxCombo >= 5 ? 2 : 1; jxSc += (jxSt[i] == 2 ? 5 : 1) * mult; bip(1100 + min(jxCombo, 12) * 40, 30); jxMood(CONTENT, 500); }
        else if (jxSt[i] == 3) { jxMagnetFin = m + 6000; bip(900, 80); jxMood(CONTENT, 600); }
        else { jxCombo = 0; jxVies--; bip(jxSt[i] == 4 ? 160 : 220, 140); vibrer(150); jxMood(PEUR, 900); cv.fillRect(0, 23, 320, 177, C(120, 120, 255)); } }
      else if (jxSy[i] > 205) jxSa[i] = false; }
    if (jxId == 5) cafeDessinerQui(R.perso, (int)jxBx, by + 2, (millis() < jxMoodT) ? jxMoodA : NORMALE, false); else { cv.fillRoundRect((int)jxBx - 28, by, 56, 14, 6, aimant ? C(220, 60, 90) : C(255, 140, 190)); cv.drawRoundRect((int)jxBx - 28, by, 56, 14, 6, C(255, 255, 255)); }
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.setTextDatum(top_left); cv.drawString(String("Niveau ") + jxNiveau + (jxCombo >= 5 ? "  COMBO x2" : (jxCombo > 0 ? String("  série ") + jxCombo : String(""))) + (aimant ? "  AIMANT" : ""), 8, 28);
    if (jxVies <= 0) jxFin(jxSc >= 12);
  }
  else if (jxId == 1) {      // Forge express
    const float v = (0.7f + 0.12f * jxSc) * JX_VIT[jxDif], zw = max(0.08f, (0.26f - 0.02f * jxSc) * (jxDif == 0 ? 1.3f : (jxDif == 1 ? 1.0f : 0.8f))); float ph = fmodf((m - jxT0) / 1000.0f * v, 2.0f); jxMarq = ph < 1 ? ph : 2 - ph;
    cv.fillRoundRect(30, 184, 260, 16, 6, C(50, 50, 80)); cv.fillRoundRect((int)(30 + (0.5f - zw / 2) * 260), 184, (int)(zw * 260), 16, 6, C(60, 200, 90)); cv.fillTriangle((int)(30 + jxMarq * 260) - 7, 170, (int)(30 + jxMarq * 260) + 7, 170, (int)(30 + jxMarq * 260), 183, C(255, 255, 255));      // la jauge de rythme est en bas : elle ne cache pas le jeu
    float ax2 = 0, ay2 = 0, az2 = 0; M5.Imu.getAccel(&ax2, &ay2, &az2); static float pm = 1; const float mg = sqrtf(ax2 * ax2 + ay2 * ay2 + az2 * az2); if (fabsf(mg - pm) > 0.9f && m - jxFroidT > 900) { jxFroidT = m; if (jxChaud > 0) { jxChaud--; bip(500, 40); } } pm = mg;      // secouer refroidit
    cafeDessinerQui(1, 70, 138, jxChaud >= 2 ? ENERVE : (m - jxBonT < 500 ? CONTENT : NORMALE), false);
    cv.fillRect(200, 150, 80, 10, C(70, 70, 90)); cv.fillTriangle(190, 150, 290, 150, 240, 132, C(90, 90, 110));
    const uint16_t pc = mel565(C(120, 60, 50), C(255, 200, 60), jxCoups * 60); cv.fillRoundRect(222, 138, 36, 12, 4, pc);
    for (int i = 0; i < 4; i++) cv.fillCircle(200 + i * 14, 122, 4, i < jxCoups ? C(255, 170, 40) : C(60, 60, 80));
    for (int i = 0; i < 3; i++) cv.fillCircle(290 - i * 14, 36 + 0, 4, i < jxChaud ? C(255, 60, 20) : C(60, 60, 80));
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(200, 205, 240)); cv.drawString("Chaleur", 218, 28); cv.drawString("Secoue pour refroidir !", 150, 52);
    if (m - jxRateT < 700) { cv.setTextColor(C(255, 90, 60)); cv.setTextDatum(middle_center); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("Pièce ratée !", 160, 72); cv.setTextDatum(top_left); }
    const auto t = M5.Touch.getDetail();
    if (t.wasPressed() && t.y < 204 && t.y > 40) {
      if (m - jxCoupT < 260) { jxChaud++; bip(300, 60); }      // trop vite : colère
      else if (fabsf(jxMarq - 0.5f) < zw / 2) { jxCoups++; jxBonT = m; bip(900 + jxCoups * 100, 40); vibrer(40); if (jxCoups >= 4) { jxCoups = 0; jxSc++; bip(1500, 120); } }
      else { jxChaud++; bip(250, 80); }
      jxCoupT = m;
      if (jxChaud >= (jxDif == 0 ? 4 : 3)) { jxVies--; jxChaud = 0; jxCoups = 0; jxRateT = m; vibrer(200); if (!veille) jouer(S_COLERE); }
    }
    if (jxVies <= 0) jxFin(jxSc >= 5);
  }
  else if (jxId == 2 || jxId == 6) {      // Potion folle / Mémoire : suite de fioles à refaire de mémoire
    static const int FQ[4] = {440, 554, 659, 784};
    for (int i = 0; i < 4; i++) { const int x = (i & 1) ? 162 : 8, y = (i >> 1) ? 112 : 40; const bool allume = (jxFlashV == i && m < jxFlashT); const uint16_t c = JX_COUL[i];
      cv.fillRoundRect(x, y, 150, 64, 12, allume ? c : mel565(c, C(10, 12, 26), 190)); cv.drawRoundRect(x, y, 150, 64, 12, allume ? C(255, 255, 255) : c); cv.fillCircle(x + 75, y + 32, allume ? 22 : 12, allume ? C(255, 255, 255) : mel565(c, C(10, 12, 26), 120)); }
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(200, 205, 240)); cv.drawString(jxPh == 0 ? "Regarde..." : (jxPh == 1 ? "À toi !" : ""), 8, 28);
    if (jxPh == 0 && m > jxProch) { if (jxPos < jxLen) { jxFlashV = jxSeq[jxPos]; jxFlashT = m + ((jxId == 6 && jxMode == 2) ? 220 : (jxDif == 0 ? 650 : (jxDif == 1 ? 450 : 300))); bip(FQ[jxFlashV], 300); jxPos++; jxProch = m + ((jxId == 6 && jxMode == 2) ? 380 : 700); } else { jxPh = 1; jxPos = 0; } }
    const auto t = M5.Touch.getDetail();
    if (jxPh == 1 && t.wasPressed() && t.y > 36 && t.y < 204) { const int k = ((t.y > 108) ? 2 : 0) + ((t.x > 158) ? 1 : 0); jxFlashV = k; jxFlashT = m + 250; bip(FQ[k], 200);
      if (k == ((jxId == 6 && jxMode == 1) ? (jxSeq[jxPos] ^ 1) : jxSeq[jxPos])) { jxPos++; jxMood(CONTENT, 300); if (jxPos >= jxLen) { jxSc = jxLen - 1; jxLen++; if (jxLen > 23) jxLen = 23; jxPh = 0; jxPos = 0; jxProch = m + 900; vibrer(60); } }
      else if (jxId == 2 && jxTrain) { jxPh = 0; jxPos = 0; jxProch = m + 1000; bip(200, 200); }      // mode entraînement : pas d'explosion, on revoit la suite
      else { jxPh = 2; jxExplT = m + 1100; bip(120, 400); vibrer(300); jxMood(PEUR, 1200); } }
    if (jxPh == 2) { const float p = 1.0f - (jxExplT - m) / 1100.0f; for (int i = 0; i < 14; i++) { const float a = i * 0.45f; cv.fillCircle(160 + (int)(cosf(a) * p * 150), 110 + (int)(sinf(a) * p * 90), 8, (i & 1) ? C(255, 160, 40) : C(255, 230, 80)); } if (m > jxExplT) jxFin(jxSc >= (jxId == 6 ? 6 : 5)); }
  }
  else if (jxId == 3) {      // Forme mystère : on devine la forme à moitié cachée
    if (jxManche % 4 == 3) { jxTrace(m); } else {
    const float f = min(0.78f, 0.45f + 0.05f * jxDif + 0.03f * jxManche); const int r = 34, cx = 160, cy = 88, d = 2 * r + 4, h = (int)(f * d);
    jxForme(jxCible, cx, cy, r, C(120, 230, 255));
    switch (jxManche % 4) { case 0: cv.fillRect(cx - r - 2, cy - r - 2, h, d, C(10, 12, 26)); break; case 1: cv.fillRect(cx + r + 2 - h, cy - r - 2, h, d, C(10, 12, 26)); break; case 2: cv.fillRect(cx - r - 2, cy - r - 2, d, h, C(10, 12, 26)); break; default: cv.fillRect(cx - r - 2, cy + r + 2 - h, d, h, C(10, 12, 26)); }
    const float tl = max(3.0f, (jxDif == 0 ? 11.0f : (jxDif == 1 ? 8.0f : 5.5f)) - 0.4f * jxManche), rest = 1.0f - (m - jxMancheT) / (tl * 1000.0f); cv.fillRect(20, 134, (int)(280 * max(0.0f, rest)), 4, rest < 0.3f ? C(255, 90, 60) : C(120, 230, 255));
    for (int i = 0; i < 3; i++) { const int x = 8 + i * 104; cv.fillRoundRect(x, 146, 96, 52, 10, C(30, 34, 72)); cv.drawRoundRect(x, 146, 96, 52, 10, C(0, 230, 255)); if (jxOpt[i] >= 0) jxForme(jxOpt[i], x + 48, 172, 16, C(255, 255, 255)); }
    if (!jxIndice && points >= 3) { jxBouton(236, 40, 76, 24, "Indice -3", false); }
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(200, 205, 240)); cv.drawString(String("Forme ") + (jxManche + 1) + " / 8", 8, 28);
    const auto t = M5.Touch.getDetail(); int rep = -1;
    if (t.wasPressed() && t.y >= 144 && t.y < 202) rep = constrain((t.x - 8) / 104, 0, 2); else if (rest <= 0) rep = 9;
    if (t.wasPressed() && t.y >= 40 && t.y < 64 && t.x >= 236 && !jxIndice && points >= 3) { points -= 3; prefs.putUInt("pts", points); jxIndice = true; for (int i = 0; i < 3; i++) if (jxOpt[i] != jxCible) { jxOpt[i] = -1; break; } bip(700, 50); rep = -1; }      // indice payant : écarte une mauvaise forme
    if (rep >= 0 && rep < 3 && jxOpt[rep] < 0) rep = -1;
    if (rep >= 0) { if (rep < 3 && jxOpt[rep] == jxCible) { jxSc++; bip(1200, 60); jxMood(CONTENT, 600); } else { jxVies--; bip(220, 150); vibrer(100); jxMood(TRISTE, 900); }
      jxManche++; if (jxVies <= 0 || jxManche >= 8) jxFin(jxSc >= 6); else jxManchePrep(); }
    }
  }
  else if (jxId == 7) {      // Pierre, feuille, ciseaux (+ lézard, Spock)
    jxPfc(m);
  }
  else {      // Service à la cafétéria
    const auto t = M5.Touch.getDetail();
    if (jxAtt < 0 && m > jxArrT) { int n = 0, cand[4]; for (int j = 0; j < 4; j++) { bool dedans = false; for (int s = 0; s < 4; s++) if (jxQui[s] == j) dedans = true; if (!dedans && arrive(j)) cand[n++] = j; } if (n) { jxAtt = cand[random(n)]; } jxArrT = m + 3500; }
    for (int s = 0; s < 4; s++) { cv.fillRoundRect(s * 80 + 4, 44, 72, 96, 8, C(28, 30, 60)); cv.drawRoundRect(s * 80 + 4, 44, 72, 96, 8, (jxAtt >= 0 && jxQui[s] < 0) ? C(120, 255, 150) : C(70, 75, 120)); }
    for (int s = 0; s < 4; s++) if (jxQui[s] >= 0) {
      const int j = jxQui[s]; bool rival = false; for (int o = s - 1; o <= s + 1; o += 2) if (o >= 0 && o < 4 && jxQui[o] >= 0 && (REL[j][jxQui[o]][RL_RIV] >= 40 || REL[jxQui[o]][j][RL_RIV] >= 40)) rival = true;
      jxPat[s] -= dt * (0.07f + 0.003f * jxSc) * JX_VIT[jxDif] * (rival ? 2.6f : 1.0f);
      cafeDessinerQui(j, s * 80 + 40, 108, (rival || jxPat[s] < 0.3f) ? ENERVE : NORMALE, false);
      cv.fillRect(s * 80 + 10, 48, 60, 5, C(50, 50, 80)); cv.fillRect(s * 80 + 10, 48, (int)(60 * max(0.0f, jxPat[s])), 5, jxPat[s] < 0.3f ? C(255, 80, 60) : C(120, 230, 120));
      cafeNourr(j, s * 80 + 40, 138, 1);
      if (rival) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 90, 60)); cv.setTextDatum(top_center); cv.drawString("Grr !", s * 80 + 40, 56); cv.setTextDatum(top_left); }
      if (jxPat[s] <= 0) { jxQui[s] = -1; jxVies--; bip(220, 150); vibrer(120); } }
    if (jxAtt >= 0) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255)); cv.drawString(String(FI[jxAtt].nom) + " attend : touche une place", 8, 28); }
    for (int i = 0; i < 4; i++) { cv.fillRoundRect(i * 80 + 6, 150, 68, 48, 10, C(200, 205, 215)); cv.drawRoundRect(i * 80 + 6, 150, 68, 48, 10, C(255, 255, 255)); cafeNourr(i, i * 80 + 40, 180, 3); }
    if (t.wasPressed()) {
      if (t.y >= 44 && t.y < 140 && jxAtt >= 0) { const int s = constrain(t.x / 80, 0, 3); if (jxQui[s] < 0) { jxQui[s] = jxAtt; jxPat[s] = 1; jxAtt = -1; jxArrT = m + 1500; bip(800, 30); } }
      else if (t.y >= 148 && t.y < 204) { jxDrag = constrain(t.x / 80, 0, 3); }
    }
    if (jxDrag >= 0) { if (t.isPressed()) { jxDx = t.x; jxDy = t.y; cafeNourr(jxDrag, jxDx, jxDy, 1); }
      if (t.wasReleased()) { const int s = constrain(jxDx / 80, 0, 3); if (jxDy >= 44 && jxDy < 144 && jxQui[s] >= 0) { if (jxQui[s] == jxDrag) { jxQui[s] = -1; jxSc++; bip(1200, 50); vibrer(40); } else { jxPat[s] -= 0.3f; bip(260, 100); } } jxDrag = -1; } }
    if (jxVies <= 0) jxFin(false); else if (jxSc >= 12) jxFin(true);
  }
  if ((jxId == 0 || jxId == 2 || jxId == 3) && jxEt == 1) cafeDessinerQui(JX_PERSO[jxId], 292, 78, (millis() < jxMoodT) ? jxMoodA : NORMALE, false);      // le personnage joue et réagit
  if ((jxId == 0 || jxId == 5) && jxCmd == 2) { cv.fillRoundRect(112, 190, 98, 48, 10, C(70, 60, 30)); cv.drawRoundRect(112, 190, 98, 48, 10, C(120, 130, 190)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Pause", 161, 214); cv.setTextDatum(top_left); }      // manette : Pause au milieu (le bouton Menu en haut permet de quitter)
  else { boutonBas(4, 100, "Retour", C(52, 56, 96)); boutonBas(232, 84, "Pause", C(70, 60, 30)); }
  pousser();
}
void jeuToucher(const m5::touch_detail_t& t) {
  const int x = t.x, y = t.y;
  const bool manette = (page == 40 && jxEt == 1 && !jxPause && (jxId == 0 || jxId == 5) && jxCmd == 2);      // 3.1.76 : en manette, le bas de l'écran sert aux gros boutons
  if (!manette && t.wasPressed() && y >= 206 && x < 104) { page = (page == 39) ? 20 : jxRetour; jxPause = false; bip(700, 40); return; }
  if (page == 39 && t.wasPressed() && y < 22) { static int nt = 0; static uint32_t tt0 = 0; if (millis() - tt0 > 4000) nt = 0; tt0 = millis(); if (++nt >= 5) { nt = 0; arrMasque = 15; prefs.putInt("arr", 15); noterJournal(R.perso, "Tous les personnages sont là !"); bip(1200, 120); } return; }      // réglage caché : tous les personnages tout de suite
  if (page == 39) { if (t.wasPressed()) for (int i = 0; i < 5; i++) { const int yy = 28 + i * 34; if (y >= yy && y < yy + 30) jeuOuvrir(i, 39); } return; }
  if (page != 40 || !t.wasPressed()) return;
  if (jxEt == 1) { if (jxPause) { jxPause = false; const uint32_t d = millis() - jxPauseT0; jxT0 += d; jxProch += d; jxCoupT += d; jxMancheT += d; jxFlashT += d; jxExplT += d; jxArrT += d; jxMagnetFin += d; jxPrec = millis(); }
    else if (manette ? (y >= 190 && x >= 112 && x < 212) : (y >= 206 && x >= 232)) { jxPause = true; jxPauseT0 = millis(); } return; }
  if (jxEt == 2 && millis() - jxDern > 500 && y < 206) { jxEt = 3; jxCompte = millis() + 3000; return; }
  if (jxEt == 0) {
    if ((jxId == 0 || jxId == 5) && y >= 72 && y < 120) { jxCmd = constrain((x - 8) / 104, 0, 2); prefs.putInt("jcmd", jxCmd); bip(800, 20); }
    else if (jxId == 6 && y >= 72 && y < 120) { jxMode = constrain((x - 8) / 104, 0, 2); bip(800, 20); }
    else if (jxId == 7 && y >= 72 && y < 120) { jxMode = (x > 160) ? 1 : 0; bip(800, 20); }
    else if (jxId == 2 && y >= 174 && y < 222 && x >= 112 && x < 212) { jxTrain = !jxTrain; bip(800, 20); }
    else if (y >= 122 && y < 170) { jxDif = constrain((x - 8) / 104, 0, 2); prefs.putInt("jdif", jxDif); bip(800, 20); }
    else if (y >= 174 && y < 224 && x >= (jxId == 2 ? 214 : 112)) { jxEt = 3; jxCompte = millis() + 3000; bip(900, 40); }
  }
}
