#pragma once
// fluide.h : Nano, le 4e personnage (3.1.48).
// Une boule faite d'un fluide de nanoparticules (56 grains au plus) qui change de forme : boule, serpent, main, oiseau, cube, vague,
// pointes, nuage, copie d'un objet de la pièce, flaque. Chaque grain est tiré vers sa place dans la forme voulue par un ressort :
// le passage d'une forme à l'autre est donc fluide et animé. La forme dépend de son humeur, des caresses, des secousses,
// de l'inclinaison du Core2, du bruit, de son âge et de ses gestes à lui.
// Ce fichier est inclus dans le programme principal, après les définitions du personnage (P, W, FA, phase(), cv, C()...).
#include <M5Unified.h>

void dessinerChapeau(int px, int yTop, int w);                              // définis dans le programme principal
void jetsEnergie(int cx, int yBase, float haut, int n, float ecartX);

#define NP_FLU 112      // grains au plus (réglage « Finesse de Nano » : fin 100, normal 56, léger 32 ; et baisse automatique si la cadence d'images descend sous 20 par seconde)
static uint8_t fluFin = 1;      // 0 fin, 1 normal, 2 léger (clé mémoire fluf)
static float fluAuto = 1.0f;    // 0,45 à 1 : réduction automatique du nombre de grains
static int fluNPrev = 0;
static float *fpx = nullptr, *fpy = nullptr, *fpz = nullptr, *fvx = nullptr, *fvy = nullptr;     // position (en unités de corps), profondeur, vitesse de chaque grain
static void fluReserver() { if (fpx) return; float* p = (float*)ps_calloc(5 * NP_FLU, sizeof(float)); if (!p) p = (float*)calloc(5 * NP_FLU, sizeof(float)); if (!p) return; fpx = p; fpy = p + NP_FLU; fpz = p + 2 * NP_FLU; fvx = p + 3 * NP_FLU; fvy = p + 4 * NP_FLU; }      // 3.1.75 : les grains de Nano en PSRAM (2,2 Ko de mémoire rapide rendus), réservés au démarrage
static bool fluPret = false;
static uint32_t fluT0 = 0;
static float fluDir = 1.0f, fluSon = 0.0f, fluSlosh = 0.0f, fluVit = 0.9f, fluEcart = 1.1f;
static const char* const NOMS_FORMES_FLUIDE[FL_NB] = {"boule", "serpent", "main", "oiseau", "cube", "vague", "pointes", "nuage", "copie", "flaque"};

