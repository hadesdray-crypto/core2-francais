// telecommande.h : 3.1.82 - mode « Télécommande » : le personnage vit sur l'écran LED 32 x 32, le Core2 devient une télécommande.
// Inclus après ecran_led.h et après les actions du Core2 (nourrir, caresser...).
void nourrir(); void caresser(); void reveillerEcran();      // définis plus loin dans le programme principal

namespace led {
// ---------------------------------------------------------------- côté écran LED : le personnage, la physique, trois mini-jeux
inline float tcX = 16, tcY = 22, tcVx = 0, tcVy = 0;      // position du centre du personnage et vitesse (points et points par seconde)
inline float tcDirX = 0, tcDirY = 0;                      // croix tenue par le doigt (-1 à 1)
inline float tcGx = 0, tcGy = 18;                         // pesanteur (points par seconde au carré), selon l'inclinaison du Core2
inline uint8_t tcJeu = 0, tcPhase = 0;                    // jeu : 0 libre, 1 attrape, 2 esquive, 3 course ; phase : 0 on joue, 1 fin
inline int tcScore = 0, tcVies = 3, tcModeAvant = MO_INFOS;
inline uint32_t tcDernier = 0, tcT0 = 0, tcFinPhase = 0, tcEvFin = 0, tcInvuln = 0, tcProchain = 0, tcSouffleFin = 0, tcPommeFin = 0;
inline int tcEv = 0; inline bool tcDort = false, tcSol = false, tcRecord = false; inline float tcPommeY = 0, tcPommeX = 0, tcChute = 0;
inline uint32_t tcMeilleur[4] = {0, 0, 0, 0};
struct TcObj { float x, y, v; uint8_t t; bool a; };
inline TcObj tcObj[6];

inline void tcEvenement(int e, uint32_t ms) { tcEv = e; tcEvFin = millis() + ms; }
inline void telecoEntrer() {
  if (!tcActif) tcModeAvant = (mode == MO_TELECO) ? MO_INFOS : mode;
  tcActif = true; tcX = 16; tcY = 20; tcVx = tcVy = 0; tcDirX = tcDirY = 0; tcJeu = 0; tcPhase = 0; tcDort = false; tcEv = 0; tcDernier = 0; tcPommeFin = 0;
  for (int i = 1; i <= 3; i++) { char k[8]; snprintf(k, sizeof(k), "tcs%d", i); tcMeilleur[i] = prefs.getUInt(k, 0); }
  ssActif = false; gifActif = false;
  voulerOui(); if (etat != LE_CONNECTE) reprendre(); else activer();
  fixerMode(MO_TELECO); rafraichir = true;
}
inline void telecoQuitter() {
  if (!tcActif) return;
  tcActif = false; tcDirX = tcDirY = 0;
  if (mode == MO_TELECO) fixerMode(tcModeAvant == MO_TELECO ? MO_INFOS : tcModeAvant);
}
inline bool telecoAuSol() { return tcSol; }
inline void telecoSaut() {
  if (tcDort) { tcDort = false; return; }
  if (tcJeu == 3) { if (tcSol) { tcVy = -48; tcSol = false; ::jouer(S_GRAVITE); ::vibrer(25); } return; }
  if (tcSol || tcJeu == 0) { tcVy = -46; tcSol = false; ::jouer(S_GRAVITE); ::vibrer(25); }
}
inline void telecoPousse(float dx, float dy) {      // glisser le doigt : le personnage est poussé
  if (tcDort) tcDort = false;
  tcVx += dx * 0.55f; tcVy += dy * 0.55f;
  if (tcVx > 70) tcVx = 70; if (tcVx < -70) tcVx = -70; if (tcVy > 70) tcVy = 70; if (tcVy < -70) tcVy = -70;
}
inline void telecoSecoue() {      // le Core2 est secoué : il est secoué aussi
  if (tcJeu == 3) { telecoSaut(); return; }
  tcDort = false; tcVx = (random(2) ? 1 : -1) * (30 + random(25)); tcVy = -(28 + random(20)); tcSol = false; tcEvenement(EVL_SECOUSSE, 2200); ::vibrer(120);
}
inline void telecoSouffle() {      // souffle ou voix dans le micro : il réagit
  const uint32_t m = millis(); if ((int32_t)(m - tcSouffleFin) < 0) return; tcSouffleFin = m + 1400;
  if (tcDort) tcDort = false;
  tcVy -= 16; tcVx += (random(2) ? 1 : -1) * 14; tcEvenement(EVL_BRUIT, 1400);
}
inline void telecoNourrir() { tcPommeX = tcX; tcPommeY = 0; tcPommeFin = millis() + 3000; tcDort = false; }
inline void telecoCaresse() { tcDort = false; tcEvenement(EVL_CARESSE, 2200); }
inline void telecoDormir() { tcDort = !tcDort; if (tcDort) { tcVx = 0; tcDirX = 0; } }
inline void tcDemarrerJeu(int j) {
  tcJeu = (uint8_t)j; tcPhase = 0; tcScore = 0; tcVies = 3; tcT0 = millis(); tcProchain = millis() + 700; tcInvuln = 0; tcRecord = false; tcDort = false;
  for (auto& o : tcObj) o.a = false;
  if (j == 1 || j == 3) { tcY = 24; tcVy = 0; tcSol = true; }
  if (j == 3) { tcX = 9; tcVies = 1; }
}
inline void telecoJeuSuivant() { const int j = (tcJeu + 1) % 4; if (j == 0) { tcJeu = 0; tcPhase = 0; for (auto& o : tcObj) o.a = false; } else tcDemarrerJeu(j); }
inline const char* telecoNomJeu() { static const char* const N[4] = {"Libre", "Attrape", "Esquive", "Course"}; return N[tcJeu & 3]; }
inline void tcFinDeJeu() {
  tcPhase = 1; tcFinPhase = millis() + 3600; const int j = tcJeu;
  tcRecord = (uint32_t)tcScore > tcMeilleur[j];
  if (tcRecord) { tcMeilleur[j] = (uint32_t)tcScore; char k[8]; snprintf(k, sizeof(k), "tcs%d", j); prefs.putUInt(k, (uint32_t)tcScore); }
  noterScore(8 + j, tcScore, false); gagner(tcScore / 3);
  tcEvenement(tcScore >= 8 ? EVL_VICTOIRE : EVL_AUCUN, 3000); ::jouer(tcScore >= 8 ? S_RIRE : S_PILE); ::vibrer(150);
}

// ---- dessin des quatre personnages (environ 13 points de large)
inline void tcSprite(int forme, int X, int Y, int hum, int ev, uint32_t ms, uint32_t c) {
  const int oe = oeilDe(hum, ev, ms); const uint32_t clair = melange(c, 0xFFFFFF, 0.45f); const bool joie = (hum == HU_CONTENT || ev == EVL_CARESSE || ev == EVL_NOURRI || ev == EVL_VICTOIRE);
  switch (forme) {
    case 1: {      // Enclume : une enclume qui a du caractère
      const uint32_t g1 = melange(c, LED_RVB(110, 112, 125), 0.6f), g2 = melange(c, LED_RVB(70, 72, 85), 0.6f);
      rect(X - 5, Y + 3, 10, 3, g2); rect(X - 3, Y, 6, 3, g2); rect(X - 6, Y - 4, 12, 4, g1); px(X - 7, Y - 3, g1); px(X - 8, Y - 3, g1); px(X + 6, Y - 3, g1);
      rect(X - 5, Y - 4, 10, 1, clair);
      yeux(X - 3, X + 1, Y - 3, oe == 0 ? 0 : oe);
      if (joie) { px(X - 1, Y - 1, 0xFFFFFF); px(X, Y - 1, 0xFFFFFF); }
      break; }
    case 2: {      // Savant fou : cheveux dressés, lunettes, blouse
      ellipse(X, Y, 5.0f, 4.6f, c); rect(X - 4, Y + 4, 8, 3, 0xE8EEF8); px(X - 1, Y + 4, LED_RVB(200, 60, 60));
      for (int i = -4; i <= 4; i += 2) { const int h = 2 + (((ms / 160u) + (uint32_t)(i + 4)) % 3u == 0 ? 1 : 0); for (int j = 0; j < h; j++) px(X + i, Y - 5 - j, 0xF0F0F0); }
      yeux(X - 3, X + 1, Y - 1, oe);
      for (int i = 0; i < 4; i++) { px(X - 4 + i, Y - 2, 0xDDE6FF); px(X - 4 + i, Y + 1, 0xDDE6FF); px(X + i, Y - 2, 0xDDE6FF); px(X + i, Y + 1, 0xDDE6FF); }
      px(X - 4, Y - 1, 0xDDE6FF); px(X - 4, Y, 0xDDE6FF); px(X + 3, Y - 1, 0xDDE6FF); px(X + 3, Y, 0xDDE6FF);
      if (joie) { px(X - 1, Y + 3, 0xFFFFFF); px(X, Y + 3, 0xFFFFFF); px(X + 1, Y + 3, 0xFFFFFF); }
      break; }
    case 3: {      // Nano : un nuage de grains qui tourne autour d'un cœur
      const float t = ms / 700.0f;
      for (int i = 0; i < 20; i++) { const float a = i * 0.62f + t * (1.0f + (i % 3) * 0.25f); const float r = 3.6f + 2.6f * sinf(t * 1.7f + i) + (i % 4) * 0.5f;
        px(X + (int)lroundf(cosf(a) * r * 1.25f), Y + (int)lroundf(sinf(a) * r), (i % 3) ? c : clair); }
      rect(X - 2, Y - 2, 4, 4, c); px(X - 2, Y - 2, clair);
      px(X - 2, Y - 1, oe == 1 ? c : 0xFFFFFF); px(X + 1, Y - 1, oe == 1 ? c : 0xFFFFFF);
      if (joie) { px(X - 1, Y + 1, 0xFFFFFF); px(X, Y + 1, 0xFFFFFF); }
      break; }
    default: {      // Bulle : une bulle ronde avec deux petites mains
      ellipse(X, Y, 6.0f, 5.6f, c); ellipse(X - 2, Y - 3, 2.0f, 1.3f, clair);
      const int mh = joie ? -3 : 1; rect(X - 8, Y + mh, 2, 3, c); rect(X + 6, Y + mh, 2, 3, c);
      yeux(X - 3, X + 1, Y - 2, oe);
      if (joie) { px(X - 2, Y + 2, 0xFFFFFF); px(X - 1, Y + 3, 0xFFFFFF); px(X, Y + 3, 0xFFFFFF); px(X + 1, Y + 2, 0xFFFFFF); }
      break; }
  }
}
inline void tcFond(int jeu, uint32_t ms) {
  degrade(LED_RVB(3, 5, 20), LED_RVB(14, 16, 40), 0, 30);
  for (int i = 0; i < 7; i++) px((i * 13 + 4) & 31, (i * 7 + 2) % 18, ((ms / 400u + (uint32_t)i) % 5u == 0) ? 0xFFFFFF : LED_RVB(90, 100, 150));
  rect(0, 30, 32, 2, jeu == 3 ? LED_RVB(90, 70, 40) : LED_RVB(34, 60, 44));
}
inline void tcJauges() {      // deux fines barres sur les bords : joie (jaune, à gauche) et faim (orange, à droite)
  const int j = (int)(P.joie * 0.28f), f = (int)(P.faim * 0.28f);
  for (int i = 0; i < j; i++) px(0, 29 - i, LED_RVB(240, 210, 60)); for (int i = 0; i < f; i++) px(31, 29 - i, LED_RVB(240, 120, 40));
}
inline void tcVies3() { for (int i = 0; i < tcVies; i++) rect(1 + i * 4, 1, 3, 2, LED_RVB(255, 60, 90)); }
inline void tcScoreHaut() { char b[8]; snprintf(b, sizeof(b), "%d", tcScore > 999 ? 999 : tcScore); texte(32 - largTexte(b, 1) - 1, 1, b, 1, LED_RVB(255, 255, 255)); }

inline void telecoRendre(uint32_t m) {
  float dt = tcDernier ? (float)(m - tcDernier) / 1000.0f : 0.04f; tcDernier = m; if (dt > 0.08f) dt = 0.08f; if (dt < 0.001f) dt = 0.001f;
  if (tcEv != EVL_AUCUN && (int32_t)(m - tcEvFin) > 0) tcEv = EVL_AUCUN;
  const int forme = FA.forme; const uint32_t c = LED_RVB(FA.r, FA.g, FA.b); int hum = humeurActuelle(); if (tcDort) hum = HU_SOMMEIL;
  // ---- jeux : fin de partie, puis retour au mode libre
  if (tcPhase == 1) {
    if ((int32_t)(m - tcFinPhase) > 0) { tcJeu = 0; tcPhase = 0; tcSol = false; }
    else {
      effacer(0); texteCentre(2, tcRecord ? "RECORD" : "SCORE", 1, tcRecord ? LED_RVB(120, 255, 120) : LED_RVB(255, 200, 60));
      char b[12]; snprintf(b, sizeof(b), "%d", tcScore > 9999 ? 9999 : tcScore); const int ech = largTexte(b, 2) <= 32 ? 2 : 1; texteCentre(ech == 2 ? 11 : 15, b, ech, 0xFFFFFF);
      tcSprite(forme, 16 + (int)(3 * sinf(m / 200.0f)), 25, (tcScore >= 8 || tcRecord) ? HU_CONTENT : HU_TRISTE, tcEv, m, c); return;
    }
  }
  // ---- commandes : la croix, la pesanteur
  const float gX = tcGx, gY = tcGy;
  if (tcJeu == 0) {
    if (!tcDort) { tcVx += (tcDirX * 110.0f + gX) * dt; tcVy += (gY + tcDirY * 60.0f) * dt; }
    else { tcVy += 60.0f * dt; tcVx *= 0.9f; }
    tcVx *= (1.0f - 1.3f * dt); tcVy *= (1.0f - 0.25f * dt);
    tcX += tcVx * dt; tcY += tcVy * dt;
    const float xm = 8.5f, xM = 23.5f, ym = 8.0f, yM = 24.0f;
    if (tcX < xm) { tcX = xm; tcVx = -tcVx * 0.5f; } if (tcX > xM) { tcX = xM; tcVx = -tcVx * 0.5f; }
    if (tcY < ym) { tcY = ym; tcVy = -tcVy * 0.4f; }
    tcSol = false;
    if (tcY >= yM) { tcY = yM; if (tcVy > 34) { ::vibrer(50); ::jouer(S_CHOC); if (tcVy > 55) tcEvenement(EVL_SECOUSSE, 900); } tcVy = (tcVy > 14) ? -tcVy * 0.35f : 0; tcSol = true; if (tcVy > -4) tcVy = 0; tcVx *= (1.0f - 4.0f * dt); }
  } else if (tcJeu == 3) {      // course : il reste à gauche, saute les obstacles
    tcVy += 150.0f * dt; tcY += tcVy * dt; tcSol = false; if (tcY >= 24) { tcY = 24; tcVy = 0; tcSol = true; } tcX = 9;
  } else {      // attrape, esquive : il court de gauche à droite en bas
    tcVx += (tcDirX * 220.0f + gX * 1.5f) * dt; tcVx *= (1.0f - 4.0f * dt); tcX += tcVx * dt; tcY = 24; tcSol = true;
    if (tcX < 8.5f) { tcX = 8.5f; tcVx = 0; } if (tcX > 23.5f) { tcX = 23.5f; tcVx = 0; }
  }
  // ---- jeux : objets
  if (tcJeu >= 1 && tcPhase == 0) {
    const float el = (float)(m - tcT0) / 1000.0f;
    if ((int32_t)(m - tcProchain) >= 0) {
      for (auto& o : tcObj) if (!o.a) {
        o.a = true; o.t = (uint8_t)random(2);
        if (tcJeu == 1) { o.x = (float)(4 + random(24)); o.y = 0; o.v = 13.0f + tcScore * 0.7f + random(8); tcProchain = m + (uint32_t)max(380.0f, 950.0f - tcScore * 22.0f); }
        else if (tcJeu == 2) { o.x = (float)(4 + random(24)); o.y = 0; o.v = 17.0f + el * 0.7f + random(10); tcProchain = m + (uint32_t)max(260.0f, 700.0f - el * 8.0f); }
        else { o.x = 33; o.y = 27; o.v = 20.0f + el * 0.5f + (tcScore > 20 ? 6 : 0); o.t = (uint8_t)random(2); tcProchain = m + (uint32_t)(max(0.62f, 1.45f - el * 0.015f) * 1000.0f) + (uint32_t)random(500); }
        break; }
    }
    for (auto& o : tcObj) if (o.a) {
      if (tcJeu == 3) o.x -= o.v * dt; else o.y += o.v * dt;
      if (tcJeu == 1) {
        if (fabsf(o.x - tcX) < 7 && o.y > tcY - 7 && o.y < tcY + 3) { o.a = false; tcScore++; ::bip(900 + (tcScore % 5) * 90, 40); ::vibrer(20); tcEvenement(EVL_NOURRI, 600); }
        else if (o.y > 31) { o.a = false; if (--tcVies <= 0) { tcFinDeJeu(); break; } ::bip(200, 80); }
      } else if (tcJeu == 2) {
        if ((int32_t)(m - tcInvuln) > 0 && fabsf(o.x - tcX) < 5 && o.y > tcY - 6 && o.y < tcY + 5) { o.a = false; tcInvuln = m + 1100; ::vibrer(80); ::jouer(S_CHOC); if (--tcVies <= 0) { tcFinDeJeu(); break; } tcEvenement(EVL_SECOUSSE, 800); }
        else if (o.y > 31) { o.a = false; tcScore++; }
      } else {
        const int h = o.t ? 5 : 3;
        if (o.x > 5 && o.x < 13 && tcY > 30 - h - 6.5f) { tcFinDeJeu(); ::vibrer(120); ::jouer(S_CHOC); break; }
        if (o.x < -3) { o.a = false; tcScore++; }
      }
    }
  }
  if (tcPhase == 1) return;      // la partie vient de se finir : l'écran de score est dessiné à l'image suivante
  // ---- dessin
  tcFond(tcJeu, m);
  for (auto& o : tcObj) if (o.a) {
    const int ox = (int)lroundf(o.x), oy = (int)lroundf(o.y);
    if (tcJeu == 1) { const uint32_t cc = o.t ? LED_RVB(255, 220, 60) : LED_RVB(255, 90, 130); rect(ox - 1, oy - 1, 3, 3, cc); px(ox, oy - 2, 0xFFFFFF); }
    else if (tcJeu == 2) { rect(ox - 1, oy - 1, 3, 3, LED_RVB(150, 150, 165)); px(ox - 1, oy - 1, LED_RVB(210, 210, 225)); px(ox + 1, oy + 1, LED_RVB(90, 90, 105)); }
    else { const int h = o.t ? 5 : 3; rect(ox, 30 - h, 3, h, LED_RVB(60, 190, 80)); px(ox + 1, 30 - h, LED_RVB(140, 255, 150)); if (o.t) { px(ox - 1, 27, LED_RVB(60, 190, 80)); px(ox + 3, 26, LED_RVB(60, 190, 80)); } }
  }
  if (tcPommeFin && (int32_t)(m - tcPommeFin) < 0) {      // la pomme tombe vers sa bouche
    tcPommeY += 38.0f * dt; const int ax = (int)lroundf(tcPommeX), ay = (int)lroundf(tcPommeY);
    if (tcPommeY >= tcY - 5) { tcPommeFin = 0; tcEvenement(EVL_NOURRI, 1800); }
    else { rect(ax - 1, ay, 3, 3, LED_RVB(235, 50, 50)); px(ax, ay - 1, LED_RVB(60, 200, 60)); }
  }
  int sx = (int)lroundf(tcX), sy = (int)lroundf(tcY);
  if (tcSol && fabsf(tcVx) > 6.0f && tcJeu != 3) sy += (int)((m / 90u) & 1u); else if (tcJeu == 3 && tcSol) sy += (int)((m / 110u) & 1u);
  if (tcJeu == 2 && (int32_t)(m - tcInvuln) < 0 && ((m / 90u) & 1u)) { /* clignote quand il est touché */ }
  else tcSprite(forme, sx, sy, hum, tcEv, m, c);
  if (tcJeu == 0) { tcJauges(); if (tcDort) { static const char* const zz[3] = {"###", ".#.", "###"}; motif(23, 2 + (int)((m / 500u) & 1u), zz, 3, LED_RVB(150, 180, 255)); } decorsHumeur(hum, tcEv, (int)((m / 500u) & 1u)); }
  else { tcScoreHaut(); if (tcJeu != 3) tcVies3(); }
}

// ---------------------------------------------------------------- côté Core2 : la télécommande (page 51)
inline int tcBoutonSous(int x, int y) {      // numéro du bouton touché, ou -1
  if (x >= 57 && x < 111 && y >= 42 && y < 94) return 0;      // haut
  if (x >= 57 && x < 111 && y >= 146 && y < 198) return 1;    // bas
  if (x >= 3 && x < 57 && y >= 94 && y < 146) return 2;       // gauche
  if (x >= 111 && x < 165 && y >= 94 && y < 146) return 3;    // droite
  for (int i = 0; i < 6; i++) { const int bx = 172 + (i % 2) * 74, by = 42 + (i / 2) * 48; if (x >= bx && x < bx + 70 && y >= by && y < by + 44) return 4 + i; }
  return -1;
}
}  // namespace led

