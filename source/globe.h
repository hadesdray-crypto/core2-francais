// globe.h (3.1.61) : menu « Globe » : toutes les tuiles sont posées sur une boule qu'on fait tourner au doigt (grille toujours disponible).
// Pas de 3D complète : une projection simple ; les icônes (billes de verre ou carrés) sont pré-dessinées en 4 tailles dans la mémoire externe.
static uint8_t menuMode = 0;      // 0 grille, 1 globe en billes de verre, 2 globe en carrés
static const int G_SZ[4] = {18, 26, 36, 50}; static const uint16_t G_CLE = 0xF81F;
static M5Canvas* gIc[24][4]; static int gN = -1, gStyle = -1; static float gYaw = 0, gPit = 0, gVy = 0, gVp = 0, gZoom = 1.0f, gTY = 0, gTP = 0; static int gCible = -1;
static float gPx[24], gPy[24], gPz[24], gX[24], gY[24], gZ[24]; static int gSx[24], gSy[24], gSs[24], gOrd[24];
static void gLibere() { for (int i = 0; i < 24; i++) for (int s = 0; s < 4; s++) if (gIc[i][s]) { gIc[i][s]->deleteSprite(); delete gIc[i][s]; gIc[i][s] = nullptr; } }
static uint16_t gMel(uint16_t a, uint16_t b, int k) { const int ra = (a >> 11) & 31, ga = (a >> 5) & 63, ba = a & 31, rb = (b >> 11) & 31, gb = (b >> 5) & 63, bb = b & 31; return (uint16_t)((((ra * (255 - k) + rb * k) / 255) << 11) | (((ga * (255 - k) + gb * k) / 255) << 5) | ((ba * (255 - k) + bb * k) / 255)); }
static void gIcone(M5Canvas* c, int sz, uint16_t col, int style, const char* nom) {
  const uint16_t sombre = gMel(col, 0x0000, 150), clair = gMel(col, 0xFFFF, 110);
  c->fillSprite(G_CLE);
  if (style == 1) {      // bille de verre : dégradé, reflet, ombre
    const int rad = sz / 2 - 1; c->fillEllipse(sz / 2, sz - 2, max(2, rad * 7 / 10), max(1, sz / 14), 0x2104);
    for (int rr = rad; rr >= 1; rr--) { const float t = 1.0f - (float)rr / rad; c->fillCircle(sz / 2 - (int)(t * rad * 0.28f), sz / 2 - 1 - (int)(t * rad * 0.28f), rr, gMel(sombre, clair, (int)(t * 255))); }
    c->drawCircle(sz / 2, sz / 2 - 1, rad, sombre);
    c->fillEllipse(sz * 36 / 100, sz * 28 / 100, max(1, sz * 16 / 100), max(1, sz * 9 / 100), 0xFFFF); c->fillCircle(sz * 66 / 100, sz * 68 / 100, max(1, sz / 16), gMel(col, 0xFFFF, 200));
  } else {      // carré arrondi à reflet
    const int rad = max(3, sz / 5);
    for (int y = 0; y < sz; y++) { int ins = 0; if (y < rad) ins = rad - (int)sqrtf((float)(rad * rad - (rad - y) * (rad - y))); else if (y >= sz - rad) { const int d = y - (sz - rad); ins = rad - (int)sqrtf((float)(rad * rad - d * d)); } c->drawFastHLine(ins, y, sz - 2 * ins, gMel(clair, sombre, y * 255 / sz)); }
    c->drawRoundRect(0, 0, sz, sz, rad, sombre); c->fillRoundRect(sz / 8, sz / 10, sz * 3 / 4, max(2, sz / 5), max(2, rad / 2), gMel(col, 0xFFFF, 170));
  }
  if (sz >= 26) { char l[4] = {0, 0, 0, 0}; const unsigned char b0 = (unsigned char)nom[0]; const int nbo = (b0 >= 0xC0) ? 2 : 1; for (int k = 0; k < nbo; k++) l[k] = nom[k]; c->setFont(sz >= 36 ? &fonts::lgfxJapanGothic_24 : &fonts::lgfxJapanGothic_16); c->setTextDatum(middle_center); c->setTextColor(0xFFFF); c->drawString(l, sz / 2, sz / 2); }
}
static void gConstruire(int n, int style) {
  gLibere();
  for (int i = 0; i < n && i < 24; i++) for (int s = 0; s < 4; s++) { M5Canvas* c = new M5Canvas(&M5.Display); c->setColorDepth(16); c->setPsram(true); if (!c->createSprite(G_SZ[s], G_SZ[s])) { delete c; continue; } gIc[i][s] = c; gIcone(c, G_SZ[s], TUILES[tuilesVis[i]].coul, style, TUILES[tuilesVis[i]].nom); }
  for (int i = 0; i < n; i++) { const float y = 1 - 2 * (i + 0.5f) / n, r = sqrtf(max(0.0f, 1 - y * y)), th = i * 2.39996f; gPx[i] = cosf(th) * r; gPy[i] = y; gPz[i] = sinf(th) * r; }      // répartition régulière sur la boule
  gN = n; gStyle = style;
}
static void gVers(int i) { const float h = hypotf(gPx[i], gPz[i]); gTY = atan2f(-gPx[i], gPz[i]); gTP = atan2f(gPy[i], h); gCible = i; }
static float gDiff(float a, float b) { float d = a - b; while (d > 3.14159f) d -= 6.28318f; while (d < -3.14159f) d += 6.28318f; return d; }
void dessinerGlobe() {
  cadrePage("Menu"); listerTuiles(); const int n = nbVis;
  if (gN != n || gStyle != menuMode) { const bool prem = (gN < 0); gConstruire(n, menuMode); if (prem) { gVers(n / 2); gYaw = gTY; gPit = gTP; gCible = -1; } }
  if (gCible >= 0) { gYaw += gDiff(gTY, gYaw) * 0.2f; gPit += (gTP - gPit) * 0.2f; if (fabsf(gDiff(gTY, gYaw)) < 0.01f && fabsf(gTP - gPit) < 0.01f) gCible = -1; gVy = gVp = 0; }
  else { gYaw += gVy; gPit += gVp; gVy *= 0.95f; gVp *= 0.95f; if (fabsf(gVy) < 0.0004f) gVy = 0; if (fabsf(gVp) < 0.0004f) gVp = 0; }
  gPit = constrain(gPit, -1.4f, 1.4f);
  const float cy = cosf(gYaw), sy = sinf(gYaw), cp = cosf(gPit), sp = sinf(gPit);
  for (int i = 0; i < n; i++) { const float x1 = gPx[i] * cy + gPz[i] * sy, z1 = -gPx[i] * sy + gPz[i] * cy, y2 = gPy[i] * cp - z1 * sp, z2 = gPy[i] * sp + z1 * cp; gX[i] = x1; gY[i] = y2; gZ[i] = z2; gOrd[i] = i; }
  for (int a = 1; a < n; a++) { const int v = gOrd[a]; int b = a - 1; while (b >= 0 && gZ[gOrd[b]] > gZ[v]) { gOrd[b + 1] = gOrd[b]; b--; } gOrd[b + 1] = v; }      // du fond vers l'avant
  const float Rr = 78.0f * gZoom; const int cx0 = 160, cy0 = 128; int front = -1; float bz = -2;
  for (int k = 0; k < n; k++) { const int i = gOrd[k]; const float z = gZ[i]; gSs[i] = 0; if (z < -0.45f) continue;
    const float f = constrain((z + 1.0f) * 0.5f * 0.75f + 0.25f, 0.25f, 1.0f); const int si = (z < 0.15f) ? 0 : (f < 0.62f ? 1 : (f < 0.85f ? 2 : 3)); const int sz = G_SZ[si];
    gSx[i] = cx0 + (int)(gX[i] * Rr * (0.85f + 0.15f * f)); gSy[i] = cy0 + (int)(-gY[i] * Rr * (0.85f + 0.15f * f)); gSs[i] = sz; if (z > bz) { bz = z; front = i; }
    if (gIc[i][si]) gIc[i][si]->pushSprite(&cv, gSx[i] - sz / 2, gSy[i] - sz / 2, G_CLE);
    if (z < 0.2f) { const int dens = (z < 0.0f) ? 3 : 2; for (int dy = -sz / 2; dy < sz / 2; dy++) for (int dx = -sz / 2; dx < sz / 2; dx++) if (dx * dx + dy * dy < sz * sz / 4 && ((dx + dy * 2) & 3) < dens) cv.drawPixel(gSx[i] + dx, gSy[i] + dy, C(10, 12, 26)); }      // les tuiles de derrière sont atténuées
  }
  if (front >= 0) { cv.drawCircle(gSx[front], gSy[front], gSs[front] / 2 + 3, C(0, 230, 255)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(TUILES[tuilesVis[front]].nom, 160, 226); cv.setTextDatum(top_left); }
  cv.fillRoundRect(86, 2, 82, 18, 6, C(40, 60, 110)); cv.fillRoundRect(172, 2, 82, 18, 6, C(70, 50, 100)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(menuMode == 1 ? "Billes" : "Carrés", 127, 11); cv.drawString("Grille", 213, 11); cv.setTextDatum(top_left);
  pousser();
}
void ouvrirTuileGlobe(int i);
void globeToucher(const m5::touch_detail_t& t) {
  static bool down = false, moved = false, pinch = false; static int x0 = 0, y0 = 0, xl = 0, yl = 0; static uint32_t t0 = 0, lastTap = 0; static float p0 = 1, z0 = 1;
  const uint32_t m = millis(); const int x = t.x, y = t.y;
  if (M5.Touch.getCount() >= 2) { const auto a = M5.Touch.getDetail(0), b = M5.Touch.getDetail(1); const float d = hypotf((float)(a.x - b.x), (float)(a.y - b.y)); if (!pinch) { pinch = true; p0 = max(10.0f, d); z0 = gZoom; } gZoom = constrain(z0 * d / p0, 0.8f, 1.35f); down = false; return; }      // pincer : zoom
  pinch = false;
  if (t.wasPressed()) {
    if (y < 30) { if (x >= 172 && x < 262) { menuMode = 0; prefs.putUChar("menug", menuMode); bip(700, 40); } else if (x >= 86 && x < 170) { menuMode = (menuMode == 1) ? 2 : 1; prefs.putUChar("menug", menuMode); bip(800, 30); } return; }
    down = true; moved = false; x0 = xl = x; y0 = yl = y; t0 = m; gVy = gVp = 0; gCible = -1;
  }
  if (t.isPressed() && down) { if (hypotf((float)(x - x0), (float)(y - y0)) > 9) moved = true; if (moved) { gYaw += (x - xl) * 0.012f; gPit -= (y - yl) * 0.012f; gVy = (x - xl) * 0.012f; gVp = -(y - yl) * 0.012f; } xl = x; yl = y; }
  if (t.wasReleased() && down) { down = false;
    if (!moved && m - t0 < 450) {
      if (m - lastTap < 350) { gZoom = (gZoom > 1.1f) ? 1.0f : 1.25f; lastTap = 0; bip(800, 20); return; }      // double tapotement : zoom
      lastTap = m;
      for (int k = nbVis - 1; k >= 0; k--) { const int i = gOrd[k]; if (!gSs[i]) continue; if (hypotf((float)(x0 - gSx[i]), (float)(y0 - gSy[i])) < gSs[i] / 2 + 6) {
        if (fabsf(gX[i]) < 0.2f && fabsf(gY[i]) < 0.2f && gZ[i] > 0.85f) { ouvrirTuileGlobe(tuilesVis[i]); } else { gVers(i); bip(900, 15); } return; } }
    }
  }
}