// Où va chaque grain pour une forme donnée : x et y en unités de corps (1 = environ un rayon), z de -1 (derrière) à 1 (devant).
static void fluCible(int f, int i, int n, float t, float& x, float& y, float& z) {
  x = 0.0f; y = 0.0f; z = 0.0f;
  switch (f) {
    case FL_SERPENT: {          // un serpent : tête dressée à droite, corps qui ondule au sol
      const int seg = i / 2, ns = (n + 1) / 2;
      const float q = (ns > 1) ? seg / (float)(ns - 1) : 0.0f, side = (i & 1) ? 1.0f : -1.0f;
      const float w = 0.16f * (1.0f - 0.8f * q * q * q) * (q < 0.06f ? 0.8f : 1.0f);
      float lift = 1.0f - q * 3.3f; if (lift < 0.0f) lift = 0.0f; lift *= lift;
      x = 1.35f - q * 2.7f;
      y = 0.66f + 0.15f * sinf(q * 8.0f - t * 4.5f) * (0.2f + 0.8f * q) - lift * (0.6f + 0.08f * sinf(t * 2.2f)) + side * w;
      z = side * 0.3f;
      break; }
    case FL_MAIN: {             // une main ouverte qui salue : paume (grille), cinq doigts qui s'agitent
      const int np = n * 36 / 100;
      if (i < np) { const int cols = 5, rows = (np + cols - 1) / cols, c = i % cols, r = i / cols; x = -0.46f + c * 0.23f; y = 0.0f + (rows > 1 ? r * 0.62f / (rows - 1) : 0.3f); z = 0.1f; }
      else {
        static const float LONG[5] = {0.62f, 0.86f, 1.02f, 0.9f, 0.7f};
        const int k = i - np, fg = k % 5, j = k / 5, per = max(1, (n - np + 4) / 5);
        const float ang = 0.18f * sinf(t * 6.0f + fg * 0.7f) + (fg == 0 ? -0.75f : (fg - 2) * 0.1f), len = LONG[fg] * (j + 1) / (float)per;
        x = -0.46f + fg * 0.23f + sinf(ang) * len; y = 0.02f - cosf(ang) * len; z = 0.1f;
      }
      break; }
    case FL_OISEAU: {           // un oiseau vu de face : corps, tête, queue, deux ailes qui battent
      const float fl = sinf(t * 8.0f), bob = -0.28f - 0.07f * sinf(t * 4.0f);
      const int nb = n * 28 / 100, nh = 5, nt = 4, nw = n - nb - nh - nt;
      if (i < nb) { const float a = i * 2.39996f, r = sqrtf((i + 0.5f) / nb); x = cosf(a) * r * 0.34f; y = bob + sinf(a) * r * 0.46f; z = 0.4f; }
      else if (i < nb + nh) { const int k = i - nb; const float a = k * 2.4f, q = k ? 1.0f : 0.0f; x = cosf(a) * 0.14f * q; y = bob - 0.62f + sinf(a) * 0.12f * q; z = 0.5f; }
      else if (i < nb + nh + nt) { const int k = i - nb - nh; x = (k - 1.5f) * 0.11f; y = bob + 0.52f + (k & 1) * 0.1f; z = 0.2f; }
      else {
        const int k = i - nb - nh - nt, per = max(1, nw / 2); const float side = (k & 1) ? 1.0f : -1.0f, sp = ((k >> 1) + 1) / (float)per, a = 0.25f + 0.85f * fl;
        x = side * (0.28f + sp * 1.1f * cosf(a)); y = bob - 0.12f - sp * 1.1f * sinf(a) + sp * sp * 0.3f; z = -0.2f;
      }
      break; }
    case FL_CUBE: {             // un cube (les 12 arêtes) qui tourne
      const int e = i % 12, k = i / 12, cnt = (n + 11) / 12;
      const float fr = (k + 0.5f) / cnt * 2.0f - 1.0f;
      const int axe = e / 4, c = e % 4, a1 = (axe + 1) % 3, a2 = (axe + 2) % 3;
      float v[3]; v[axe] = fr; v[a1] = (c & 1) ? 1.0f : -1.0f; v[a2] = (c & 2) ? 1.0f : -1.0f;
      const float ay = t * 0.9f, ax = 0.5f + 0.2f * sinf(t * 0.6f);
      const float x1 = v[0] * cosf(ay) + v[2] * sinf(ay), z1 = -v[0] * sinf(ay) + v[2] * cosf(ay), y1 = v[1];
      const float y2 = y1 * cosf(ax) - z1 * sinf(ax), z2 = y1 * sinf(ax) + z1 * cosf(ax);
      x = x1 * 0.5f; y = y2 * 0.5f + 0.15f; z = constrain(z2 * 0.6f, -1.0f, 1.0f);
      break; }
    case FL_VAGUE: {            // une vague : quatre rangées de grains, plus haute quand il y a du bruit
      const int cols = max(2, (n + 3) / 4), c = i / 4, r = i % 4;
      const float xx = -1.4f + 2.8f * (c / (float)(cols - 1)), A = 0.2f + 0.45f * fluSon;
      x = xx; y = 0.28f + r * 0.13f + A * sinf(xx * 3.2f - t * 4.5f + fluSlosh * 3.0f) * (0.75f + 0.25f * sinf(xx * 1.3f + t)); z = (r - 1.5f) * 0.3f;
      break; }
    case FL_POINTES: {          // un oursin : un cœur et dix pointes qui pulsent
      const int core = n * 30 / 100;
      if (i < core) { const float a = i * 2.39996f + t, r = 0.1f + 0.35f * sqrtf((i + 0.5f) / core); x = cosf(a) * r; y = sinf(a) * r * 0.95f; z = 0.2f; }
      else {
        const int k = i - core, ns = 10, sp = k % ns, j = k / ns, per = max(1, (n - core + ns - 1) / ns);
        const float a = sp * 6.28318f / ns + 0.3f * sinf(t * 1.3f);
        const float len = 0.5f + (0.55f + 0.35f * fluSon) * (0.75f + 0.25f * sinf(t * 7.0f + sp * 2.1f)), rr = 0.4f + (len - 0.4f) * (j + 1) / per;
        x = cosf(a) * rr; y = sinf(a) * rr * 0.95f; z = 0.0f;
      }
      break; }
    case FL_NUAGE: {            // un nuage de particules : chaque grain dérive tout seul
      const float A = fluEcart, ph = i * 2.39996f;
      x = A * sinf(t * (0.55f + 0.2f * sinf(ph)) + ph * 1.7f) * (0.5f + 0.5f * cosf(ph * 0.7f));
      y = A * 0.7f * sinf(t * (0.45f + 0.2f * cosf(ph)) + ph) - 0.05f; z = sinf(ph + t * 0.4f);
      break; }
    case FL_COPIE: {            // il copie un objet de la pièce : la balle (copieVar 0), la caisse (1) ou la gamelle (2)
      if (copieVar == 0) { const float a = i * 2.39996f, r = 0.5f * sqrtf((i + 0.5f) / n); x = cosf(a) * r; y = 0.30f + sinf(a) * r; z = 0.3f; }
      else if (copieVar == 1) {
        const float hs = 0.52f; const int np = n * 60 / 100;
        if (i < np) { const float uu = i / (float)np * 4.0f; const int sd = (int)uu; const float fr = (uu - sd) * 2.0f - 1.0f;
          if (sd == 0) { x = fr * hs; y = -hs; } else if (sd == 1) { x = hs; y = fr * hs; } else if (sd == 2) { x = -fr * hs; y = hs; } else { x = -hs; y = -fr * hs; } }
        else { const int k = i - np, m2 = max(1, n - np); const float fr = ((k >> 1) + 0.5f) / max(1.0f, m2 / 2.0f) * 2.0f - 1.0f; x = fr * hs; y = (k & 1) ? fr * hs : -fr * hs; }
        y += 0.35f; z = 0.3f;
      } else {
        const int np = n * 65 / 100;
        if (i < np) { const float a = 3.14159f * i / (float)max(1, np - 1); x = cosf(a) * 0.75f; y = 0.35f + sinf(a) * 0.45f; }
        else { const int k = i - np, m2 = max(1, n - np - 1); x = -0.75f + 1.5f * k / (float)m2; y = 0.35f; }
        z = 0.3f;
      }
      break; }
    case FL_FLAQUE: {           // une flaque : trois rangées de grains étalés au sol
      const int cols = max(2, (n + 2) / 3), c = i / 3, r = i % 3;
      x = -1.55f + 3.1f * (c / (float)(cols - 1));
      const float bord = 1.0f - fabsf(x) / 1.7f;
      y = 0.82f - r * 0.09f * bord + 0.03f * sinf(t * 2.0f + x * 3.0f); z = 0.0f;
      break; }
    default: {                  // la boule : une sphère de grains qui tourne, un peu plus agitée quand il y a du bruit
      const float yy = 1.0f - 2.0f * (i + 0.5f) / n, rr = sqrtf(fmaxf(0.0f, 1.0f - yy * yy)), a = i * 2.39996f + t * fluVit;
      const float R = 0.82f * (1.0f + 0.05f * sinf(t * 2.3f + i) + fluSon * 0.10f * sinf(t * 9.0f + i * 0.7f));
      x = cosf(a) * rr * R; z = sinf(a) * rr; y = yy * R * 0.95f;
      break; }
  }
}

