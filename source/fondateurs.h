// fondateurs.h (3.1.68) : « Les Fondateurs », une civilisation miniature qui évolue d'âge en âge, même quand on n'est pas dans la pièce.
// 3.1.68 : VRAIE CARTE (112 x 72 cases, environ 6,7 écrans), croissance organique depuis le centre, chantiers visibles (fondations, murs, toit),
// habitants qui portent, coupent, cultivent, routes qui se tracent, 4 niveaux de zoom, glisser au doigt, vitesse Très rapide.
struct FondS { uint8_t ver, age, civ, mem, vit; uint16_t pop, quakes, hist; uint32_t t, last; };      // vit : 0 rapide, 1 normal, 2 lent, 3 pause, 4 très rapide ; mem : 0 rien, 1 vénération, 2 peur
static FondS FD = {1, 0, 1, 0, 1, 6, 0, 0, 0, 0};
static const char* const FD_AGE[10] = {"Rien", "Le feu", "Les huttes", "Champs et élevage", "Village", "Pierre et fer", "Château et ville", "Industrie", "Monde moderne", "La fusée"};
static const char* const FD_TXT[10] = {"", "Le feu est maîtrisé !", "Premières huttes.", "Champs et troupeaux.", "Village, puits, palissade.", "Pierre et fer : forge, routes.", "Château, marché et temple.", "Usines, fumée et rails.", "Immeubles et lumières.", "La fusée est prête !"};
static const uint16_t FD_CAP[10] = {6, 8, 14, 22, 32, 44, 64, 90, 130, 180};
static const char* const FD_VIT[5] = {"Rapide", "Normal", "Lent", "Pause", "Très rapide"};
static const uint8_t FD_VORD[5] = {4, 0, 1, 2, 3};      // ordre du bouton : Très rapide, Rapide, Normal, Lent, Pause
static uint8_t fdVSuiv(uint8_t v) { for (int i = 0; i < 5; i++) if (FD_VORD[i] == v) return FD_VORD[(i + 1) % 5]; return 0; }
#define FD_W 112
#define FD_H 72
#define FD_BMAX 128
#define FD_NV 40
#define FD_CX 56
#define FD_CY 36
enum { T_FEU, T_HUT, T_CHAMP, T_ENCLOS, T_PUITS, T_FORGE, T_MARCHE, T_TEMPLE, T_CHATEAU, T_USINE, T_QUAI, T_TOUR, T_FUSEE, FD_TNB };
static const uint8_t FD_FW[FD_TNB] = {1, 1, 2, 2, 1, 2, 2, 2, 3, 3, 2, 1, 2};
static const uint8_t FD_FH[FD_TNB] = {1, 1, 2, 2, 1, 1, 1, 2, 2, 2, 1, 1, 3};
struct FdB { uint8_t x, y, t, lv, pg, par, rp; };      // un bâtiment : case, type, niveau, avancement du chantier (255 = fini), parent (route), route tracée (255 = finie)
struct FdV { float x, y, tx, ty; uint32_t t; uint8_t st, job, tgt, carry, n; };
enum { J_WANDER, J_PICK, J_DELIV, J_FARM, J_CHOP, J_STORE, J_SLEEP };
static FdB* fb = nullptr; static int fbN = 0; static uint8_t fbOrd[FD_BMAX];
static uint8_t* fdTer = nullptr;      // bits 0-1 : 0 herbe, 1 eau, 2 forêt, 3 colline ; bit 2 : forêt coupée ; bit 3 : arbre planté
static FdV* fv = nullptr;
static bool fdAlloc() {      // la carte vit en PSRAM : la mémoire rapide est trop juste
  if (fdTer && fb && fv) return true; const size_t a = FD_W * FD_H, b = sizeof(FdB) * FD_BMAX, c = sizeof(FdV) * FD_NV; uint8_t* p = (uint8_t*)ps_malloc(a + b + c); if (!p) p = (uint8_t*)malloc(a + b + c); if (!p) return false;
  memset(p, 0, a + b + c); fdTer = p; fb = (FdB*)(p + a); fv = (FdV*)(p + a + b); return true;
}
static const uint8_t FD_ZP[4] = {8, 5, 3, 2};      // pixels par case : proche, moyen, large, tout
static int fdZi = 0, fdCamX = 0, fdCamY = 0, fdZ = 8;
static bool fdSale = false, fdRattrape = false, fdInit = false, fdNouv = false, fdCatch = false, fdFoc = false, fdVueSale = false;
static uint32_t fdLastSave = 0, fdLastTick = 0, fdEvT = 0, fdEvFin = 0, fdSeismeFin = 0, fdPluieFin = 0, fdIncFin = 0, fdLancT = 0, fdMemT = 0, fdSavBucket = 0xFFFFFFFF, fdLastDraw = 0;
static int fdEv = 0, fdPluieX = 0, fdPluieY = 0, fdIncB = -1, fdEvB = 0, fdSavTxt = 0, fdNk = 0, fdTk = 0; static uint16_t fdTc = 0, fdNc = 0;
static void fondNote(const String& s) { noterJournal(2, String("Fondateurs : ") + s); }
static uint32_t fondDuree() { static const uint32_t D[5] = {8640UL, 259200UL, 3153600UL, 0UL, 240UL}; return D[constrain((int)FD.vit, 0, 4)]; }      // secondes par âge : 1 jour (rapide), 30 jours, 1 an ; très rapide : 4 minutes par âge
static uint32_t fondInterv() { const uint32_t d = fondDuree() / 200; return constrain(d, FD.vit == 4 ? 45UL : 90UL, 1800UL); }
static uint16_t fondCap() { uint32_t c = FD_CAP[constrain((int)FD.age, 0, 9)]; if (fdEv == 2 && millis() < fdEvFin) c = c * 6 / 10; return (uint16_t)c; }
static uint32_t fondAnneeSec() { const time_t n = time(nullptr); return n > 1700000000 ? (uint32_t)n : 0; }
static int fdMn(int a, int b) { return a < b ? a : b; }
static int fdMx(int a, int b) { return a > b ? a : b; }
// ---------- le terrain (généré, jamais stocké en entier : seules les différences sont sauvegardées) ----------
static uint32_t fdHash(uint32_t a, uint32_t b, uint32_t s) { uint32_t h = a * 374761393u + b * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static float fdNoise(float x, float y, uint32_t s) {
  const int xi = (int)floorf(x), yi = (int)floorf(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  const float a = (fdHash(xi, yi, s) & 1023) / 1023.0f, b = (fdHash(xi + 1, yi, s) & 1023) / 1023.0f, c = (fdHash(xi, yi + 1, s) & 1023) / 1023.0f, d = (fdHash(xi + 1, yi + 1, s) & 1023) / 1023.0f;
  return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
static int fdH(int i, int k) { return (int)(((uint32_t)(i + 1) * 2654435761UL >> 16) % (uint32_t)k); }
static void fdGenTer() {
  const uint32_t s = (uint32_t)FD.civ * 7919u + 13u;
  for (int y = 0; y < FD_H; y++) for (int x = 0; x < FD_W; x++) {
    const float dc = hypotf((float)(x - FD_CX), (float)(y - FD_CY) * 1.4f); uint8_t t = 0;
    const float nw = fdNoise(x / 9.0f, y / 8.0f, s + 1), nf = fdNoise(x / 5.0f, y / 5.0f, s + 2) * 0.7f + fdNoise(x / 2.0f, y / 2.0f, s + 5) * 0.3f, nr = fdNoise(x / 6.0f, y / 6.0f, s + 3);
    if (x < 2 || y < 2 || x >= FD_W - 2 || y >= FD_H - 2) t = 1;
    else if (nw < 0.34f && dc > 12) t = 1;
    else if (nr > 0.76f && dc > 9) t = 3;
    else if (nf > 0.56f && dc > 5) t = 2;
    fdTer[y * FD_W + x] = t;
  }
}
static bool fdLand(float wx, float wy) { const int cx = (int)(wx / 8), cy = (int)(wy / 8); if (cx < 1 || cy < 1 || cx >= FD_W - 1 || cy >= FD_H - 1) return false; return (fdTer[cy * FD_W + cx] & 3) != 1; }
static int fdHouseLv(int a) { static const uint8_t L[10] = {1, 1, 1, 1, 2, 2, 3, 4, 5, 5}; return L[constrain(a, 0, 9)]; }
static int fdCount(int t) { int n = 0; for (int i = 0; i < fbN; i++) if (fb[i].t == t) n++; return n; }
static bool fdFree(int x, int y, int t) {
  const int w = FD_FW[t], h = FD_FH[t]; if (x < 3 || y < 3 || x + w > FD_W - 3 || y + h > FD_H - 3) return false; bool eau = false;
  for (int j = -1; j <= h; j++) for (int i = -1; i <= w; i++) { const int ty = fdTer[(y + j) * FD_W + x + i] & 3; const bool in = (i >= 0 && i < w && j >= 0 && j < h); if (in && (ty == 1 || ty == 3)) return false; if (!in && ty == 1) eau = true; }
  if (t == T_QUAI && !eau) return false;
  for (int k = 0; k < fbN; k++) { const FdB& b = fb[k]; if (x < b.x + FD_FW[b.t] + 1 && x + w + 1 > b.x && y < b.y + FD_FH[b.t] + 1 && y + h + 1 > b.y) return false; }
  return true;
}
static bool fdPlace(int t, bool inst) {      // nouveau chantier : cherche un emplacement près de la ville, en partant du centre (croissance organique)
  if (fbN >= FD_BMAX) return false; int bx = -1, by = -1; float best = 1e9f;
  for (int k = 0; k < (fbN ? 36 : 1); k++) {
    int x, y; if (!fbN) { x = FD_CX; y = FD_CY; } else { const FdB& r = fb[random(fbN)]; const float a = random(628) / 100.0f, rr = 2 + random(5) + (t == T_QUAI ? random(14) : 0); x = r.x + (int)(cosf(a) * rr); y = r.y + (int)(sinf(a) * rr * 0.8f); }
    if (!fdFree(x, y, t)) continue;
    const float d = hypotf((float)(x - FD_CX), (float)(y - FD_CY) * 1.25f); float sc;
    if (t == T_CHAMP || t == T_ENCLOS) sc = fabsf(d - 9) + random(30) / 10.0f; else if (t == T_FORGE || t == T_USINE || t == T_FUSEE) sc = fabsf(d - 11) + random(40) / 10.0f;
    else if (t == T_QUAI) sc = d * 0.3f; else if (t == T_HUT || t == T_TOUR) sc = d + random(35) / 10.0f; else sc = d * 0.5f + random(20) / 10.0f;
    if ((fdTer[y * FD_W + x] & 7) == 2) sc += 1.5f;
    if (sc < best) { best = sc; bx = x; by = y; }
  }
  if (bx < 0) return false;
  FdB& b = fb[fbN]; b.x = bx; b.y = by; b.t = t; b.lv = (t == T_HUT) ? fdHouseLv(FD.age) : 1; b.pg = inst ? 255 : 0; b.rp = inst ? 255 : 0; b.par = 255;
  int bd = 1 << 30; for (int k = 0; k < fbN; k++) { const int d = abs(fb[k].x - bx) + abs(fb[k].y - by); if (d < bd) { bd = d; b.par = k; } }
  for (int j = 0; j < FD_FH[t]; j++) for (int i = 0; i < FD_FW[t]; i++) { uint8_t& c = fdTer[(by + j) * FD_W + bx + i]; if ((c & 7) == 2) { if (c & 8) c = 0; else c = (uint8_t)((c & 3) | 4); } }
  fbN++; fdSale = true; return true;
}
static void fdRemove(int i) {
  if (i < 0 || i >= fbN) return; const uint8_t gp = fb[i].par;
  for (int j = 0; j < fbN; j++) { if (j == i) continue; uint8_t p = fb[j].par; if (p == i) p = gp; if (p != 255 && p > i) p--; fb[j].par = p; }
  for (int k = i; k < fbN - 1; k++) fb[k] = fb[k + 1];
  fbN--; fdIncB = -1; for (int j = 0; j < FD_NV; j++) { fv[j].job = J_WANDER; fv[j].st = 0; fv[j].carry = 0; } fdSale = true;
}
static int fdChoose() {
  const int a = FD.age;
  if (a >= 4 && fdCount(T_PUITS) < 2 && random(100) < 30) return T_PUITS;
  if (a >= 4 && fdCount(T_TOUR) < 3 && random(100) < 12) return T_TOUR;
  if (a >= 4 && fdCount(T_QUAI) < 3 && random(100) < 12) return T_QUAI;
  if (a >= 5 && fdCount(T_FORGE) < 2 && random(100) < 30) return T_FORGE;
  if (a >= 6 && !fdCount(T_CHATEAU) && random(100) < 40) return T_CHATEAU;
  if (a >= 6 && !fdCount(T_TEMPLE) && random(100) < 40) return T_TEMPLE;
  if (a >= 6 && fdCount(T_MARCHE) < (a >= 8 ? 2 : 1) && random(100) < 40) return T_MARCHE;
  if (a >= 7 && fdCount(T_USINE) < 4 && random(100) < 25) return T_USINE;
  if (a >= 3) { const int h = fdCount(T_HUT), c = fdCount(T_CHAMP); if (c < h / 2 + 1 && random(100) < 30) return T_CHAMP; if (fdCount(T_ENCLOS) < c / 2 + 1 && random(100) < 15) return T_ENCLOS; }
  return T_HUT;
}
static int fdTarget() {      // nombre de bâtiments voulu selon l'âge et l'avancement vers l'âge suivant
  static const uint8_t N[10] = {0, 1, 8, 18, 30, 42, 58, 76, 98, 112}; const int a = constrain((int)FD.age, 0, 9); if (a == 0) return 0;
  const uint32_t D = fondDuree(); const float f = D ? fminf(1.0f, (float)FD.t / (float)D) : 1.0f; return fdMx(1, N[a - 1] + (int)((N[a] - N[a - 1]) * f));
}
static void fdRattrapeBat() {      // retard (absence, ancienne sauvegarde) : les bâtiments manquants sont déjà construits
  if (FD.age < 1) return; if (!fbN) fdPlace(T_FEU, true);
  int g = 0; const int tgt = fdTarget(); while (fbN < tgt && g++ < 140) { const int t = fdChoose(); if (!fdPlace(t, true) && !fdPlace(T_HUT, true)) break; }
  if (FD.age >= 9 && !fdCount(T_FUSEE)) fdPlace(T_FUSEE, true);
  const int L = fdHouseLv(FD.age); for (int i = 0; i < fbN; i++) if (fb[i].t == T_HUT && fb[i].lv < L) fb[i].lv = L;
}
static void fdAddPg(int k, int d) { if (k < 0 || k >= fbN) return; FdB& b = fb[k]; b.pg = (uint8_t)fdMn(255, b.pg + d); if (b.rp < 255) b.rp = (uint8_t)fdMn(255, b.pg * 2); fdSale = true; }
static void fdSim() {      // une fois par seconde : nouveaux chantiers, améliorations, chantiers qui avancent tout seuls (lenteur de secours)
  if (FD.age < 1) return; const int creep = FD.vit == 4 ? 3 : 1;
  if (FD.vit != 3) {
    int under = 0; for (int i = 0; i < fbN; i++) if (fb[i].pg < 255) under++;
    if (!fbN) fdPlace(T_FEU, true);
    else if (under < 3) {
      if (FD.age >= 9 && !fdCount(T_FUSEE)) fdPlace(T_FUSEE, false);
      else if (fbN < fdTarget()) { if (!fdPlace(fdChoose(), false)) fdPlace(T_HUT, false); }
      else { int c[8], n = 0; const int L = fdHouseLv(FD.age); for (int i = 0; i < fbN && n < 8; i++) if (fb[i].t == T_HUT && fb[i].pg == 255 && fb[i].lv < L) c[n++] = i; if (n) { FdB& b = fb[c[random(n)]]; b.lv++; b.pg = 0; fdSale = true; } }
    }
  }
  for (int i = 0; i < fbN; i++) if (fb[i].pg < 255) fdAddPg(i, creep);
}
static void fdSauverMonde() {
  if (!fdTer) return;
  { uint8_t buf[2 + FD_BMAX * 7]; buf[0] = (uint8_t)(FD.civ & 0xFF); buf[1] = (uint8_t)fbN; memcpy(buf + 2, fb, (size_t)fbN * 7); memEcrire("fondb", buf, 2 + fbN * 7); }
  { uint8_t cl[(FD_W * FD_H + 7) / 8]; memset(cl, 0, sizeof(cl)); for (int i = 0; i < FD_W * FD_H; i++) if (fdTer[i] & 12) cl[i >> 3] |= (uint8_t)(1 << (i & 7)); memEcrire("fondc", cl, sizeof(cl)); }
  const int z = FD_ZP[fdZi]; uint8_t v[5] = {1, (uint8_t)fdZi, 0, 0, 0}; const int cx = (fdCamX + 160) / z, cy = (fdCamY + 89) / z; v[2] = (uint8_t)constrain(cx, 0, 255); v[3] = (uint8_t)constrain(cy, 0, 255); memEcrire("fondv", v, 4);
}
static void fondSauver() { memEcrire("fond", &FD, sizeof(FD)); fdSauverMonde(); fdSale = false; fdVueSale = false; fdLastSave = millis(); }
static void fondSauverSiBesoin() { if (fdInit && fdTer && (fdSale || fdVueSale)) fondSauver(); }      // 3.1.74 : appelée avec la sauvegarde des personnages (redémarrage, mise à jour, pile vide)
static void fdClampCam() { const int z = FD_ZP[fdZi], mw = FD_W * z, mh = FD_H * z; fdCamX = mw <= 320 ? -(320 - mw) / 2 : constrain(fdCamX, 0, mw - 320); fdCamY = mh <= 178 ? -(178 - mh) / 2 : constrain(fdCamY, 0, mh - 178); }
static void fdCenter(float cx, float cy) { const int z = FD_ZP[fdZi]; fdCamX = (int)(cx * z - 160); fdCamY = (int)(cy * z - 89); fdClampCam(); }
static void fdZoom(int d) {
  const int z0 = FD_ZP[fdZi]; const float cx = (fdCamX + 160) / (float)z0, cy = (fdCamY + 89) / (float)z0; const int n = constrain(fdZi + d, 0, 3); if (n == fdZi) return;
  fdZi = n; fdCenter(cx, cy); fdVueSale = true; bip(750 + 80 * n, 25);
}
static void fdV_init() { for (int i = 0; i < FD_NV; i++) { fv[i].x = FD_CX * 8 + 4 + random(-30, 31); fv[i].y = FD_CY * 8 + 12 + random(-20, 21); fv[i].tx = fv[i].x; fv[i].ty = fv[i].y; fv[i].st = 0; fv[i].job = J_WANDER; fv[i].tgt = 0; fv[i].carry = 0; fv[i].n = 0; fv[i].t = 0; } }
static void fdNouveauMonde() {
  fbN = 0; fdGenTer(); fdV_init(); fdIncB = -1; fdEv = 0; fdZi = 0; fdCenter(FD_CX + 0.5f, FD_CY + 0.5f); fdSale = true; fdFoc = false;
}
static void fdChargerMonde() {
  if (!fdAlloc()) return;
  fdGenTer(); fbN = 0;
  { uint8_t cl[(FD_W * FD_H + 7) / 8]; if (memTaille("fondc") == sizeof(cl)) { memLire("fondc", cl, sizeof(cl)); for (int i = 0; i < FD_W * FD_H; i++) if (cl[i >> 3] & (1 << (i & 7))) { uint8_t& c = fdTer[i]; if ((c & 3) == 2) c |= 4; else if ((c & 3) == 0) c = 2 | 8; } } }
  { uint8_t buf[2 + FD_BMAX * 7]; const size_t L = memTaille("fondb");
  if (L >= 2 && L <= sizeof(buf)) { memLire("fondb", buf, L); const int n = buf[1]; if (buf[0] == (uint8_t)(FD.civ & 0xFF) && n <= FD_BMAX && L == (size_t)(2 + n * 7)) { memcpy(fb, buf + 2, (size_t)n * 7); fbN = n; for (int i = 0; i < fbN; i++) { if (fb[i].t >= FD_TNB || fb[i].x >= FD_W || fb[i].y >= FD_H) { fbN = 0; break; } if (fb[i].par != 255 && fb[i].par >= fbN) fb[i].par = 255; } } } }
  fdV_init(); fdZi = 0; fdCenter(FD_CX + 0.5f, FD_CY + 0.5f);
  uint8_t v[5]; if (memTaille("fondv") == 4) { memLire("fondv", v, 4); if (v[0] == 1 && v[1] < 4) { fdZi = v[1]; fdCenter(v[2] + 0.5f, v[3] + 0.5f); } }
}
static void fondCharger() { FondS t; if (memTaille("fond") == sizeof(FondS)) { memLire("fond", &t, sizeof(t)); if (t.ver == 1) FD = t; } if (FD.vit > 4) FD.vit = 1; }
static void fondAgeSuivant(bool vis) {
  if (FD.age >= 9) { FD.civ++; FD.age = 0; FD.hist = 0; FD.pop = 6; FD.mem = 0; fondNote(String("La fusée décolle ! Civilisation ") + FD.civ + " : tout recommence."); fdNouv = true; if (vis) { fdLancT = millis(); fdFoc = true; if (!veille) jouer(S_PORTAIL); } }
  else { FD.age++; FD.hist |= (1 << FD.age); fondNote(FD_TXT[FD.age]); if (vis && !veille) bip(900 + FD.age * 60, 80); }
  fdSale = true;
}
static void fondEvenement(bool vis) {
  int pool[8], n = 0; pool[n++] = 1; pool[n++] = 1; pool[n++] = 2; pool[n++] = 3; if (FD.age >= 4) pool[n++] = 4; if (FD.age >= 1) pool[n++] = 5; if (FD.age >= 2) pool[n++] = 7; if (FD.age >= 6 && random(100) < 40) pool[n++] = 6;
  const int e = pool[random(n)]; const uint32_t m = millis(); const uint32_t D = fondDuree();
  if (e == 1) fondNote("Un orage éclate."); else if (e == 2) fondNote("Sécheresse : les récoltes souffrent."); else if (e == 3) { FD.pop -= FD.pop / 4; fondNote("Épidémie : beaucoup tombent malades."); }
  else if (e == 4) { FD.pop -= FD.pop / 6; fondNote("Guerre entre deux villages !"); fdEvB = fbN ? random(fbN) : 0; }
  else if (e == 5) { FD.t += D / 12; fondNote("Une découverte !"); }
  else if (e == 6) { if (FD.age > 1) FD.age--; FD.pop /= 2; fondNote("Effondrement de la civilisation !"); for (int i = fbN - 1; i >= 0; i--) if (fb[i].t != T_FEU && random(3) == 0) fdRemove(i); }
  else { fondNote("Un incendie ravage le village !"); if (vis && fbN > 1) { fdIncB = 1 + random(fbN - 1); fdIncFin = m + 25000; } }
  if (vis) { fdEv = e; fdEvFin = m + 15000; if (e == 1 && !veille) bip(150, 100); }
  fdSale = true;
}
static void fondAvance(uint32_t dt, bool vis) {
  if (FD.vit == 3 || !dt) return; const uint32_t D = fondDuree(); if (!D) return; uint32_t g = dt;
  while (dt > 0) { const uint32_t dA = FD.age == 0 ? D / 10 : D; const uint32_t reste = dA > FD.t ? dA - FD.t : 0; if (dt < reste) { FD.t += dt; dt = 0; } else { dt -= reste; FD.t = 0; fondAgeSuivant(vis && dt == 0); } }
  if (g > 600) { const uint16_t c = fondCap(); FD.pop = (uint16_t)(c * 85 / 100 + 1); const int n = (int)((g / fondInterv()) > 6 ? 6 : (g / fondInterv())); for (int i = 0; i < n; i++) fondEvenement(false); fdCatch = true; }
  fdSale = true;
}
static void fondSeisme() {
  fdSeismeFin = millis() + 2500; FD.quakes++; FD.pop -= FD.pop / 20; FD.mem = 1 + random(2); fdMemT = millis() + 25000;
  fondNote(FD.mem == 1 ? "Un séisme ! Ils te vénèrent." : "Un séisme ! Ils ont peur de toi."); vibrer(250); if (!veille) bip(100, 300); fdSale = true;
}
static void fondDieu(float wx, float wy) {      // toucher la carte : premier feu, éteindre un incendie, pluie sur l'eau ou la forêt, ou planter un arbre
  if (!fdTer) return;
  const uint32_t m = millis();
  if (FD.age == 0) { FD.age = 1; FD.t = 0; FD.hist |= 2; fondNote("Le premier feu est allumé !"); bip(700, 80); fdSale = true; return; }
  if (fdIncB >= 0 && fdIncB < fbN && m < fdIncFin) { const FdB& b = fb[fdIncB]; if (hypotf(wx - (b.x * 8 + FD_FW[b.t] * 4), wy - (b.y * 8 + FD_FH[b.t] * 4)) < 22) { fdIncFin = 0; fdIncB = -1; fondNote("Tu as éteint l'incendie."); bip(500, 60); return; } }
  const int cx = (int)(wx / 8), cy = (int)(wy / 8); if (cx < 3 || cy < 3 || cx >= FD_W - 3 || cy >= FD_H - 3) return;
  const uint8_t ty = fdTer[cy * FD_W + cx];
  if ((ty & 3) == 1 || (ty & 7) == 2) { fdPluieFin = m + 6000; fdPluieX = (int)wx; fdPluieY = (int)wy; bip(900, 20); return; }
  if ((ty & 3) == 0) { for (int k = 0; k < fbN; k++) { const FdB& b = fb[k]; if (cx >= b.x - 1 && cx <= b.x + FD_FW[b.t] && cy >= b.y - 1 && cy <= b.y + FD_FH[b.t]) return; } fdTer[cy * FD_W + cx] = 2 | 8; fdSale = true; bip(600, 20); }
}
void fondTick() {
  const uint32_t m = millis();
  { static float pa = 1, pb = 0, pc = 0; if (fonde && cafe && page == 0) { const float d = fabsf(ax - pa) + fabsf(ay - pb) + fabsf(az - pc); if (d > 1.5f && m > fdSeismeFin + 4000) fondSeisme(); } pa = ax; pb = ay; pc = az; }      // secouer : tremblement de terre
  if (m - fdLastTick < 1000) return; fdLastTick = m; if (fdInit && !fdTer) return;
  if (!fdInit) { fdInit = true; fdAlloc(); fondCharger(); if (FD.age == 0 && FD.hist == 0) FD.hist = 1; fdEvT = m + 1000UL * fondInterv(); fdChargerMonde(); fdCatch = true; }
  const uint32_t now = fondAnneeSec(); const uint32_t capRat = FD.vit == 4 ? 7200UL : 31536000UL;
  if (now && !fdRattrape) { fdRattrape = true; if (FD.last && now > FD.last) fondAvance((now - FD.last) > capRat ? capRat : (uint32_t)(now - FD.last), false); }
  if (now) { if (FD.last && now > FD.last && fdRattrape) fondAvance(now - FD.last > 5 ? 1 : now - FD.last, true); FD.last = now; } else fondAvance(1, true);
  if (fdNouv && !(fdLancT && m - fdLancT < 7000)) { fdNouv = false; fdNouveauMonde(); }
  if (fdCatch) { fdCatch = false; fdRattrapeBat(); }
  fdSim();
  if (FD.pop < fondCap() && random(100) < 25) FD.pop++; else if (FD.pop > fondCap() && random(100) < 50) FD.pop--;
  if (m > fdEvT && FD.vit != 3) { fdEvT = m + 1000UL * fondInterv() / 2 + random(1000UL * fondInterv()); fondEvenement(true); }
  if (fdIncB >= 0) { if (m >= fdIncFin) { if (fdIncB < fbN && fb[fdIncB].pg == 255) { fb[fdIncB].pg = 0; FD.pop = FD.pop > 2 ? FD.pop - 2 : FD.pop; fondNote("Un bâtiment a brûlé : on le reconstruit."); } fdIncB = -1; fdSale = true; } else if (random(100) < 15 && FD.pop > 2) FD.pop--; }
  if ((fdSale && m - fdLastSave > 60000) || (fdVueSale && m - fdLastSave > 30000)) fondSauver();
}
// ---------- dessin ----------
static uint16_t fdKc(uint16_t c) { if (fdTk) c = mel565(c, fdTc, fdTk); if (fdNk) c = mel565(c, fdNc, fdNk); return c; }
static uint16_t fdK(int r, int g, int b) { return fdKc(C((uint8_t)r, (uint8_t)g, (uint8_t)b)); }
static inline int fdS(int v) { return (v * fdZ + 4) / 8; }
static void fdR(int ox, int oy, int x, int y, int w, int h, uint16_t c) { const int X = ox + fdS(x), Y = oy + fdS(y); int W = fdS(x + w) - fdS(x), H = fdS(y + h) - fdS(y); if (W < 1) W = 1; if (H < 1) H = 1; cv.fillRect(X, Y, W, H, c); }
static void fdT(int ox, int oy, int x1, int y1, int x2, int y2, int x3, int y3, uint16_t c) { cv.fillTriangle(ox + fdS(x1), oy + fdS(y1), ox + fdS(x2), oy + fdS(y2), ox + fdS(x3), oy + fdS(y3), c); }
static bool fdLit(int salt) { return fdNk > 70 && fdH(salt * 7 + 3, 3) != 0; }
static void fdBoite(int ox, int oy, int bw, int bh, int w, int h, uint16_t wall, uint16_t roof, int rh, int p, bool flat, int salt) {      // une construction en chantier : fondations, murs qui montent, échafaudage, toit
  const int lx = (bw * 8 - w) / 2, by = bh * 8 - 1;
  if (p < 30) { fdR(ox, oy, lx, by - 2, w, 3, fdK(125, 105, 80)); fdR(ox, oy, lx, by - 5, 1, 4, fdK(110, 75, 40)); fdR(ox, oy, lx + w - 1, by - 5, 1, 4, fdK(110, 75, 40)); return; }
  const float wp = fminf(1.0f, (p - 30) / 130.0f), rp = p > 170 ? (p - 170) / 85.0f : 0.0f; const int hh = fdMx(2, (int)(h * wp));
  fdR(ox, oy, lx, by - hh, w, hh + 1, wall); fdR(ox, oy, lx, by, w, 1, fdKc(mel565(wall, C(0, 0, 0), 90)));
  if (p < 255) { fdR(ox, oy, lx - 2, by - hh - 3, 1, hh + 4, fdK(150, 110, 60)); fdR(ox, oy, lx + w + 1, by - hh - 3, 1, hh + 4, fdK(150, 110, 60)); fdR(ox, oy, lx - 2, by - hh, w + 4, 1, fdK(170, 130, 70)); }
  if (rp > 0 || p == 255) { const float r = p == 255 ? 1.0f : rp; if (flat) fdR(ox, oy, lx - 1, by - h - 1, w + 2, 2, roof); else { const int rr = fdMx(1, (int)(rh * r)); fdT(ox, oy, lx - 2, by - h, lx + w + 2, by - h, lx + w / 2, by - h - rr, roof); } }
  if (p == 255) {
    if (!flat) { fdR(ox, oy, lx + w / 2 - 1, by - 3, 2, 4, fdK(55, 35, 25)); const bool lit = fdLit(salt); fdR(ox, oy, lx + 2, by - h + 2, 2, 2, lit ? C(255, 225, 120) : fdK(190, 225, 255)); if (w >= 12) fdR(ox, oy, lx + w - 4, by - h + 2, 2, 2, lit ? C(255, 225, 120) : fdK(190, 225, 255)); }
    else for (int wy = by - h + 3; wy < by - 3; wy += 5) for (int wx = lx + 2; wx < lx + w - 2; wx += 4) fdR(ox, oy, wx, wy, 2, 3, fdLit(wx * 5 + wy + salt) ? C(255, 225, 120) : fdK(60, 70, 100));
  }
}
static void fdChamp(int ox, int oy, const FdB& b, int idx, uint32_t m, bool seche) {
  const float p = b.pg / 255.0f; const int rows = fdMx(1, (int)(4 * p + 0.5f));
  fdR(ox, oy, 0, 2, 16, 14, fdK(110, 80, 50));
  for (int r = 0; r < rows; r++) {
    fdR(ox, oy, 1, 3 + r * 3, 14, 1, fdK(80, 55, 35));
    if (b.pg == 255) { const float gr = ((m / 600 + idx * 11 + r * 3) % 80) / 80.0f; const int hh = 1 + (int)(gr * 3); const uint16_t cc = seche ? fdK(190, 165, 70) : fdKc(mel565(C(70, 170, 60), C(225, 195, 70), (int)(gr * 220))); for (int x = 2; x < 15; x += 3) fdR(ox, oy, x, 2 + r * 3 - hh + 1, 1, hh, cc); }
  }
  if (b.pg < 255) for (int x = 0; x < 16; x += 5) fdR(ox, oy, x, 1, 1, 3, fdK(130, 90, 50));
}
static void fdEnclos(int ox, int oy, const FdB& b, int idx, uint32_t m) {
  fdR(ox, oy, 0, 2, 16, 14, fdK(105, 150, 70)); const int per = (int)(b.pg * 40 / 255);      // la clôture se pose peu à peu
  for (int k = 0; k < per; k++) { int x, y; if (k < 10) { x = k * 16 / 10; y = 2; } else if (k < 20) { x = 15; y = 2 + (k - 10) * 14 / 10; } else if (k < 30) { x = 15 - (k - 20) * 16 / 10; y = 15; } else { x = 0; y = 15 - (k - 30) * 14 / 10; } fdR(ox, oy, x, y, 1, 2, fdK(130, 90, 50)); }
  if (b.pg == 255) for (int a = 0; a < 3; a++) { const int x = 8 + (int)(sinf(m / 1700.0f + a * 2.1f + idx) * 4), y = 9 + (int)(cosf(m / 2300.0f + a * 3.3f + idx) * 3); fdR(ox, oy, x, y, 3, 2, a == 1 ? fdK(235, 235, 235) : fdK(150, 110, 70)); fdR(ox, oy, x + 2, y - 1, 1, 1, fdK(40, 40, 40)); }
}
static void fdBat(const FdB& b, int idx, uint32_t m, int A, int rise, bool seche) {
  const int z = fdZ; const int ox = b.x * z - fdCamX, oy = 22 + b.y * z - fdCamY; const int bw = FD_FW[b.t], bh = FD_FH[b.t];
  if (ox > 340 || ox + bw * z < -30 || oy > 208 || oy + bh * z < -10) return; const int t = b.t, p = b.pg;
  if (z < 5) {      // vue d'ensemble : de petits blocs de couleur
    uint16_t c; int up = 0;
    switch (t) {
      case T_FEU: c = A < 6 ? C(255, 150, 40) : fdK(80, 130, 200); break;
      case T_HUT: { static const uint8_t Rr[5] = {150, 175, 165, 190, 115}, Gg[5] = {110, 125, 165, 100, 130}, Bb[5] = {70, 75, 175, 80, 170}; const int l = constrain(b.lv, 1, 5) - 1; c = fdK(Rr[l], Gg[l], Bb[l]); if (l == 4) up = z; break; }
      case T_CHAMP: c = seche ? fdK(190, 165, 70) : fdK(110, 170, 65); break; case T_ENCLOS: c = fdK(150, 120, 70); break; case T_PUITS: c = fdK(80, 130, 200); break;
      case T_FORGE: c = fdK(100, 90, 90); break; case T_MARCHE: c = fdK(220, 90, 70); break; case T_TEMPLE: c = fdK(230, 230, 235); up = 1; break; case T_CHATEAU: c = fdK(150, 150, 165); up = 2; break;
      case T_USINE: c = fdK(150, 72, 56); up = 1; break; case T_QUAI: c = fdK(130, 95, 60); break; case T_TOUR: c = fdK(150, 150, 160); up = 1; break; default: c = fdK(235, 235, 240); up = 2; break;
    }
    int h = bh * z; if (p < 255) { c = fdKc(mel565(c, C(110, 90, 60), 130)); h = fdMx(1, h * p / 255); }
    cv.fillRect(ox, oy + bh * z - h - up, bw * z, h + up, c); if (p == 255 && z >= 3) cv.drawFastHLine(ox, oy + bh * z - h - up, bw * z, fdKc(mel565(c, C(255, 255, 255), 90)));
    if (p == 255 && fdNk > 70 && (t == T_HUT && b.lv >= 5)) cv.fillRect(ox + 1, oy + bh * z - h - up + 1, 1, 1, C(255, 225, 120));
    return;
  }
  switch (t) {
    case T_FEU: {
      const int cx = 4, by = 7;
      if (A < 6) { fdR(ox, oy, cx - 4, by - 1, 8, 2, fdK(90, 60, 40)); for (int k = 0; k < 4; k++) fdT(ox, oy, cx - 3 + k, by - 1, cx + 3 - k, by - 1, cx + (int)(sinf(m / 90.0f + k) * 1.5f), by - 3 - k * 2 - (int)((m / 70 + k) % 3), k < 2 ? C(255, 120, 30) : C(255, 220, 80)); }
      else { cv.fillCircle(ox + fdS(4), oy + fdS(5), fdMx(2, fdS(4)), fdK(150, 150, 160)); cv.fillCircle(ox + fdS(4), oy + fdS(5), fdMx(1, fdS(3)), fdK(80, 150, 220)); cv.drawPixel(ox + fdS(4) + (int)(sinf(m / 200.0f) * 1), oy + fdS(2) - (int)((m / 90) % 3), fdK(200, 230, 255)); }
      break; }
    case T_HUT: {
      static const uint8_t W[5] = {10, 12, 12, 12, 12}; const int l = constrain(b.lv, 1, 5);
      if (l == 1) fdBoite(ox, oy, bw, bh, 10, 6, fdK(150, 110, 70), fdK(200, 160, 60), 6, p, false, idx);
      else if (l == 2) fdBoite(ox, oy, bw, bh, 12, 8, fdK(175, 125, 75), fdK(190, 60, 50), 6, p, false, idx);
      else if (l == 3) fdBoite(ox, oy, bw, bh, 12, 10, fdK(165, 165, 175), fdK(85, 85, 110), 6, p, false, idx);
      else if (l == 4) fdBoite(ox, oy, bw, bh, 12, 12, fdK(190, 100, 80), fdK(70, 60, 75), 5, p, false, idx);
      else fdBoite(ox, oy, bw, bh, 12, 20 + fdH(idx, 12), fdK(115, 130, 170), fdK(70, 80, 100), 0, p, true, idx);
      (void)W; if (p == 255 && l >= 2 && l <= 4) fdR(ox, oy, 8, 7 - (l == 2 ? 8 : l == 3 ? 10 : 12) - 4, 2, 4, fdK(90, 60, 50));
      break; }
    case T_CHAMP: fdChamp(ox, oy, b, idx, m, seche); break;
    case T_ENCLOS: fdEnclos(ox, oy, b, idx, m); break;
    case T_PUITS: fdR(ox, oy, 1, 4, 6, 4, fdK(120, 120, 130)); fdR(ox, oy, 2, 5, 4, 2, fdK(60, 120, 200)); if (p == 255) { fdR(ox, oy, 1, -1, 1, 6, fdK(100, 70, 40)); fdR(ox, oy, 6, -1, 1, 6, fdK(100, 70, 40)); fdR(ox, oy, 0, -2, 8, 2, fdK(150, 70, 50)); } break;
    case T_FORGE: fdBoite(ox, oy, bw, bh, 16, 9, fdK(110, 100, 100), fdK(55, 45, 45), 5, p, false, idx); if (p == 255) { fdR(ox, oy, 12, -6, 3, 6, fdK(80, 60, 55)); fdR(ox, oy, 3, 3, 3, 3, ((m / 200) % 2) ? C(255, 140, 40) : C(255, 90, 20)); } break;
    case T_TOUR: fdBoite(ox, oy, bw, bh, 8, 16, fdK(150, 150, 160), fdK(190, 60, 50), 6, p, false, idx); break;
    case T_MARCHE: { const int n = p == 255 ? 3 : (int)((p * 3 + 254) / 255); fdR(ox, oy, 0, 7, 16, 1, fdK(130, 110, 80)); for (int s = 0; s < n; s++) { const int x = s * 5 + 1; fdR(ox, oy, x, 2, 1, 6, fdK(100, 70, 40)); fdR(ox, oy, x + 3, 2, 1, 6, fdK(100, 70, 40)); fdR(ox, oy, x - 1, 0, 6, 3, s & 1 ? fdK(235, 200, 70) : fdK(220, 70, 60)); if (p == 255) fdR(ox, oy, x + 1, 5, 2, 2, s == 1 ? fdK(230, 100, 60) : fdK(100, 190, 80)); } break; }
    case T_TEMPLE: fdR(ox, oy, -1, 14, 18, 2, fdK(205, 205, 210)); fdBoite(ox, oy, bw, bh, 16, 12, fdK(228, 228, 235), fdK(205, 195, 175), 6, p, false, idx); if (p == 255) for (int c = 0; c < 4; c++) fdR(ox, oy, 2 + c * 4, 4, 1, 10, fdK(175, 175, 190)); break;
    case T_CHATEAU: {
      fdBoite(ox, oy, bw, bh, 24, 14, fdK(150, 150, 162), fdK(120, 120, 135), 0, p, true, idx);
      if (p > 120) { const float tp = fminf(1.0f, (p - 120) / 100.0f); const int th = fdMx(2, (int)(26 * tp)); for (int s = 0; s < 2; s++) { const int x = s ? 19 : -1; fdR(ox, oy, x, 15 - th, 6, th, fdK(140, 140, 152)); if (p == 255) { fdT(ox, oy, x - 1, 15 - th, x + 7, 15 - th, x + 3, 15 - th - 7, fdK(190, 60, 50)); fdR(ox, oy, x + 2, 15 - th + 4, 2, 3, fdLit(s + idx) ? C(255, 225, 120) : fdK(60, 70, 100)); } } if (p == 255) { fdR(ox, oy, 11, 9, 3, 6, fdK(55, 35, 25)); for (int c = 0; c < 4; c++) fdR(ox, oy, 6 + c * 4, 0, 2, 2, fdK(150, 150, 162)); fdR(ox, oy, 22, -13 + (int)(sinf(m / 300.0f) * 1), 4, 3, fdK(220, 50, 50)); } }
      break; }
    case T_USINE: fdBoite(ox, oy, bw, bh, 24, 12, fdK(150, 72, 56), fdK(110, 55, 45), 0, p, true, idx); if (p == 255) { fdR(ox, oy, 5, -4, 3, 12, fdK(110, 55, 45)); fdR(ox, oy, 15, -4, 3, 12, fdK(110, 55, 45)); } break;
    case T_QUAI: { const int len = fdMx(2, 16 * p / 255); fdR(ox, oy, 0, 4, len, 3, fdK(130, 95, 60)); for (int x = 1; x < len; x += 5) fdR(ox, oy, x, 6, 1, 3, fdK(80, 55, 35)); break; }
    case T_FUSEE: {
      fdR(ox, oy, 0, 21, 16, 3, fdK(110, 110, 120)); fdR(ox, oy, 0, 3, 2, 18, fdK(140, 140, 150)); fdR(ox, oy, 2, 8, 3, 1, fdK(140, 140, 150)); fdR(ox, oy, 2, 14, 3, 1, fdK(140, 140, 150));
      const int rh = p == 255 ? 26 : fdMx(2, 26 * p / 255); const int rx = 5, ry = 21 - rh - rise; fdR(ox, oy, rx, ry, 6, rh, fdK(235, 235, 240));
      if (p == 255 || rh > 12) { fdT(ox, oy, rx, ry, rx + 6, ry, rx + 3, ry - 7, fdK(220, 60, 60)); fdR(ox, oy, rx + 2, ry + 7, 2, 2, fdK(120, 200, 255)); fdT(ox, oy, rx, ry + rh - 8, rx - 4, ry + rh, rx, ry + rh, fdK(220, 60, 60)); fdT(ox, oy, rx + 6, ry + rh - 8, rx + 10, ry + rh, rx + 6, ry + rh, fdK(220, 60, 60)); }
      if (rise > 0 || (A == 9 && fondDuree() && FD.t * 100UL / fondDuree() > 85)) for (int k = 0; k < 5; k++) cv.fillCircle(ox + fdS(8) + random(-2, 3), oy + fdS(21 - rise + 4 + k * 4), fdMx(1, fdS(6 - k)), k < 2 ? C(255, 220, 80) : C(255, 120, 40));
      break; }
  }
}
static void fdFumee(int x, int y, int n, int up, uint32_t m, int salt) {      // une colonne de fumée qui monte et grossit
  for (int s = 0; s < n; s++) { const int ph = (int)((m / 60 + s * (up * 2 / fdMx(1, n)) + salt * 7) % (uint32_t)(up * 2)); const int r = 1 + ph * 3 / (up * 2); cv.fillCircle(x + (int)(sinf(m / 500.0f + s + salt) * 2) + ph / 8, y - ph * fdZ / 12, fdMx(1, r * fdZ / 8), fdKc(mel565(C(200, 200, 205), C(80, 80, 90), ph * 200 / (up * 2)))); }
}
static void fdVil(int i, uint32_t m, bool malade) {
  const FdV& v = fv[i]; const int z = fdZ; const int x = (int)(v.x * z / 8.0f) - fdCamX, y = 22 + (int)(v.y * z / 8.0f) - fdCamY; if (x < -6 || x > 326 || y < 18 || y > 206) return;
  const uint16_t sh = malade ? fdK(130, 190, 90) : (i % 3 == 0 ? fdK(220, 80, 70) : (i % 3 == 1 ? fdK(80, 120, 220) : fdK(240, 200, 90)));
  if (z < 5) { cv.drawPixel(x, y, sh); return; }
  if (v.st == 3) { cv.fillRect(x - 1, y - 1, 3, 1, sh); cv.drawPixel(x + 2, y - 1, fdK(255, 220, 180)); return; }
  const bool bend = (v.st == 2 && v.job == J_FARM); const bool tap = (v.st == 2 && (v.job == J_DELIV || v.job == J_CHOP)); const int k = bend ? 2 : 0; const bool leg = ((m / 150 + i) & 1);
  cv.fillRect(x - 1, y - 4 + k, 3, 3, sh); cv.fillRect(x - 1, y - 6 + k, 2, 2, fdK(255, 220, 180)); cv.drawPixel(x + (leg ? -1 : 1), y - 1, fdK(60, 40, 30)); cv.drawPixel(x + (leg ? 1 : -1), y, fdK(60, 40, 30));
  if (v.carry == 1) cv.fillRect(x - 3, y - 8, 6, 2, fdK(130, 90, 50)); else if (v.carry == 2) cv.fillRect(x - 2, y - 8, 4, 3, fdK(150, 150, 160)); else if (v.carry == 3) cv.fillRect(x - 2, y - 8, 4, 3, fdK(230, 200, 80)); else if (v.carry == 4) cv.fillRect(x - 2, y - 8, 4, 3, fdK(190, 90, 70));
  if (tap && ((m / 120 + i) % 2 == 0)) { cv.drawPixel(x + 3, y - 6, C(255, 240, 160)); cv.drawPixel(x + 4, y - 7, C(255, 240, 160)); }
}
static void fdBatCtr(int k, float& wx, float& wy, int jit) { if (k < 0 || k >= fbN) { wx = FD_CX * 8 + 4 + random(-jit, jit + 1); wy = FD_CY * 8 + 14 + random(0, 5); return; } wx = fb[k].x * 8 + FD_FW[fb[k].t] * 4 + random(-jit, jit + 1); wy = fb[k].y * 8 + FD_FH[fb[k].t] * 8 + 3 + random(0, 5); }
static void fdPick(int i, bool nuit, uint32_t m) {
  FdV& v = fv[i]; v.carry = 0; v.n = 0; v.st = 1; float wx, wy;
  if (nuit) { int c[12], n = 0; for (int k = 0; k < fbN && n < 12; k++) if (fb[k].t == T_HUT || fb[k].t == T_FEU) c[n++] = k; fdBatCtr(n ? c[random(n)] : -1, wx, wy, 5); v.job = J_SLEEP; v.tx = wx; v.ty = wy; return; }
  int site = -1; const int s0 = fbN ? random(fbN) : 0;
  for (int q = 0; q < fbN; q++) { const int k = (s0 + q) % fbN; if (fb[k].pg < 255) { int c = 0; for (int j = 0; j < FD_NV; j++) if (j != i && (fv[j].job == J_PICK || fv[j].job == J_DELIV) && fv[j].tgt == k) c++; if (c < 3) { site = k; break; } } }
  if (site >= 0 && random(100) < 85) {
    bool ok = false; for (int q = 0; q < 14 && !ok; q++) { const int cx = fb[site].x + random(-14, 15), cy = fb[site].y + random(-10, 11); if (cx < 2 || cy < 2 || cx >= FD_W - 2 || cy >= FD_H - 2) continue; const int ty = fdTer[cy * FD_W + cx]; if ((ty & 7) == 2 || (FD.age >= 5 && (ty & 3) == 3)) { wx = cx * 8 + 4; wy = cy * 8 + 9; ok = true; } }
    if (!ok) fdBatCtr(-1, wx, wy, 14);
    v.job = J_PICK; v.tgt = (uint8_t)site; v.tx = wx; v.ty = wy; return;
  }
  const int r = random(100); const int nc = fdCount(T_CHAMP);
  if (r < 30 && nc) { int c = random(nc), k = 0; for (int q = 0; q < fbN; q++) if (fb[q].t == T_CHAMP) { if (k == c) { v.tgt = (uint8_t)q; break; } k++; } v.job = J_FARM; v.tx = fb[v.tgt].x * 8 + 8; v.ty = fb[v.tgt].y * 8 + 17; return; }
  if (r < 55 && fbN) {
    for (int q = 0; q < 24; q++) { const FdB& b = fb[random(fbN)]; const int cx = b.x + random(-9, 10), cy = b.y + random(-7, 8); if (cx < 2 || cy < 2 || cx >= FD_W - 2 || cy >= FD_H - 2) continue; if ((fdTer[cy * FD_W + cx] & 7) == 2) { v.job = J_CHOP; v.tx = cx * 8 + 4; v.ty = cy * 8 + 9; return; } }
  }
  v.job = J_WANDER; if (fbN && random(100) < 80) fdBatCtr(random(fbN), wx, wy, 14); else fdBatCtr(-1, wx, wy, 40); v.tx = wx; v.ty = wy;
}
static void fdArrive(int i, uint32_t m) {
  FdV& v = fv[i];
  switch (v.job) {
    case J_PICK: if (v.tgt < fbN && fb[v.tgt].pg < 255) { v.carry = FD.age >= 7 ? 4 : (FD.age >= 5 ? 2 : 1); v.job = J_DELIV; float wx, wy; fdBatCtr(v.tgt, wx, wy, 6); v.tx = wx; v.ty = wy; v.st = 1; } else { v.st = 0; v.job = J_WANDER; } break;
    case J_DELIV: v.st = 2; v.t = m + 1200; v.n = 0; break;
    case J_FARM: v.st = 2; v.t = m + 3000; break;
    case J_CHOP: v.st = 2; v.t = m + 2400; break;
    case J_STORE: v.carry = 0; v.st = 2; v.job = J_WANDER; v.t = m + 300; break;
    case J_SLEEP: v.st = 3; break;
    default: v.st = 2; v.t = m + 500 + random(2500); break;
  }
}
static void fdDone(int i, uint32_t m) {
  FdV& v = fv[i]; float wx, wy;
  switch (v.job) {
    case J_DELIV: v.carry = 0; v.st = 0; break;
    case J_FARM: v.carry = 3; v.job = J_STORE; fdBatCtr(fbN ? random(fbN) : -1, wx, wy, 6); v.tx = wx; v.ty = wy; v.st = 1; break;
    case J_CHOP: { const int cx = (int)(v.tx / 8), cy = (int)(v.ty / 8); if (cx > 0 && cy > 0 && cx < FD_W && cy < FD_H) { uint8_t& c = fdTer[cy * FD_W + cx]; if ((c & 7) == 2) { c = (c & 8) ? 0 : (uint8_t)((c & 3) | 4); fdSale = true; } } v.carry = 1; v.job = J_STORE; fdBatCtr(fbN ? random(fbN) : -1, wx, wy, 6); v.tx = wx; v.ty = wy; v.st = 1; break; }
    default: v.st = 0; break;
  }
}
static void fdVMaj(int i, float dt, uint32_t m, bool nuit, float spd) {
  FdV& v = fv[i];
  if (nuit && v.job != J_SLEEP && v.st != 3) { v.st = 0; v.job = J_WANDER; }
  if (!nuit && v.job == J_SLEEP) { v.job = J_WANDER; v.st = 0; }
  if (v.st == 0) { fdPick(i, nuit, m); return; }
  if (v.st == 1) {
    const float dx = v.tx - v.x, dy = v.ty - v.y, d = hypotf(dx, dy), s = 16.0f * spd * dt * (v.carry ? 0.8f : 1.0f);
    if (d <= s + 0.5f) { v.x = v.tx; v.y = v.ty; fdArrive(i, m); }
    else { const float nx = v.x + dx / d * s, ny = v.y + dy / d * s; if (fdLand(nx, ny)) { v.x = nx; v.y = ny; } else { v.st = 2; v.job = J_WANDER; v.t = m + 400; v.carry = 0; } }
  } else if (v.st == 2) {
    if (v.job == J_DELIV && v.n < 3 && (long)(m - (v.t - 1200 + 400 * (v.n + 1))) >= 0) { v.n++; fdAddPg(v.tgt, 14); }
    if ((long)(m - v.t) >= 0) fdDone(i, m);
  }
}
static void fdRoute(const FdB& b, int A) {
  if (b.par == 255 || b.par >= fbN) return; const FdB& p = fb[b.par]; const int z = fdZ;
  const int xa = p.x + FD_FW[p.t] / 2, ya = p.y + FD_FH[p.t], xb = b.x + FD_FW[b.t] / 2, yb = b.y + FD_FH[b.t]; const int l1 = abs(xb - xa), l2 = abs(yb - ya);
  const float tot = (float)(l1 + l2) * b.rp / 255.0f; const int tw = z >= 8 ? 3 : (z >= 5 ? 2 : 1);
  const uint16_t col = A <= 3 ? fdK(150, 115, 75) : (A <= 5 ? fdK(165, 145, 112) : (A <= 7 ? fdK(140, 140, 150) : fdK(72, 74, 82)));
  const int px0 = xa * z + z / 2 - fdCamX, py0 = 22 + ya * z + z / 2 - fdCamY; const float s1 = fminf(tot, (float)l1), s2 = fmaxf(0.0f, tot - l1);
  if (px0 < -400 || px0 > 720 || py0 < -300 || py0 > 500) return;
  { const int len = (int)(s1 * z); const int sg = xb >= xa ? 1 : -1; if (len > 0) cv.fillRect(sg > 0 ? px0 - tw / 2 : px0 - len - tw / 2 + 1, py0 - tw / 2, len + tw, tw, col); }
  if (s2 > 0) { const int len = (int)(s2 * z); const int sg = yb >= ya ? 1 : -1; const int px1 = (xb * z + z / 2 - fdCamX); if (len > 0) cv.fillRect(px1 - tw / 2, sg > 0 ? py0 - tw / 2 : py0 - len - tw / 2 + 1, tw, len + tw, col); }
  if (b.rp < 255 && z >= 5) { const float s = tot; float fx, fy; if (s <= l1) { fx = xa + (xb >= xa ? s : -s); fy = ya; } else { fx = xb; fy = ya + (yb >= ya ? s - l1 : -(s - l1)); } cv.fillRect((int)(fx * z + z / 2) - fdCamX - 1, 22 + (int)(fy * z + z / 2) - fdCamY - 3, 2, 3, C(255, 160, 40)); }
}
static void fdRoutePos(const FdB& b, float u, float& cx, float& cy, bool& horiz) {
  const FdB& p = fb[b.par]; const float xa = p.x + FD_FW[p.t] / 2 + 0.5f, ya = p.y + FD_FH[p.t] + 0.5f, xb = b.x + FD_FW[b.t] / 2 + 0.5f, yb = b.y + FD_FH[b.t] + 0.5f; const float l1 = fabsf(xb - xa), l2 = fabsf(yb - ya), s = u * (l1 + l2);
  if (s <= l1) { cx = xa + (xb >= xa ? s : -s); cy = ya; horiz = true; } else { cx = xb; cy = ya + (yb >= ya ? s - l1 : -(s - l1)); horiz = false; }
}
static void fdBtn(int x, int y, int w, int h, const char* s, uint16_t f) { cv.fillRoundRect(x, y, w, h, 6, f); cv.drawRoundRect(x, y, w, h, 6, C(255, 230, 120)); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(s, x + w / 2, y + h / 2); cv.setTextDatum(top_left); }
void dessinerFond() {
  if (!fdTer) { cv.fillRect(0, 0, 320, 200, C(8, 8, 24)); dessinerBarre(); composerGlisse(); pointsPieces(); pousserAccueil(); return; }
  const uint32_t m = millis(); float dt = (m - fdLastDraw) / 1000.0f; if (dt > 0.1f || dt < 0.0f) dt = 0.033f; fdLastDraw = m;
  const bool lancement = (fdLancT && m - fdLancT < 7000); const int A = lancement ? 9 : FD.age; fdZ = FD_ZP[fdZi]; const int z = fdZ;
  const float ph = (m % 40000) / 40000.0f, lum = constrain(0.5f + 0.9f * sinf(ph * 6.2832f), 0.0f, 1.0f); const int nk = (int)(255 * (1 - lum)); const int sea = (m % 160000) / 40000; const bool nuit = lum < 0.25f;
  const bool seche = (fdEv == 2 && m < fdEvFin);
  fdNc = C(8, 12, 40); fdNk = nk * 72 / 100; fdTk = 0; fdTc = 0;
  if (fdEv == 1 && m < fdEvFin) { fdTc = C(40, 50, 80); fdTk = 70; if ((m / 300) % 7 == 0) { fdTc = C(255, 255, 255); fdTk = 170; } } else if (seche) { fdTc = C(190, 160, 70); fdTk = 60; } else if (fdEv == 3 && m < fdEvFin) { fdTc = C(120, 200, 80); fdTk = 60; }
  if (lancement && fdFoc) { fdFoc = false; for (int i = 0; i < fbN; i++) if (fb[i].t == T_FUSEE) { fdZi = 0; fdZ = 8; fdCenter(fb[i].x + 1.0f, fb[i].y - 2.0f); } }
  const int shk = (m < fdSeismeFin) ? random(-2, 3) : 0; const int camX = fdCamX; fdCamX += shk;
  cv.setClipRect(0, 22, 320, 178);
  static const uint16_t SOL[4] = {0x5D4B, 0x9D0A, 0xB3A6, 0xEF7D};
  cv.fillRect(0, 22, 320, 178, fdK(35, 85, 150));
  { const int mx0 = -fdCamX, my0 = 22 - fdCamY; cv.fillRect(mx0, my0, FD_W * z, FD_H * z, fdKc(SOL[sea])); }
  // le terrain : eau, collines, forêts (les souches restent là où on a coupé)
  { const int st = z == 2 ? 2 : 1; int cx0 = fdMx(0, fdCamX / z), cx1 = fdMn(FD_W - 1, (fdCamX + 320) / z), cy0 = fdMx(0, fdCamY / z), cy1 = fdMn(FD_H - 1, (fdCamY + 178) / z); cx0 -= cx0 % st; cy0 -= cy0 % st;
    const uint16_t cEau = fdK(60, 120, 200), cEau2 = fdK(120, 175, 235), cRoc = fdK(130, 130, 140), cRoc2 = fdK(95, 95, 105), cArb = fdK(40, 125, 55), cArb2 = fdK(55, 150, 65), cTr = fdK(90, 60, 30);
    for (int cy = cy0; cy <= cy1; cy += st) for (int cx = cx0; cx <= cx1; cx += st) {
      const uint8_t t = fdTer[cy * FD_W + cx]; const int ty = t & 3; const int sx = cx * z - fdCamX, sy = 22 + cy * z - fdCamY;
      if (ty == 0 && !(t & 4)) continue;
      if (ty == 1) { cv.fillRect(sx, sy, z * st, z * st, cEau); if (z >= 5 && ((m >> 8) + cx * 3 + cy * 5) % 11 == 0) cv.drawFastHLine(sx + 1, sy + z / 2, z - 2, cEau2); }
      else if (ty == 3) { if (z >= 5) { cv.fillRect(sx, sy + z / 2, z, z - z / 2, cRoc); cv.fillTriangle(sx, sy + z / 2, sx + z, sy + z / 2, sx + z / 2, sy, cRoc2); } else cv.fillRect(sx, sy, z * st, z * st, cRoc); }
      else if (t & 4) { if (z >= 5) cv.fillRect(sx + 2 + fdH(cx + cy * 7, 3), sy + z - 2, 2, 1, cTr); }
      else { if (z >= 8) { const int j = fdH(cx * 31 + cy, 3); cv.fillRect(sx + 3 + j, sy + 5, 2, 3, cTr); cv.fillCircle(sx + 4 + j, sy + 3, 4, ((cx + cy) & 1) ? cArb : cArb2); } else if (z >= 5) { cv.fillRect(sx + 2, sy + 3, 1, 2, cTr); cv.fillCircle(sx + 3, sy + 2, 2, cArb); } else cv.fillRect(sx, sy, z * st, z * st, cArb); }
    } }
  // les lueurs de la nuit sur le sol
  if (nk > 90 && A >= 1) for (int i = 0; i < fbN; i++) if ((fb[i].t == T_FEU && A < 6) || (fb[i].t == T_FORGE && fb[i].pg == 255)) { const int sx = fb[i].x * z + z / 2 - fdCamX, sy = 22 + fb[i].y * z + z / 2 - fdCamY; if (sx > -30 && sx < 350 && sy > -10 && sy < 230) cv.fillCircle(sx, sy, z * 3, fdKc(mel565(SOL[sea], C(255, 160, 60), 95))); }
  // routes puis bâtiments (triés par profondeur)
  for (int i = 0; i < fbN; i++) fbOrd[i] = (uint8_t)i;
  for (int i = 1; i < fbN; i++) { const uint8_t o = fbOrd[i]; const int key = fb[o].y + FD_FH[fb[o].t]; int j = i - 1; while (j >= 0 && fb[fbOrd[j]].y + FD_FH[fb[fbOrd[j]].t] > key) { fbOrd[j + 1] = fbOrd[j]; j--; } fbOrd[j + 1] = o; }
  for (int i = 0; i < fbN; i++) fdRoute(fb[i], A);
  const int rise = lancement ? (int)((m - fdLancT) * 90 / 1000) : 0;
  for (int q = 0; q < fbN; q++) { const int i = fbOrd[q]; fdBat(fb[i], i, m, A, fb[i].t == T_FUSEE ? rise : 0, seche); }
  // bateaux, charrettes, voitures, animaux
  if (z >= 3) {
    for (int i = 0; i < fbN; i++) if (fb[i].t == T_QUAI) { int wx = -1, wy = -1; for (int j = -3; j <= 3 && wx < 0; j++) for (int k = -3; k <= 3; k++) { const int cx = fb[i].x + 1 + k, cy = fb[i].y + j; if (cx > 1 && cy > 1 && cx < FD_W - 1 && cy < FD_H - 1 && (fdTer[cy * FD_W + cx] & 3) == 1) { wx = cx; wy = cy; break; } } if (wx < 0) continue;
      const float bx = wx * 8 + 4 + sinf(m / 1900.0f + i) * 10, by = wy * 8 + 4 + cosf(m / 1400.0f + i) * 4; if (!fdLand(bx, by)) { const int sx = (int)(bx * z / 8) - fdCamX, sy = 22 + (int)(by * z / 8) - fdCamY; if (z >= 5) { cv.fillRect(sx - 3, sy, 7, 2, fdK(120, 80, 45)); cv.fillRect(sx, sy - 5, 1, 5, fdK(90, 60, 35)); cv.fillTriangle(sx + 1, sy - 5, sx + 1, sy - 1, sx + 4, sy - 1, fdK(245, 245, 235)); } else cv.fillRect(sx, sy, 2, 1, fdK(245, 245, 235)); } }
    if (A >= 5) { const int nv = A >= 8 ? 6 : (A == 7 ? 3 : 2); for (int k = 0; k < nv && fbN > 2; k++) { const int ii = 1 + (k * 7 + 3) % (fbN - 1); const FdB& b = fb[ii]; if (b.par == 255 || b.par >= fbN || b.rp < 255 || b.pg < 255) continue; const float u = (float)((m / (3 + k)) % 4000) / 2000.0f; const float uu = u <= 1 ? u : 2 - u; float cx, cy; bool hz; fdRoutePos(b, uu, cx, cy, hz); const int sx = (int)(cx * z) - fdCamX, sy = 22 + (int)(cy * z) - fdCamY;
        if (A >= 8) { cv.fillRect(sx - 2, sy - 1, hz ? 5 : 3, hz ? 3 : 5, k & 1 ? fdK(220, 60, 50) : fdK(60, 120, 220)); if (z >= 5) cv.drawPixel(sx, sy, C(190, 220, 255)); } else if (z >= 5) { cv.fillRect(sx - 2, sy - 2, 4, 2, fdK(140, 95, 55)); cv.drawPixel(sx - 2, sy, fdK(40, 30, 20)); cv.drawPixel(sx + 1, sy, fdK(40, 30, 20)); cv.fillRect(sx + 2, sy - 3, 2, 2, fdK(120, 80, 50)); } else cv.drawPixel(sx, sy, fdK(140, 95, 55)); } }
  }
  if (z >= 5) {
    for (int i = 0; i < 5; i++) { const float bx = fmodf(m / (60.0f + i * 9) + i * 190, FD_W * 8.0f), by = 40 + i * 90 + sinf(m / 700.0f + i) * 8; const int sx = (int)(bx * z / 8) - fdCamX, sy = 22 + (int)(by * z / 8) - fdCamY; const int w = (m / 160 + i) % 2; cv.drawLine(sx - 2, sy - w, sx, sy, fdK(40, 40, 50)); cv.drawLine(sx, sy, sx + 2, sy - w, fdK(40, 40, 50)); }
  }
  // les bonshommes
  const int np = fdMn(FD_NV, fdMx(2, (int)FD.pop / 3)); const bool malade = (fdEv == 3 && m < fdEvFin); const float spd = FD.vit == 4 ? 1.6f : 1.0f;
  for (int i = 0; i < np; i++) fdVMaj(i, dt, m, nuit, spd);
  for (int i = 0; i < np; i++) fdVil(i, m, malade);
  // fumée, feux, incendie
  if (z >= 3) for (int q = 0; q < fbN; q++) { const FdB& b = fb[q]; if (b.pg < 255) continue; const int sx = b.x * z - fdCamX, sy = 22 + b.y * z - fdCamY; if (sx < -30 || sx > 350 || sy < -10 || sy > 260) continue;
    if (b.t == T_FORGE) fdFumee(sx + z * 13 / 8, sy - z / 2, 3, 20, m, q); else if (b.t == T_USINE) { fdFumee(sx + z * 6 / 8, sy - z / 2, 4, 30, m, q); fdFumee(sx + z * 16 / 8, sy - z / 2, 4, 30, m, q + 3); } else if (b.t == T_HUT && b.lv >= 2 && b.lv <= 4 && z >= 5 && (q % 2)) fdFumee(sx + z * 9 / 8, sy - z * (b.lv * 2 + 4) / 8, 2, 14, m, q); else if (b.t == T_FEU && A < 6 && z >= 5) fdFumee(sx + z / 2, sy, 2, 14, m, q); }
  if (fdIncB >= 0 && fdIncB < fbN && m < fdIncFin) { const FdB& b = fb[fdIncB]; const int sx = b.x * z + z / 2 - fdCamX, sy = 22 + (b.y + FD_FH[b.t]) * z - fdCamY; for (int k = 0; k < 6; k++) cv.fillTriangle(sx - z + k * z / 3, sy, sx - z + k * z / 3 + z / 2, sy, sx - z + k * z / 3 + z / 4 + (int)(sinf(m / 70.0f + k) * 2), sy - z - (int)((m / 60 + k * 3) % 9), k & 1 ? C(255, 210, 60) : C(255, 90, 20)); fdFumee(sx, sy - z, 4, 24, m, 9); }
  if (fdEv == 4 && m < fdEvFin && fdEvB < fbN && z >= 5) { const FdB& b = fb[fdEvB]; const int sx = b.x * z - fdCamX, sy = 22 + (b.y + FD_FH[b.t]) * z - fdCamY + 4; for (int i = 0; i < 6; i++) { cv.fillRect(sx - 20 + i * 3, sy, 2, 5, C(200, 50, 50)); cv.fillRect(sx + 24 - i * 3, sy, 2, 5, C(60, 80, 200)); cv.drawPixel(sx + 2 + random(18), sy - 2 + random(6), C(255, 230, 90)); } }
  // météo
  if (fdEv == 1 && m < fdEvFin) for (int i = 0; i < 40; i++) cv.drawLine((i * 29 + m / 6) % 320, 22 + (i * 17 + m / 3) % 178, (i * 29 + m / 6) % 320 - 2, 22 + (i * 17 + m / 3) % 178 + 6, C(150, 180, 255));
  if (m < fdPluieFin) { const int px = (int)(fdPluieX * z / 8.0f) - fdCamX, py = 22 + (int)(fdPluieY * z / 8.0f) - fdCamY; for (int i = 0; i < 26; i++) { const int x = px - 40 + (i * 7) % 80, y = py - 40 + (i * 13 + m / 4) % 80; cv.drawLine(x, y, x - 1, y + 5, C(130, 170, 255)); } }
  if (fdEv == 5 && m < fdEvFin) { cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 230, 90)); cv.drawString("?!", 160, 70); cv.setTextDatum(top_left); }
  // la vitre du Savant : parfois ils l'aperçoivent
  { const uint32_t bk = m / 90000; const uint32_t ps = m % 90000; if (bk != fdSavBucket && ps < 400) { fdSavBucket = bk; fdSavTxt = (FD.mem == 1) ? 0 : (FD.mem == 2 ? 1 : random(2)); fondNote(fdSavTxt == 0 ? "Ils ont aperçu le Savant : un dieu !" : "Ils ont aperçu le Savant : un monstre !"); }
    if (ps < 6000) { cv.fillRect(224, 28, 44, 44, C(70, 50, 40)); cv.fillRect(227, 31, 38, 38, C(150, 200, 230)); cv.fillCircle(246, 52, 10, C(250, 215, 190)); cv.fillCircle(246, 46, 11, C(240, 240, 250)); cv.fillCircle(242, 52, 3, C(255, 255, 255)); cv.fillCircle(250, 52, 3, C(255, 255, 255)); cv.drawCircle(242, 52, 3, C(30, 30, 40)); cv.drawCircle(250, 52, 3, C(30, 30, 40)); if (fdSavTxt == 0) cv.drawCircle(246, 40, 14, C(255, 235, 120)); else cv.fillRect(241, 51, 3, 2, C(220, 30, 30)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(fdSavTxt == 0 ? "Un dieu !" : "Un monstre !", 246, 74); cv.setTextDatum(top_left); } }
  if (noelActif()) {      // 3.1.69 : Noël au village : lumières sur les maisons, sapin, traîneau, neige
    for (int i = 0; i < fbN && z >= 5; i++) if (fb[i].pg == 255) { const int sx = fb[i].x * z - fdCamX, sy = 22 + fb[i].y * z - fdCamY; if (sx > -10 && sx < 330 && sy > 14 && sy < 210) noelLumieresToit(sx, sy, z, m, i); }
    noelFondateursDessiner(z, fdCamX, fdCamY, m);
  }
  cv.clearClipRect(); fdCamX = camX;
  // en-tête, indicateurs et boutons
  cv.fillRect(0, 0, 320, 22, C(8, 8, 24));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(String("Âge : ") + FD_AGE[A] + "  Pop " + FD.pop + "  Bât " + fbN + "  Civ " + FD.civ, 4, 3);
  { String s; if (FD.vit == 3) s = "En pause"; else if (A >= 9) s = String("Départ dans ") + dureeTexte(fdMx(1, (int)((fondDuree() > FD.t ? fondDuree() - FD.t : 1) / 60))); else { const uint32_t dA = A == 0 ? fondDuree() / 10 : fondDuree(); const uint32_t sec = dA > FD.t ? dA - FD.t : 1; s = String(A == 0 ? "Premier feu dans " : "Prochaine découverte : ") + (sec < 120 ? String(sec) + " s" : dureeTexte(fdMx(1, (int)(sec / 60)))); } cv.setTextColor(C(255, 235, 150)); cv.drawString(s, 4, 13); }
  if (A == 0) { cv.fillRect(40, 96, 240, 18, C(8, 8, 24)); cv.setTextDatum(top_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Touche le sol : allume le premier feu", 160, 100); cv.setTextDatum(top_left); }
  fdBtn(288, 28, 28, 24, "+", C(40, 60, 110)); fdBtn(288, 56, 28, 24, "-", C(40, 60, 110)); fdBtn(288, 84, 28, 24, "o", C(40, 60, 110));
  { static const char* const ZN[4] = {"Proche", "Moyen", "Large", "Tout"}; cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(top_center); cv.drawString(ZN[fdZi], 302, 112); cv.setTextDatum(top_left); }
  fdBtn(6, 174, 84, 22, FD_VIT[FD.vit], C(40, 60, 110)); fdBtn(94, 174, 62, 22, "Histoire", C(90, 60, 100));
  dessinerBarre(); composerGlisse(); pointsPieces(); pousserAccueil();
}
void fondToucher(const m5::touch_detail_t& tt) {
  static bool dn = false, pan = false, bord = false, pin = false; static int sx = 0, sy = 0, lx = 0, ly = 0; static uint32_t st = 0; static float p0 = 1;
  const int x = tt.x, y = tt.y; const uint32_t m = millis();
  if (M5.Touch.getCount() >= 2) { const auto a = M5.Touch.getDetail(0), b = M5.Touch.getDetail(1); const float d = hypotf((float)(a.x - b.x), (float)(a.y - b.y)); if (!pin) { pin = true; p0 = fmaxf(10.0f, d); } else if (d > p0 * 1.4f) { fdZoom(-1); p0 = d; } else if (d < p0 * 0.7f) { fdZoom(1); p0 = d; } dn = false; return; }
  pin = false;
  if (tt.wasPressed()) {
    if (y >= 204) { int b = constrain((x - 4) / 106, 0, 2); if (b == 1 && x >= 161) { pageRetourPerso = 24; page = 24; bip(700, 40); } else actionBarre(b); return; }
    if (x >= 288 && x < 316 && y >= 28 && y < 52) { fdZoom(-1); return; }
    if (x >= 288 && x < 316 && y >= 56 && y < 80) { fdZoom(1); return; }
    if (x >= 288 && x < 316 && y >= 84 && y < 108) { float sx2 = 0, sy2 = 0; for (int i = 0; i < fbN; i++) { sx2 += fb[i].x + 0.5f; sy2 += fb[i].y + 0.5f; } if (fbN) fdCenter(sx2 / fbN, sy2 / fbN); else fdCenter(FD_CX, FD_CY); bip(700, 25); return; }
    if (x >= 6 && x < 90 && y >= 174 && y < 196) { FD.vit = fdVSuiv(FD.vit); fdSale = true; fondSauver(); bip(800, 30); return; }
    if (x >= 94 && x < 156 && y >= 174 && y < 196) { page = 41; bip(700, 40); return; }
    dn = true; pan = false; bord = (x < 20 || x >= 300); sx = lx = x; sy = ly = y; st = m;
  }
  if (dn && tt.isPressed()) {
    if (!pan && hypotf((float)(x - sx), (float)(y - sy)) > 9) pan = true;
    if (pan) { if (bord) { if (abs(x - sx) >= 70 && abs(y - sy) < 35 && m - st < 450) { dn = false; changerPieceGlisse(x < sx ? 1 : -1); return; } } else { fdCamX -= (x - lx); fdCamY -= (y - ly); fdClampCam(); fdVueSale = true; } lx = x; ly = y; }
  }
  if (dn && tt.wasReleased()) { dn = false; if (!pan && m - st < 600 && y > 22 && y < 204) { const int z = FD_ZP[fdZi]; fondDieu((x + fdCamX) * 8.0f / z, (y - 22 + fdCamY) * 8.0f / z); } }
}
void dessinerFondHistoire() {      // page 41 : l'histoire des Fondateurs, âge par âge
  cadrePage("Histoire des Fondateurs"); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  cv.setTextColor(C(255, 235, 150)); cv.drawString(String("Civilisation ") + FD.civ + "   Pop " + FD.pop + "   Bât " + fbN + "   Séismes " + FD.quakes + (FD.mem == 1 ? "   Ils te vénèrent" : (FD.mem == 2 ? "   Ils te craignent" : "")), 8, 28);
  for (int a = 1; a < 10; a++) { const bool ok = (FD.age >= a) || (FD.hist & (1 << a)); cv.setTextColor(ok ? C(120, 255, 150) : C(110, 115, 150)); cv.drawString(String(ok ? "+ " : "- ") + FD_AGE[a] + (ok ? String(" : ") + FD_TXT[a] : String("")), 8, 44 + (a - 1) * 15); }
  cv.setTextColor(C(200, 205, 240)); cv.drawString(String("Vitesse : ") + FD_VIT[FD.vit] + "  (touche pour changer)", 8, 184);
  boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void toucherFondHistoire(int x, int y, bool clic) { if (!clic) return; if (y >= 206 && x < 104) { page = 0; bip(700, 40); } else if (y >= 178 && y < 204) { FD.vit = fdVSuiv(FD.vit); fdSale = true; fondSauver(); bip(800, 30); } }
