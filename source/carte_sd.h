#pragma once
// Page « Carte SD » (page 44, 3.1.54) : voir tout ce qu'il y a sur la carte micro SD du Core2, écouter la musique (MP3, WAV),
// lire les textes, voir les images (et les envoyer sur l'écran LED), et s'en servir comme mémoire (dossier /Core2).
// La prise USB du Core2 ne sait pas lire une clé USB (le processeur ESP32 n'a pas d'USB « hôte ») : la carte SD la remplace.
// Le fabricant garantit les cartes jusqu'à 16 Go, formatées en FAT32.
#include <SD.h>
#include <AudioFileSourceSD.h>
#include <AudioGeneratorWAV.h>
#include <vector>
#include <algorithm>

namespace sdc {

struct Ent { String nom; bool dos; uint32_t taille; };
static std::vector<Ent> L;
static String chemin = "/";
static int haut = 0;                 // première ligne affichée
static int8_t monte = -1;            // -1 pas encore essayé, 0 pas de carte, 1 carte prête
static uint8_t vue = 0;              // 0 liste, 1 texte, 2 image
static String fichierVu; static std::vector<String> lignes; static int texteHaut = 0;
static String info; static uint32_t infoFin = 0;
static M5Canvas* imgSd = nullptr; static bool imgOk = false;
// musique : la lecture vit dans sa propre tâche (cœur 0)
static volatile int cmdSon = 0;      // 1 jouer fichierSon, 2 arrêter
static volatile bool joue = false, finPiste = false;
static String fichierSon, titreSon, dossierSon;
static TaskHandle_t hSon = nullptr;

enum { T_DOS = 0, T_SON, T_IMG, T_TXT, T_AUTRE };
static String extension(const String& n) { int p = n.lastIndexOf('.'); if (p < 0) return ""; String e = n.substring(p + 1); e.toLowerCase(); return e; }
static int typeDe(const Ent& e) {
  if (e.dos) return T_DOS;
  const String x = extension(e.nom);
  if (x == "mp3" || x == "wav") return T_SON;
  if (x == "jpg" || x == "jpeg" || x == "png" || x == "bmp") return T_IMG;
  if (x == "txt" || x == "md" || x == "csv" || x == "json" || x == "log" || x == "ini" || x == "htm" || x == "html" || x == "xml") return T_TXT;
  return T_AUTRE;
}
static String joindre(const String& d, const String& n) { return d.endsWith("/") ? d + n : d + "/" + n; }
static String tailleTexte(uint64_t o) {
  char b[24];
  if (o < 1024) snprintf(b, sizeof(b), "%u o", (unsigned)o);
  else if (o < 1048576ULL) snprintf(b, sizeof(b), "%u Ko", (unsigned)(o / 1024));
  else if (o < 1073741824ULL) snprintf(b, sizeof(b), "%.1f Mo", o / 1048576.0);
  else snprintf(b, sizeof(b), "%.1f Go", o / 1073741824.0);
  String s(b); s.replace(".", ","); return s;
}
static void message(const String& m) { info = m; infoFin = millis() + 3500; }

static bool monter() {
  if (monte == 1) return true;
  SPI.begin(18, 38, 23, -1);      // bus partagé avec l'écran du Core2 (lecture sur la broche 38)
  bool ok = SD.begin(GPIO_NUM_4, SPI, 25000000);
  if (ok && SD.cardType() == CARD_NONE) { SD.end(); ok = false; }
  monte = ok ? 1 : 0; return ok;
}
static void lister() {
  L.clear(); haut = 0;
  File d = SD.open(chemin);
  if (!d || !d.isDirectory()) { if (d) d.close(); chemin = "/"; d = SD.open("/"); }
  if (!d) { monte = 0; return; }
  while (L.size() < 300) {
    File f = d.openNextFile(); if (!f) break;
    String n = f.name(); int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
    if (n.length() && n[0] != '.' && n != "System Volume Information") L.push_back({n, f.isDirectory(), (uint32_t)f.size()});
    f.close();
  }
  d.close();
  std::sort(L.begin(), L.end(), [](const Ent& a, const Ent& b) { if (a.dos != b.dos) return a.dos; return strcasecmp(a.nom.c_str(), b.nom.c_str()) < 0; });
}
static void entrer() { if (monter()) lister(); }      // à l'ouverture de la page

// ---- musique
static void tacheSon(void*) {
  AudioGenerator* gen = nullptr; AudioFileSourceSD* src = nullptr; AudioFileSourceBuffer* tamp = nullptr; SortieM5* sortie = nullptr;
  auto arreter = [&]() {
    if (gen) { if (gen->isRunning()) gen->stop(); delete gen; gen = nullptr; }
    if (tamp) { delete tamp; tamp = nullptr; }
    if (src) { src->close(); delete src; src = nullptr; }
    if (joue) { joue = false; lectureEnCours = false; M5.Speaker.end(); M5.Mic.begin(); }
  };
  for (;;) {
    const int c = cmdSon;
    if (c) {
      cmdSon = 0; arreter();
      if (c == 1) {
        if (lectureEnCours) { matCommande = 4; vTaskDelay(pdMS_TO_TICKS(250)); }      // la Matinale se tait
        src = new AudioFileSourceSD(fichierSon.c_str());
        if (!src->isOpen()) { delete src; src = nullptr; message("Ce fichier ne s'ouvre pas"); }
        else {
          tamp = new AudioFileSourceBuffer(src, 8192);
          if (!sortie) sortie = new SortieM5(&M5.Speaker, 6);
          M5.Mic.end(); M5.Speaker.begin(); M5.Speaker.setVolume(R.volume ? R.volume : 120);
          lectureEnCours = true; joue = true;
          if (extension(fichierSon) == "wav") gen = new AudioGeneratorWAV(); else gen = new AudioGeneratorMP3();
          if (!gen->begin(tamp, sortie)) { message("Son illisible"); arreter(); }
        }
      }
    }
    if (gen && gen->isRunning()) { if (!gen->loop()) { arreter(); finPiste = true; } vTaskDelay(1); }
    else { if (gen) { arreter(); finPiste = true; } vTaskDelay(pdMS_TO_TICKS(30)); }
  }
}
static void jouer(const String& dossier, const String& nom) {
  fichierSon = joindre(dossier, nom); titreSon = nom; dossierSon = dossier; finPiste = false; cmdSon = 1;
  if (!hSon) xTaskCreatePinnedToCore(tacheSon, "carte-son", 12288, NULL, 2, &hSon, 0);
}
static void arreterSon() { cmdSon = 2; finPiste = false; titreSon = ""; }
static void suivante() {      // la musique suivante du même dossier (dans l'ordre de la liste)
  if (dossierSon != chemin) return;
  int i = -1; for (int k = 0; k < (int)L.size(); k++) if (L[k].nom == titreSon) { i = k; break; }
  for (int k = i + 1; k < (int)L.size(); k++) if (typeDe(L[k]) == T_SON) { jouer(chemin, L[k].nom); return; }
  titreSon = "";
}
static void tick() { if (finPiste) { finPiste = false; if (titreSon.length()) suivante(); } }

// ---- textes et images
static void ouvrirTexte(const String& n) {      // le texte est coupé en lignes une seule fois, à l'ouverture
  File f = SD.open(joindre(chemin, n)); if (!f) { message("Ce fichier ne s'ouvre pas"); return; }
  String t; t.reserve(4100); int k = 0;
  while (f.available() && k < 4000) { char c = (char)f.read(); if (c != '\r' && c != '\t') t += c; else if (c == '\t') t += ' '; k++; }
  const bool coupe = f.available(); f.close();
  cv.setFont(&fonts::lgfxJapanGothic_12); lignes.clear();
  int pos = 0; const int n_ = t.length();
  while (pos < n_ && lignes.size() < 400) {
    int fin = t.indexOf('\n', pos); if (fin < 0) fin = n_;
    String l = t.substring(pos, fin); pos = fin + 1;
    while (cv.textWidth(l) > 308) {
      int c = l.length() - 1; while (c > 1 && cv.textWidth(l.substring(0, c)) > 308) c--;
      int esp = l.lastIndexOf(' ', c); if (esp > c / 2) c = esp;
      lignes.push_back(l.substring(0, c)); l = l.substring(c); l.trim();
    }
    lignes.push_back(l);
  }
  if (coupe) lignes.push_back("[... fichier trop long : début seulement]");
  fichierVu = n; texteHaut = 0; vue = 1;
}
static bool dessinerFichierImage(LovyanGFX* g, const String& p, int w, int h) {
  const String x = extension(p);
  if (x == "png") return g->drawPngFile(SD, p.c_str(), 0, 0, w, h, 0, 0, 0.0f, 0.0f, middle_center);
  if (x == "bmp") return g->drawBmpFile(SD, p.c_str(), 0, 0, w, h, 0, 0, 0.0f, 0.0f, middle_center);
  return g->drawJpgFile(SD, p.c_str(), 0, 0, w, h, 0, 0, 0.0f, 0.0f, middle_center);
}
static void ouvrirImage(const String& n) {
  if (!imgSd) { imgSd = new M5Canvas(&M5.Display); imgSd->setColorDepth(16); imgSd->setPsram(true); if (!imgSd->createSprite(320, 182)) { delete imgSd; imgSd = nullptr; } }
  if (!imgSd) { message("Mémoire insuffisante"); return; }
  imgSd->fillScreen(0); imgOk = dessinerFichierImage(imgSd, joindre(chemin, n), 320, 182);
  fichierVu = n; vue = 2;
}
static void imageVersLed() {
  if (!led::preparer() || !led::apercu) { message("Mémoire insuffisante"); return; }
  led::apercu->fillScreen(0);
  if (!dessinerFichierImage(led::apercu, joindre(chemin, fichierVu), 32, 32)) { message("Image illisible"); return; }
  led::depuisApercu(); if (led::etat == led::LE_CONNECTE || led::adrEcran[0]) led::activer(); led::fixerMode(led::MO_IMAGE);
  message(led::etat == led::LE_CONNECTE ? "Envoyée sur l'écran LED" : "Prête : connecte l'écran LED (page Écran LED)");
}
static void creerMemoire() {      // le dossier de mémoire du Core2
  const char* const D[5] = {"/Core2", "/Core2/Musique", "/Core2/Images", "/Core2/Dessins", "/Core2/Textes"};
  bool ok = true; for (const char* d : D) if (!SD.exists(d) && !SD.mkdir(d)) ok = false;
  if (ok && !SD.exists("/Core2/LISEZ-MOI.txt")) {
    File f = SD.open("/Core2/LISEZ-MOI.txt", FILE_WRITE);
    if (f) { f.print("Dossier du Core2.\nMusique : MP3 ou WAV, ecoutes depuis la page Carte SD.\nImages : JPG, PNG ou BMP, a voir et a envoyer sur l'ecran LED.\nDessins : les dessins de l'ecran LED, gardes ici aussi.\nTextes : TXT, a lire sur le Core2.\n"); f.close(); }
  }
  message(ok ? "Dossier Core2 prêt" : "Impossible d'écrire sur la carte"); chemin = "/Core2"; lister();
}

// ---- affichage
static void dessiner() {
  if (monte < 0) entrer();
  cadrePage("Carte SD");
  const uint16_t gris = C(150, 160, 210);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  if (monte != 1) {
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 170, 130)); cv.drawString("Pas de carte SD", 10, 34);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(gris);
    cv.drawString("Glisse une carte micro SD dans la fente", 10, 62); cv.drawString("sur le côté du Core2 (32 Go au plus,", 10, 78);
    cv.drawString("formatée en FAT32), puis Réessayer.", 10, 94);
    cv.drawString("La prise USB du Core2 ne lit pas les clés :", 10, 122); cv.drawString("elle sert seulement à le recharger.", 10, 138);
    boutonBas(4, 78, "Retour", C(52, 56, 96)); boutonBas(196, 120, "Réessayer", C(50, 130, 80)); pousser(); return;
  }
  if (vue == 1) {      // texte
    cv.setTextColor(C(0, 230, 255)); cv.drawString(fichierVu, 6, 26);
    cv.setTextColor(C(230, 232, 245));
    for (int i = 0; i < 10 && texteHaut + i < (int)lignes.size(); i++) cv.drawString(lignes[texteHaut + i], 6, 44 + i * 15);
    boutonBas(4, 78, "Retour", C(52, 56, 96)); boutonBas(86, 112, "Monter", C(52, 56, 96)); boutonBas(204, 112, "Descendre", C(52, 56, 96)); pousser(); return;
  }
  if (vue == 2) {      // image
    cv.fillRect(0, 23, 320, 183, 0);
    if (imgSd && imgOk) imgSd->pushSprite(&cv, 0, 24); else { cv.setTextColor(C(255, 170, 130)); cv.drawString("Image illisible", 10, 40); }
    boutonBas(4, 78, "Retour", C(52, 56, 96)); boutonBas(86, 230, "Sur l'écran LED", C(0, 110, 140));
    if ((int32_t)(infoFin - millis()) > 0) { cv.fillRect(0, 184, 320, 20, C(24, 28, 60)); cv.setTextColor(C(255, 220, 120)); cv.drawString(info, 6, 188); }
    pousser(); return;
  }
  // liste
  String ch = chemin; if (ch.length() > 30) ch = "..." + ch.substring(ch.length() - 27);
  cv.setTextColor(C(0, 230, 255)); cv.drawString(ch, 6, 26);
  { uint64_t tot = SD.totalBytes(), pris = SD.usedBytes(); String e = tailleTexte(tot - pris) + " libres / " + tailleTexte(tot); cv.setTextDatum(top_right); cv.setTextColor(gris); cv.drawString(e, 314, 26); cv.setTextDatum(top_left); }
  static const char* const TAG[5] = {"Dossier", "Musique", "Image", "Texte", "Fichier"};
  const uint16_t COUL[5] = {C(200, 160, 40), C(200, 60, 140), C(40, 150, 200), C(80, 170, 90), C(90, 90, 110)};
  if (L.empty()) { cv.setTextColor(C(110, 115, 150)); cv.drawString("Dossier vide", 12, 50); }
  for (int i = 0; i < 7 && haut + i < (int)L.size(); i++) {
    const Ent& e = L[haut + i]; const int y = 42 + i * 23, t = typeDe(e);
    const bool enCours = (t == T_SON && joue && titreSon == e.nom && dossierSon == chemin);
    cv.fillRoundRect(4, y, 266, 21, 5, enCours ? C(60, 40, 80) : C(26, 30, 56));
    cv.fillRoundRect(6, y + 3, 54, 15, 4, COUL[t]); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_center); cv.drawString(TAG[t], 33, y + 11); cv.setTextDatum(top_left);
    String n = e.nom; while (n.length() > 3 && cv.textWidth(n) > (e.dos ? 200 : 150)) n = n.substring(0, n.length() - 1); if (n != e.nom) n += "...";
    cv.setTextColor(C(230, 232, 245)); cv.drawString(n, 64, y + 5);
    if (!e.dos) { cv.setTextDatum(top_right); cv.setTextColor(gris); cv.drawString(tailleTexte(e.taille), 266, y + 5); cv.setTextDatum(top_left); }
  }
  const bool plusHaut = haut > 0, plusBas = haut + 7 < (int)L.size();
  cv.fillRoundRect(274, 42, 42, 76, 6, plusHaut ? C(52, 56, 96) : C(26, 28, 46)); cv.fillTriangle(295, 70, 285, 88, 305, 88, C(255, 255, 255));
  cv.fillRoundRect(274, 122, 42, 78, 6, plusBas ? C(52, 56, 96) : C(26, 28, 46)); cv.fillTriangle(295, 172, 285, 154, 305, 154, C(255, 255, 255));
  if ((int32_t)(infoFin - millis()) > 0) { cv.fillRect(0, 184, 320, 20, C(24, 28, 60)); cv.setTextColor(C(255, 220, 120)); cv.drawString(info, 6, 188); }
  else if (joue && titreSon.length()) { cv.fillRect(0, 186, 270, 18, C(30, 20, 44)); String t = "Musique : " + titreSon; if (t.length() > 44) t = t.substring(0, 44); cv.setTextColor(C(255, 170, 230)); cv.drawString(t, 6, 189); }
  boutonBas(4, 78, "Retour", C(52, 56, 96)); boutonBas(86, 92, "Remonter", chemin == "/" ? C(30, 32, 50) : C(52, 56, 96));
  if (joue) boutonBas(184, 132, "Arrêter le son", C(140, 50, 70)); else boutonBas(184, 132, "Dossier Core2", C(50, 130, 80));
  pousser();
}
static void toucher(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  const int x = t.x, y = t.y;
  if (monte != 1) { if (y >= 206) { if (x < 84) page = 6; else if (x >= 196) { SD.end(); monte = -1; entrer(); } bip(700, 40); } return; }
  if (vue == 1) {
    if (y >= 206) { if (x < 84) vue = 0; else if (x < 200) texteHaut = max(0, texteHaut - 8); else if (texteHaut + 10 < (int)lignes.size()) texteHaut += 8; bip(700, 30); }
    return;
  }
  if (vue == 2) { if (y >= 206) { if (x < 84) vue = 0; else imageVersLed(); bip(700, 40); } return; }
  if (y >= 206) {
    if (x < 84) page = 6;
    else if (x < 180) { if (chemin != "/") { int p = chemin.lastIndexOf('/'); chemin = (p <= 0) ? "/" : chemin.substring(0, p); lister(); } }
    else if (joue) arreterSon(); else creerMemoire();
    bip(700, 40); return;
  }
  if (x >= 274) { if (y >= 42 && y < 118) haut = max(0, haut - 6); else if (y >= 122 && y < 200 && haut + 7 < (int)L.size()) haut += 6; bip(800, 20); return; }
  if (y >= 42 && y < 203 && x < 270) {
    const int i = haut + (y - 42) / 23; if (i >= (int)L.size()) return;
    const Ent e = L[i];
    switch (typeDe(e)) {
      case T_DOS: chemin = joindre(chemin, e.nom); lister(); break;
      case T_SON: if (joue && titreSon == e.nom && dossierSon == chemin) arreterSon(); else jouer(chemin, e.nom); break;
      case T_IMG: ouvrirImage(e.nom); break;
      case T_TXT: ouvrirTexte(e.nom); break;
      default: message(e.nom + " : " + tailleTexte(e.taille) + ", je ne sais pas l'ouvrir"); break;
    }
    bip(800, 30);
  }
}