// La forme qu'il prend maintenant : l'humeur d'abord, puis la caresse, son geste, l'inclinaison ; sinon la boule.
static int fluFormeCourante() {
  const uint32_t m = millis(); int f = FL_BOULE;
  switch (P.attitude) {
    case ENERVE: case SURPRIS: f = FL_POINTES; break;                 // il se hérisse
    case PEUR: case ETOURDI: case CHAUD: f = FL_NUAGE; break;         // il se disperse (peur, secousse, chaleur)
    case TRISTE: case SOMMEIL: case PLUIE: f = FL_FLAQUE; break;      // il s'affaisse
    case ECOUTE: f = FL_VAGUE; break;                                 // le bruit le fait onduler
    case AFFAME: f = FL_SERPENT; break;                               // il chasse
    default: break;
  }
  if (f == FL_BOULE && !W.charge) {
    if (m < finCaresse) f = FL_MAIN;                                  // on le caresse : il tend la main
    else if (geste >= G_SERPENT && geste <= G_COPIE) {
      f = (int)(geste - G_SERPENT) + 1;
      if (f == FL_COPIE && !(fabsf(P.x - copieX) + fabsf(P.y - copieY) < 0.3f)) f = FL_BOULE;      // il court vers l'objet, puis le copie
    }
    else if (fabsf(gxL) + fabsf(gzL) > 0.7f) f = FL_VAGUE;            // on penche beaucoup le Core2 : il coule comme une vague
  }
  if (!fluFormeOuverte(f, modeApercu)) f = (f == FL_POINTES) ? FL_NUAGE : FL_BOULE;      // ses formes se débloquent avec l'âge
  return f;
}

