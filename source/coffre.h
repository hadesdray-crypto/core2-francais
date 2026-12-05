#pragma once
// coffre.h (3.1.74) : LE COFFRE DU MONDE.
// La petite mémoire des réglages du Core2 (NVS, 20 Ko, 504 cases) était pleine : plus rien ne s'enregistrait (âges, journal, Fondateurs...).
// Les gros blocs de la vie du monde (journal, relations, sacs, Fondateurs, fiches, corbeaux, dessins) vivent maintenant dans des FICHIERS
// de la mémoire interne : la partition « spiffs » de 3,3 Mo, jamais utilisée jusque-là, avec LittleFS (qui résiste aux coupures de courant).
// Chaque bloc = un fichier « /cle.bin » (en-tête : marque, taille, contrôle) ; la version d'avant reste dans « /cle.old ».
// Règles : 1) un bloc présent dans le coffre fait foi ; 2) sinon on lit l'ancienne mémoire des réglages ; 3) au démarrage, les blocs encore
// dans les réglages sont copiés dans le coffre, et les plus gros en sont retirés pour libérer la place.
// La carte SD (coffre_sd.h) reçoit la chronique complète et une copie datée du monde : elle n'est jamais nécessaire pour jouer.
// Inclus juste après « Preferences prefs; ».
#include <LittleFS.h>
#include <esp_partition.h>
#include <nvs.h>

#define COF_MAX 262144UL      // taille maximale d'un bloc