// =====================================================================================================
// 3.1.76 : « Téléchargements » : dossier /Core2/Telechargements. Routes web (envoi en flux par morceaux, jamais le fichier entier en mémoire) et page « Fichiers » du Core2 (page 50).
// La carte est refermée après usage (sauf si elle servait déjà : page Carte SD, copie du monde, musique).
// =====================================================================================================
static const char* const DIR_TEL = "/Core2/Telechargements";
static bool telVu = false;                 // la page Fichiers est ouverte (la liste a été lue)
static std::vector<Ent> LT;                // la liste du dossier
static int telHaut = 0, telSel = -1;       // première ligne affichée ; fichier choisi (-1 : la liste)
static uint8_t telVue = 0;                 // 0 liste, 1 fichier choisi, 2 image, 3 « supprimer ? »
static String telInfo; static uint32_t telInfoFin = 0;
static uint64_t telLibre = 0, telTotal = 0;
static void fermer() { SD.end(); monte = -1; }
static bool carteLibre() { return !joue && !lectureEnCours; }
static String nomSur(const String& brut) {      // nom de fichier sans chemin, sans accents ni caractères interdits
  String n = brut; int p = max(n.lastIndexOf('/'), n.lastIndexOf('\\')); if (p >= 0) n = n.substring(p + 1);
  String o; o.reserve(64);
  for (int i = 0; i < (int)n.length() && o.length() < 60; i++) {
    const uint8_t c = (uint8_t)n[i];
    if (c == 0xC3 && i + 1 < (int)n.length()) {      // lettres accentuées usuelles
      const uint8_t d = (uint8_t)n[++i]; const char* T = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
      if (d >= 0x80 && d <= 0xBF) { const char r = T[d - 0x80]; o += (r == '*' || r == '/') ? 'x' : r; } else o += '_';
    } else if (c >= 0x80) { if ((c & 0xC0) != 0x80) o += '_'; }
    else if (isalnum(c) || c == '.' || c == '-' || c == '_' || c == ' ') o += (char)c;
    else o += '_';
  }
  o.trim(); while (o.startsWith(".")) o = o.substring(1);
  return o;
}
static bool prepTel() {
  if (!monter()) return false;
  if (!SD.exists("/Core2") && !SD.mkdir("/Core2")) return false;
  return SD.exists(DIR_TEL) || SD.mkdir(DIR_TEL);
}
static void listerTel() {
  LT.clear(); telLibre = telTotal = 0;
  if (!prepTel()) return;
  File d = SD.open(DIR_TEL); if (!d) return;
  while (LT.size() < 200) { File f = d.openNextFile(); if (!f) break; String n = f.name(); int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1); if (!f.isDirectory() && n.length() && n[0] != '.') LT.push_back({n, false, (uint32_t)f.size()}); f.close(); }
  d.close();
  std::sort(LT.begin(), LT.end(), [](const Ent& a, const Ent& b) { return strcasecmp(a.nom.c_str(), b.nom.c_str()) < 0; });
  telTotal = SD.totalBytes(); const uint64_t pris = SD.usedBytes(); telLibre = telTotal > pris ? telTotal - pris : 0;
}
// appelée par le coffre quand il n'a rien à faire : si la page Fichiers vient d'être quittée, la carte est refermée
static void quitterFichiers() {
  if (!telVu || page == 50 || page == 44) return;
  telVu = false; telVue = 0; telSel = -1; telHaut = 0; LT.clear();
  if (monte == 1 && carteLibre()) fermer();
}
static const char* typeMime(const String& n) {
  const String x = extension(n);
  if (x == "png") return "image/png"; if (x == "jpg" || x == "jpeg") return "image/jpeg"; if (x == "bmp") return "image/bmp"; if (x == "gif") return "image/gif";
  if (x == "mp3") return "audio/mpeg"; if (x == "wav") return "audio/wav"; if (x == "txt" || x == "log" || x == "md" || x == "csv") return "text/plain; charset=utf-8";
  if (x == "json") return "application/json"; if (x == "htm" || x == "html") return "text/html; charset=utf-8"; if (x == "pdf") return "application/pdf";
  return "application/octet-stream";
}
// ---- routes web
static File telF; static String telNom, telErr; static bool telOk = false, telEtaitMonte = false; static uint32_t telOctets = 0;
static void telEnvoyer(int code, bool ok, const char* err, const String& nom, uint32_t taille) {
  autoriserCors(); String r = String("{\"ok\":") + (ok ? "true" : "false");
  if (ok) { r += ",\"nom\":\""; led::echapJson(r, nom.c_str()); r += "\",\"taille\":" + String(taille); } else { r += ",\"erreur\":\""; led::echapJson(r, err); r += "\""; }
  if (monte == 1) { const uint64_t pris = SD.usedBytes(), tot = SD.totalBytes(); char b[64]; snprintf(b, sizeof(b), ",\"libre\":%llu", (unsigned long long)(tot > pris ? tot - pris : 0)); r += b; }
  r += "}"; serveur.send(code, "application/json; charset=utf-8", r);
}
static void telFinUsage() { if (!telEtaitMonte && page != 44 && page != 50 && monte == 1 && carteLibre()) fermer(); }
static void telEnvoiFlux() {      // appelée à chaque morceau du fichier reçu (multipart) : écrit tout de suite sur la carte
  HTTPUpload& u = serveur.upload();
  if (u.status == UPLOAD_FILE_START) {
    telOk = false; telErr = ""; telOctets = 0; telNom = ""; telEtaitMonte = (monte == 1);
    if (!carteLibre()) { telErr = "musique en cours : arrête-la d'abord"; return; }
    if (!prepTel()) { telErr = "pas de carte SD, ou carte illisible"; return; }
    telNom = nomSur(serveur.hasArg("nom") ? serveur.arg("nom") : u.filename);
    if (!telNom.length()) { telErr = "nom de fichier vide"; return; }
    const String ch = String(DIR_TEL) + "/" + telNom; if (SD.exists(ch)) SD.remove(ch);
    telF = SD.open(ch, FILE_WRITE); if (!telF) { telErr = "impossible de créer le fichier sur la carte"; return; }
    telOk = true;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    esp_task_wdt_reset();
    if (telOk && u.currentSize) { if (telF.write(u.buf, u.currentSize) != u.currentSize) { telOk = false; telErr = "écriture impossible : carte pleine ?"; telF.close(); SD.remove((String(DIR_TEL) + "/" + telNom).c_str()); } else telOctets += (uint32_t)u.currentSize; }
  } else if (u.status == UPLOAD_FILE_END) { if (telOk) { telF.close(); } }
  else if (u.status == UPLOAD_FILE_ABORTED) { if (telOk) { telF.close(); SD.remove((String(DIR_TEL) + "/" + telNom).c_str()); } telOk = false; telErr = "envoi interrompu"; }
}
static void routes() {
  serveur.on("/api/fichiers", HTTP_POST, []() {
    if (telOk) { telEnvoyer(200, true, nullptr, telNom, telOctets); telOk = false; }
    else telEnvoyer(telErr.indexOf("pleine") >= 0 ? 507 : (telErr.startsWith("pas de carte") ? 503 : 400), false, telErr.length() ? telErr.c_str() : "aucun fichier reçu (envoie le fichier en multipart/form-data)", "", 0);
    telFinUsage();
  }, telEnvoiFlux);
  serveur.on("/api/fichiers", HTTP_GET, []() {
    const bool etaitMonte = (monte == 1);
    if (!carteLibre() && !etaitMonte) { telEnvoyer(503, false, "carte occupée", "", 0); return; }
    listerTel();
    if (monte != 1) { telEnvoyer(503, false, "pas de carte SD, ou carte illisible", "", 0); return; }
    String r; r.reserve(300 + LT.size() * 60); char b[96];
    snprintf(b, sizeof(b), "{\"ok\":true,\"dossier\":\"%s\",\"libre\":%llu,\"total\":%llu,\"nombre\":%d,\"fichiers\":[", DIR_TEL, (unsigned long long)telLibre, (unsigned long long)telTotal, (int)LT.size()); r += b;
    for (size_t i = 0; i < LT.size(); i++) { if (i) r += ","; r += "{\"nom\":\""; led::echapJson(r, LT[i].nom.c_str()); r += "\",\"taille\":" + String(LT[i].taille) + "}"; }
    r += "]}"; autoriserCors(); serveur.send(200, "application/json; charset=utf-8", r);
    if (!etaitMonte && page != 44 && page != 50 && carteLibre()) fermer();
  });
  serveur.on("/api/fichiers/lire", HTTP_GET, []() {
    const bool etaitMonte = (monte == 1);
    const String n = nomSur(serveur.arg("nom"));
    if (!n.length()) { telEnvoyer(400, false, "paramètre nom manquant", "", 0); return; }
    if (!carteLibre() && !etaitMonte) { telEnvoyer(503, false, "carte occupée", "", 0); return; }
    if (!prepTel()) { telEnvoyer(503, false, "pas de carte SD, ou carte illisible", "", 0); return; }
    File f = SD.open(String(DIR_TEL) + "/" + n); if (!f || f.isDirectory()) { if (f) f.close(); telEnvoyer(404, false, "fichier introuvable", "", 0); if (!etaitMonte && page != 44 && page != 50 && carteLibre()) fermer(); return; }
    autoriserCors(); serveur.sendHeader("Content-Disposition", String("inline; filename=\"") + n + "\"");
    serveur.streamFile(f, typeMime(n)); f.close();
    if (!etaitMonte && page != 44 && page != 50 && carteLibre()) fermer();
  });
  serveur.on("/api/fichiers/supprimer", HTTP_GET, []() {
    const bool etaitMonte = (monte == 1);
    const String n = nomSur(serveur.arg("nom"));
    if (!n.length()) { telEnvoyer(400, false, "paramètre nom manquant", "", 0); return; }
    if (!carteLibre() && !etaitMonte) { telEnvoyer(503, false, "carte occupée", "", 0); return; }
    if (!prepTel()) { telEnvoyer(503, false, "pas de carte SD, ou carte illisible", "", 0); return; }
    const String ch = String(DIR_TEL) + "/" + n; const bool ok = SD.exists(ch) && SD.remove(ch);
    if (ok) { LT.clear(); telVu = false; }
    telEnvoyer(ok ? 200 : 404, ok, "fichier introuvable ou impossible à supprimer", n, 0);
    if (!etaitMonte && page != 44 && page != 50 && carteLibre()) fermer();
  });
  const char* chemins[] = {"/api/fichiers", "/api/fichiers/lire", "/api/fichiers/supprimer"};
  for (const char* c : chemins) serveur.on(c, HTTP_OPTIONS, []() { autoriserCors(); serveur.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS"); serveur.sendHeader("Access-Control-Allow-Headers", "*"); serveur.sendHeader("Access-Control-Allow-Private-Network", "true"); serveur.send(204); });
}
// ---- page « Fichiers » du Core2 (page 50) : lignes et boutons d'au moins 48 points de haut
static bool telEstImage(const String& n) { const String x = extension(n); return x == "png" || x == "jpg" || x == "jpeg" || x == "bmp"; }
static bool telEstSon(const String& n) { const String x = extension(n); return x == "mp3" || x == "wav"; }
static void telBouton(int x, int y, int w, int h, const char* lib, uint16_t fond) {
  cv.fillRoundRect(x, y, w, h, 8, fond); cv.drawRoundRect(x, y, w, h, 8, C(120, 130, 190));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(lib, x + w / 2, y + h / 2); cv.setTextDatum(top_left);
}
static void telMessage(const String& m) { telInfo = m; telInfoFin = millis() + 3500; }
static void telImageVersLed() {
  if (telSel < 0 || telSel >= (int)LT.size()) return;
  if (!led::preparer() || !led::apercu) { telMessage("Mémoire insuffisante"); return; }
  led::apercu->fillScreen(0);
  if (!dessinerFichierImage(led::apercu, String(DIR_TEL) + "/" + LT[telSel].nom, 32, 32)) { telMessage("Image illisible"); return; }
  led::depuisApercu(); led::activer(); led::fixerMode(led::MO_IMAGE);
  telMessage(led::etat == led::LE_CONNECTE ? "Envoyée sur l'écran LED" : "Prête : l'écran LED n'est pas connecté");
}
static void dessinerFichiers() {
  if (!telVu) { telVu = true; telVue = 0; telSel = -1; telHaut = 0; listerTel(); }      // première image de la page : la carte est lue une seule fois
  cadrePage("Fichiers");
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  if (monte != 1) {
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 170, 130)); cv.drawString("Pas de carte SD", 10, 40);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); cv.drawString("Glisse une carte micro SD dans le Core2.", 10, 66);
    telBouton(4, 190, 150, 48, "Retour", C(52, 56, 96)); telBouton(166, 190, 150, 48, "Réessayer", C(50, 130, 80)); pousser(); return;
  }
  if (telVue == 2) {      // image en grand
    cv.fillRect(0, 23, 320, 167, 0);
    if (imgSd && imgOk) imgSd->pushSprite(&cv, 0, 22); else { cv.setTextColor(C(255, 170, 130)); cv.drawString("Image illisible", 10, 40); }
    telBouton(4, 190, 100, 48, "Retour", C(52, 56, 96)); telBouton(110, 190, 206, 48, "Sur l'écran LED", C(0, 110, 140)); pousser(); return;
  }
  if (telSel >= 0 && telSel < (int)LT.size() && telVue >= 1) {      // un fichier choisi
    const Ent& e = LT[telSel]; String n = e.nom; while (n.length() > 3 && cv.textWidth(n) > 300) n = n.substring(0, n.length() - 1);
    cv.setTextColor(C(0, 230, 255)); cv.drawString(n, 8, 28); cv.setTextColor(C(150, 160, 210)); cv.drawString(tailleTexte(e.taille), 8, 44);
    if (telVue == 3) {
      cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 220, 120)); cv.setTextDatum(middle_center); cv.drawString("Supprimer ce fichier ?", 160, 100); cv.setTextDatum(top_left);
      telBouton(4, 130, 150, 56, "Oui, supprimer", C(150, 45, 50)); telBouton(166, 130, 150, 56, "Non", C(52, 56, 96));
    } else {
      if (telEstImage(e.nom)) { telBouton(4, 62, 154, 56, "Afficher", C(40, 110, 150)); telBouton(162, 62, 154, 56, "Sur l'écran LED", C(0, 110, 140)); }
      else if (telEstSon(e.nom)) telBouton(4, 62, 154, 56, (joue && titreSon == e.nom) ? "Arrêter" : "Jouer", C(150, 50, 110));
      telBouton(4, 126, 154, 56, "Supprimer", C(130, 45, 55)); telBouton(162, 126, 154, 56, "Retour", C(52, 56, 96));
    }
    if ((int32_t)(telInfoFin - millis()) > 0) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 220, 120)); cv.drawString(telInfo, 8, 192); }
    pousser(); return;
  }
  // la liste : trois lignes de 48
  { char b[64]; snprintf(b, sizeof(b), "%d fichiers, %s libres", (int)LT.size(), tailleTexte(telLibre).c_str()); cv.setTextColor(C(150, 160, 210)); cv.drawString(b, 8, 27); }
  if (LT.empty()) { cv.setTextColor(C(110, 115, 150)); cv.drawString("Aucun fichier. Envoie-en depuis la page web du Core2", 8, 60); cv.drawString("(bloc Téléchargements) ou depuis l'appli.", 8, 76); }
  for (int i = 0; i < 3 && telHaut + i < (int)LT.size(); i++) {
    const Ent& e = LT[telHaut + i]; const int y = 44 + i * 48;
    cv.fillRoundRect(4, y, 312, 46, 8, C(26, 30, 56)); cv.drawRoundRect(4, y, 312, 46, 8, C(60, 70, 130));
    const int t = telEstImage(e.nom) ? 2 : (telEstSon(e.nom) ? 1 : 4); static const char* const TAG[5] = {"Dossier", "Musique", "Image", "Texte", "Fichier"};
    const uint16_t COUL[5] = {C(200, 160, 40), C(200, 60, 140), C(40, 150, 200), C(80, 170, 90), C(90, 90, 110)};
    cv.fillRoundRect(10, y + 12, 58, 22, 5, COUL[t]); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_center); cv.drawString(TAG[t], 39, y + 23); cv.setTextDatum(top_left);
    String n = e.nom; cv.setFont(&fonts::lgfxJapanGothic_16); while (n.length() > 3 && cv.textWidth(n) > 170) n = n.substring(0, n.length() - 1); if (n != e.nom) n += "...";
    cv.setTextColor(C(230, 232, 245)); cv.drawString(n, 76, y + 6); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); cv.drawString(tailleTexte(e.taille), 76, y + 27);
  }
  const bool plusHaut = telHaut > 0, plusBas = telHaut + 3 < (int)LT.size();
  telBouton(4, 190, 74, 48, "Haut", plusHaut ? C(52, 56, 96) : C(26, 28, 46)); telBouton(82, 190, 74, 48, "Bas", plusBas ? C(52, 56, 96) : C(26, 28, 46));
  telBouton(160, 190, 74, 48, "Actualiser", C(50, 100, 80)); telBouton(238, 190, 78, 48, "Retour", C(110, 50, 60));
  pousser();
}
static void toucherFichiers(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  const int x = t.x, y = t.y;
  if (monte != 1) { if (y >= 190) { if (x < 160) page = 6; else { fermer(); LT.clear(); listerTel(); } bip(700, 40); } return; }
  if (telVue == 2) { if (y >= 190) { if (x < 106) telVue = 1; else telImageVersLed(); bip(700, 40); } return; }
  if (telSel >= 0 && telSel < (int)LT.size() && telVue >= 1) {
    const Ent e = LT[telSel];
    if (telVue == 3) {
      if (y >= 130 && y < 186) {
        if (x < 160) { const bool ok = SD.remove((String(DIR_TEL) + "/" + e.nom).c_str()); telMessage(ok ? "Fichier supprimé" : "Impossible de supprimer"); listerTel(); telSel = -1; telVue = 0; if (telHaut > 0 && telHaut >= (int)LT.size()) telHaut = max(0, (int)LT.size() - 3); }
        else telVue = 1;
        bip(700, 40);
      }
      return;
    }
    if (y >= 62 && y < 118) {
      if (telEstImage(e.nom)) {
        if (x < 160) {
          if (!imgSd) { imgSd = new M5Canvas(&M5.Display); imgSd->setColorDepth(16); imgSd->setPsram(true); if (!imgSd->createSprite(320, 182)) { delete imgSd; imgSd = nullptr; } }
          if (!imgSd) { telMessage("Mémoire insuffisante"); return; }
          imgSd->fillScreen(0); imgOk = dessinerFichierImage(imgSd, String(DIR_TEL) + "/" + e.nom, 320, 167); telVue = 2;
        } else telImageVersLed();
      } else if (telEstSon(e.nom)) { if (joue && titreSon == e.nom) arreterSon(); else jouer(DIR_TEL, e.nom); }
      bip(800, 30); return;
    }
    if (y >= 126 && y < 182) { if (x < 160) telVue = 3; else { telVue = 0; telSel = -1; } bip(700, 40); }
    return;
  }
  if (y >= 190) {
    if (x < 80) { if (telHaut > 0) telHaut = max(0, telHaut - 3); }
    else if (x < 158) { if (telHaut + 3 < (int)LT.size()) telHaut += 3; }
    else if (x < 236) { listerTel(); telHaut = 0; telMessage("Liste mise à jour"); }
    else page = 6;
    bip(700, 30); return;
  }
  if (y >= 44 && y < 188) { const int i = telHaut + (y - 44) / 48; if (i < (int)LT.size()) { telSel = i; telVue = 1; bip(800, 30); } }
}

}  // namespace sdc