static void fluYeux(int f, int n, int px, int py, float u, Phase ph) {
  float ax = 0.0f, ay = 0.0f, esp = 0.3f, tail = 0.12f;
  switch (f) {
    case FL_BOULE: ay = -0.12f; esp = 0.30f; break;
    case FL_FLAQUE: ay = 0.70f; esp = 0.34f; break;
    case FL_SERPENT: ax = (fpx[0] + fpx[1]) * 0.5f; ay = (fpy[0] + fpy[1]) * 0.5f - 0.02f; esp = 0.11f; tail = 0.07f; break;
    case FL_OISEAU: { const int k = n * 28 / 100; ax = fpx[k]; ay = fpy[k]; esp = 0.09f; tail = 0.06f; break; }
    case FL_CUBE: esp = 0.22f; tail = 0.10f; break;
    case FL_POINTES: esp = 0.24f; tail = 0.11f; break;
    default: return;
  }
  const uint32_t m = millis();
  int eo = max(2, (int)(tail * u)); if (ph == BEBE) eo++;
  const int ex1 = px + (int)((ax - esp) * u), ex2 = px + (int)((ax + esp) * u), ey = py + (int)(ay * u) + (int)(regardY * 2.0f);
  const int rg = (int)(regardX * eo * 0.5f);
  const uint16_t blanc = C(235, 245, 255), noir = C(10, 20, 40), pale = C(150, 170, 210);
  const bool clin = (m % 3700) < 120;
  const bool content = (P.attitude == CONTENT) || (m < finCaresse);
  for (int s = 0; s < 2; s++) {
    const int cx = s ? ex2 : ex1;
    if (P.attitude == SOMMEIL || clin) { cv.drawFastHLine(cx - eo, ey, eo * 2 + 1, pale); }
    else if (P.attitude == SURPRIS || P.attitude == PEUR) { cv.fillCircle(cx, ey, eo + 2, blanc); cv.fillCircle(cx, ey, max(1, eo / 3), noir); }
    else if (P.attitude == ETOURDI) { cv.drawLine(cx - eo, ey - eo, cx + eo, ey + eo, blanc); cv.drawLine(cx - eo, ey + eo, cx + eo, ey - eo, blanc); }
    else if (content) { cv.drawArc(cx, ey + eo / 2, max(1, eo - 1), eo + 1, 200, 340, blanc); }
    else { cv.fillCircle(cx, ey, eo, blanc); cv.fillCircle(cx + rg, ey, max(1, eo / 2), noir); }
    if (P.attitude == ENERVE) { const int d = s ? -1 : 1; epais(cx - d * (eo + 3), ey - eo - 5, cx + d * (eo + 3), ey - eo - 1, 3, C(255, 120, 40)); }
  }
}

