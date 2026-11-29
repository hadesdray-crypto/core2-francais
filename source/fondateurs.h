// fondateurs.h (3.1.60) : « Les Fondateurs », une civilisation miniature qui évolue d'âge en âge, même quand on n'est pas dans la pièce.
// Rien -> feu -> huttes -> champs -> village -> pierre et fer -> château et ville -> industrie -> monde moderne -> fusée (puis nouvelle civilisation).
struct FondS { uint8_t ver, age, civ, mem, vit; uint16_t pop, quakes, hist; uint32_t t, last; };      // vit : 0 rapide, 1 normal, 2 lent, 3 pause ; mem : 0 rien, 1 vénération, 2 peur
static FondS FD = {1, 0, 1, 0, 1, 6, 0, 0, 0, 0};
static const char* const FD_AGE[10] = {"Rien", "Le feu", "Les huttes", "Champs et élevage", "Village", "Pierre et fer", "Château et ville", "Industrie", "Monde moderne", "La fusée"};
static const char* const FD_TXT[10] = {"", "Le feu est maîtrisé !", "Premières huttes.", "Champs et troupeaux.", "Village, puits, palissade.", "Pierre et fer : forge, routes.", "Château, marché et temple.", "Usines, fumée et rails.", "Immeubles et lumières.", "La fusée est prête !"};
static const uint16_t FD_CAP[10] = {6, 8, 14, 22, 32, 44, 64, 90, 130, 180};
static const char* const FD_VIT[4] = {"Rapide", "Normal", "Lent", "Pause"};
static bool fdSale = false, fdRattrape = false; static uint32_t fdLastSave = 0, fdLastTick = 0, fdEvT = 0, fdEvFin = 0, fdSeismeFin = 0, fdPluieFin = 0, fdIncFin = 0, fdLancT = 0, fdMemT = 0, fdSavBucket = 0xFFFFFFFF; static int fdEv = 0, fdPluieX = 160, fdIncX = 0, fdNb = 0, fdSavTxt = 0;
static float fdPx[48], fdPy[48], fdPv[48]; static uint8_t fdPt[48]; static uint32_t fdPn[48]; static int16_t fdTrX[12], fdTrY[12]; static int fdNTr = 0; static bool fdInit = false;
static void fondSauver() { prefs.putBytes("fond", &FD, sizeof(FD)); fdSale = false; fdLastSave = millis(); }
static void fondCharger() { FondS t; if (prefs.getBytesLength("fond") == sizeof(FondS)) { prefs.getBytes("fond", &t, sizeof(t)); if (t.ver == 1) FD = t; } }
static uint32_t fondDuree() { static const uint32_t D[3] = {8640UL, 259200UL, 3153600UL}; return FD.vit >= 3 ? 0 : D[FD.vit]; }      // secondes par âge : cycle de 1 jour, 30 jours (un âge tous les 3 jours) ou 1 an
static uint32_t fondInterv() { const uint32_t d = fondDuree() / 200; return constrain(d, 90UL, 1800UL); }
static uint16_t fondCap() { uint32_t c = FD_CAP[constrain((int)FD.age, 0, 9)]; if (fdEv == 2 && millis() < fdEvFin) c = c * 6 / 10; return (uint16_t)c; }
static void fondNote(const String& s) { noterJournal(2, String("Fondateurs : ") + s); }
static uint32_t fondAnneeSec() { const time_t n = time(nullptr); return n > 1700000000 ? (uint32_t)n : 0; }
static void fondAgeSuivant(bool vis) {
  if (FD.age >= 9) { FD.civ++; FD.age = 0; FD.hist = 0; FD.pop = 6; FD.mem = 0; fondNote(String("La fusée décolle ! Civilisation ") + FD.civ + " : tout recommence."); if (vis) { fdLancT = millis(); if (!veille) jouer(S_PORTAIL); } }
  else { FD.age++; FD.hist |= (1 << FD.age); fondNote(FD_TXT[FD.age]); if (vis && !veille) bip(900 + FD.age * 60, 80); }
  fdSale = true;
}
static void fondEvenement(bool vis) {
  int pool[8], n = 0; pool[n++] = 1; pool[n++] = 1; pool[n++] = 2; pool[n++] = 3; if (FD.age >= 4) pool[n++] = 4; if (FD.age >= 1) pool[n++] = 5; if (FD.age >= 2) pool[n++] = 7; if (FD.age >= 6 && random(100) < 40) pool[n++] = 6;
  const int e = pool[random(n)]; const uint32_t m = millis(); const uint32_t D = fondDuree();
  if (e == 1) fondNote("Un orage éclate."); else if (e == 2) fondNote("Sécheresse : les récoltes souffrent."); else if (e == 3) { FD.pop -= FD.pop / 4; fondNote("Épidémie : beaucoup tombent malades."); }
  else if (e == 4) { FD.pop -= FD.pop / 6; fondNote("Guerre entre deux villages !"); }
  else if (e == 5) { FD.t += D / 12; fondNote("Une découverte !"); }
  else if (e == 6) { if (FD.age > 1) FD.age--; FD.pop /= 2; fondNote("Effondrement de la civilisation !"); }
  else { fondNote("Un incendie ravage le village !"); if (vis) { fdIncFin = m + 25000; fdIncX = 40 + random(240); } }
  if (vis) { fdEv = e; fdEvFin = m + 15000; if (e == 1 && !veille) bip(150, 100); }
  fdSale = true;
}
static void fondAvance(uint32_t dt, bool vis) {
  if (FD.vit >= 3 || !dt) return; const uint32_t D = fondDuree(); if (!D) return; uint32_t g = dt;
  while (dt > 0) { const uint32_t dA = FD.age == 0 ? D / 10 : D; const uint32_t reste = dA > FD.t ? dA - FD.t : 0; if (dt < reste) { FD.t += dt; dt = 0; } else { dt -= reste; FD.t = 0; fondAgeSuivant(vis && dt == 0); } }
  if (g > 600) { const uint16_t c = fondCap(); FD.pop = (uint16_t)(c * 85 / 100 + 1); const int n = (int)((g / fondInterv()) > 6 ? 6 : (g / fondInterv())); for (int i = 0; i < n; i++) fondEvenement(false); }
  fdSale = true;
}
static void fondSeisme() {
  fdSeismeFin = millis() + 2500; FD.quakes++; FD.pop -= FD.pop / 20; FD.mem = 1 + random(2); fdMemT = millis() + 25000;
  fondNote(FD.mem == 1 ? "Un séisme ! Ils te vénèrent." : "Un séisme ! Ils ont peur de toi."); vibrer(250); if (!veille) bip(100, 300); fdSale = true;
}
static void fondDieu(int x, int y) {      // toucher la scène : premier feu, pluie, arbre, ou éteindre un incendie
  const uint32_t m = millis();
  if (FD.age == 0) { FD.age = 1; FD.t = 0; FD.hist |= 2; fondNote("Le premier feu est allumé !"); bip(700, 80); fdSale = true; return; }
  if (m < fdIncFin && abs(x - fdIncX) < 55) { fdIncFin = 0; fondNote("Tu as éteint l'incendie."); bip(500, 60); return; }
  if (y < 110) { fdPluieFin = m + 6000; fdPluieX = x; bip(900, 20); }
  else { fdTrX[fdNTr % 12] = x; fdTrY[fdNTr % 12] = constrain(y, 136, 192); fdNTr++; bip(600, 20); }
}
void fondTick() {
  const uint32_t m = millis();
  { static float pa = 1, pb = 0, pc = 0; if (fonde && cafe && page == 0) { const float d = fabsf(ax - pa) + fabsf(ay - pb) + fabsf(az - pc); if (d > 1.5f && m > fdSeismeFin + 4000) fondSeisme(); } pa = ax; pb = ay; pc = az; }      // secouer : tremblement de terre
  if (m - fdLastTick < 1000) return; fdLastTick = m;
  if (!fdInit) { fdInit = true; fondCharger(); if (FD.age == 0 && FD.hist == 0) FD.hist = 1; fdEvT = m + 1000UL * fondInterv(); }
  const uint32_t now = fondAnneeSec();
  if (now && !fdRattrape) { fdRattrape = true; if (FD.last && now > FD.last) fondAvance((now - FD.last) > 31536000UL ? (uint32_t)31536000UL : (uint32_t)(now - FD.last), false); }
  if (now) { if (FD.last && now > FD.last && fdRattrape) fondAvance(now - FD.last > 5 ? 1 : now - FD.last, true); FD.last = now; } else fondAvance(1, true);
  if (FD.pop < fondCap() && random(100) < 25) FD.pop++; else if (FD.pop > fondCap() && random(100) < 50) FD.pop--;
  if (m > fdEvT && FD.vit < 3) { fdEvT = m + 1000UL * fondInterv() / 2 + random(1000UL * fondInterv()); fondEvenement(true); }
  if (m < fdIncFin && random(100) < 20 && FD.pop > 2) FD.pop--;
  if (fdSale && m - fdLastSave > 60000) fondSauver();
}
static int fdH(int i, int k) { return (int)(((uint32_t)(i + 1) * 2654435761UL >> 16) % (uint32_t)k); }
static void fdBat(int i, int x, int y, int type, uint16_t c1) {      // un bâtiment de l'âge en cours
  if (type <= 1) { cv.fillTriangle(x - 9, y, x + 9, y, x, y - 12, C(140, 95, 55)); cv.fillRect(x - 2, y - 5, 4, 5, C(50, 30, 20)); }
  else if (type == 2) { cv.fillRect(x - 8, y - 9, 16, 9, C(200, 170, 120)); cv.fillTriangle(x - 10, y - 9, x + 10, y - 9, x, y - 18, C(190, 60, 50)); cv.fillRect(x - 2, y - 5, 4, 5, C(60, 35, 25)); }
  else if (type == 3) { cv.fillRect(x - 9, y - 11, 18, 11, C(150, 150, 160)); cv.fillTriangle(x - 11, y - 11, x + 11, y - 11, x, y - 19, C(80, 80, 95)); cv.fillRect(x - 2, y - 6, 4, 6, C(40, 40, 50)); }
  else { const int h = 24 + fdH(i, 40); cv.fillRect(x - 7, y - h, 14, h, c1); for (int wy = y - h + 4; wy < y - 3; wy += 6) for (int wx = x - 5; wx < x + 5; wx += 5) cv.fillRect(wx, wy, 3, 3, (FD.age >= 8 && fdH(wx + wy + i, 3) != 0 && (millis() / 40000) < 99) ? C(255, 230, 120) : C(60, 70, 100)); }
}
void dessinerFond() {
  const uint32_t m = millis(); const float dt = 0.033f; const int A = FD.age; const bool lancement = (fdLancT && m - fdLancT < 7000);
  const float ph = (m % 40000) / 40000.0f, lum = constrain(0.5f + 0.9f * sinf(ph * 6.2832f), 0.0f, 1.0f); const int nk = (int)(255 * (1 - lum)); const int sea = (m % 160000) / 40000;
  const int shk = (m < fdSeismeFin) ? random(-2, 3) : 0;
  for (int b = 0; b < 4; b++) cv.fillRect(0, b * 32, 320, 32, mel565(mel565(C(110, 180, 255), C(200, 225, 255), b * 60), C(8, 12, 40), nk));      // le ciel
  if (lum < 0.5f) for (int i = 0; i < 18; i++) cv.drawPixel(fdH(i, 320), fdH(i + 50, 110), C(255, 255, 230));
  { const int sx = 20 + (int)(ph * 280), sy = 100 - (int)(sinf(ph * 6.2832f) * 70); cv.fillCircle(sx, constrain(sy, 8, 120), 8, lum > 0.3f ? C(255, 235, 120) : C(235, 235, 210)); }
  cv.fillEllipse(80, 132, 120, 22, mel565(C(90, 130, 90), C(20, 30, 40), nk)); cv.fillEllipse(260, 134, 110, 18, mel565(C(100, 140, 95), C(20, 30, 40), nk));
  static const uint16_t SOL[4] = {0x5D4B, 0x9D0A, 0xB3A6, 0xEF7D}; cv.fillRect(0, 130, 320, 70, mel565(SOL[sea], C(15, 25, 20), nk * 6 / 10));
  if (fdEv == 2 && m < fdEvFin) cv.fillRect(0, 130, 320, 70, C(190, 160, 70));      // sécheresse
  const int n = constrain(FD.pop / 4 + 1, 1, 12); const int prog = (fondDuree() ? (int)min(100UL, (uint32_t)FD.t * 100UL / max(1UL, (unsigned long)fondDuree())) : 100);
  for (int i = 0; i < fdNTr && i < 12; i++) { cv.fillRect(fdTrX[i] - 1, fdTrY[i] - 7, 3, 7, C(90, 60, 30)); cv.fillCircle(fdTrX[i], fdTrY[i] - 10, 6, C(40, 130, 50)); }
  for (int i = 0; i < 5; i++) { const int x = 20 + fdH(i * 3 + 700, 280), y = 150 + fdH(i + 800, 40); cv.fillRect(x - 1, y - 6, 3, 6, C(90, 60, 30)); cv.fillCircle(x, y - 9, 5, C(50, 140, 60)); }
  if (A >= 4) for (int x = 8; x < 312; x += 8) cv.fillRect(x + shk, 130, 3, 9, C(120, 80, 45));      // palissade
  if (A >= 4) { cv.fillCircle(60, 170, 7, C(70, 70, 80)); cv.fillCircle(60, 170, 4, C(60, 120, 200)); }      // puits
  if (A >= 3) for (int c = 0; c < 4; c++) { const int x = 12 + c * 26; cv.fillRect(x, 176, 22, 14, (fdEv == 2 && m < fdEvFin) ? C(170, 150, 60) : C(90, 170, 70)); for (int l = 0; l < 3; l++) cv.drawFastHLine(x, 179 + l * 4, 22, C(60, 120, 50)); }
  if (A >= 5) { cv.drawLine(0, 172, 320, 176, C(150, 120, 80)); cv.drawLine(0, 173, 320, 177, C(150, 120, 80)); }      // routes
  if (A >= 7) for (int x = 0; x < 320; x += 6) cv.fillRect(x, 190, 3, 3, C(90, 70, 50)), cv.drawFastHLine(0, 189, 320, C(150, 150, 160));      // rails
  if (A >= 6) { cv.fillRect(250 + shk, 96, 30, 38, C(150, 150, 160)); for (int c = 0; c < 4; c++) cv.fillRect(250 + c * 8, 90, 5, 7, C(150, 150, 160)); cv.fillRect(262, 112, 6, 22, C(40, 40, 50)); cv.fillRect(8, 128, 304, 6, C(135, 135, 145)); for (int c = 0; c < 38; c++) cv.fillRect(8 + c * 8, 124, 4, 4, C(135, 135, 145)); for (int s = 0; s < 4; s++) { cv.fillRect(100 + s * 22, 150, 16, 4, s & 1 ? C(220, 80, 60) : C(240, 220, 90)); cv.fillRect(102 + s * 22, 154, 2, 8, C(100, 70, 40)); } cv.fillTriangle(24, 140, 56, 140, 40, 128, C(220, 220, 225)); cv.fillRect(26, 140, 28, 10, C(225, 225, 230)); }
  if (A >= 7) for (int f = 0; f < 3; f++) { const int x = 40 + f * 100; cv.fillRect(x, 118, 30, 18, C(150, 70, 55)); cv.fillRect(x + 22, 96, 5, 22, C(100, 50, 40)); for (int s = 0; s < 4; s++) cv.fillCircle(x + 24 + (int)(sinf(m / 500.0f + s + f) * 3), 92 - s * 8 - (int)((m / 80 + s * 20) % 20), 3 + s, mel565(C(190, 190, 195), C(90, 90, 100), s * 50)); }
  if (A >= 1 && A < 6) { const int fx = 160; for (int k = 0; k < 4; k++) cv.fillTriangle(fx - 5 + k, 168, fx + 5 - k, 168, fx + (int)(sinf(m / 90.0f + k) * 2), 154 - k * 3 - (int)((m / 70 + k) % 3), k < 2 ? C(255, 120, 30) : C(255, 220, 80)); cv.fillCircle(fx, 168, 12, mel565(C(255, 150, 40), C(0, 0, 0), 230)); cv.drawFastHLine(fx - 8, 169, 16, C(90, 60, 40)); }
  if (A >= 2) { const int nb = (A >= 8 ? 10 : n); for (int i = 0; i < nb; i++) { const int cur = (A == 2 || (A >= 4 && i * 100 / max(1, nb) < prog)) ? 1 : 1; (void)cur; const int x = 16 + fdH(i * 7 + FD.civ * 13, 290), y = 146 + fdH(i * 11 + 3, 36); if (i * 100 / max(1, nb) <= prog + 30 || A > 2) fdBat(i, x + shk, y, A <= 2 ? 1 : (A == 3 ? 1 : (A <= 4 ? 2 : (A <= 6 ? 3 : 4))), i & 1 ? C(110, 125, 160) : C(140, 150, 180)); } }
  if (A >= 8) for (int c = 0; c < 3; c++) { const int x = (int)((m / 12 + c * 110) % 340) - 10; cv.fillRect(x, 181 + c, 10, 4, c == 1 ? C(220, 60, 50) : C(60, 120, 220)); cv.fillRect(x + 2, 179 + c, 5, 3, C(190, 220, 255)); }
  if (A == 9 || lancement) { const int base = lancement ? 7000 : 0; int ry = 120 - (lancement ? (int)((m - fdLancT) * 90 / 1000) : (prog > 85 ? (int)((prog - 85) * 8) : 0)); const int rx = 160; cv.fillRect(rx - 20, 176, 40, 6, C(110, 110, 120)); cv.fillRoundRect(rx - 6, ry, 12, 50, 5, C(235, 235, 240)); cv.fillTriangle(rx - 6, ry + 6, rx + 6, ry + 6, rx, ry - 10, C(220, 60, 60)); cv.fillTriangle(rx - 6, ry + 40, rx - 14, ry + 54, rx - 6, ry + 54, C(220, 60, 60)); cv.fillTriangle(rx + 6, ry + 40, rx + 14, ry + 54, rx + 6, ry + 54, C(220, 60, 60)); cv.fillCircle(rx, ry + 18, 3, C(120, 200, 255)); if (lancement || prog > 85) for (int k = 0; k < 5; k++) cv.fillCircle(rx + random(-4, 5), ry + 56 + k * 5, 6 - k, k < 2 ? C(255, 220, 80) : C(255, 120, 40)); (void)base; }
  if (A >= 1 && m < fdIncFin) for (int k = 0; k < 6; k++) cv.fillTriangle(fdIncX - 10 + k * 4, 170, fdIncX - 6 + k * 4, 170, fdIncX - 8 + k * 4 + (int)(sinf(m / 70.0f + k) * 2), 152 - (int)((m / 60 + k * 3) % 9), k & 1 ? C(255, 210, 60) : C(255, 90, 20));
  // les bonshommes
  const int np = min((int)FD.pop, 48); const bool genou = (FD.mem == 1 && m < fdMemT), fuite = (FD.mem == 2 && m < fdMemT);
  if (!fdPn[0] || fdPn[0] > m + 100000) for (int i = 0; i < 48; i++) { fdPx[i] = 20 + fdH(i * 5, 280); fdPy[i] = 142 + fdH(i * 3 + 9, 46); fdPv[i] = (fdH(i, 5) - 2) * 6.0f; fdPt[i] = fdH(i, 3); fdPn[i] = m + 500 + fdH(i, 2000); }
  for (int i = 0; i < np; i++) {
    if (m > fdPn[i]) { fdPn[i] = m + 1000 + random(2500); fdPv[i] = (random(7) - 3) * 7.0f; fdPt[i] = random(3); if (genou) fdPv[i] = (160 - fdPx[i]) * 0.2f; else if (fuite) fdPv[i] = (fdPx[i] < 160 ? -40.0f : 40.0f); }
    if (lum > 0.25f || fuite) fdPx[i] += fdPv[i] * dt; if (fdPx[i] < 6) { fdPx[i] = 6; fdPv[i] = fabsf(fdPv[i]); } if (fdPx[i] > 314) { fdPx[i] = 314; fdPv[i] = -fabsf(fdPv[i]); }
    const int x = (int)fdPx[i] + shk, y = (int)fdPy[i], k = genou ? 3 : 0;
    cv.fillRect(x, y - 5 + k, 2, 3, i % 3 == 0 ? C(220, 80, 70) : (i % 3 == 1 ? C(80, 120, 220) : C(240, 200, 90))); cv.fillRect(x, y - 7 + k, 2, 2, C(255, 220, 180)); cv.drawPixel(x, y - 2, C(60, 40, 30)); cv.drawPixel(x + 1, y - 2, C(60, 40, 30));
    if (A >= 2 && fdPt[i] == 1 && (m / 200 + i) % 3 == 0) cv.drawPixel(x + 3, y - 8, C(255, 230, 90));      // il construit
  }
  // météo, événements
  if (fdEv == 1 && m < fdEvFin) { for (int i = 0; i < 40; i++) cv.drawLine((i * 29 + m / 6) % 320, (i * 17 + m / 3) % 130, (i * 29 + m / 6) % 320 - 2, (i * 17 + m / 3) % 130 + 6, C(150, 180, 255)); if ((m / 300) % 7 == 0) cv.fillRect(0, 22, 320, 110, C(255, 255, 255)); }
  if (m < fdPluieFin) for (int i = 0; i < 26; i++) { const int x = fdPluieX - 40 + (i * 7) % 80, y = 30 + (i * 13 + m / 4) % 110; cv.drawLine(x, y, x - 1, y + 5, C(130, 170, 255)); }
  if (fdEv == 3 && m < fdEvFin) cv.fillRect(0, 22, 320, 178, mel565(C(0, 0, 0), C(120, 200, 80), 245));
  if (fdEv == 4 && m < fdEvFin) for (int i = 0; i < 6; i++) { cv.fillRect(80 + i * 4, 150, 2, 6, C(200, 50, 50)); cv.fillRect(220 - i * 4, 150, 2, 6, C(60, 80, 200)); cv.drawPixel(150 + random(20), 148 + random(6), C(255, 230, 90)); }
  if (fdEv == 5 && m < fdEvFin) { cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 230, 90)); cv.drawString("?!", 160, 60); cv.setTextDatum(top_left); }
  if (nk > 140) { cv.fillRect(0, 22, 320, 178, mel565(C(0, 0, 0), C(0, 0, 30), 255)); }
  // la vitre du Savant : parfois ils l'aperçoivent
  { const uint32_t bk = m / 90000; const uint32_t ps = m % 90000; if (bk != fdSavBucket && ps < 400) { fdSavBucket = bk; fdSavTxt = (FD.mem == 1) ? 0 : (FD.mem == 2 ? 1 : random(2)); fondNote(fdSavTxt == 0 ? "Ils ont aperçu le Savant : un dieu !" : "Ils ont aperçu le Savant : un monstre !"); }
    if (ps < 6000) { cv.fillRect(268, 26, 44, 44, C(70, 50, 40)); cv.fillRect(271, 29, 38, 38, C(150, 200, 230)); cv.fillCircle(290, 50, 10, C(250, 215, 190)); cv.fillCircle(290, 44, 11, C(240, 240, 250)); cv.fillCircle(286, 50, 3, C(255, 255, 255)); cv.fillCircle(294, 50, 3, C(255, 255, 255)); cv.drawCircle(286, 50, 3, C(30, 30, 40)); cv.drawCircle(294, 50, 3, C(30, 30, 40)); if (fdSavTxt == 0) cv.drawCircle(290, 38, 14, C(255, 235, 120)); else cv.fillRect(285, 49, 3, 2, C(220, 30, 30)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(fdSavTxt == 0 ? "Un dieu !" : "Un monstre !", 290, 72); cv.setTextDatum(top_left); } }
  // en-tête et boutons
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(String("Âge : ") + FD_AGE[A] + "   Pop " + FD.pop + "   Civ " + FD.civ, 4, 3);
  { String s; if (FD.vit >= 3) s = "En pause"; else if (A >= 9) s = String("Départ dans ") + dureeTexte(max(1UL, (unsigned long)((fondDuree() > FD.t ? fondDuree() - FD.t : 1) / 60))); else { const uint32_t dA = A == 0 ? fondDuree() / 10 : fondDuree(); s = String(A == 0 ? "Premier feu dans " : "Prochaine découverte : ") + dureeTexte(max(1UL, (unsigned long)((dA > FD.t ? dA - FD.t : 1) / 60))); } cv.setTextColor(C(255, 235, 150)); cv.drawString(s, 4, 17); }
  if (A == 0) { cv.setTextDatum(top_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Touche le sol : allume le premier feu", 160, 60); cv.setTextDatum(top_left); }
  cv.fillRoundRect(6, 150, 78, 22, 8, C(40, 60, 110)); cv.drawRoundRect(6, 150, 78, 22, 8, C(255, 230, 120)); cv.fillRoundRect(88, 150, 62, 22, 8, C(90, 60, 100)); cv.drawRoundRect(88, 150, 62, 22, 8, C(255, 230, 120));
  cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(FD_VIT[FD.vit], 45, 161); cv.drawString("Histoire", 119, 161); cv.setTextDatum(top_left);
  dessinerBarre(); composerGlisse(); pointsPieces(); pousserAccueil();
}
void fondToucher(const m5::touch_detail_t& tt) {
  static bool arme = false; static int sx = 0, sy = 0; static uint32_t st = 0;
  const int x = tt.x, y = tt.y; const uint32_t m = millis();
  if (tt.wasPressed()) {
    if (y >= 204) { int b = constrain((x - 4) / 106, 0, 2); if (b == 1 && x >= 161) { pageRetourPerso = 24; page = 24; bip(700, 40); } else actionBarre(b); return; }
    if (x >= 6 && x < 84 && y >= 150 && y < 172) { FD.vit = (FD.vit + 1) % 4; fdSale = true; fondSauver(); bip(800, 30); return; }
    if (x >= 88 && x < 150 && y >= 150 && y < 172) { page = 41; bip(700, 40); return; }
    arme = true; sx = x; sy = y; st = m;
  }
  if (arme && tt.isPressed()) { const int dx = x - sx, dy = y - sy; if (abs(dx) >= 70 && abs(dy) < 35 && m - st < 450) { arme = false; changerPieceGlisse(dx < 0 ? 1 : -1); return; } if (m - st >= 450) arme = false; }
  if (arme && tt.wasReleased()) { arme = false; if (abs(x - sx) < 20 && abs(y - sy) < 20 && m - st < 500 && y > 24 && y < 204) fondDieu(x, y); }
}
void dessinerFondHistoire() {      // page 41 : l'histoire des Fondateurs, âge par âge
  cadrePage("Histoire des Fondateurs"); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  cv.setTextColor(C(255, 235, 150)); cv.drawString(String("Civilisation ") + FD.civ + "   Pop " + FD.pop + "   Séismes " + FD.quakes + (FD.mem == 1 ? "   Ils te vénèrent" : (FD.mem == 2 ? "   Ils te craignent" : "")), 8, 28);
  for (int a = 1; a < 10; a++) { const bool ok = (FD.age >= a) || (FD.hist & (1 << a)); cv.setTextColor(ok ? C(120, 255, 150) : C(110, 115, 150)); cv.drawString(String(ok ? "+ " : "- ") + FD_AGE[a] + (ok ? String(" : ") + FD_TXT[a] : String("")), 8, 44 + (a - 1) * 15); }
  cv.setTextColor(C(200, 205, 240)); cv.drawString(String("Vitesse : ") + FD_VIT[FD.vit] + "  (touche pour changer)", 8, 184);
  boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void toucherFondHistoire(int x, int y, bool clic) { if (!clic) return; if (y >= 206 && x < 104) { page = 0; bip(700, 40); } else if (y >= 178 && y < 204) { FD.vit = (FD.vit + 1) % 4; fdSale = true; fondSauver(); bip(800, 30); } }