namespace led {
bool sdGarderBmp(const uint8_t* rvb) {      // un dessin gardé l'est aussi sur la carte SD, dans /Core2/Dessins
  if (sdc::monte == -1) sdc::monter();
  if (sdc::monte != 1) return false;
  if (!SD.exists("/Core2/Dessins")) { SD.mkdir("/Core2"); SD.mkdir("/Core2/Dessins"); }
  char n[40]; int k = 1; do { snprintf(n, sizeof(n), "/Core2/Dessins/dessin_%03d.bmp", k++); } while (SD.exists(n) && k < 1000);
  uint8_t* bmp = tampon(LED_BMP_TAILLE); if (!bmp) return false; bmpDepuis(rvb, bmp);
  File f = SD.open(n, FILE_WRITE); if (!f) { free(bmp); return false; }
  const bool ok = f.write(bmp, LED_BMP_TAILLE) == LED_BMP_TAILLE; f.close(); free(bmp); return ok;
}
}  // namespace led

// ---------------------------------------------------------------- 3.1.81 : photos et GIF sur la carte SD (/Core2/LED/Photos et /Core2/LED/Gifs)
namespace led {
static const char* const DIR_LED = "/Core2/LED";
static const char* dossierMedia(int t) { return t ? "/Core2/LED/Gifs" : "/Core2/LED/Photos"; }
static bool extOk(int t, const String& n) {
  const String x = sdc::extension(n);
  return t ? (x == "gif") : (x == "png" || x == "jpg" || x == "jpeg" || x == "bmp");
}
static bool prepMedia(int t) {
  if (!sdc::monter()) return false;
  if (!SD.exists("/Core2") && !SD.mkdir("/Core2")) return false;
  if (!SD.exists(DIR_LED) && !SD.mkdir(DIR_LED)) return false;
  return SD.exists(dossierMedia(t)) || SD.mkdir(dossierMedia(t));
}
static void mediaFin(bool etait) { if (!etait && page != 44 && page != 50 && sdc::monte == 1 && sdc::carteLibre()) sdc::fermer(); }
void mediaLister(int t) {
  mediaN = 0; mediaSel = 0; const bool etait = (sdc::monte == 1);
  if (!sdc::carteLibre() && !etait) return;
  if (!prepMedia(t)) { mediaFin(etait); return; }
  File d = SD.open(dossierMedia(t)); if (!d) { mediaFin(etait); return; }
  while (mediaN < 60) {
    File f = d.openNextFile(); if (!f) break;
    String n = f.name(); const int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
    if (!f.isDirectory() && n.length() && n[0] != '.' && n.length() < 47 && extOk(t, n)) { strncpy(mediaNom[mediaN], n.c_str(), 47); mediaNom[mediaN][47] = 0; mediaN++; }
    f.close();
  }
  d.close(); mediaFin(etait);
  for (int i = 1; i < mediaN; i++) { char tmp[48]; strcpy(tmp, mediaNom[i]); int j = i - 1; while (j >= 0 && strcasecmp(mediaNom[j], tmp) > 0) { strcpy(mediaNom[j + 1], mediaNom[j]); j--; } strcpy(mediaNom[j + 1], tmp); }
}
static uint8_t* lireMedia(int t, const char* nom, size_t& n, const char*& err) {
  n = 0; err = nullptr;
  if (!sdc::carteLibre() && sdc::monte != 1) { err = "carte occupée"; return nullptr; }
  if (!prepMedia(t)) { err = "pas de carte SD"; return nullptr; }
  const String ch = String(dossierMedia(t)) + "/" + nom;
  File f = SD.open(ch); if (!f || f.isDirectory()) { if (f) f.close(); err = "fichier introuvable"; return nullptr; }
  const size_t sz = f.size();
  if (sz < 10 || sz > (t ? 3000000UL : 2500000UL)) { f.close(); err = "fichier trop gros ou vide"; return nullptr; }
  uint8_t* b = (uint8_t*)heap_caps_malloc(sz, MALLOC_CAP_SPIRAM);
  if (!b) { f.close(); err = "mémoire insuffisante"; return nullptr; }
  size_t lu = 0; while (lu < sz) { const int k = f.read(b + lu, min((size_t)4096, sz - lu)); if (k <= 0) break; lu += k; esp_task_wdt_reset(); }
  f.close(); if (lu != sz) { heap_caps_free(b); err = "lecture impossible"; return nullptr; }
  n = sz; return b;
}
const char* mediaAfficher(int t, const char* nom, bool retenir) {
  const bool etait = (sdc::monte == 1); size_t n; const char* err;
  uint8_t* b = lireMedia(t, nom, n, err); mediaFin(etait);
  if (!b) return err;
  const bool etaitSs = ssActif;
  const char* r = t ? afficherGif(b, n) : afficherPhoto(b, n);
  heap_caps_free(b);
  if (r) return r;
  if (!etaitSs || retenir) ssActif = false;
  if (retenir) { strncpy(t ? gifChoisi : phChoisie, nom, 47); (t ? gifChoisi : phChoisie)[47] = 0; sauverRegles(); }
  return nullptr;
}
bool mediaSupprimer(int t, const char* nom) {
  const bool etait = (sdc::monte == 1); bool ok = false;
  if (sdc::carteLibre() || etait) { if (prepMedia(t)) ok = SD.remove(String(dossierMedia(t)) + "/" + nom); }
  mediaFin(etait);
  if (ok) { char* c = t ? gifChoisi : phChoisie; if (!strcmp(c, nom)) { c[0] = 0; sauverRegles(); } }
  return ok;
}
static char ssListe[60][48]; static int ssN = 0;
void mediaDiaporama(int t) {
  mediaLister(t); if (mediaN == 0) return;
  ssN = mediaN; for (int i = 0; i < ssN; i++) strcpy(ssListe[i], mediaNom[i]);
  ssType = (uint8_t)t; ssIdx = 0; ssActif = true; ssProchain = 0;
  if (!mediaAfficher(t, ssListe[0], false)) { ssActif = true; ssIdx = 0; ssProchain = millis() + (uint32_t)dureeRotationS() * 1000UL; } else ssActif = false;
}
void mediaTick(uint32_t m) {
  if (mode != MO_IMAGE) { ssActif = false; return; }
  if ((int32_t)(m - ssProchain) < 0 || ssN == 0) return;
  ssIdx = (ssIdx + 1) % ssN;
  const bool garde = ssActif;
  if (mediaAfficher(ssType, ssListe[ssIdx], false)) { ssActif = false; return; }
  ssActif = garde; ssProchain = millis() + (uint32_t)dureeRotationS() * 1000UL;
}
void mediaDefaut(int kind) {      // 2 photo, 3 gif, 5 diaporama (utilisé au démarrage et après la priorité de l'appli)
  const char* choix = (kind == 3) ? gifChoisi : phChoisie;
  if (kind == 5) { mediaDiaporama(0); if (!ssActif) mediaDiaporama(1); if (ssActif) return; }
  else if (choix[0] && !mediaAfficher(kind == 3 ? 1 : 0, choix, false)) return;
  fixerMode(MO_INFOS);
}

static File mFile; static String mNom, mErr; static bool mOk = false, mEtait = false; static int mType = 0; static uint32_t mOctets = 0;
static void mRepondre(int code, bool ok, const char* err) {
  autoriserCors(); String r = String("{\"ok\":") + (ok ? "true" : "false");
  if (ok) { r += ",\"nom\":\""; echapJson(r, mNom.c_str()); r += "\",\"taille\":" + String(mOctets); } else { r += ",\"erreur\":\""; echapJson(r, err); r += "\""; }
  r += "}"; serveur.send(code, "application/json; charset=utf-8", r);
}
static int typeDemande() { return (serveur.hasArg("type") && (serveur.arg("type") == "gif")) ? 1 : 0; }
static void mFlux() {
  HTTPUpload& u = serveur.upload();
  if (u.status == UPLOAD_FILE_START) {
    mOk = false; mErr = ""; mOctets = 0; mNom = ""; mEtait = (sdc::monte == 1); mType = typeDemande();
    if (!sdc::carteLibre()) { mErr = "musique en cours : arrête-la d'abord"; return; }
    if (!prepMedia(mType)) { mErr = "pas de carte SD, ou carte illisible"; return; }
    mNom = sdc::nomSur(serveur.hasArg("nom") ? serveur.arg("nom") : u.filename);
    if (!mNom.length()) { mErr = "nom de fichier vide"; return; }
    if (!extOk(mType, mNom)) { mErr = mType ? "il faut un fichier .gif" : "il faut un fichier .png, .jpg ou .bmp"; return; }
    const String ch = String(dossierMedia(mType)) + "/" + mNom; if (SD.exists(ch)) SD.remove(ch);
    mFile = SD.open(ch, FILE_WRITE); if (!mFile) { mErr = "impossible de créer le fichier sur la carte"; return; }
    mOk = true;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    esp_task_wdt_reset();
    if (mOk && u.currentSize) { if (mFile.write(u.buf, u.currentSize) != u.currentSize) { mOk = false; mErr = "écriture impossible : carte pleine ?"; mFile.close(); SD.remove(String(dossierMedia(mType)) + "/" + mNom); } else mOctets += (uint32_t)u.currentSize; }
  } else if (u.status == UPLOAD_FILE_END) { if (mOk) mFile.close(); }
  else if (u.status == UPLOAD_FILE_ABORTED) { if (mOk) { mFile.close(); SD.remove(String(dossierMedia(mType)) + "/" + mNom); } mOk = false; mErr = "envoi interrompu"; }
}
static void mCors() { autoriserCors(); serveur.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS"); serveur.sendHeader("Access-Control-Allow-Headers", "*"); serveur.sendHeader("Access-Control-Allow-Private-Network", "true"); serveur.send(204); }
void routesMedia() {
  serveur.on("/api/led/fichier", HTTP_POST, []() {
    if (mOk) { mRepondre(200, true, nullptr); mOk = false; }
    else mRepondre(mErr.indexOf("pleine") >= 0 ? 507 : (mErr.startsWith("pas de carte") ? 503 : 400), false, mErr.length() ? mErr.c_str() : "aucun fichier reçu (envoie-le en multipart/form-data)");
    mediaFin(mEtait);
  }, mFlux);
  serveur.on("/api/led/fichiers", HTTP_GET, []() {
    const int t = typeDemande(); mediaLister(t);
    String r; r.reserve(200 + mediaN * 70); r = String("{\"ok\":true,\"type\":\"") + (t ? "gif" : "photo") + "\",\"dossier\":\"" + dossierMedia(t) + "\",\"fichiers\":[";
    const bool etait = (sdc::monte == 1); (void)etait;
    for (int i = 0; i < mediaN; i++) {
      uint32_t sz = 0; { const bool e2 = (sdc::monte == 1); if (sdc::monter()) { File f = SD.open(String(dossierMedia(t)) + "/" + mediaNom[i]); if (f) { sz = f.size(); f.close(); } } mediaFin(e2); }
      if (i) r += ","; r += "{\"nom\":\""; echapJson(r, mediaNom[i]); r += "\",\"taille\":" + String(sz) + "}";
    }
    r += "]}"; autoriserCors(); serveur.send(200, "application/json; charset=utf-8", r);
  });
  serveur.on("/api/led/afficher", HTTP_GET, []() {
    const int t = typeDemande(); const String n = sdc::nomSur(serveur.arg("nom")); const bool etaitInfos = (mode == MO_INFOS) || retourInfos;
    const char* er = n.length() ? mediaAfficher(t, n.c_str(), false) : "nom manquant";
    autoriserCors(); String r;
    if (er) { r = String("{\"ok\":false,\"erreur\":\""); echapJson(r, er); r += "\"}"; serveur.send(er[0] == 'f' && er[1] == 'i' ? 404 : 400, "application/json; charset=utf-8", r); return; }
    appliPrend(etaitInfos);
    r = String("{\"ok\":true,\"nom\":\""); echapJson(r, n.c_str()); r += "\",\"type\":\"" + String(t ? "gif" : "photo") + "\",\"images\":" + String(t ? gifN : 1) + "}";
    serveur.send(200, "application/json; charset=utf-8", r);
  });
  serveur.on("/api/led/supprimer", HTTP_GET, []() {
    const int t = typeDemande(); const String n = sdc::nomSur(serveur.arg("nom")); autoriserCors();
    const bool ok = n.length() && mediaSupprimer(t, n.c_str());
    serveur.send(ok ? 200 : 404, "application/json; charset=utf-8", ok ? "{\"ok\":true}" : "{\"ok\":false,\"erreur\":\"fichier introuvable ou carte indisponible\"}");
  });
  for (const char* c : {"/api/led/fichier", "/api/led/fichiers", "/api/led/afficher", "/api/led/supprimer"}) serveur.on(c, HTTP_OPTIONS, mCors);
}
}  // namespace led