void dessinerOeufFluide(int px, int py, float e) {        // son œuf : une capsule de confinement où le fluide s'agite
  const uint32_t t = millis(); const int sec = (t / 300) % 2;
  const int w = (int)(24 * e), h = (int)(34 * e), dx = (P.ageMin >= 8) ? (sec ? 2 : -2) : 0, r = max(4, w);
  const uint16_t verre = C(150, 215, 255), liq = C(0, 130, 190), clair = C(150, 255, 255);
  cv.fillEllipse(px + dx, py + h + 3, w + 6, 5, C(40, 10, 60));
  cv.fillRoundRect(px + dx - w, py - h, w * 2, h * 2, r, C(10, 22, 36));
  const int niv = py - h / 4 + (int)(3 * sinf(t / 350.0f));
  cv.fillRoundRect(px + dx - w + 3, niv, w * 2 - 6, py + h - 3 - niv, max(3, r - 3), liq);
  cv.drawFastHLine(px + dx - w + 6, niv, w * 2 - 12, clair);
  for (int i = 0; i < 6; i++) cv.fillCircle(px + dx - w / 2 + (i * 7) % max(1, w), py + (int)((h * 0.55f) * sinf(t / 600.0f + i * 1.3f)), 2, clair);       // les grains
  cv.drawRoundRect(px + dx - w, py - h, w * 2, h * 2, r, verre);
  cv.drawFastVLine(px + dx - w + 5, py - h / 2, h / 2, C(230, 245, 255));
  cv.fillRect(px + dx - w - 3, py + h - 2, w * 2 + 6, 5, C(60, 100, 116));        // son socle
  if (P.ageMin >= 6) { cv.drawLine(px + dx - 6, py - h + 4, px + dx + 1, py - 6, C(255, 255, 255)); cv.drawLine(px + dx + 1, py - 6, px + dx + 9, py - h / 2, C(255, 255, 255)); }      // la capsule se fend
}