// ---- côté Core2 : état, page, gestes
static const int PAGE_TELECO = 51;
static int tcPageAvant = 0; static int tcTenu = -1; static bool tcGlisse = false; static int tcPx = 0, tcPy = 0; static uint32_t tcLumFin = 0, tcSecVu = 0, tcMsgFin = 0; static char tcMsg[40] = "";
void telecoOuvrir() {
  tcPageAvant = (page == PAGE_TELECO) ? 0 : page; if (tcPageAvant != 0 && tcPageAvant != 36) tcPageAvant = 0;
  page = PAGE_TELECO; tcTenu = -1; tcGlisse = false; tcSecVu = dernierSecouement; tcMsg[0] = 0;
  led::telecoEntrer(); if (veille) reveillerEcran();
  M5.Display.setBrightness(28); tcLumFin = millis() + 1500; bip(700, 40);
}
void telecoSortir() {
  led::telecoQuitter();
  if (page == PAGE_TELECO) page = tcPageAvant;
  M5.Display.setBrightness((uint8_t)R.luminosite); tcLumFin = 0; tcTenu = -1;
}
static void telecoMsg(const char* t) { snprintf(tcMsg, sizeof(tcMsg), "%s", t); tcMsgFin = millis() + 2500; }
void telecoTick() {      // chaque tour de boucle : gestes (inclinaison, secousse, souffle) et sécurité
  if (!led::tcActif) return;
  if (page != PAGE_TELECO || led::mode != led::MO_TELECO) { telecoSortir(); return; }      // on a quitté la page ou le téléphone a repris l'écran LED : retour normal
  const uint32_t m = millis();
  led::tcGx = constrain(-ax * 95.0f, -80.0f, 80.0f); led::tcGy = constrain(16.0f + ay * 95.0f, -80.0f, 110.0f);
  if (dernierSecouement != tcSecVu) { tcSecVu = dernierSecouement; led::telecoSecoue(); }
  if (W.niveauSon > 3200.0f) led::telecoSouffle();
  if (!veille && (int32_t)(m - tcLumFin) > 0) { tcLumFin = m + 1000; M5.Display.setBrightness(28); }      // lumière basse pour la pile
}
void telecoDessiner() {
  cv.fillScreen(C(0, 0, 0));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(170, 180, 210)); cv.drawString("Télécommande", 6, 4);
  const bool co = (led::etat == led::LE_CONNECTE);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(co ? C(90, 220, 120) : C(255, 170, 90)); cv.drawString(co ? "écran LED connecté" : "écran LED : connexion...", 150, 8);
  cv.setTextColor(C(150, 160, 190)); cv.drawString("Faim", 6, 26); cv.drawString("Joie", 170, 26);
  cv.fillRect(36, 28, 120, 8, C(30, 30, 40)); cv.fillRect(36, 28, (int)(1.2f * constrain(P.faim, 0.0f, 100.0f)), 8, C(220, 120, 50));
  cv.fillRect(200, 28, 114, 8, C(30, 30, 40)); cv.fillRect(200, 28, (int)(1.14f * constrain(P.joie, 0.0f, 100.0f)), 8, C(220, 200, 60));
  auto bouton = [&](int x, int y, int w, int h, const char* t, uint16_t f, bool tenu) {
    cv.fillRoundRect(x, y, w, h, 8, tenu ? C(120, 130, 190) : f); cv.drawRoundRect(x, y, w, h, 8, C(90, 100, 140));
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(235, 238, 255)); cv.drawString(t, x + w / 2, y + h / 2); cv.setTextDatum(top_left); };
  const uint16_t fc = C(28, 32, 56);
  bouton(57, 42, 54, 52, "^", fc, tcTenu == 0); bouton(57, 146, 54, 52, "v", fc, tcTenu == 1); bouton(3, 94, 54, 52, "<", fc, tcTenu == 2); bouton(111, 94, 54, 52, ">", fc, tcTenu == 3);
  cv.fillCircle(84, 120, 6, C(40, 44, 70));
  static const char* const NB[6] = {"Caresser", "Nourrir", "Jouer", "Dormir", "Perso", "Quitter"};
  const uint16_t cb[6] = {C(90, 40, 70), C(90, 60, 30), C(30, 70, 60), C(40, 40, 90), C(60, 50, 90), C(110, 30, 30)};
  for (int i = 0; i < 6; i++) { char t[20]; if (i == 3 && led::tcDort) snprintf(t, sizeof(t), "Réveil"); else snprintf(t, sizeof(t), "%s", NB[i]); bouton(172 + (i % 2) * 74, 42 + (i / 2) * 48, 70, 44, t, cb[i], tcTenu == 4 + i); }
  cv.drawRoundRect(172, 188, 144, 48, 8, C(60, 66, 100)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(120, 130, 170)); cv.drawString("Glisse ici (ou sur l'écran)", 244, 212); cv.setTextDatum(top_left);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(200, 205, 230));
  char b[64];
  if (led::tcJeu) { snprintf(b, sizeof(b), "Jeu : %s", led::telecoNomJeu()); cv.drawString(b, 6, 204); snprintf(b, sizeof(b), "Score %d   Record %u", led::tcScore, (unsigned)led::tcMeilleur[led::tcJeu]); cv.drawString(b, 6, 220); }
  else { cv.drawString("Penche, secoue, souffle...", 6, 204); cv.setTextColor(C(120, 128, 160)); cv.drawString("Jouer : Attrape, Esquive, Course", 6, 220); }
  if (tcMsg[0] && (int32_t)(millis() - tcMsgFin) < 0) { cv.fillRect(0, 196, 168, 42, C(0, 0, 0)); cv.setTextColor(C(255, 230, 120)); cv.drawString(tcMsg, 6, 210); }
}
void telecoToucher(const m5::touch_detail_t& t) {
  const int x = t.x, y = t.y;
  if (t.wasPressed()) {
    tcTenu = led::tcBoutonSous(x, y); tcGlisse = (tcTenu < 0); tcPx = x; tcPy = y;
    switch (tcTenu) {
      case 0: led::tcDirY = -1; led::telecoSaut(); break;
      case 1: led::tcDirY = 1; break;
      case 2: led::tcDirX = -1; break;
      case 3: led::tcDirX = 1; break;
      case 4: caresser(); led::telecoCaresse(); telecoMsg("Il aime ça ?"); break;
      case 5: nourrir(); led::telecoNourrir(); telecoMsg("Miam"); break;
      case 6: led::telecoJeuSuivant(); { char b[32]; snprintf(b, sizeof(b), "Jeu : %s", led::telecoNomJeu()); telecoMsg(b); } break;
      case 7: led::telecoDormir(); if (led::tcDort) { jouer(S_DORT); telecoMsg("Il dort"); } else telecoMsg("Réveillé"); break;
      case 8: { const int av = R.perso; for (int k = 1; k <= NB_PERSOS; k++) { changerPerso(av + k); if (R.perso != av) break; } led::tcEvenement(led::EVL_SECOUSSE, 600); telecoMsg("Autre personnage"); break; }
      case 9: telecoSortir(); bip(500, 60); return;
      default: break;
    }
    if (tcTenu >= 0) bip(760, 20);
  } else if (t.isPressed()) {
    if (tcGlisse) { const int dx = x - tcPx, dy = y - tcPy; if (abs(dx) + abs(dy) > 1) { led::telecoPousse((float)dx, (float)dy); tcPx = x; tcPy = y; } }
  }
  if (t.wasReleased()) { if (tcTenu >= 0 && tcTenu <= 3) { led::tcDirX = 0; led::tcDirY = 0; } tcTenu = -1; tcGlisse = false; }
}