namespace cof {

static bool ok = false;                       // la mémoire interne du coffre est prête
static uint32_t nbEcr = 0, nbErr = 0, nbRepris = 0, octEcr = 0;
static uint32_t serie = 0;                    // augmente à chaque écriture réussie (la copie sur carte SD s'en sert)
static char derniereErreur[56] = "";
struct Tete { uint8_t marque[4]; uint32_t taille; uint32_t controle; };      // 12 octets en tête de chaque fichier

static uint32_t crc32(const uint8_t* d, size_t n, uint32_t c = 0) {
  c = ~c;
  for (size_t i = 0; i < n; i++) { c ^= d[i]; for (int k = 0; k < 8; k++) c = (c & 1) ? ((c >> 1) ^ 0xEDB88320UL) : (c >> 1); }
  return ~c;
}
static void nomFichier(char* b, size_t n, const char* cle, const char* ext) { snprintf(b, n, "/%s.%s", cle, ext); }
static void noterErreur(const char* quoi, const char* cle) { nbErr++; snprintf(derniereErreur, sizeof(derniereErreur), "%s : %s", quoi, cle); }

// Lit un fichier du coffre et le contrôle. Renvoie la taille des données ; 0 = absent, abîmé, ou plus grand que « max ».
// buf == nullptr : contrôle complet sans rien copier.
static size_t lireFichier(const char* nom, void* buf, size_t max) {
  if (!LittleFS.exists(nom)) return 0;
  File f = LittleFS.open(nom, "r"); if (!f) return 0;
  Tete t; bool bon = false;
  if (f.read((uint8_t*)&t, sizeof(t)) == sizeof(t) && t.marque[0] == 'C' && t.marque[1] == '2' && t.marque[2] == 'F' && t.marque[3] == '1'
      && t.taille > 0 && t.taille <= COF_MAX && (size_t)f.size() == sizeof(t) + t.taille && (!buf || t.taille <= max)) {
    if (buf) bon = (f.read((uint8_t*)buf, t.taille) == t.taille) && (crc32((const uint8_t*)buf, t.taille) == t.controle);
    else {
      uint8_t tmp[128]; uint32_t c = 0; size_t lu = 0;
      while (lu < t.taille) { const size_t veut = min((size_t)(t.taille - lu), sizeof(tmp)); const size_t n = f.read(tmp, veut); if (!n) break; c = crc32(tmp, n, c); lu += n; }
      bon = (lu == t.taille && c == t.controle);
    }
  }
  f.close(); return bon ? (size_t)t.taille : 0;
}

// taille d'un bloc du coffre (0 = absent) : la version courante, sinon la version d'avant
static size_t taille(const char* cle) {
  if (!ok) return 0;
  char b[40]; nomFichier(b, sizeof(b), cle, "bin"); size_t n = lireFichier(b, nullptr, 0);
  if (!n) { nomFichier(b, sizeof(b), cle, "old"); n = lireFichier(b, nullptr, 0); }
  return n;
}
// lit un bloc : « buf » n'est touché que si la lecture est bonne (passage par un tampon)
static size_t lire(const char* cle, void* buf, size_t max) {
  if (!ok || !buf || !max) return 0;
  uint8_t* tmp = (uint8_t*)malloc(max); if (!tmp) return 0;
  char b[40]; nomFichier(b, sizeof(b), cle, "bin"); size_t n = lireFichier(b, tmp, max);
  if (!n) { nomFichier(b, sizeof(b), cle, "old"); n = lireFichier(b, tmp, max); }
  if (n) memcpy(buf, tmp, n);
  free(tmp); return n;
}
// écrit un bloc : fichier provisoire, relecture et contrôle, puis l'ancien devient « .old » et le nouveau prend sa place
static bool ecrire(const char* cle, const void* buf, size_t n) {
  if (!ok || !buf || !n || n > COF_MAX) return false;
  char a[40], b[40], o[40]; nomFichier(a, sizeof(a), cle, "tmp"); nomFichier(b, sizeof(b), cle, "bin"); nomFichier(o, sizeof(o), cle, "old");
  Tete t; t.marque[0] = 'C'; t.marque[1] = '2'; t.marque[2] = 'F'; t.marque[3] = '1'; t.taille = (uint32_t)n; t.controle = crc32((const uint8_t*)buf, n);
  File f = LittleFS.open(a, "w"); if (!f) { noterErreur("ouverture", cle); return false; }
  const bool ecrit = (f.write((const uint8_t*)&t, sizeof(t)) == sizeof(t)) && (f.write((const uint8_t*)buf, n) == n);
  f.close();
  if (!ecrit || lireFichier(a, nullptr, 0) != n) { LittleFS.remove(a); noterErreur("ecriture", cle); return false; }
  if (LittleFS.exists(b)) { if (LittleFS.exists(o)) LittleFS.remove(o); LittleFS.rename(b, o); }
  if (!LittleFS.rename(a, b)) { noterErreur("renommage", cle); return false; }
  nbEcr++; octEcr += (uint32_t)n; serie++; return true;
}
static void oublier(const char* cle) {
  if (!ok) return;
  char b[40]; nomFichier(b, sizeof(b), cle, "bin"); if (LittleFS.exists(b)) LittleFS.remove(b);
  nomFichier(b, sizeof(b), cle, "old"); if (LittleFS.exists(b)) LittleFS.remove(b);
}

// La partition porte-t-elle déjà un système LittleFS ? (on ne reformate JAMAIS un coffre qui a déjà existé)
static bool dejaFormate() {
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs"); if (!p) return true;
  for (int bloc = 0; bloc < 2; bloc++) { uint8_t e[24]; if (esp_partition_read(p, (size_t)bloc * 4096, e, sizeof(e)) == ESP_OK && memcmp(e + 8, "littlefs", 8) == 0) return true; }
  return false;
}
// Un bloc resté dans les réglages : copié dans le coffre s'il n'y est pas encore ; retiré des réglages s'il est gros.
static void reprendre(const char* cle, bool retirer) {
  const size_t n = prefs.getBytesLength(cle); if (!n) return;
  if (!taille(cle)) {
    if (n > 8192) return;
    uint8_t* b = (uint8_t*)malloc(n); if (!b) return;
    const bool fait = (prefs.getBytes(cle, b, n) == n) && ecrire(cle, b, n); free(b);
    if (!fait) return;
    nbRepris++;
  }
  if (retirer) prefs.remove(cle);
}
// À appeler une fois, après l'ouverture des réglages (prefs.begin) et avant de charger la vie du monde.
static void demarrer() {
  ok = LittleFS.begin(false, "/coffre", 6, "spiffs");
  if (!ok && !dejaFormate()) ok = LittleFS.begin(true, "/coffre", 6, "spiffs");      // première fois : la partition est vierge, on la prépare
  if (!ok) { strcpy(derniereErreur, "memoire interne illisible"); return; }
  static const char* const GROS[] = {"jrnl", "rel", "fondb", "fondc", "cbnoms", "cbafne", "cbpet", "cbgrp", "cbnat"};      // retirés des réglages : la place est libérée
  static const char* const PETITS[] = {"fond", "fondv", "invd", "noels", "conf", "cerv", "dexcr"};      // copiés seulement : un retour à l'ancien programme les retrouve
  for (const char* c : GROS) reprendre(c, true);
  for (const char* c : PETITS) reprendre(c, false);
  char k[8];
  for (int i = 0; i < 8; i++) { snprintf(k, sizeof(k), "fiche%d", i); reprendre(k, false); snprintf(k, sizeof(k), "ledd%d", i); reprendre(k, true); }
}

// ---------- la chronique : chaque ligne du journal est gardée pour toujours (mémoire interne, puis carte SD) ----------
static String chronAttente; static uint32_t chronLignes = 0;
static void chronique(const char* qui, const char* texte) {
  if (chronAttente.length() > 4000) return;      // garde-fou si rien ne peut être écrit
  char d[20] = "sans date"; const time_t t = time(nullptr);
  if (t > 1700000000) { struct tm tv; localtime_r(&t, &tv); strftime(d, sizeof(d), "%Y-%m-%d %H:%M", &tv); }
  chronAttente += d; chronAttente += " | "; chronAttente += qui; chronAttente += " | "; chronAttente += texte; chronAttente += "\n"; chronLignes++;
}
static void chroniqueVider() {      // écrit les lignes en attente à la fin du fichier (appelé avec la sauvegarde du journal)
  if (!ok || !chronAttente.length()) return;
  File f = LittleFS.open("/chronique.txt", "a"); if (!f) { noterErreur("chronique", "ouverture"); return; }
  const size_t n = f.print(chronAttente); f.close();
  if (n == chronAttente.length()) chronAttente = ""; else noterErreur("chronique", "ecriture");
  size_t poids = 0; { File g = LittleFS.open("/chronique.txt", "r"); if (g) { poids = g.size(); g.close(); } }      // 3.1.75 : taille relue sur le fichier refermé (celle d'un fichier tout juste créé n'était pas fiable)
  if (poids > 400000UL && poids < 8000000UL) {      // très longtemps sans carte SD : on met de côté ; ce qui attend déjà n'est effacé que si la mémoire interne se remplit vraiment (plus de 1,2 Mo)
    const bool ancien = LittleFS.exists("/chronique.1");
    if (!ancien || poids > 1200000UL) { if (ancien) LittleFS.remove("/chronique.1"); LittleFS.rename("/chronique.txt", "/chronique.1"); }
  }
}

}      // namespace cof

// ---------- remplaçants de prefs.getBytesLength / getBytes / putBytes / isKey pour les blocs ----------
static size_t memTaille(const char* cle) { const size_t n = cof::taille(cle); return n ? n : prefs.getBytesLength(cle); }
static size_t memLire(const char* cle, void* buf, size_t max) { const size_t n = cof::lire(cle, buf, max); if (n) return n; return prefs.getBytesLength(cle) ? prefs.getBytes(cle, buf, max) : 0; }
static size_t memEcrire(const char* cle, const void* buf, size_t n) {
  if (cof::ecrire(cle, buf, n)) return n;
  if (cof::ok) cof::oublier(cle);      // le coffre a refusé : l'ancienne mémoire des réglages prend le relais, et fera foi au prochain démarrage
  return prefs.putBytes(cle, buf, n);
}
static bool memExiste(const char* cle) { return memTaille(cle) > 0; }
static void fondSauverSiBesoin();      // fondateurs.h : la civilisation est enregistrée aussi avant un redémarrage