void dessinerFluide(int px, int py, float e) {
  const Phase ph = modeApercu ? ADULTE : phase();
  const float u = 34.0f * e * tailleAge(); const uint32_t m = millis(); const float t = m / 1000.0f;
  { static uint32_t tPrev = 0; static int lent = 0, vite = 0; const uint32_t dtm = m - tPrev; tPrev = m;      // cadence d'images : trop lente, on allège
    if (dtm > 0 && dtm < 250 && !modeApercu) { if (dtm > 50) { lent++; vite = 0; } else if (dtm < 36) { vite++; lent = 0; } else { lent = 0; vite = 0; }
      if (lent >= 20) { lent = 0; fluAuto = fmaxf(0.45f, fluAuto * 0.8f); } else if (vite >= 200 && fluAuto < 1.0f) { vite = 0; fluAuto = fminf(1.0f, fluAuto * 1.15f); } } }
  const int base = (fluFin == 0) ? 100 : (fluFin == 2 ? 32 : 56);
  const float kph = (ph == BEBE) ? 0.5f : (ph == ENFANT) ? 0.7f : (ph == ADO) ? 0.85f : 1.0f;
  const int n = constrain((int)(base * kph * fluAuto + 0.5f), 16, NP_FLU);
  if (fluPret && n > fluNPrev && fluNPrev > 0) for (int i = fluNPrev; i < n; i++) { fpx[i] = fpx[i % fluNPrev]; fpy[i] = fpy[i % fluNPrev]; fpz[i] = fpz[i % fluNPrev]; fvx[i] = fvy[i] = 0; }
  fluNPrev = n;
  fluSon = constrain(W.niveauSon / 4000.0f, 0.0f, 1.5f);
  { const float g = constrain(-gxL * 0.5f, -0.5f, 0.5f); fluSlosh += (g - fluSlosh) * 0.15f; }
  fluVit = W.charge ? 4.5f : 0.9f;
  fluEcart = (P.attitude == PEUR || P.attitude == ETOURDI) ? 1.6f : (P.attitude == CHAUD ? 1.35f : 1.1f);
  if (fabsf(P.vx) > 0.05f) fluDir = (P.vx > 0) ? 1.0f : -1.0f;
  const int f = fluFormeCourante();
  // couleur : la sienne, ou celle de l'humeur ; l'ancien grisonne ; en charge il s'éclaire
  uint16_t neon = FA.couleurAuto ? C(110, 200, 255) : C(FA.r, FA.g, FA.b);
  if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
  if (ph == ANCIEN) neon = mel565(neon, C(190, 190, 200), 110);
  if (!modeApercu && W.charge) neon = mel565(neon, C(150, 255, 255), 90 + (int)(60 * sinf(t * 9.0f)));
  const uint16_t sombre = mel565(neon, 0, 190), moyen = mel565(neon, 0, 105), blanc = C(255, 255, 255);
  // les grains avancent vers leur place (ressorts : un peu élastique, donc fluide)
  float dt = (m - fluT0) / 1000.0f; fluT0 = m;
  if (!fluPret) {
    for (int i = 0; i < NP_FLU; i++) { float x, y, z; fluCible(FL_BOULE, i, NP_FLU, t, x, y, z); fpx[i] = x; fpy[i] = y; fpz[i] = z; fvx[i] = 0; fvy[i] = 0; }
    fluPret = true; dt = 0.0f;
  }
  if (dt > 0.001f) {
    if (dt > 0.05f) dt = 0.05f;
    const float hs = constrain(1.0f - 0.6f * sqY + 0.25f * sqX, 0.55f, 1.3f), ws = constrain(1.0f + 0.45f * sqY - 0.5f * sqX, 0.75f, 1.35f);
    const bool rigide = (f == FL_CUBE || f == FL_MAIN);
    const float kp = (ph == ANCIEN) ? 0.6f : (ph == BEBE ? 0.8f : 1.0f), D = rigide ? 11.0f : 8.0f;
    for (int i = 0; i < n; i++) {
      float tx, ty, tz; fluCible(f, i, n, t, tx, ty, tz);
      if (f == FL_SERPENT) tx *= fluDir;
      ty = 0.85f - (0.85f - ty) * hs; tx *= ws;
      tx += fluSlosh * (0.9f - ty) * 0.7f;
      if (ty > 0.9f) ty = 0.9f;
      const float K = 60.0f * (0.75f + ((i * 37) % 11) * 0.05f) * kp * (rigide ? 1.6f : 1.0f);
      fvx[i] += ((tx - fpx[i]) * K - fvx[i] * D) * dt; fpx[i] += fvx[i] * dt;
      fvy[i] += ((ty - fpy[i]) * K - fvy[i] * D) * dt; fpy[i] += fvy[i] * dt;
      fpz[i] += (tz - fpz[i]) * fminf(1.0f, dt * 8.0f);
    }
  }
  // un petit tremblement : il grelotte, il est furieux
  if (P.attitude == FROID) px += ((m / 60) % 2) ? 1 : -1;
  if (P.attitude == ENERVE) { px += random(-2, 3); py += random(-1, 2); }
  // dessin : ombre, puis trois couches de grains (halo sombre, chair, cœur clair) pour que le fluide « fonde » en une seule masse
  float mx = 0.0f, top = 9.0f; int topI = 0;
  for (int i = 0; i < n; i++) { mx += fabsf(fpx[i]); if (fpy[i] < top) { top = fpy[i]; topI = i; } }
  mx /= n;
  cv.fillEllipse(px, py + (int)(0.92f * u) + 2, (int)((0.5f + mx) * u * 0.9f), max(3, (int)(6 * e)), C(40, 10, 60));
  const int rc = max(fluFin == 0 ? 1 : 2, (int)(u * (fluFin == 0 ? 0.055f : (fluFin == 2 ? 0.11f : 0.085f)) + 0.5f));
  for (int i = 0; i < n; i++) cv.fillCircle(px + (int)(fpx[i] * u), py + (int)(fpy[i] * u), rc * 2, sombre);
  for (int i = 0; i < n; i++) cv.fillCircle(px + (int)(fpx[i] * u), py + (int)(fpy[i] * u), rc + max(1, rc / 2), moyen);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
    if ((fpz[i] >= 0.0f) != (pass == 1)) continue;
    const int k = constrain((int)(70 + 70 * fpz[i] - 50 * fpy[i]), 0, 190);
    cv.fillCircle(px + (int)(fpx[i] * u), py + (int)(fpy[i] * u), rc, mel565(neon, blanc, k));
  }
  for (int i = 0; i < n; i++) if (((i * 7 + (int)(m / 110)) % 13) == 0) cv.fillCircle(px + (int)(fpx[i] * u) - rc / 3, py + (int)(fpy[i] * u) - rc / 3, max(1, rc / 2), blanc);      // des éclats qui brillent
  fluYeux(f, n, px, py, u, ph);
  // effets
  if (W.charge && !modeApercu) for (int k = 0; k < 3; k++) {      // en charge : des arcs électriques entre les grains
    const int a = random(n), b = random(n); int x0 = px + (int)(fpx[a] * u), y0 = py + (int)(fpy[a] * u);
    const int x1 = px + (int)(fpx[b] * u), y1 = py + (int)(fpy[b] * u);
    for (int s = 1; s <= 3; s++) { const int xn = x0 + (x1 - x0) / (4 - s + 1) + random(-4, 5), yn = y0 + (y1 - y0) / (4 - s + 1) + random(-4, 5); cv.drawLine(x0, y0, xn, yn, C(200, 255, 255)); x0 = xn; y0 = yn; }
  }
  if (P.attitude == SOMMEIL) { cv.setTextColor(C(220, 220, 255)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("z z", px + (int)(0.5f * u), py - (int)(0.9f * u)); }
  if (P.attitude == ENERVE) jetsEnergie(px, py - (int)(0.4f * u), 0.9f * u, 2, 0.5f * u);
  if (P.attitude == ETOURDI) { for (int i = 0; i < 3; i++) { const float a = m / 150.0f + i * 2.1f; cv.fillCircle(px + (int)(cosf(a) * 24), py - (int)(1.0f * u) + (int)(sinf(a) * 5), 3, C(255, 230, 90)); } }
  if (P.attitude == FROID) for (int i = 0; i < 5; i++) { const int cx = px + (int)(((i * 53) % 100 - 50) * u / 60.0f), cy = py - (int)(0.7f * u) + (int)((i * 29) % 40 * u / 60.0f); cv.drawLine(cx - 2, cy, cx + 2, cy, C(230, 245, 255)); cv.drawLine(cx, cy - 2, cx, cy + 2, C(230, 245, 255)); }
  if (P.attitude == PLUIE) {
    for (int k = 0; k < 3; k++) { const int rr = (int)(((m / 25) + k * 12) % 36); cv.drawEllipse(px, py + (int)(0.85f * u), 4 + rr, 2 + rr / 5, C(130, 170, 255)); }      // les gouttes font des ronds dans la flaque
    if (!modeApercu) for (int i = 0; i < 8; i++) cv.drawLine(20 + (i * 41 + m / 8) % 280, 40 + (i * 29 + m / 5) % 120, 18 + (i * 41 + m / 8) % 280, 48 + (i * 29 + m / 5) % 120, C(130, 170, 255));
  }
  if (f == FL_BOULE || f == FL_SERPENT || f == FL_CUBE || f == FL_POINTES || f == FL_OISEAU) dessinerChapeau(px + (int)(fpx[topI] * u), py + (int)(top * u), max(6, (int)(0.32f * u)));
}

void dessinerFluideDessus(int px, int py, float e) {        // vu d'en haut (Core2 à plat) : un disque de grains qui tournent
  const Phase ph = phase(); const float u = 34.0f * e * tailleAge(); const float t = millis() / 1000.0f;
  uint16_t neon = FA.couleurAuto ? C(110, 200, 255) : C(FA.r, FA.g, FA.b);
  if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
  if (ph == ANCIEN) neon = mel565(neon, C(190, 190, 200), 110);
  const int R0 = (int)(0.85f * u), rg = max(2, (int)(0.09f * u));
  cv.fillCircle(px + 4, py + 4, R0, C(30, 8, 46));
  cv.fillCircle(px, py, R0, mel565(neon, 0, 190)); cv.fillCircle(px, py, R0 - 3, mel565(neon, 0, 120));
  for (int k = 0; k < 3; k++) {
    const int nb = 8 + k * 6; const float rad = R0 * (0.35f + 0.28f * k), sens = (k % 2) ? -1.0f : 1.0f;
    for (int j = 0; j < nb; j++) { const float a = j * 6.28318f / nb + t * (0.8f - 0.2f * k) * sens, rr = rad * (1.0f + 0.06f * sinf(t * 3.0f + j)); cv.fillCircle(px + (int)(cosf(a) * rr), py + (int)(sinf(a) * rr), rg, mel565(neon, C(255, 255, 255), 40 + k * 40)); }
  }
  cv.fillCircle(px, py, max(2, (int)(0.15f * u + 2 * sinf(t * 3.0f))), C(255, 255, 255));
}
