// Core2 français - programme du M5Stack Core2 v1.1, entièrement en français.
// Personnage : « Bulle », l'âme du boîtier. Naît œuf, grandit, vit dans une boîte en 3D.
// Modules activables, protection contre les plantages, mise à jour sans câble avec retour arrière.
#define AVEC_CORBEAU 1      // 3.1.75 : les corbeaux reviennent (leurs gros tableaux sont en PSRAM) ; 3.1.72 : 1 = mode Corbeaux compile (corbeau.h, monde.h, famille.h, nature.h, sons, oeil_pal.h) ; 0 = exclu pour liberer la memoire interne
#define AVEC_SHARINGAN 0      // 3.1.72 : 1 = Dex des yeux (page 33 : dex.h, dex_textes.h, narr_data.h, sons_pouvoirs.h) ; 0 = exclu
#include <SD.h>            // 3.1.52 : avant M5Unified, pour que l écran sache dessiner les images de la carte SD
#include <M5Unified.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <Update.h>
#include <HTTPUpdate.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <vector>
#include <esp_task_wdt.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <esp_sntp.h>      // 3.1.52 : savoir quand l'heure vient d'être mise à jour par Internet
#include <mbedtls/sha256.h>      // contrôle de l'empreinte du programme téléchargé
#include <AudioFileSource.h>
#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutput.h>
#include "page_web.h"
#include "types.h"
#include "presence.h"      // presence / absence des personnages et des univers (3.1.6)
#include "habitat.h"      // 3.1.48 : la pièce de chaque personnage (palettes, habitat automatique) ; en haut du fichier : le préprocesseur d'Arduino place les prototypes avant les types du programme
#define NB_PERSOS 4      // personnages disponibles : Bulle, Enclume, Savant, Nano (4 emplacements en mémoire)

#define VERSION_PROGRAMME "3.1.82"
#define SOURCE_MAJ "https://raw.githubusercontent.com/hadesdray-crypto/core2-francais/main/version.json"
#define DEBUT_BIN "https://raw.githubusercontent.com/hadesdray-crypto/core2-francais/"
#define SOURCE_MAJ_TEST "https://raw.githubusercontent.com/hadesdray-crypto/core2-francais/corbeau/version.json"      // canal « test » (par défaut) : publié automatiquement après chaque compilation réussie de la branche corbeau
#define TAILLE_BIN_MAX 6553600UL      // taille maximale d'un programme (partition d'application)

// ---------- Modules ----------
enum Module { M_METEO = 0, M_WIFI, M_SON, M_BATTERIE, M_HEURE, M_GRAVITE, M_MESSAGES, M_NB };
struct Reseau { String nom; int dbm; bool ferme; int canal; };
struct Touche { int x, y, w, h; String lib; int code; };      // code > 0 : caractère ; < 0 : action
static const char* NOMS_MODULES[M_NB] = {"Météo", "Wi-Fi", "Son", "Batterie", "Heure et sommeil", "Gravité", "Messages"};
static const char* CLES_MODULES[M_NB] = {"meteo", "wifi", "son", "batterie", "heure", "gravite", "messages"};
RTC_NOINIT_ATTR int dernierModule;      // module en cours au moment d'un plantage
RTC_NOINIT_ATTR uint32_t marqueRtc;

// ---------- Réglages (mémoire permanente) ----------
struct Reglages {
  bool actif[M_NB] = {true, true, true, true, true, true, true};
  String ssid, motDePasse, ssid2, mdp2, nom = "Bulle";
  float lat = 48.85f, lon = 2.35f;     // Paris par défaut ; réglable depuis la page web ou l'appli
  int luminosite = 160, volume = 120;
  int perso = 0; String reveil = ""; bool objets = true; int habitat = -1;      // habitat : -1 = Auto (la pièce du personnage), 0 à 3 = choix manuel
} R;
Preferences prefs;
#include "coffre.h"      // 3.1.74 : le coffre du monde (gros blocs en fichiers dans la mémoire interne ; la carte SD : coffre_sd.h)

// ---------- Réseaux connus : le Core2 se souvient de 8 réseaux et prend celui qu'il voit le mieux ----------
#define NB_CONNUS 8
String connuN[NB_CONNUS], connuM[NB_CONNUS];
int nbConnus() { int n = 0; for (int i = 0; i < NB_CONNUS; i++) if (connuN[i].length()) n++; return n; }
int indexConnu(const String& n) { for (int i = 0; i < NB_CONNUS; i++) if (connuN[i].length() && connuN[i] == n) return i; return -1; }
void sauverConnus() { for (int i = 0; i < NB_CONNUS; i++) { prefs.putString(("cn" + String(i)).c_str(), connuN[i]); prefs.putString(("cm" + String(i)).c_str(), connuM[i]); } }
void ajouterConnu(const String& n, const String& m) {     // le dernier utilisé passe en tête
  if (!n.length()) return;
  int j = indexConnu(n); if (j < 0) j = NB_CONNUS - 1;
  for (int i = j; i > 0; i--) { connuN[i] = connuN[i - 1]; connuM[i] = connuM[i - 1]; }
  connuN[0] = n; connuM[0] = m; sauverConnus();
}
void oublierConnu(const String& n) { int j = indexConnu(n); if (j < 0) return; for (int i = j; i < NB_CONNUS - 1; i++) { connuN[i] = connuN[i + 1]; connuM[i] = connuM[i + 1]; } connuN[NB_CONNUS - 1] = ""; connuM[NB_CONNUS - 1] = ""; sauverConnus(); }
void chargerConnus() {
  for (int i = 0; i < NB_CONNUS; i++) { connuN[i] = prefs.getString(("cn" + String(i)).c_str(), ""); connuM[i] = prefs.getString(("cm" + String(i)).c_str(), ""); }
  if (R.ssid2.length() && indexConnu(R.ssid2) < 0) ajouterConnu(R.ssid2, R.mdp2);     // reprise des anciens réglages
  if (R.ssid.length() && indexConnu(R.ssid) < 0) ajouterConnu(R.ssid, R.motDePasse);
}
void chargerReglages() {
  prefs.begin("core2fran", false);
  for (int i = 0; i < M_NB; i++) R.actif[i] = prefs.getBool(CLES_MODULES[i], true);
  R.ssid = prefs.getString("ssid", "");
  R.motDePasse = prefs.getString("mdp", "");
  R.ssid2 = prefs.getString("ssid2", ""); R.mdp2 = prefs.getString("mdp2", "");
  R.nom = prefs.getString("nom", "Bulle");
  R.lat = prefs.getFloat("lat", 48.85f);
  R.lon = prefs.getFloat("lon", 2.35f);
  R.luminosite = prefs.getInt("lum", 160);
  R.volume = prefs.getInt("vol", 120);
  R.perso = constrain(prefs.getInt("perso", 0), 0, NB_PERSOS - 1); R.reveil = prefs.getString("reveil", ""); R.objets = prefs.getBool("objets", true); R.habitat = constrain(prefs.getInt("habm", -1), -1, NB_HABITATS - 1);      // 3.1.48 : nouvelle clé (habm) ; -1 = Auto
  chargerConnus();
}
void sauverReglages() {
  if (R.ssid.length()) { int j = indexConnu(R.ssid); if (j < 0 || connuM[j] != R.motDePasse) ajouterConnu(R.ssid, R.motDePasse); }
  if (R.ssid2.length()) { int j = indexConnu(R.ssid2); if (j < 0 || connuM[j] != R.mdp2) ajouterConnu(R.ssid2, R.mdp2); }
  for (int i = 0; i < M_NB; i++) prefs.putBool(CLES_MODULES[i], R.actif[i]);
  prefs.putString("ssid", R.ssid); prefs.putString("mdp", R.motDePasse); prefs.putString("nom", R.nom);
  prefs.putString("ssid2", R.ssid2); prefs.putString("mdp2", R.mdp2);
  prefs.putFloat("lat", R.lat); prefs.putFloat("lon", R.lon);
  prefs.putInt("lum", R.luminosite); prefs.putInt("vol", R.volume);
  prefs.putInt("perso", R.perso); prefs.putString("reveil", R.reveil); prefs.putBool("objets", R.objets); prefs.putInt("habm", R.habitat);
}

// ---------- Personnage ----------
static const char* NOMS_PHASES[] = {"Œuf", "Bébé", "Enfant", "Ado", "Adulte", "Ancien"};
// Durées de chaque phase, en minutes d'éveil.
static const uint32_t FIN_PHASE_MIN[] = {10, 360, 2880, 10080, 43200, 0xFFFFFFFF};

struct Perso {
  uint32_t ageMin = 0;      // minutes d'éveil
  float faim = 20, joie = 70, energie = 80;
  Attitude attitude = NORMALE; uint32_t finAttitude = 0;
  float x = 0, y = 0, z = 0.3f, vx = 0, vy = 0;   // position dans la boîte (-1..1), z = profondeur (0 devant, 1 au fond)
  bool porte = false;
  uint32_t clignement = 0;
} P;
float cibleX[4] = {0, 0.63f, -0.75f, 0}, cibleY[4] = {0, 0.70f, 0.76f, 0.15f};   // 1 = lit, 2 = gamelle (position dans la boîte)
int cible = 0; uint32_t finRepas = 0; extern uint32_t debutCharge;

Phase phase() { Phase p = OEUF; for (int i = 0; i < 6; i++) { if (P.ageMin < FIN_PHASE_MIN[i]) { p = (Phase)i; break; } } return p; }
void telecoOuvrir(); void telecoTick();      // 3.1.82 : mode Télécommande (telecommande.h)
namespace led { inline void evenement(int e); inline void noterScore(int jeu, int score, bool gagne); }      // 3.1.76 : définis dans ecran_led.h (inclus plus bas)
void attitude(Attitude a, uint32_t ms) { if (a == ENERVE && P.attitude != ENERVE) led::evenement(5); P.attitude = a; P.finAttitude = millis() + ms; }      // 3.1.76 : la colère se voit tout de suite sur l'écran LED (5 = EVL_COLERE)


// ---------- Fiches des personnages : tout est réglable et gardé en mémoire ----------
static const char* NOMS_EV[EV_NB] = {"Branché sur le courant", "Caresse", "Secousse", "Gros bruit", "Pluie", "Froid", "Chaud", "Faim", "Nuit", "Wi-Fi coupé", "Tête en bas"};
Fiche FI[NMAX_PERSOS];
#define FA (FI[constrain(R.perso, 0, NB_PERSOS - 1)])
#include "histoire.h"      // 3.1.50 : histoires de vie, journal commun, relations (tableaux prévus pour 8 personnages)
static void setHum(Fiche& f, int a, int r, int g, int b) { f.cHum[a][0] = r; f.cHum[a][1] = g; f.cHum[a][2] = b; }
void fichePardefaut(Fiche& f, int idx) {
  memset(&f, 0, sizeof(f)); f.version = 2; f.forme = (idx >= 1 && idx <= 3) ? idx : 0; f.humeurCouleur = true;
  strncpy(f.nom, idx == 1 ? "Enclume" : (idx == 0 ? "Bulle" : (idx == 2 ? "Savant" : "Nano")), 15);
  if (idx == 1) {
    f.r = 220; f.g = 60; f.b = 35; f.couleurAuto = false;
    const uint8_t ca[5] = {10, 10, 10, 90, 10}; memcpy(f.carac, ca, 5);
    f.aime[EV_COURANT] = -1; f.aime[EV_SECOUSSE] = -1; f.aime[EV_BRUIT] = -1; f.aime[EV_PLUIE] = -1; f.aime[EV_FAIM] = -1;
    f.poids = 95; f.milieu = 0; f.gravite = 140; f.saut = 0; f.rebond = 12; f.mode0g = 1;
    setHum(f, ENERVE, 255, 40, 15); setHum(f, TRISTE, 120, 60, 70); setHum(f, FROID, 130, 150, 200); setHum(f, CHAUD, 255, 150, 40);
  } else if (idx == 2) {      // le Savant fou : très curieux, farceur, adore l'électricité et la nuit, déteste qu'on secoue ses fioles
    f.r = 80; f.g = 255; f.b = 140; f.couleurAuto = false;
    const uint8_t ca[5] = {95, 30, 65, 20, 15}; memcpy(f.carac, ca, 5);
    f.aime[EV_COURANT] = 1; f.aime[EV_NUIT] = 1; f.aime[EV_SECOUSSE] = -1; f.aime[EV_BRUIT] = 1;
    f.poids = 35; f.milieu = 0; f.gravite = 100; f.saut = 60; f.rebond = 30; f.mode0g = 1;
    setHum(f, ENERVE, 255, 90, 60); setHum(f, TRISTE, 110, 130, 170);
  } else if (idx == 3) {      // Nano : un fluide de nanoparticules, curieux et farceur, adore le courant et le bruit, déteste la pluie et le froid
    f.r = 110; f.g = 200; f.b = 255; f.couleurAuto = false;
    const uint8_t ca[5] = {60, 45, 60, 10, 25}; memcpy(f.carac, ca, 5);
    f.aime[EV_COURANT] = 1; f.aime[EV_BRUIT] = 1; f.aime[EV_CARESSE] = 1; f.aime[EV_PLUIE] = -1; f.aime[EV_FROID] = -1;
    f.poids = 40; f.milieu = 0; f.gravite = 80; f.saut = 0; f.rebond = 20; f.mode0g = 1;
    setHum(f, ENERVE, 255, 100, 40); setHum(f, TRISTE, 80, 100, 190); setHum(f, FROID, 190, 230, 255); setHum(f, CHAUD, 255, 160, 70); setHum(f, AFFAME, 190, 255, 100); setHum(f, CONTENT, 120, 255, 220);
  } else {
    f.couleurAuto = true;
    const uint8_t ca[5] = {40, 60, 30, 20, 20}; memcpy(f.carac, ca, 5);
    f.poids = 30; f.milieu = 0; f.gravite = 100; f.saut = 100; f.rebond = 33; f.mode0g = 0;
    setHum(f, TRISTE, 110, 120, 170); setHum(f, FROID, 150, 200, 255); setHum(f, CHAUD, 255, 90, 60); setHum(f, ENERVE, 255, 70, 40);
  }
}
void chargerFiches() {
  for (int i = 0; i < NB_PERSOS; i++) {
    char k[8]; snprintf(k, sizeof(k), "fiche%d", i);
    fichePardefaut(FI[i], i);
    if (memTaille(k) == sizeof(Fiche)) { Fiche t; memLire(k, &t, sizeof(t)); if ((t.version == 1 || t.version == 2) && !(i >= 2 && t.forme != i)) { if (t.version == 1 && i == 1 && t.r == 190 && t.g == 45 && t.b == 38) { t.r = 40; t.g = 130; t.b = 255; } if (i == 1 && t.r == 40 && t.g == 130 && t.b == 255) { t.r = 220; t.g = 60; t.b = 35; } t.version = 2; FI[i] = t; } }
    FI[i].nom[15] = 0;
  }
}
void sauverFiche(int i) { char k[8]; snprintf(k, sizeof(k), "fiche%d", i); memEcrire(k, &FI[i], sizeof(Fiche)); }
int dominant() { int b = 0; for (int i = 1; i < 5; i++) if (FA.carac[i] > FA.carac[b]) b = i; return b; }

// ---------- Petits gestes et paroles ----------
static const char* NOMS_CARACT[5] = {"Curieux", "Câlin", "Farceur", "Bougon", "Timide"};
enum Geste { G_AUCUN = 0, G_REGARDE, G_BAILLE, G_ETIRE, G_SAUT, G_CACHE, G_POINGS, G_EPAULES, G_CROISE, G_ASSIS, G_GRATTE, G_LOUPE, G_FIOLE, G_PORTAIL, G_EUREKA, G_NOTE,
  G_SERPENT, G_MAIN, G_OISEAU, G_CUBE, G_VAGUE, G_POINTES, G_NUAGE, G_COPIE };      // les 8 derniers sont les gestes de Nano (il se transforme)
void jeuOuvrir(int g, int retour);      // 3.1.53 : défini dans mini_jeux.h, appelé plus haut
// 3.1.67 : inventaire par personnage (inventaire.h, inclus plus bas) ; page 45
extern char invGainTxt[48];
void invRecompense(int perso, int source, int force);
int invBonusJeu(int perso);
const char* invJeuApercu(int perso);
void invDessinerPiece(bool devant, bool dessus);
void invDessinerBouton();
bool invToucherPiece(int x, int y);
void invOuvrir();
void invDessinerPage();
void invToucherPage(const m5::touch_detail_t& t);
void invTick();
bool invNourrirAuto();
void invCharger();
void invSauver();
String invApi();
enum { FL_BOULE = 0, FL_SERPENT, FL_MAIN, FL_OISEAU, FL_CUBE, FL_VAGUE, FL_POINTES, FL_NUAGE, FL_COPIE, FL_FLAQUE, FL_NB };      // les formes de Nano (fluide.h)
void changerPieceGlisse(int dir, int vers = -1);      // 3.1.50 : déclarée ici (appelée plus haut que sa définition)
// 3.1.69 : Noël (noel.h, inclus plus bas) : pages 46 (menu), 47 (jeu), 48 (sac de Noël)
bool noelActif(); void noelChapeau(int px, int yTop, int w); void noelDecorPiece(bool dessus); void noelDecorCafe(); void noelAvant(); void noelBoutonPiece(); void noelOuvrir();
bool noelToucherPiece(int x, int y); void noelFondateursDessiner(int z, int camX, int camY, uint32_t m); void noelLumieresToit(int sx, int sy, int z, uint32_t m, int i);
void noelTick(); void noelCharger(); void noelSauver(); void noelToucherPage(const m5::touch_detail_t& t); void noelDessinerToutesPages(); String noelApi(); int noelJoursAvant();
extern uint32_t prochaineMarche;      // défini plus bas (marche au sol)
bool fonde = false;      // 3.1.60 : pièce « Les Fondateurs » (cafe est alors vrai aussi)
bool cafe = false;                                      // on regarde la cafétéria (le personnage actif R.perso ne change pas)
enum { CF_ABS = 0, CF_ENTRE, CF_ATTEND, CF_MANGE, CF_PARLE, CF_PART, CF_FUIT, CF_PRET };
struct CafeP { int8_t etat, siege; float x, y; uint32_t t0, colereFin; uint8_t bouchees, dit; };
static CafeP CF[NMAX_PERSOS];
uint32_t renaisT[NMAX_PERSOS]; int8_t renaisSorte[NMAX_PERSOS];      // plusieurs personnages peuvent renaître ou arriver en même temps ; sorte : 0 renaissance suivie, 1 arrivée par le portail, 2 accident de labo, 3 renaissance ailleurs
int arrMasque = 15;      // 3.1.54 : qui est déjà arrivé (bit 0 Bulle, 1 Enclume, 2 Savant, 3 Nano)
bool arrive(int j) { return j >= 0 && j < NB_PERSOS && ((arrMasque >> j) & 1); }
bool enRenaissance(int j) { return j >= 0 && j < NMAX_PERSOS && renaisT[j] != 0; }
void arriveesCharger();
      // renaissance : le personnage mort revient par le portail du Savant (qui) et depuis quand
#define AGE_MORT 73440UL      // minutes d'éveil : l'ancien s'éteint au bout de 21 jours d'éveil de plus, puis renaît
void renaissance(int c);
float copieX = 0, copieY = 0; int copieVar = 0;      // Nano copie un objet : sa place (mise à jour par objetsPhysique) et lequel (0 balle, 1 caisse, 2 gamelle)
bool fluFormeOuverte(int f, bool tout = false) {      // les formes que Nano sait faire : elles se débloquent avec l'âge (bébé : boule, flaque, nuage ; enfant : + serpent, vague, pointes ; ado : + cube, oiseau ; adulte : + main, copie)
  if (tout) return true; const int ph = (int)phase();
  switch (f) { case FL_SERPENT: case FL_VAGUE: case FL_POINTES: return ph >= (int)ENFANT; case FL_CUBE: case FL_OISEAU: return ph >= (int)ADO; case FL_MAIN: case FL_COPIE: return ph >= (int)ADULTE; default: return true; }
}

uint32_t viensDebut = 0, viensFin = 0, viensTouchFin = 0, actDebut = 0, actFin = 0; int viensTouchX = 0, viensTouchY = 0, actType = 0; uint8_t conf[NMAX_PERSOS]; bool confSale = false;      // 3.1.58 : « Viens ! » (gros plan), confiance, occupations
Geste geste = G_AUCUN; uint32_t debutGeste = 0, finGeste = 0, prochainGeste = 20000, finDanse = 0, dernierBipDanse = 0;
String parole; uint32_t finParole = 0;
uint32_t points = 0;      // points gagnés aux jeux (gardés en mémoire)
void dire(const char* t, uint32_t ms = 3500) { parole = String(t); finParole = millis() + ms; }
// Phrases : 0 faim, 1 caresse, 2 il grandit, 3 plus de Wi-Fi, 4 réveil, 5 tête en bas, 6 branché, 7 énervé
static const char* PHRASES[5][8] = {
  {"J'ai un petit creux...", "Oh, c'est quoi ça ?", "Je grandis, super !", "Où est passé le Wi-Fi ?", "Debout, belle journée !", "Le monde est à l'envers !", "Mmh, de l'énergie !", "Hé, c'est quoi ça ?!"},
  {"Un câlin et à manger ?", "Encore, j'adore...", "Je grandis grâce à toi !", "Le Wi-Fi est parti... snif", "Bonjour toi, bien dormi ?", "Aide-moi, je suis à l'envers", "Merci, ça fait du bien", "Pas gentil, ça..."},
  {"Mon ventre fait un concert !", "Hihi, ça chatouille !", "Regarde, je deviens énorme !", "Quelqu'un a volé le Wi-Fi !", "Debout les marmottes !", "Je fais le poirier !", "Plein les piles !", "Ah non, pas ça !"},
  {"J'ai faim. Encore.", "Bon... d'accord.", "Pff, déjà plus grand.", "Même le Wi-Fi me lâche.", "Déjà ? Cinq minutes.", "Remets-moi à l'endroit.", "Enfin, du courant.", "GRRR ! LAISSE-MOI !"},
  {"Euh... j'ai un peu faim...", "Oh... merci...", "J'ai grandi... pardon ?", "Le Wi-Fi... il est parti...", "Euh... bonjour... déjà ?", "Je... je suis à l'envers...", "Oh, du courant, merci !", "S-stop... s'il te plaît"}};
const char* phrase(int type) { return PHRASES[dominant()][type]; }
bool forcerReaction = false;     // pour montrer une réaction dans l'aperçu des réglages
static const uint16_t REFROIDI[EV_NB] = {4000, 1500, 2500, 3000, 20000, 20000, 20000, 20000, 30000, 30000, 5000};
// Il réagit selon ce qu'il aime ou déteste : content ou, s'il déteste, énervé (ou triste s'il n'est pas bougon).
namespace led { inline void pauserPourMaj(bool on); }      // défini dans ecran_led.h (inclus plus bas)
void reagir(int ev) {
  static uint32_t dernier[EV_NB]; uint32_t m = millis();
  if (ev < 0 || ev >= EV_NB) return;
  if (!forcerReaction && m - dernier[ev] < REFROIDI[ev]) return; dernier[ev] = m;
  if (ev == EV_SECOUSSE) led::evenement(3); else if (ev == EV_BRUIT) led::evenement(4);      // 3 = secousse, 4 = bruit (EVL_* de ecran_led.h)      // écran LED : le petit corbeau réagit aussi
  int v = FA.aime[ev]; if (!v) return;
  if (!forcerReaction && phase() == OEUF) return;
  if (v > 0) { P.joie = min(100.0f, P.joie + 4); attitude(CONTENT, 3500); }
  else {
    P.joie = max(0.0f, P.joie - 4);
    if (FA.carac[3] >= 35) { attitude(ENERVE, 3500); dire(phrase(7), 3000); } else attitude(TRISTE, 3500);
  }
}

// ---------- Etat du monde ----------
struct Monde {
  int batterie = 100; bool charge = false;
  bool wifiOk = false; int rssi = 0;
  float temperature = 20; int codeMeteo = -1; uint32_t derniereMeteo = 0; bool meteoValide = false;
  float niveauSon = 0; uint32_t picSon = 0;
  bool nuit = false; bool heureValide = false;
  String message; uint32_t finMessage = 0;
  bool gravite = true;
} W;

WebServer serveur(80);
static int cacheCourantMa = 0, cacheTensionMv = 0;      // lus une fois toutes les 2 s dans la boucle (jamais pendant le dessin d'un ecran)
bool modeAcces = false;     // le Core2 crée son propre Wi-Fi quand aucun réseau n'est réglé
// 3.1.66 : la police des écrans (IPAGothic) n'a ni œ Œ, ni ō ū Ō, ni µ • ≈, ni les tirets longs : ils s'affichaient en carrés.
// Toute la toile d'affichage (M5Canvas) les remplace maintenant au moment de dessiner (œ -> oe, – -> -, etc.) ; les accents français, « », …, ’ et → existent dans la police.
class Toile : public M5Canvas {
 public:
  static bool texteASubstituer(const char* s) { for (; *s; s++) { const uint8_t c = (uint8_t)*s; if (c == 0xC5 || c == 0xE2 || c == 0xC2 || c == 0xEF) return true; } return false; }
  static String texteSansCarres(const char* s) {
    String o; o.reserve(strlen(s) + 4);
    while (*s) {
      const uint8_t c = (uint8_t)*s; uint32_t cp = c; int n = 1;
      if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
      if (n > 1) { cp = c & (0xFFu >> (n + 1)); for (int i = 1; i < n; i++) { if (((uint8_t)s[i] & 0xC0) != 0x80) { n = i; break; } cp = (cp << 6) | ((uint8_t)s[i] & 0x3F); } }
      const char* r = nullptr;
      switch (cp) {
        case 0x152: r = "OE"; break; case 0x153: r = "oe"; break;
        case 0x14C: case 0x14D: r = (cp == 0x14C) ? "O" : "o"; break;
        case 0x16A: case 0x16B: r = (cp == 0x16A) ? "U" : "u"; break;
        case 0xB5: r = "u"; break;
        case 0x2022: r = "\xC2\xB7"; break;
        case 0x2248: r = "~"; break;
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: r = "-"; break;
        case 0xA0: case 0x202F: case 0x2007: case 0x2008: case 0x2009: case 0x200A: r = " "; break;
        case 0x200B: case 0xFEFF: r = ""; break;
        default: break;
      }
      if (r) o += r; else for (int i = 0; i < n; i++) o += s[i];
      s += n;
    }
    return o;
  }
  Toile() : M5Canvas() {}
  template <class P> Toile(P* parent) : M5Canvas(parent) {}
  using M5Canvas::drawString;
  using M5Canvas::textWidth;
  size_t drawString(const char* s, int32_t x, int32_t y) { if (!texteASubstituer(s)) return M5Canvas::drawString(s, x, y); const String t = texteSansCarres(s); return M5Canvas::drawString(t.c_str(), x, y); }
  size_t drawString(const String& s, int32_t x, int32_t y) { return drawString(s.c_str(), x, y); }
  int32_t textWidth(const char* s) { if (!texteASubstituer(s)) return M5Canvas::textWidth(s); const String t = texteSansCarres(s); return M5Canvas::textWidth(t.c_str()); }
  int32_t textWidth(const String& s) { return textWidth(s.c_str()); }
};
#define M5Canvas Toile      // tous les canevas du programme passent par ce filtre
M5Canvas cv(&M5.Display);
String infoDemarrage;       // message affiché au démarrage (module désactivé après plantage, retour arrière...)
uint32_t debutDemarrage, tPage = 0;
int page = 0;               // 0 = accueil, 1 = réglages
uint32_t dernierBip = 0;
// ---------- Veille de l'écran, pile, effets ----------
bool veille = false, brancheUsb = false;
uint32_t derniereActivite = 0, dernierTap = 0;
float pileLissee = 0, pctPile = -1;
uint32_t finEcrase = 0, finVol = 0, prochainVol = 20000, finVibre = 0, finCaresse = 0;
String versionDispo, urlBinDispo, infoMaj; volatile int matCommande = 0; volatile bool lectureEnCours = false;   // Matinale : 1 tout charger, 2 charger un jour, 3 jouer, 4 arrêter
bool vientDeMaj = false, canalTest = true;      // canal de mise à jour : test (branche corbeau, par défaut) ou stable (branche main) ; clé mémoire canalmaj
String shaDispo, notesMaj; uint32_t tailleDispo = 0; volatile uint8_t etatVerif = 0;      // empreinte SHA-256 et taille publiées, nouveautés, état de la vérification (0 rien, 1 en cours, 2 faite, 3 impossible)
uint32_t debutAttenteMaj = 0;
volatile uint32_t sntpSyncMs = 0; volatile bool sntpNouveau = false; uint32_t syncEpoch = 0;      // syncEpoch : dernière heure venue d'Internet (secondes, enregistrée)
bool rapideActif = false; uint32_t rapideDebut = 0, rapideFin = 0, rapideProchaine = 0; bool rapideNtp = false;
bool demandeMaj = false; volatile bool majVoulue = false; volatile uint32_t prochaineVerif = 0xFFFFFFFFUL; bool wifiCoupe = false; uint32_t finBesoinNet = 120000; uint32_t finGriffe = 0;
int essaiReseau = 0;
// ---------- 3.1.70 : mise à jour automatique, journal, autotest ----------
bool majAuto = true;      // réglage « Mises à jour automatiques » (clé majauto), activé par défaut
volatile bool majEnCours = false;      // une installation est en cours : aucune autre connexion sécurisée (météo...) ne doit prendre la mémoire
volatile bool majAutoEchecMem = false;      // 3.1.71 : la vérification en cours de fonctionnement a raté (mémoire) : la suivante passe par le démarrage léger
String memDemarrage, modeLegerRes; bool tlsPsram = false, extmemOn = false;      // mémoire interne à la fin du démarrage normal, résultat du dernier démarrage léger, mbedTLS / gros blocs en PSRAM
volatile bool majAutoVerif = false;      // une vérification automatique est en cours (garde le Wi-Fi éveillé)
bool majAutoLancee = false, majEnEssai = false;      // installation lancée par le mode automatique ; ce programme vient d'être installé et attend son autotest
uint32_t majAutoProchaine = 0, majAutoDebut = 0, majProchainEssai = 0; uint8_t majEssai = 0;
String majRefusee;      // version retirée après un échec d'autotest ou des plantages : plus jamais installée toute seule (à la main, oui)
String journalMaj; static bool journalCharge = false; static SemaphoreHandle_t mtxJournal = nullptr;      // créé au début de setup()
static inline void verrouJ(bool on) { if (!mtxJournal) return; if (on) xSemaphoreTake(mtxJournal, portMAX_DELAY); else xSemaphoreGive(mtxJournal); }
static String horodatageMaj() {
  time_t t = time(nullptr);
  if (t > 1700000000) { struct tm tv; localtime_r(&t, &tv); char b[20]; strftime(b, sizeof(b), "%d/%m %H:%M", &tv); return String(b); }
  return String("+") + String((unsigned long)(millis() / 60000UL)) + " min";
}
static void journalChargerSiBesoin() { if (!journalCharge) { journalCharge = true; journalMaj = prefs.getString("jmaj", ""); } }
// Une ligne dans le journal des mises à jour (gardé en mémoire permanente, 1800 caractères au plus : les plus anciennes lignes partent).
void jMaj(const String& t) {
  String l = horodatageMaj() + " " + t; if (l.length() > 150) l = l.substring(0, 147) + "...";
  Serial.print("[journal] "); Serial.println(l);
  verrouJ(true);
  journalChargerSiBesoin(); journalMaj += l + "\n";
  while (journalMaj.length() > 1800) { int k = journalMaj.indexOf('\n'); if (k < 0) { journalMaj = ""; break; } journalMaj = journalMaj.substring(k + 1); }
  prefs.putString("jmaj", journalMaj);
  verrouJ(false);
}
static String journalLire() { verrouJ(true); journalChargerSiBesoin(); String r = journalMaj; verrouJ(false); return r; }
void activite() { derniereActivite = millis(); }
uint32_t derniereVraie = 0;      // dernier vrai geste de l'utilisateur (toucher, secousse, bouton, branchement) ; activite() est aussi forcée par des pages qui restent éveillées
void activiteReelle() { derniereVraie = millis(); activite(); pr::interaction(); }      // presence : un vrai geste (toucher, secousse, bouton, branchement) = quelqu'un est la
uint8_t reposNiv = 1;      // Ralentissement au repos (cle repos) : 0 Jamais, 1 Apres 5 min (defaut), 2 Apres 15 min ; seulement sur pile, jamais en USB
const char* predEnvoiMsg = "";      // 3.1.36 : resultat du dernier envoi de predateur par l'API
bool presenceOn = true;      // presence : animations reduites quand personne n'interagit depuis 25 s (cle memoire pres) ; reglable dans Reglages des corbeaux > Image
bool ecoForte = true;            // réglage « Économie de batterie : normale / forte » (clé econiv), forte par défaut ; sans effet quand le Core2 est branché
int palierEco = 0;               // 0 plein régime, 1 puis 2 = inactivité de plus en plus longue (écran qui baisse, moins d'images)
bool matVisible = false;         // réglage « Afficher la Matinale » (clé matvis), masquée par défaut
float consoMa = 0;               // courant moyen tiré sur la pile (mA, lissé) pour estimer l'autonomie

// ---------- Protection contre les plantages ----------
// Chaque module est exécuté entouré de debut()/fin() : si le Core2 plante, on sait lequel.
void debutModule(int m) { dernierModule = m; }
void finModule() { dernierModule = -1; }

void gererDemarrageSecurise() {
  esp_reset_reason_t r = esp_reset_reason();
  if (marqueRtc != 0xC02F5A11u) { marqueRtc = 0xC02F5A11u; dernierModule = -1; }
  bool plantage = (r == ESP_RST_PANIC || r == ESP_RST_TASK_WDT || r == ESP_RST_INT_WDT || r == ESP_RST_WDT);
  int essais = prefs.getInt("essais", 0);
  if (plantage) {
    prefs.putInt("essais", ++essais);
    if (dernierModule >= 0 && dernierModule < M_NB) {
      prefs.putBool(CLES_MODULES[dernierModule], false);
      infoDemarrage = String("Le module « ") + NOMS_MODULES[dernierModule] + " » a planté : désactivé.";
    } else infoDemarrage = "Redémarrage après un plantage.";
  }
  // 3.1.65 : les démarrages normaux (allumer, éteindre, redémarrer à la main) ne comptent plus : seuls les plantages comptent, sinon quatre allumages rapprochés
  // ramenaient une version saine à l'ancienne. Et un nouveau programme (installé par câble ou par Wi-Fi) repart toujours d'un compteur à zéro.
  { String vv = prefs.getString("verprog", ""); if (vv != VERSION_PROGRAMME) { prefs.putString("verprog", VERSION_PROGRAMME); if (!plantage) { essais = 0; prefs.putInt("essais", 0); } } }
  dernierModule = -1;
  majRefusee = prefs.getString("majrefus", "");
  const String essaiMaj = prefs.getString("majessai", "");
  majEnEssai = (essaiMaj == VERSION_PROGRAMME);      // 3.1.70 : ce programme vient d'être installé par Internet : il doit réussir son autotest avant d'être gardé
  if (essaiMaj.length() && !majEnEssai) prefs.putString("majessai", "");
  if (majEnEssai) jMaj(String("demarrage de ") + VERSION_PROGRAMME + " apres mise a jour (ancienne version " + prefs.getString("majprec", "?") + "), autotest dans 45 s");
  { String mo = prefs.getString("majok", ""); if (mo.length()) { prefs.putString("majok", ""); if (mo == VERSION_PROGRAMME) { infoDemarrage = "Mis à jour en " + mo; vientDeMaj = true; } } }      // mise à jour automatique réussie
  // Retour arrière : 4 démarrages ratés de suite → on repart sur l'ancienne version.
  if (essais >= (majEnEssai ? 2 : 4)) {      // 3.1.70 : un programme tout juste installé a droit à 2 plantages seulement
    const esp_partition_t* run = esp_ota_get_running_partition();
    const esp_partition_t* autre = esp_ota_get_next_update_partition(run);
    uint8_t magique = 0;
    if (autre && esp_partition_read(autre, 0, &magique, 1) == ESP_OK && magique == 0xE9) {
      prefs.putInt("essais", 0);
      if (majEnEssai) { prefs.putString("majrefus", essaiMaj); majRefusee = essaiMaj; prefs.putString("majessai", ""); jMaj(String("RETOUR a l'ancienne version : ") + essaiMaj + " a plante au demarrage (" + String(essais) + " fois)"); }
      else jMaj(String("retour a l'ancienne version apres ") + String(essais) + " plantages de " + VERSION_PROGRAMME);
      esp_ota_set_boot_partition(autre);
      delay(200); esp_restart();
    } else {
      prefs.putInt("essais", 0);
      infoDemarrage = "Pas d'ancienne version à retrouver.";
    }
  }
}
void validerSiStable() {
  static bool fait = false;
  if (!fait && !majEnEssai && millis() - debutDemarrage > 30000) {      // un programme en essai est validé par l'autotest (majAutotest), pas ici
    fait = true; prefs.putInt("essais", 0);
    esp_ota_mark_app_valid_cancel_rollback();
  }
}
#ifdef CONFIG_APP_ROLLBACK_ENABLE
extern "C" bool verifyRollbackLater() { return true; }      // le programme se valide lui-même après son autotest (si le chargeur de démarrage gère le retour arrière matériel)
#endif

// ---------- Sauvegarde du personnage ----------
void sauverPerso() {      // la vie de tous les personnages (celui qu'on voit est P, les autres sont dans PS)
  prefs.putUInt("age", P.ageMin); prefs.putFloat("faim", P.faim); prefs.putFloat("joie", P.joie); prefs.putFloat("ener", P.energie);
  for (int i = 0; i < NB_PERSOS; i++) { const Perso& q = (i == R.perso) ? P : PSL[i]; char k[8];
    snprintf(k, sizeof(k), "pa%d", i); prefs.putUInt(k, q.ageMin); snprintf(k, sizeof(k), "pf%d", i); prefs.putFloat(k, q.faim);
    snprintf(k, sizeof(k), "pj%d", i); prefs.putFloat(k, q.joie); snprintf(k, sizeof(k), "pe%d", i); prefs.putFloat(k, q.energie); }
  if (jrSale) sauverJournal(); if (relSale) relSauver();
  invSauver();      // 3.1.67 : les sacs
  noelSauver();     // 3.1.69 : les sacs de Noël
  fondSauverSiBesoin();      // 3.1.74 : la civilisation aussi
}
int phasePrecVie = -1;      // phase vue au dernier tour de vieDuPerso (remis à -1 quand on change de personnage : pas de « je grandis » à tort)

void chargerPerso() {
  P.ageMin = prefs.getUInt("age", 0); P.faim = prefs.getFloat("faim", 20); P.joie = prefs.getFloat("joie", 70); P.energie = prefs.getFloat("ener", 80); points = prefs.getUInt("pts", 0);
  for (int i = 0; i < NB_PERSOS; i++) { if (i == R.perso) continue; char k[8]; snprintf(k, sizeof(k), "pa%d", i); Perso& q = PSL[i];
    if (prefs.isKey(k)) { q.ageMin = prefs.getUInt(k, 0); snprintf(k, sizeof(k), "pf%d", i); q.faim = prefs.getFloat(k, 20); snprintf(k, sizeof(k), "pj%d", i); q.joie = prefs.getFloat(k, 70); snprintf(k, sizeof(k), "pe%d", i); q.energie = prefs.getFloat(k, 80); }
    else { q.ageMin = 15; q.faim = 20; q.joie = 70; q.energie = 80; } }      // un personnage jamais vu vient d'éclore (bébé)
  chargerJournal(); relCharger(); invCharger(); noelCharger();
}

// ---------- Sons ----------
// Sons non bloquants (3.1.31) : avant, bip() et jouer() attendaient la fin du son avec delay() (50 a 250 ms d'ecran fige a chaque toucher, caresse, choc, bonne reponse...).
// Maintenant le son est lance, puis la boucle principale (sonPomper) joue les notes suivantes et referme le haut-parleur a l'heure : l'image ne s'arrete plus.
static struct { int16_t f[3], d[3]; uint8_t n, i, garde; uint32_t t; bool actif; } SQ;
static void sonSequence(const int16_t* f, const int16_t* d, int n, int garde) {
  if (n < 1) return; if (n > 3) n = 3;
  for (int i = 0; i < n; i++) { SQ.f[i] = f[i]; SQ.d[i] = d[i]; }
  SQ.n = (uint8_t)n; SQ.i = 0; SQ.garde = (uint8_t)garde; SQ.t = millis(); SQ.actif = true;
  M5.Mic.end(); M5.Speaker.begin(); M5.Speaker.setVolume(R.volume);
}
void bip(int freq, int ms) {
  if (!R.actif[M_SON] || lectureEnCours || page == 32) return;
  if (SQ.actif) return;      // un son est deja en cours
  if (millis() - dernierBip < 150) return; dernierBip = millis();
  const int16_t f[1] = {(int16_t)freq}, d[1] = {(int16_t)ms};
  sonSequence(f, d, 1, 10);
}
// Petits sons du personnage : une suite de notes très courte pour chaque événement.
enum { S_MANGER = 0, S_CARESSE, S_CHOC, S_SECOUE, S_PILE, S_WIFI_OK, S_WIFI_KO, S_REVEIL, S_BRANCHE, S_VOL, S_GRAVITE,
  S_RIRE, S_PEUR, S_COLERE, S_DORT, S_TRANSFORME, S_PORTAIL, S_RENAIS, S_CAFE, S_PARLER, S_NB };      // 3.1.50 : sons de la vie des personnages
void jouer(int s) {
  if (!R.actif[M_SON] || R.volume == 0 || s < 0 || s >= S_NB || lectureEnCours || page == 32) return;
  if (SQ.actif) return;
  static uint32_t dernier[S_NB];
  if (millis() - dernier[s] < 400) return; dernier[s] = millis();
  static const int16_t N[S_NB][6] = {
    {660, 60, 880, 60, 990, 80}, {520, 50, 620, 50, 740, 70}, {140, 60, 0, 0, 0, 0}, {400, 50, 300, 50, 220, 70},
    {500, 90, 350, 120, 0, 0}, {700, 50, 1000, 70, 0, 0}, {600, 60, 400, 90, 0, 0}, {800, 40, 1100, 60, 0, 0},
    {660, 60, 990, 80, 0, 0}, {900, 30, 1200, 40, 0, 0}, {300, 50, 500, 50, 0, 0},
    {880, 40, 1100, 40, 880, 50}, {1200, 40, 900, 40, 1300, 40}, {180, 60, 140, 60, 110, 90}, {420, 90, 330, 90, 260, 120}, {350, 40, 520, 40, 760, 60},
    {500, 60, 380, 60, 640, 80}, {330, 80, 495, 80, 990, 120}, {700, 30, 560, 30, 700, 30}, {840, 40, 1000, 60, 0, 0} };
  int16_t f[3], d[3]; int n = 0;
  static const uint8_t QF[4] = {100, 62, 125, 140};      // chacun sa voix : Bulle moyen, Enclume grave, le Savant aigu, Nano très clair
  const int qf = (s == S_PILE || s == S_WIFI_OK || s == S_WIFI_KO || s == S_BRANCHE) ? 100 : QF[constrain(R.perso, 0, 3)];
  for (int i = 0; i < 3; i++) { if (!N[s][i * 2]) break; f[n] = (int16_t)(N[s][i * 2] * qf / 100); d[n] = N[s][i * 2 + 1]; n++; }
  dernierBip = millis();
  sonSequence(f, d, n, 8);
}
void sonPomper() {      // appelee a chaque tour de boucle : joue la note suivante, puis referme le haut-parleur
  if (!SQ.actif) return;
  const uint32_t m = millis();
  if ((int32_t)(m - SQ.t) < 0) return;
  if (SQ.i < SQ.n) { M5.Speaker.tone(SQ.f[SQ.i], SQ.d[SQ.i]); SQ.t = m + SQ.d[SQ.i] + SQ.garde; SQ.i++; return; }
  SQ.actif = false;
  if (page == 32 || lectureEnCours || M5.Speaker.isPlaying()) return;      // les corbeaux, la Matinale ou la voix du Dex jouent : ils gerent eux-memes le haut-parleur
  M5.Speaker.end(); if (!(veille && !brancheUsb)) M5.Mic.begin();
}
// Meme son, mais on attend la fin (seulement avant l'extinction de l'ecran, ou l'image n'a plus d'importance)
static void bipAttendre(int freq, int ms) {
  if (!R.actif[M_SON] || lectureEnCours || page == 32) return;
  if (millis() - dernierBip < 150) return; dernierBip = millis();
  while (SQ.actif) { sonPomper(); delay(2); }
  M5.Mic.end(); M5.Speaker.begin(); M5.Speaker.setVolume(R.volume);
  M5.Speaker.tone(freq, ms); delay(ms + 10);
  M5.Speaker.end(); M5.Mic.begin();
}
void vibrer(int ms) { M5.Power.setVibration(150); finVibre = millis() + ms; }

// ---------- Pages d'outils ----------
// Pages : 0 accueil, 1 réglages, 2-4 réglage Wi-Fi, 5 matériel, 6 menu,
// 7 radar Wi-Fi, 8 analyseur réseau, 9 détection de mouvement, 10 météo, 11 horloge, 12 niveau, 13 sonomètre, 14 lampe.
int pageAvant = 0;
int lampeNiveau = 255;
volatile uint32_t sniffType[3] = {0, 0, 0};
volatile uint32_t sniffCanal[15] = {0};
volatile uint32_t sniffTotal = 0;
volatile long sRssiSum = 0, sRssiSq = 0; volatile int sRssiN = 0;
bool detection = false; float mvtNiveau = 0, mvtBase = 5.0f; bool mouvement = false;
uint8_t histMvt[300]; int histMvtPos = 0; uint32_t detDerniere = 0; int canalDet = 1;
uint32_t nbClicPwr = 0, nbSommeilClic = 0, nbSommeilTimeout = 0, nbTouch = 0, dbgM = 0, dbgAct = 0;
bool sniffActif = false; uint32_t debutSniff = 0, dernierHop = 0; int canalSniff = 1;
uint32_t sniffParSeconde = 0, sniffDernierTotal = 0, sniffDerniereSec = 0;
void IRAM_ATTR rappelSniff(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type == WIFI_PKT_MGMT) sniffType[0]++;
  else if (type == WIFI_PKT_CTRL) sniffType[1]++;
  else if (type == WIFI_PKT_DATA) sniffType[2]++;
  else return;
  sniffTotal++;
  wifi_promiscuous_pkt_t* p = (wifi_promiscuous_pkt_t*)buf;
  int c = p->rx_ctrl.channel; if (c >= 1 && c <= 14) sniffCanal[c]++;
  int rs = p->rx_ctrl.rssi; sRssiSum += rs; sRssiSq += (long)rs * rs; sRssiN++;
}
void demarrerSniff() {
  for (int i = 0; i < 3; i++) sniffType[i] = 0; for (int i = 0; i < 15; i++) sniffCanal[i] = 0;
  sniffTotal = 0; sniffDernierTotal = 0; sniffParSeconde = 0;
  WiFi.disconnect(); delay(20);
  esp_wifi_set_promiscuous(true); esp_wifi_set_promiscuous_rx_cb(&rappelSniff);
  canalSniff = 1; esp_wifi_set_channel(canalSniff, WIFI_SECOND_CHAN_NONE);
  sniffActif = true; debutSniff = millis(); dernierHop = millis();
}
void arreterSniff() {
  esp_wifi_set_promiscuous(false); sniffActif = false;
  if (nbConnus()) WiFi.begin(connuN[0].c_str(), connuM[0].c_str());
}
// Détection de mouvement par Wi-Fi : on mesure les variations de la force des ondes
// autour du module. Quand quelqu'un bouge, les ondes sont perturbées : l'agitation monte.
void demarrerDetection() {
  sRssiSum = 0; sRssiSq = 0; sRssiN = 0; mvtNiveau = 0; mvtBase = 5.0f; mouvement = false;
  for (int i = 0; i < (int)sizeof(histMvt); i++) histMvt[i] = 0; histMvtPos = 0;
  int ch = WiFi.channel(); if (ch < 1 || ch > 13) ch = 1; canalDet = ch;
  WiFi.disconnect(); delay(20);
  esp_wifi_set_promiscuous(true); esp_wifi_set_promiscuous_rx_cb(&rappelSniff);
  esp_wifi_set_channel(canalDet, WIFI_SECOND_CHAN_NONE);
  detection = true; detDerniere = millis();
}
void arreterDetection() {
  esp_wifi_set_promiscuous(false); detection = false;
  if (nbConnus()) WiFi.begin(connuN[0].c_str(), connuM[0].c_str());
}
uint32_t chronoDebut = 0; bool chronoMarche = false; uint32_t chronoFige = 0;
uint8_t histSon[220]; int histSonPos = 0;
float distanceWifi(int dbm) { return powf(10.0f, (-45.0f - dbm) / 22.0f); }

// ---------- Modules : lecture du monde ----------
int pourcentTension(float mv) {
  static const int T[][2] = {{4150,100},{4050,90},{3950,80},{3870,70},{3800,60},{3750,50},{3700,40},{3650,30},{3600,20},{3500,10},{3400,5},{3300,2},{3200,0}};
  int n = sizeof(T) / sizeof(T[0]);
  if (mv >= T[0][0]) return 100;
  for (int i = 0; i < n - 1; i++) if (mv <= T[i][0] && mv > T[i+1][0]) return T[i+1][1] + (int)((T[i][1] - T[i+1][1]) * (mv - T[i+1][0]) / (float)(T[i][0] - T[i+1][0]));
  return 0;
}
// Pourcentage de la pile.
// Sur pile : la tension fait foi. Branché : la tension monte artificiellement, donc on compte le courant qui entre (pile de 500 mAh).
int phaseCharge = 0;      // 0 pas de charge, 1 démarrage doux, 2 à fond, 3 ralentit avant la fin, 4 pleine (la puce coupe)
void moduleBatterie() {
  debutModule(M_BATTERIE);
  static uint32_t tPrec = 0; static int dernierSauve = -100;
  uint32_t m = millis();
  float mv = M5.Power.getBatteryVoltage(), ma = M5.Power.getBatteryCurrent();
  bool avant = W.charge;
  W.charge = (M5.Power.isCharging() == M5.Power.is_charging);
  uint8_t etatPuce = M5.In_I2C.readRegister8(0x34, 0x01, 400000) & 0x07;
  bool finie = brancheUsb && etatPuce == 4;
  phaseCharge = !brancheUsb ? 0 : (etatPuce == 4 ? 4 : (etatPuce == 3 ? 3 : (etatPuce == 2 ? 2 : (etatPuce == 1 ? 1 : (W.charge ? 2 : 0)))));
  if (mv > 2500 && mv < 4500) {
    pileLissee = (pileLissee == 0) ? mv : pileLissee * 0.7f + mv * 0.3f;
    float parTension = pourcentTension(pileLissee);
    if (pctPile < 0) {            // premier passage après l'allumage
      int memo = prefs.getInt("pile", -1), puce = M5.Power.getBatteryLevel();
      if (!brancheUsb) pctPile = parTension;
      else if (memo >= 0) pctPile = min((float)memo + 3, parTension);
      else { float corrige = pourcentTension(mv - max(0.0f, ma) * 1.2f); pctPile = min(corrige, (puce >= 0) ? (float)puce : corrige); }   // branché sans repère : on retire la hausse de tension due au courant de charge (estimation prudente)
    } else if (brancheUsb) {
      if (ma > 0 && tPrec) pctPile += ma * ((m - tPrec) / 3600000.0f) / 500.0f * 100.0f;
      if (pctPile > 99) pctPile = 99;
    } else {
      pctPile = pctPile * 0.8f + parTension * 0.2f;
    }
    if (finie) pctPile = 100;
    W.batterie = constrain((int)(pctPile + 0.5f), 0, 100);
    if (abs(W.batterie - dernierSauve) >= 5) { dernierSauve = W.batterie; prefs.putInt("pile", W.batterie); }
  }
  tPrec = m;
  if (W.charge && !avant) { debutCharge = millis(); attitude(SURPRIS, 700); if (!veille) jouer(S_BRANCHE); }
  finModule();
}

void moduleWifi() {
  debutModule(M_WIFI);
  bool avant = W.wifiOk;
  W.wifiOk = (WiFi.status() == WL_CONNECTED);
  W.rssi = W.wifiOk ? WiFi.RSSI() : 0;
  if (R.actif[M_WIFI] && !veille && millis() > 8000 && avant != W.wifiOk) jouer(W.wifiOk ? S_WIFI_OK : S_WIFI_KO);
  finModule();
}

void moduleSon() {
  debutModule(M_SON);
  static int16_t tampon[256];
  if (lectureEnCours || page == 32 || page == 33 || SQ.actif || M5.Speaker.isRunning()) { finModule(); return; }      // le haut-parleur joue la Matinale, les corbeaux ou le Dex : le micro attend (sinon il reprend la sortie audio et coupe le son)
  if (!M5.Mic.isEnabled()) { M5.Mic.begin(); }
  if (M5.Mic.record(tampon, 256, 16000)) {
    long somme = 0; for (int i = 0; i < 256; i++) somme += abs(tampon[i]);
    float niveau = somme / 256.0f;
    if (niveau > 5000) pr::interaction();      // un bruit fort : quelqu'un est la
    W.niveauSon = W.niveauSon * 0.7f + niveau * 0.3f;
    if (niveau > 6000 && millis() - W.picSon > 2000) { W.picSon = millis(); attitude(PEUR, 2500); reagir(EV_BRUIT); P.joie = max(0.0f, P.joie - 3); W.message = String("@#$%!"); W.finMessage = millis() + 2500; finGriffe = millis() + 1500; }
    else if (niveau > 1500 && millis() - W.picSon > 1500) { W.picSon = millis(); attitude(ECOUTE, 2500); }
  }
  finModule();
}

void moduleHeure() {
  debutModule(M_HEURE);
  struct tm t;
  if (getLocalTime(&t, 0)) {
    W.heureValide = true;
    W.nuit = (t.tm_hour >= 22 || t.tm_hour < 7);
    if (R.reveil.length() == 5) {      // réveil du matin : il danse
      static int jourFait = -1;
      if (t.tm_yday != jourFait && t.tm_hour == R.reveil.substring(0, 2).toInt() && t.tm_min == R.reveil.substring(3, 5).toInt()) {
        jourFait = t.tm_yday; if (veille) reveillerEcran(); activiteReelle();
        attitude(CONTENT, 12000); finDanse = millis() + 12000; dire(phrase(4), 12000);
      }
    }
  }
  finModule();
}

// La météo est demandée à Open-Meteo (gratuit, sans clé), dans une tâche à part pour ne jamais bloquer l'écran.
bool plusRecente(const String& a, const String& b) {
  int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
  sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]); sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
  return false;
}
// Regarde sur Internet s'il existe une version plus récente du programme (canal test = branche corbeau, canal stable = branche main).
static bool empreinteValide(const String& s) { if (s.length() != 64) return false; for (unsigned i = 0; i < 64; i++) if (!isxdigit((unsigned char)s[i])) return false; return true; }
String dernierEchec;      // 3.1.65 : raison exacte de la dernière mise à jour ratée (affichée sous « Rien n'a été installé »)
static uint32_t grosBloc() { return (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
static String memTexte() { return "mémoire " + String(ESP.getFreeHeap() / 1024) + " ko, bloc " + String(grosBloc() / 1024) + " ko"; }
static void traceMaj(const String& t) { Serial.print("[maj] "); Serial.print(t); Serial.print(" | "); Serial.println(memTexte()); }
// Une seule lecture de version.json. Renvoie "" si tout va bien, sinon la raison (avec un code V1..V5).
static String lireVersionJson(const String& adresse, bool test, bool& ok) {
  WiFiClientSecure client; client.setInsecure(); client.setTimeout(12);
  HTTPClient http; http.setTimeout(12000); http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  if (!http.begin(client, adresse)) return "Connexion au serveur impossible (V1)";
  int code = http.GET();
  if (code != 200) { String r = (code > 0) ? "Le serveur a répondu " + String(code) + " (V2)" : "Pas de connexion sécurisée : " + HTTPClient::errorToString(code) + " (V2, " + String(code) + ")"; http.end(); return r; }
  int32_t taille = http.getSize();
  JsonDocument filtre; filtre["version"] = true; filtre["bin"] = true; filtre["sha256"] = true; filtre["size"] = true; filtre["notes"] = true;      // le reste (liste des changements) est ignoré
  JsonDocument doc; DeserializationError e;
  if (taille > 0) {      // lu d'un trait par morceaux : plus rapide et plus sûr qu'un octet à la fois
    WiFiClient* st = http.getStreamPtr(); String corps; corps.reserve(taille < 40000 ? taille + 8 : 1024); uint8_t tb[512]; uint32_t t0 = millis(), der = millis();
    bool garder = taille < 40000;      // un très gros fichier (ancien format) est filtré au fil de l'eau, jamais gardé en entier
    if (garder) {
      while ((int32_t)corps.length() < taille && millis() - t0 < 30000) {
        int n = st->available(); if (n <= 0) { if (!http.connected() && !st->available()) break; if (millis() - der > 10000) break; delay(5); continue; }
        n = st->readBytes(tb, n > 512 ? 512 : n); if (n <= 0) continue; corps.concat((const char*)tb, n); der = millis();
      }
      if ((int32_t)corps.length() < taille) { String r = "Fichier de version incomplet (" + String(corps.length()) + "/" + String(taille) + " octets, V3)"; http.end(); return r; }
      e = deserializeJson(doc, corps, DeserializationOption::Filter(filtre));
    } else e = deserializeJson(doc, *st, DeserializationOption::Filter(filtre));
  } else e = deserializeJson(doc, http.getString(), DeserializationOption::Filter(filtre));
  http.end();
  if (e) return String("Fichier de version illisible : ") + e.c_str() + " (V4)";
  String v = doc["version"] | "", b = doc["bin"] | "", sh = doc["sha256"] | ""; uint32_t tl = doc["size"] | 0; sh.toLowerCase();
  if (!v.length()) return "Fichier de version sans numéro (V5)";
  String nt; { int n = 0; for (JsonVariantConst el : doc["notes"].as<JsonArrayConst>()) { if (n++ >= 3) break; String x = el.as<const char*>() ? el.as<const char*>() : ""; if (x.length() > 150) x = x.substring(0, 147) + "..."; if (nt.length()) nt += "\n"; nt += x; } }
  ok = true;
  if (plusRecente(v, VERSION_PROGRAMME) && b.startsWith(DEBUT_BIN)) {
    if (test && !empreinteValide(sh)) { ok = false; versionDispo = ""; urlBinDispo = ""; return "Version trouvée sans empreinte de sécurité : refusée (V6)"; }
    urlBinDispo = b; shaDispo = empreinteValide(sh) ? sh : String(""); tailleDispo = tl; notesMaj = nt; versionDispo = v; infoMaj = "";
  } else { versionDispo = ""; urlBinDispo = ""; shaDispo = ""; tailleDispo = 0; notesMaj = ""; infoMaj = String("Programme à jour (") + VERSION_PROGRAMME + ", canal " + (test ? "test" : "stable") + ")"; }
  return "";
}
bool verifierVersion() {
  etatVerif = 1; infoMaj = ""; dernierEchec = "";
  const bool test = canalTest; bool ok = false; String err;
  for (int essai = 1; essai <= 3 && !ok; essai++) {
    String adresse = String(test ? SOURCE_MAJ_TEST : SOURCE_MAJ) + "?t=" + String(millis());      // chaque demande est unique : jamais une vieille copie en cache
    traceMaj("verification essai " + String(essai) + " : " + adresse);
    err = lireVersionJson(adresse, test, ok);
    traceMaj(ok ? String("verification OK : ") + (versionDispo.length() ? versionDispo : String("a jour")) : "verification ratee : " + err);
    if (!ok && essai < 3) delay(1500 * essai);
  }
  if (!ok) { infoMaj = err.length() ? err : String("Vérification impossible pour l'instant"); infoMaj += ". " + memTexte() + "."; }
  etatVerif = ok ? 2 : 3;
  return ok;
}
void tacheMeteo(void*) {
  for (;;) {
    if (W.wifiOk && !majEnCours && millis() > prochaineVerif) {      // seulement quand on le demande
      const bool pause = grosBloc() < 60000;      // mémoire trop juste pour la connexion sécurisée : on coupe le Bluetooth de l'écran LED le temps de la vérification
      if (pause) { traceMaj("memoire juste : Bluetooth coupe pour la verification"); led::pauserPourMaj(true); }
      verifierVersion(); prochaineVerif = 0xFFFFFFFFUL;
      if (majAutoVerif) {      // 3.1.70 : vérification automatique (toutes les heures) : résultat dans le journal
        majAutoVerif = false;
        if (etatVerif == 3) { majAutoEchecMem = true; majAutoProchaine = millis() + 30000UL; }      // 3.1.71 : raté en fonctionnement normal : prochaine tentative en démarrage léger
        jMaj(versionDispo.length() ? String("verification auto : ") + versionDispo + " disponible" : (etatVerif == 2 ? String("verification auto : a jour (") + VERSION_PROGRAMME + ")" : String("verification auto ratee : ") + infoMaj));
      }
      if (majVoulue) { majVoulue = false; if (versionDispo.length()) demandeMaj = true; else if (etatVerif == 2) infoMaj = "Pas de nouvelle version : tu as la dernière."; }
      if (pause && !demandeMaj) led::pauserPourMaj(false);
    }
    if ((R.actif[M_METEO] || rapideActif) && W.wifiOk && !majEnCours && (!W.meteoValide || millis() - W.derniereMeteo > (brancheUsb ? 30UL : 60UL) * 60UL * 1000UL || (rapideActif && W.derniereMeteo < rapideDebut))) {
      WiFiClientSecure client; client.setInsecure(); client.setTimeout(8);
      HTTPClient http; http.setTimeout(8000);
      String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + String(R.lat, 3) + "&longitude=" + String(R.lon, 3) + "&current=temperature_2m,weather_code";
      if (http.begin(client, url)) {
        int code = http.GET();
        if (code == 200) {
          JsonDocument doc;
          if (!deserializeJson(doc, http.getString())) {
            W.temperature = doc["current"]["temperature_2m"] | 20.0f;
            W.codeMeteo = doc["current"]["weather_code"] | -1;
            W.meteoValide = true; W.derniereMeteo = millis();
          }
        }
        http.end();
      }
    }
    for (int i = 0; i < 30; i++) { vTaskDelay(pdMS_TO_TICKS(500)); if (W.wifiOk && millis() > prochaineVerif) break; }      // une vérification demandée part dans la demi-seconde (avant : jusqu'à 15 s d'attente)
  }
}

// ---------- Vie du personnage ----------
void vieDuPerso() {
  static uint32_t dernier = 0, derniereMinute = 0;
  uint32_t m = millis();
  if (m - dernier < 100) return; dernier = m;
  // Une minute d'éveil : il vieillit (sauf quand il dort la nuit).
  if (m - derniereMinute >= 60000) {
    derniereMinute = m;
    if (phase() == OEUF || !(R.actif[M_HEURE] && W.nuit)) P.ageMin++;
    P.faim = min(100.0f, P.faim + 0.6f * (1.0f + FA.carac[3] / 300.0f));
    if (P.faim > 80) P.joie = max(0.0f, P.joie - (FA.carac[1] > 70 ? 0.5f : 1.0f));
    if (W.charge) { P.joie = min(100.0f, P.joie + 3); P.energie = min(100.0f, P.energie + 5); }   // le courant lui fait du bien
    P.energie = (R.actif[M_HEURE] && W.nuit) ? min(100.0f, P.energie + 3) : max(0.0f, P.energie - 0.3f);
    if (P.ageMin % 5 == 0) sauverPerso();
    for (int j = 0; j < NB_PERSOS; j++) if (j != R.perso && arrive(j) && !enRenaissance(j)) { if (PSL[j].ageMin < 0xFFFFFF && (PSL[j].ageMin < FIN_PHASE_MIN[0] || !(R.actif[M_HEURE] && W.nuit))) PSL[j].ageMin++; if (PSL[j].ageMin >= AGE_MORT) renaissance(j); }      // ceux qu'on ne regarde pas vivent aussi
    if (P.ageMin >= AGE_MORT && phase() == ANCIEN && !enRenaissance(R.perso)) { renaissance(R.perso); return; }      // il s'éteint de vieillesse : il renaît par le portail
  }
  histoireTick();
  if (confSale) { static uint32_t ct = 0; if (!ct) ct = m; if (m - ct > 15000) { ct = 0; memEcrire("conf", conf, sizeof(conf)); confSale = false; } }
  { static uint32_t prochAct = 0; if (!prochAct) prochAct = m + 60000; if (m > prochAct) { prochAct = m + 50000 + random(60000); if (page == 0 && !cafe && !veille && phase() >= BEBE && geste == G_AUCUN && !P.porte && P.attitude == NORMALE && viensFin < m && m > finDanse && !pr::calme()) lancerActivite(); } }
  arriveesTick();
  for (int j = 0; j < NB_PERSOS; j++) if (renaisT[j] && m - renaisT[j] > 6500) { renaisT[j] = 0; if (renaisSorte[j] != 3 && j != 2 && R.perso == 2 && !cafe && page == 0) changerPieceGlisse(0, j); }      // il rejoint sa pièce
  {   // son histoire de vie : de temps en temps une phrase selon son âge ; le soir (21 h) un récit croisé dans le journal
    static uint32_t prochaineHist = 0; if (!prochaineHist) prochaineHist = m + 90000;
    if (m > prochaineHist) { prochaineHist = m + 180000 + random(180000); if (phase() != OEUF && !veille && page == 0 && m > finParole && !pr::calme() && P.attitude != SOMMEIL) dire(histLigne(R.perso, (int)phase()), 4500); }
  }      // l'histoire du soir se raconte maintenant à la cafétéria (dîner)
  if (P.attitude != NORMALE && m > P.finAttitude) P.attitude = NORMALE;
  if (P.attitude == NORMALE) {
    if (R.actif[M_HEURE] && W.nuit && phase() != OEUF) P.attitude = SOMMEIL;
    else if (W.batterie < 15 && !brancheUsb) P.attitude = TRISTE;
    else if (P.faim > 75) P.attitude = AFFAME;
    else if (R.actif[M_METEO] && W.meteoValide && ((W.codeMeteo >= 71 && W.codeMeteo <= 77) || W.codeMeteo == 85 || W.codeMeteo == 86)) P.attitude = FROID;   // neige
    else if (R.actif[M_METEO] && W.meteoValide && W.codeMeteo >= 51) P.attitude = PLUIE;                                                      // pluie, averses, orage
    else if (R.actif[M_METEO] && W.meteoValide && W.temperature < 5) P.attitude = FROID;
    else if (R.actif[M_METEO] && W.meteoValide && W.temperature > 28) P.attitude = CHAUD;
    else if (R.actif[M_WIFI] && !W.wifiOk && !wifiCoupe && nbConnus() && millis() > 60000) P.attitude = TRISTE;
    else if (P.joie > 75) P.attitude = CONTENT;
  }
  {   // il dit ce qu'il ressent
    static Attitude prec = NORMALE; int& phasePrec = phasePrecVie;
    if (P.attitude != prec) {
      if (P.attitude == AFFAME) { dire(phrase(0)); reagir(EV_FAIM); }
      else if (P.attitude == TRISTE && R.actif[M_WIFI] && !W.wifiOk && !wifiCoupe && nbConnus() && W.batterie >= 15) { dire(phrase(3), 4500); reagir(EV_WIFI); }
      else if (P.attitude == PLUIE) reagir(EV_PLUIE);
      else if (P.attitude == FROID) reagir(EV_FROID);
      else if (P.attitude == CHAUD) reagir(EV_CHAUD);
      if (!veille) { if (P.attitude == ENERVE) jouer(S_COLERE); else if (P.attitude == PEUR) jouer(S_PEUR); else if (P.attitude == SOMMEIL) jouer(S_DORT); else if (P.attitude == CONTENT) jouer(S_RIRE); }      // un son pour chaque humeur
      prec = P.attitude;
    }
    if (phasePrec >= 0 && (int)phase() != phasePrec && phase() != OEUF) { dire(phrase(2), 5000); noterJournal(R.perso, String(histLigne(R.perso, (int)phase())) + " (" + NOMS_PHASES[phase()] + ")"); invRecompense(R.perso, 4, 2); }
    phasePrec = (int)phase();
    { static bool nuitPrec = false; if (W.nuit && !nuitPrec) reagir(EV_NUIT); nuitPrec = W.nuit; }
  }
  if (millis() < finCaresse && !veille) { static uint32_t dv = 0; if (m - dv > 350) { dv = m; vibrer(35); } }   // il ronronne
  {   // petits gestes tout seuls, selon son caractère
    if (geste != G_AUCUN && m > finGeste) geste = G_AUCUN;
    if (geste == G_AUCUN && m > prochainGeste && phase() != OEUF && !veille && !P.porte && m > finVol && m > finDanse && viensFin < m
        && (P.attitude == NORMALE || P.attitude == CONTENT) && page == 0 && !pr::calme()) {
      if (FA.forme == 1) {        // Enclume a ses propres gestes : il cogne ses poings, roule des épaules, croise les bras, s'assoit, se gratte la tête
        static const uint16_t D1[5] = {1600, 2000, 3500, 6000, 2200};
        int w1[5] = {FA.carac[3] + 10, FA.carac[0] / 2 + 10, FA.carac[3] / 2 + FA.carac[4] / 2 + 5, (P.energie < 50 ? 40 : 5) + FA.carac[1] / 3, FA.carac[0] + 5};
        int tot1 = 0; for (int i = 0; i < 5; i++) tot1 += w1[i];
        int ry1 = constrain(20000 - FA.carac[0] * 80 + FA.carac[3] * 60, 8000, 40000);
        int tir = random(max(1, tot1)), g1 = 0; for (int i = 0; i < 5; i++) { if (tir < w1[i]) { g1 = i; break; } tir -= w1[i]; }
        geste = (Geste)(G_POINGS + g1); debutGeste = m; finGeste = m + D1[g1]; prochainGeste = m + ry1 + random(ry1);
        { static const char* const DIT1[5] = {"Je tape du pied !", "Je BOUILLE !!", "Pff. Je boude.", "Zzz... grrr...", "Ça me démange !"}; dire(DIT1[g1], 2200); }
        if (geste == G_POINGS && !veille) jouer(S_CHOC); else if (geste == G_EPAULES && !veille) jouer(S_COLERE);
      } else if (FA.forme == 2) {   // le Savant : loupe, potion, portail temporel, eurêka, prise de notes
        static const uint16_t D2[5] = {2600, 3200, 1800, 1800, 3000};
        int w2[5] = {FA.carac[0] + 5, FA.carac[2] + 5, FA.carac[0] / 3 + FA.carac[2] / 3 + 3, FA.carac[1] / 2 + 10, 25 - FA.carac[2] / 5};
        int tot2 = 0; for (int i = 0; i < 5; i++) tot2 += max(1, w2[i]);
        int ry2 = constrain(16000 - FA.carac[0] * 60, 7000, 30000);
        int tir = random(max(1, tot2)), g2 = 0; for (int i = 0; i < 5; i++) { if (tir < max(1, w2[i])) { g2 = i; break; } tir -= max(1, w2[i]); }
        geste = (Geste)(G_LOUPE + g2); debutGeste = m; finGeste = m + D2[g2]; prochainGeste = m + ry2 + random(ry2);
        if (geste == G_PORTAIL) ouvrirPortail(); else if (geste == G_EUREKA && !veille) jouer(S_REVEIL);
      } else if (FA.forme == 3) {   // Nano : il se transforme tout seul (serpent, main, oiseau, cube, vague, pointes, nuage, copie d'un objet de la pièce)
        static const uint16_t D3[8] = {4600, 3800, 4600, 4200, 4200, 2800, 4000, 5200};
        static const char* const DIT3[8] = {"Je suis un serpent !", "Salut, je te dis bonjour !", "Regarde, je vole !", "Un cube parfait !", "Je fais des vagues...", "Attention, ça pique !", "Je me disperse...", "Tiens, je copie ça !"};
        const int c3 = FA.carac[0], c1 = FA.carac[1], c2 = FA.carac[2], cb = FA.carac[3], ct = FA.carac[4];
        int w3[8] = {c3 / 2 + c2 / 2 + 8, c1 + 6, c2 + (P.joie > 60 ? 25 : 0) + 4, c3 / 3 + ct / 3 + 4, c1 / 2 + 10 + (P.joie > 70 ? 10 : 0), cb + 2, ct + (P.joie < 35 ? 25 : 0) + 3, c3 + 12};
        int tot3 = 0; for (int i = 0; i < 8; i++) { if (!fluFormeOuverte(i + 1)) w3[i] = 0; tot3 += w3[i]; }
        const int ry3 = constrain(14000 - c3 * 50 - c2 * 30, 6000, 30000);
        prochainGeste = m + ry3 + random(ry3);
        if (tot3 > 0) {
          int tir = random(tot3), g3 = 0; for (int i = 0; i < 8; i++) { if (tir < w3[i]) { g3 = i; break; } tir -= w3[i]; }
          geste = (Geste)(G_SERPENT + g3); debutGeste = m; finGeste = m + D3[g3];
          if (g3 == 7) copieVar = R.objets ? (int)random(3) : 2;      // la balle, la caisse ou la gamelle
          if (g3 == 0) prochaineMarche = 0;                           // le serpent file vers un nouvel endroit
          dire(DIT3[g3], 2600); if (!veille) jouer(S_TRANSFORME);
        }
      } else {
      static const uint16_t DUREE[6] = {0, 2500, 2000, 1800, 900, 2200};
      int w[5] = {FA.carac[0] + 5, FA.carac[3] / 2 + FA.carac[1] / 2 + 5, FA.carac[1] + 5, (FA.poids < 70) ? FA.carac[2] + 2 : 0, FA.carac[4]};
      int tot = 0; for (int i = 0; i < 5; i++) tot += w[i];
      int rythme = constrain(22000 - FA.carac[2] * 120 + FA.carac[3] * 100, 8000, 40000);
      int tirage = random(max(1, tot)), g = 1; for (int i = 0; i < 5; i++) { if (tirage < w[i]) { g = i + 1; break; } tirage -= w[i]; }
      geste = (Geste)g; debutGeste = m; finGeste = m + DUREE[g];
      prochainGeste = m + rythme + random(rythme);
      if (geste == G_SAUT && !veille) jouer(S_VOL);
      }
    }
  }
  cible = 0;
  if (phase() != OEUF && W.charge) cible = 3;
  else if (phase() != OEUF) { if (P.attitude == SOMMEIL) cible = 1; else if (millis() < finRepas || P.attitude == AFFAME) cible = 2; }
}

// ---------- Mouvement dans la boîte : poids, inertie, milieu, chocs ----------
float ax = 0, ay = 0, az = 1, axPrec = 0, ayPrec = 0, azPrec = 1;
uint32_t dernierSecouement = 0; float seuilSecousse = 2.2f;
float gSceneX = 0, gSceneY = 0;      // gravité et mouvement de la main vus par les objets de la pièce
float sqY = 0, sqYv = 0, sqX = 0, sqXv = 0, tremble = 0, gxL = 0, gyL = 1;   // écrasement (ressorts), tremblement, gravité filtrée
bool modeApercu = false;
float masse() { return 0.5f + FA.poids / 50.0f; }

// ---------- Vue de la pièce, miroir, marche au sol ----------
bool vueDessusOn = false;      // réglage « Vue de dessus (Core2 à plat) » : coupé par défaut, mémorisé sous la clé vdessus
int vue = 0, rotEcran = 0;          // vue 0 = de face (debout), 1 = d'en haut (à plat) ; rotEcran 0, 90 ou -90 (en hauteur)
bool changeVue = false;
uint32_t miroirFin = 0; int miroirX = 160, miroirY = 100; bool contreVitre = false; float regardX = 0, regardY = 0;   // il vient contre la vitre et suit le doigt
float pasPhase = 0; bool enMarche = false; uint32_t poussiere = 0, prochaineMarche = 0; float marcheX = 0, marcheY = 0.3f;
float gzL = 0;
int pageRetourPerso = 6, retourSous = 15;
float cibleSolX[4] = {0, 0.46f, -0.54f, 0}, cibleSolY[4] = {0, 0.72f, 0.72f, 0.1f};   // lit, gamelle, prise : sur le sol, au fond
float parX = 0, parY = 0;            // effet de profondeur : le fond se décale quand on penche le Core2 dans la main
uint32_t murFin = 0; bool murFait = false; float sacAngle = 0, sacVit = 0; int lignesTableau = 2;   // l'objet du mur de gauche
void ecranSol(float x, float y, float h, int& sx, int& sy, float& e) {        // un point du sol vers l'écran
  if (vue == 1) { e = 0.8f; sx = 160 + (int)(x * 130 + parX * 0.4f); sy = 100 + (int)(y * 80 + parY * 0.4f) - (int)(h * 0.5f); return; }
  float d = constrain((y + 0.78f) / 1.56f, 0.0f, 1.0f); e = 1.0f - 0.38f * d;
  sx = 160 + (int)(x / 0.78f * (160 - 52 * d) * 0.82f + parX * d); sy = 197 - (int)(d * 33) + (int)(parY * d) - (int)(h * e);
}
float tailleAge() { Phase ph = modeApercu ? ADULTE : phase(); return (ph == BEBE) ? 0.6f : (ph == ENFANT) ? 0.8f : (ph == ADO) ? 0.95f : (ph == ADULTE) ? 1.1f : 1.0f; }

// Un choc contre une paroi : le corps s'écrase en ressort, ça fait « boum » et le boîtier vibre.
// Un léger s'écrase beaucoup, un lourd s'écrase peu mais secoue et fait vibrer plus fort.
void choc(float v, bool vert) {
  float ms = masse();
  if (v < 0.9f - 0.4f * FA.poids / 100.0f) return;
  float k = max(0.6f, v * (3.5f - ms * 0.8f));
  if (vert) sqYv += k; else sqXv += k;
  tremble = max(tremble, min(5.0f, v * ms * 1.6f));
  if (!veille) { jouer(S_CHOC); vibrer((int)constrain(40 + v * ms * 45, 40, 260)); }
}

// ---------- Personnage n°3 : le Savant fou et son portail temporel ----------
// Le portail s'ouvre au fond de la pièce à chaque heure pile (ou quand on le touche, ou quand il le décide).
// Il en sort un objet d'une autre époque, qui suit l'heure : le savant court l'examiner à la loupe.
struct ObjTemps { float x, y, h, vh; bool actif; int ere; uint32_t fin; };
ObjTemps objT = {0, 0, 0, 0, false, 0, 0};
uint32_t portailDebut = 0, portailFin = 0; int portailEre = 0;
const float PORTAIL_X = -0.25f, PORTAIL_Y = 0.78f;
static const char* NOMS_ERES[5] = {"une amphore romaine", "un casque de chevalier", "un gramophone de 1900", "une disquette de 1995", "une tête de robot du futur"};
void ouvrirPortail() {
  uint32_t m = millis(); if (m < portailFin) return;
  struct tm th; int h = (W.heureValide && getLocalTime(&th, 0)) ? th.tm_hour : (int)(m / 3600000UL);
  portailDebut = m; portailFin = m + 6000; portailEre = h % 5; objT.actif = false;
  jouer(S_PORTAIL);
}
void majPortail(float dt) {
  uint32_t m = millis();
  { static int derniereHeure = -1; struct tm th;           // à chaque heure pile
    if (W.heureValide && getLocalTime(&th, 0) && th.tm_min == 0 && th.tm_hour != derniereHeure) { derniereHeure = th.tm_hour; ouvrirPortail(); } }
  if (m < portailFin && !objT.actif && m - portailDebut > 1800) {             // l'objet sort du portail
    objT = {PORTAIL_X, PORTAIL_Y - 0.05f, 46, 40, true, portailEre, m + 25000};
    objT.ere = portailEre; dire((String("Ooh ! ") + NOMS_ERES[portailEre] + " !").c_str(), 3500);
  }
  if (objT.actif) {
    float tx = 0.1f + 0.3f * sinf(portailDebut), ty = 0.25f;                    // il roule vers le milieu de la pièce
    if (objT.h > 0 || objT.vh > 0) { objT.vh -= 160 * dt; objT.h = max(0.0f, objT.h + objT.vh * dt); if (objT.h == 0 && objT.vh < 0) objT.vh = (objT.vh < -30) ? -objT.vh * 0.35f : 0; }
    objT.x += (tx - objT.x) * min(1.0f, dt * 1.2f); objT.y += (ty - objT.y) * min(1.0f, dt * 1.2f);
    if (m > objT.fin) objT.actif = false;
  }
}

// Enclume ne vole jamais : il marche sur le sol de la pièce, vers le fond ou vers l'avant. Il glisse seulement si on penche beaucoup.
void physiqueSol(float dt, bool pesanteur, float linx) {
  uint32_t m = millis(); float ms = masse();
  float sx = -gxL, sz = (vue == 1 && rotEcran == 0) ? gyL : gzL;       // la pente du sol
  float pente = sqrtf(sx * sx + sz * sz), seuil = 0.2f + 0.25f * ms / 2.4f;
  float ax2 = 0, az2 = 0;
  if (pente > seuil) { float k = (pente - seuil) / pente * 5.0f * (pesanteur ? FA.gravite / 100.0f : 0.4f); ax2 += sx * k; az2 += sz * k; if (pente > seuil + 0.35f && P.attitude == NORMALE) attitude(SURPRIS, 900); }
  if (fabsf(linx) > 0.1f) ax2 += -linx * 5.0f / sqrtf(ms);             // la main qui bouge : il garde son inertie
  bool miroir = m < miroirFin;
  float tx = marcheX, ty = marcheY; bool bouge = true;
  bool dessus = (vue == 1), auMur = m < murFin;
  if (miroir && dessus) { tx = constrain((miroirX - 160) / 130.0f, -0.75f, 0.75f); ty = constrain((miroirY - 100) / 80.0f, -0.75f, 0.75f); }   // vu d'en haut : il va là où on a touché
  else if (miroir) { tx = constrain((miroirX - 160) / (108.0f * 0.82f) * 0.78f, -0.7f, 0.7f); ty = -0.74f; }
  else if (auMur) {          // il va jouer avec l'objet du mur de gauche
    tx = -0.72f; ty = 0.1f;
    if (!murFait && fabsf(tx - P.x) + fabsf(ty - P.y) < 0.12f) { murFait = true; geste = (FA.forme == 1) ? G_POINGS : (FA.forme == 3 ? G_VAGUE : G_NOTE); debutGeste = m; finGeste = m + (FA.forme == 1 ? 1600 : 3000); if (FA.forme == 2 || FA.forme == 3) lignesTableau = (lignesTableau >= 6) ? 1 : lignesTableau + 1; }
  }
  else if (cible) { tx = cibleSolX[cible]; ty = cibleSolY[cible]; }
  else if (FA.forme == 3 && geste == G_COPIE) { tx = copieX; ty = copieY; }      // Nano court vers l'objet qu'il va copier
  else if (FA.forme == 2 && objT.actif) {      // le savant court voir l'objet sorti du portail, puis l'examine à la loupe
    tx = objT.x; ty = objT.y - 0.1f;
    if (fabsf(tx - P.x) + fabsf(ty - P.y) < 0.12f && geste == G_AUCUN && objT.h == 0) { geste = G_LOUPE; debutGeste = m; finGeste = m + 2600; }
  }
  else if (m > prochaineMarche) { marcheX = random(-70, 71) / 100.0f; marcheY = random(-60, 71) / 100.0f; prochaineMarche = m + 7000 + random(9000) - FA.carac[0] * 40; }
  if (FA.forme == 2 || habEff() == 1) majPortail(dt);
  if ((P.attitude == SOMMEIL && !cible) || geste == G_ASSIS || geste == G_POINGS || geste == G_CROISE || geste == G_LOUPE || geste == G_FIOLE || geste == G_NOTE || geste == G_PORTAIL || geste == G_MAIN || geste == G_CUBE || geste == G_POINTES) bouge = false;
  float dx = tx - P.x, dy = ty - P.y, d = sqrtf(dx * dx + dy * dy);
  float vmax = 0.28f / sqrtf(ms) * (P.attitude == ENERVE ? 1.8f : 1.0f) * (miroir ? 1.6f : 1.0f) * (FA.forme == 3 ? 1.5f : 1.0f);      // Nano coule plus vite qu'un bloc d'acier
  if (bouge && d > 0.04f) { ax2 += (dx / d * vmax - P.vx) * 3.0f; az2 += (dy / d * vmax * 0.8f - P.vy) * 3.0f; }
  else { ax2 += -P.vx * 4.0f; az2 += -P.vy * 4.0f; }
  P.vx += ax2 * dt; P.vy += az2 * dt;
  P.x += P.vx * dt; P.y += P.vy * dt;
  float v = fabsf(P.vx) + fabsf(P.vy); enMarche = v > 0.04f;
  if (enMarche) { int avant = (int)(pasPhase / 3.14159f); pasPhase += v * dt * 22.0f; if ((int)(pasPhase / 3.14159f) != avant) { poussiere = m; if (ms > 1.5f) tremble = max(tremble, 0.4f + 0.5f * ms / 2.4f); } }
  const float lim = 0.78f;
  if (P.x > lim) { P.x = lim; choc(fabsf(P.vx) * 3, false); P.vx = 0; } if (P.x < -lim) { P.x = -lim; choc(fabsf(P.vx) * 3, false); P.vx = 0; }
  if (P.y > lim) { P.y = lim; P.vy = 0; } if (P.y < -lim) { P.y = -lim; P.vy = 0; }
  contreVitre = miroir && !dessus && P.y < -0.68f;
  { static bool frappe = false; float pg = progGeste();             // le sac de frappe : un pendule
    if (FA.forme == 1 && geste == G_POINGS && P.x < -0.55f && pg > 0.45f && !frappe) { frappe = true; sacVit += 2.6f; jouer(S_CHOC); vibrer(60); }
    if (geste != G_POINGS) frappe = false;
    sacVit += -sinf(sacAngle) * 9.0f * dt; sacVit *= expf(-0.7f * dt); sacAngle += sacVit * dt; }
  P.z = 0.35f;
}
void physique(float dt) {
  static float zLisse = 0.35f;
  uint32_t m = millis();
  bool pesanteur = R.actif[M_GRAVITE] && W.gravite;
  float ms = masse(), dens = FA.milieu / 100.0f;
  float linx = 0, liny = 0;
  if (M5.Imu.isEnabled()) {
    axPrec = ax; ayPrec = ay; azPrec = az;
    M5.Imu.getAccel(&ax, &ay, &az);
    {   // comment le Core2 est posé : debout, à plat sur la table, ou en hauteur
      static float ox = 0, oy = 1, oz = 0; static int cand = 0; static uint32_t tCand = 0;
      float a0 = 1.0f - expf(-dt / 0.4f); ox += (ax - ox) * a0; oy += (ay - oy) * a0; oz += (az - oz) * a0;
      int c = vue;                                  // la pièce reste d'un seul bloc ; presque à plat on la voit d'en haut, redressé on revient de face
      if (fabsf(oz) > 0.92f) c = 1; else if (fabsf(oz) < 0.6f) c = 0;
      if (!vueDessusOn) c = 0;                      // vue de dessus coupée : toujours de face, plus aucune bascule automatique
      if (c != cand) { cand = c; tCand = m; }
      else if (m - tCand > 500 && c != vue) { vue = c; rotEcran = 0; changeVue = true; }
    }
    if (changeVue) { changeVue = false; axPrec = ax; ayPrec = ay; azPrec = az; }
    float sec = fabs(ax - axPrec) + fabs(ay - ayPrec) + fabs(az - azPrec);
    pr::imu(ax, ay, az, sec);      // presence : secousse, main qui le prend, changement d'orientation
    { static uint32_t debutRenverse = 0; static bool renverseDit = false;      // retourné la tête en bas
      if (ay < -0.7f && fabsf(az) < 0.6f) {
        if (!debutRenverse) debutRenverse = m;
        if (m - debutRenverse > 1200 && !renverseDit) { renverseDit = true; attitude(SURPRIS, 3000); dire(phrase(5), 3500); reagir(EV_RENVERSE); }
      } else { debutRenverse = 0; renverseDit = false; }
    }
    if (sec > seuilSecousse && m - dernierSecouement > 1200) {
      dernierSecouement = m; activiteReelle();
      attitude(ETOURDI, 3500); P.joie = max(0.0f, P.joie - 4);
      float force = (pesanteur ? 25.0f : 60.0f) * ms;     // avec la gravité il est projeté bien plus fort ; un lourd bouge moins
      P.vx += (random(-100, 100) / force); P.vy += (random(-100, 100) / force);
      finVol = 0; jouer(S_SECOUE); W.message = String("@#$%!"); W.finMessage = millis() + 2500; finGriffe = millis() + 1500;
      reagir(EV_SECOUSSE);
    }
    float a = 1.0f - expf(-dt / 0.35f);                // la gravité est la partie lente du signal, le reste est le mouvement de la main
    gxL += (ax - gxL) * a; gyL += (ay - gyL) * a; gzL += (az - gzL) * a;
    { float tx = constrain(gxL * 18.0f, -14.0f, 14.0f), ty = constrain(vue == 1 ? -gyL * 14.0f : -gzL * 16.0f, -12.0f, 12.0f); parX += (tx - parX) * 0.2f; parY += (ty - parY) * 0.2f; }
    linx = ax - gxL; liny = ay - gyL;
    float gf0 = pesanteur ? FA.gravite / 100.0f : (FA.mode0g == 1 ? 0.12f : (FA.mode0g == 2 ? 0.22f : 0.0f));
    gSceneX = -(gxL * 7.0f * gf0 + linx * 8.0f); gSceneY = gyL * 7.0f * gf0 + liny * 8.0f;
  }
  sqYv += (-220.0f * sqY - 11.0f * sqYv) * dt; sqY = constrain(sqY + sqYv * dt, -0.3f, 0.45f);
  sqXv += (-220.0f * sqX - 11.0f * sqXv) * dt; sqX = constrain(sqX + sqXv * dt, -0.3f, 0.45f);
  tremble *= expf(-dt * 7.0f);
  if (P.porte) { P.vx = P.vy = 0; return; }
  if (FA.forme >= 1 && phase() != OEUF) { physiqueSol(dt, pesanteur, linx); return; }
  contreVitre = false;
  if (m < miroirFin && phase() != OEUF) {      // Bulle vient tout contre la vitre, face au doigt
    float tx = constrain((miroirX - 160) / 110.0f, -0.7f, 0.7f), ty = constrain((miroirY - 100) / 70.0f, -0.6f, 0.5f);
    P.vx += ((tx - P.x) * 6.0f - P.vx * 3.5f) * dt; P.vy += ((ty - P.y) * 6.0f - P.vy * 3.5f) * dt;
    P.x += P.vx * dt; P.y += P.vy * dt; zLisse += ((vue == 1 ? 0.35f : -0.25f) - zLisse) * min(1.0f, dt * 2.5f); P.z = zLisse; finVol = 0;
    contreVitre = vue != 1 && P.z < -0.18f; return;
  }
  if (m < murFin && phase() != OEUF) {          // Bulle vole jusqu'au hublot du mur de gauche et regarde les étoiles
    float tx = -0.7f, ty = -0.15f;
    P.vx += ((tx - P.x) * 5.0f - P.vx * 3.5f) * dt; P.vy += ((ty - P.y) * 5.0f - P.vy * 3.5f) * dt; P.x += P.vx * dt; P.y += P.vy * dt; finVol = 0;
    if (!murFait && fabsf(tx - P.x) + fabsf(ty - P.y) < 0.1f) { murFait = true; geste = G_REGARDE; debutGeste = m; finGeste = m + 3000; }
    return;
  }
  if (cible && !(pesanteur && (fabs(ax) > 0.45f || fabs(ay) > 0.45f))) {   // il va au lit ou à la gamelle
    P.z = 0.5f;
    float lent = 1.0f / sqrtf(ms);
    P.vx += (cibleX[cible] - P.x) * 3.0f * lent * dt; P.vy += (cibleY[cible] - P.y) * 3.0f * lent * dt;
    P.vx *= 0.9f; P.vy *= 0.9f; P.x += P.vx * dt * 10.0f; P.y += P.vy * dt * 10.0f;
    return;
  }
  float gfac = 0, drag = 0.3f + 6.0f * dens, reb = FA.rebond * 0.0106f;
  bool tombe = pesanteur;
  if (pesanteur) gfac = FA.gravite / 100.0f;
  else if (FA.mode0g == 1) { gfac = 0.12f; drag += 2.0f; tombe = true; }       // chute lente, comme sous l'eau
  else if (FA.mode0g == 2) { gfac = 0.22f; reb *= 1.4f; tombe = true; }        // comme sur la Lune
  reb = constrain(reb, 0.0f, 0.95f);
  if (tombe) {
    float flot = constrain(1.0f - dens * 0.9f * (1.0f - ms / 2.5f), 0.05f, 1.0f);   // un léger flotte dans un liquide, un lourd coule
    float k = 11.0f / sqrtf(ms);                                                      // la main qui bouge : un lourd garde son inertie
    float lx = fabsf(linx) > 0.03f * ms ? linx : 0, ly = fabsf(liny) > 0.03f * ms ? liny : 0;
    float gx = -(gxL * 7.0f * gfac * flot + lx * k), gy = gyL * 7.0f * gfac * flot + ly * k;
    bool pente = (fabsf(gxL) + fabsf(gyL)) > 0.25f;
    float S = (FA.saut / 100.0f) * ((!pesanteur && FA.mode0g == 2) ? 1.8f : 1.0f);
    // Un être qui vole : de temps en temps il décolle, plane un peu, puis retombe.
    if (S > 0.01f && pente && phase() != OEUF && m > prochainVol && (P.attitude == NORMALE || P.attitude == CONTENT) && P.energie > 15) {
      finVol = m + 1300 + random(1100); prochainVol = finVol + 9000 + random(14000);
      if (!veille) jouer(S_VOL);
    }
    if (m < finVol) { P.vx += (-gx * 1.5f * S + sinf(m / 300.0f) * 0.8f * S) * dt; P.vy += -gy * 1.5f * S * dt; P.vx *= 0.96f; P.vy *= 0.96f; }
    else { P.vx += gx * dt; P.vy += gy * dt; }
    float f = expf(-drag * dt); P.vx *= f; P.vy *= f;
  } else {
    // Sans gravité : il est en lévitation, il flotte doucement et se balade.
    float tx = 0.45f * sinf(m / 5300.0f), ty = 0.22f * sinf(m / 3700.0f) + 0.06f * sinf(m / 700.0f);
    P.vx += (tx - P.x) * 1.4f * dt; P.vy += (ty - P.y) * 1.4f * dt;
    float f = expf(-(1.2f + 6.0f * dens) * dt); P.vx *= f; P.vy *= f; finVol = 0;
  }
  P.x += P.vx * dt; P.y += P.vy * dt;
  const float lim = 0.78f;
  float fr = constrain(0.95f - 0.12f * ms, 0.5f, 0.9f);       // frottement contre la paroi
  if (P.x > lim)  { P.x = lim;  choc(fabsf(P.vx), false); P.vx = -P.vx * reb; if (fabsf(P.vx) < 0.15f) P.vx = 0; P.vy *= fr; }
  if (P.x < -lim) { P.x = -lim; choc(fabsf(P.vx), false); P.vx = -P.vx * reb; if (fabsf(P.vx) < 0.15f) P.vx = 0; P.vy *= fr; }
  if (P.y > lim)  { P.y = lim;  choc(fabsf(P.vy), true);  P.vy = -P.vy * reb; if (fabsf(P.vy) < 0.15f) P.vy = 0; P.vx *= fr; }
  if (P.y < -lim) { P.y = -lim; choc(fabsf(P.vy), true);  P.vy = -P.vy * reb; if (fabsf(P.vy) < 0.15f) P.vy = 0; P.vx *= fr; }
  { float zc = tombe ? 0.35f : 0.35f + 0.25f * sinf(m / 4000.0f); zLisse += (zc - zLisse) * min(1.0f, dt * 2.0f); P.z = zLisse; }
}

// ---------- Dessin ----------
uint16_t C(uint8_t r, uint8_t g, uint8_t b) { return cv.color565(r, g, b); }
static int habEff() { int h = R.habitat; if (h < 0 || h >= NB_HABITATS) h = HAB_PERSO[constrain(R.perso, 0, 3)]; return h; }      // pièce en cours : le choix manuel, ou celle du personnage (Auto)

// ---------- Décor : ville néon, lit et gamelle ----------
static const int LIT_X = 188, LIT_W = 52, GAM_X = 74, GAM_W = 44;   // position à l'écran, au pied du mur du fond

// Le mur de gauche : un point (u de 0 = bord avant à 1 = fond, v de 0 = haut à 1 = bas) vers l'écran.
static int murGx(float u) { return (int)(u * (52 + parX)); }
static int murGy(float u, float v) { float yt = u * (36 + parY), yb = 200 + u * ((200 - 36 + parY) - 200); return (int)(yt + v * (yb - yt)); }
static void quadMur(float u0, float v0, float u1, float v1, uint16_t c) {
  int x0 = murGx(u0), x1 = murGx(u1);
  cv.fillTriangle(x0, murGy(u0, v0), x1, murGy(u1, v0), x0, murGy(u0, v1), c); cv.fillTriangle(x1, murGy(u1, v0), x1, murGy(u1, v1), x0, murGy(u0, v1), c);
}
void dessinerObjetMur() {        // l'objet du mur de gauche, différent pour chaque personnage
  uint32_t t = millis();
  if (FA.forme == 1) {           // Enclume : un sac de frappe qui se balance
    int ax = murGx(0.55f), ay = murGy(0.55f, 0.0f), l = 46;
    int bx = ax + (int)(sinf(sacAngle) * l), by = ay + (int)(cosf(sacAngle) * l);
    cv.drawLine(ax, ay, bx, by, C(150, 150, 160));
    cv.fillRoundRect(bx - 9, by, 18, 40, 7, C(150, 40, 40)); cv.drawRoundRect(bx - 9, by, 18, 40, 7, C(255, 120, 90)); cv.drawFastHLine(bx - 8, by + 12, 16, C(90, 20, 20)); cv.drawFastHLine(bx - 8, by + 28, 16, C(90, 20, 20));
  } else if (FA.forme == 2) {    // le Savant : un tableau noir couvert de formules
    quadMur(0.2f, 0.22f, 0.85f, 0.58f, C(20, 60, 40)); 
    for (int i = 0; i < lignesTableau && i < 6; i++) { float v = 0.27f + i * 0.05f; int x0 = murGx(0.28f), x1 = murGx(0.28f + 0.1f * ((i * 37) % 5 + 2)); cv.drawLine(x0, murGy(0.28f, v), x1, murGy(0.28f + 0.1f * ((i * 37) % 5 + 2), v), C(230, 235, 220)); }
    cv.drawLine(murGx(0.2f), murGy(0.2f, 0.58f), murGx(0.85f), murGy(0.85f, 0.58f), C(170, 120, 70));
  } else if (FA.forme == 3) {    // Nano : un analyseur de particules (sa courbe suit le bruit ; le toucher fait monter l'analyse)
    quadMur(0.18f, 0.2f, 0.88f, 0.64f, C(4, 16, 24));
    cv.drawLine(murGx(0.18f), murGy(0.18f, 0.2f), murGx(0.88f), murGy(0.88f, 0.2f), C(0, 230, 255)); cv.drawLine(murGx(0.18f), murGy(0.18f, 0.64f), murGx(0.88f), murGy(0.88f, 0.64f), C(0, 230, 255));
    float amp = 0.04f + 0.08f * constrain(W.niveauSon / 4000.0f, 0.0f, 1.0f);
    int qx = murGx(0.24f), qy = murGy(0.24f, 0.36f);
    for (int k = 1; k <= 12; k++) { float u1 = 0.24f + k * 0.05f, v1 = 0.36f + amp * sinf(k * 1.3f + (float)(t / 250) * 0.9f); int x1 = murGx(u1), y1 = murGy(u1, v1); cv.drawLine(qx, qy, x1, y1, C(120, 255, 230)); qx = x1; qy = y1; }
    for (int k = 0; k < lignesTableau && k < 6; k++) quadMur(0.26f + k * 0.1f, 0.5f, 0.26f + k * 0.1f + 0.06f, 0.58f, (k % 2) ? C(0, 150, 180) : C(0, 230, 255));
  } else {                       // Bulle : un hublot qui donne sur les étoiles
    int cx = murGx(0.5f), cy = murGy(0.5f, 0.38f), rx = max(6, (int)((52 + parX) * 0.16f)), ry = 20;
    cv.fillEllipse(cx, cy, rx, ry, C(8, 6, 30)); cv.drawEllipse(cx, cy, rx, ry, C(0, 230, 255)); cv.drawEllipse(cx, cy, rx + 2, ry + 2, C(180, 190, 220));
    for (int i = 0; i < 5; i++) if (((t / 400) + i) % 4) cv.drawPixel(cx - rx / 2 + (i * 7) % (rx + 1), cy - ry / 2 + (i * 11) % ry, C(255, 255, 255));
  }
}
// Chaque personnage a sa pièce (3.1.48) : 0 ville néon (Bulle), 1 laboratoire (Savant fou), 2 atelier forge (Enclume), 3 chambre de confinement (Nano).
// Décor, couleurs, objets (lit, gamelle, balle, caisse) et ambiance jour/nuit changent avec la pièce ; le choix manuel dans « Perso » reste possible.
static void litDessiner(int hab, int lx, int dy, const HabPal& p) {      // le lit, au pied du mur du fond (même place dans toutes les pièces)
  const uint32_t m = millis();
  if (hab == 1) {          // lit de camp : cadre, drap vert, oreiller blanc
    cv.fillRoundRect(lx, 146 + dy, LIT_W, 18, 5, p.litF); cv.drawRoundRect(lx, 146 + dy, LIT_W, 18, 5, p.litB);
    cv.fillRoundRect(lx + 4, 140 + dy, 16, 9, 4, C(240, 245, 250)); cv.drawFastHLine(lx + 4, 162 + dy, LIT_W - 8, p.litB);
    cv.drawFastVLine(lx + 3, 164 + dy, 6, C(150, 160, 170)); cv.drawFastVLine(lx + LIT_W - 4, 164 + dy, 6, C(150, 160, 170));
  } else if (hab == 2) {   // paillasse de paille sur une palette en bois
    cv.fillRect(lx, 158 + dy, LIT_W, 6, C(96, 62, 34)); cv.drawFastHLine(lx, 161 + dy, LIT_W, C(60, 36, 20));
    cv.fillRoundRect(lx + 2, 144 + dy, LIT_W - 4, 16, 6, p.litF); cv.drawRoundRect(lx + 2, 144 + dy, LIT_W - 4, 16, 6, p.litB);
    for (int k = 0; k < 7; k++) cv.drawLine(lx + 8 + k * 6, 148 + dy, lx + 11 + k * 6, 156 + dy, p.litB);
    cv.fillRoundRect(lx + 4, 140 + dy, 14, 7, 3, C(170, 60, 40));
  } else if (hab == 3) {   // bassin de repos : un bac plat rempli de liquide lumineux
    cv.fillRoundRect(lx, 148 + dy, LIT_W, 16, 6, p.litF); cv.drawRoundRect(lx, 148 + dy, LIT_W, 16, 6, p.litB);
    cv.fillRoundRect(lx + 4, 151 + dy, LIT_W - 8, 8, 4, C(0, 90, 120));
    for (int k = 0; k < 4; k++) { int wx = lx + 8 + k * 10 + (int)(3 * sinf(m / 500.0f + k)); cv.drawFastHLine(wx, 153 + dy + (k % 2) * 2, 5, C(120, 255, 255)); }
    cv.fillRect(lx + 4, 164 + dy, 4, 4, C(60, 100, 116)); cv.fillRect(lx + LIT_W - 8, 164 + dy, 4, 4, C(60, 100, 116));
  } else {                 // ville néon : comme avant
    cv.fillRoundRect(lx, 146 + dy, LIT_W, 18, 5, p.litF); cv.drawRoundRect(lx, 146 + dy, LIT_W, 18, 5, p.litB);
    cv.fillRoundRect(lx + 4, 140 + dy, 16, 9, 4, C(200, 200, 255)); cv.drawFastHLine(lx + 4, 162 + dy, LIT_W - 8, p.litB);
  }
}
static void gamelleDessiner(int hab, int gx, int dy, const HabPal& p) {      // la gamelle (de quoi manger) : un objet par pièce
  const uint32_t m = millis();
  if (hab == 1) {          // une grande fiole sur son support, liquide vert qui bulle
    cv.fillTriangle(gx + GAM_W / 2, 126 + dy, gx + 8, 160 + dy, gx + GAM_W - 8, 160 + dy, C(170, 220, 255));
    cv.fillTriangle(gx + GAM_W / 2, 140 + dy, gx + 11, 159 + dy, gx + GAM_W - 11, 159 + dy, p.gamF);
    cv.fillRect(gx + GAM_W / 2 - 3, 122 + dy, 6, 8, C(170, 220, 255)); cv.drawFastHLine(gx + 6, 161 + dy, GAM_W - 12, p.gamB);
    for (int g = 0; g < 3; g++) cv.drawCircle(gx + GAM_W / 2 - 6 + g * 6, 156 + dy - (int)((m / 140 + g * 4) % 14), 1, p.gamB);
  } else if (hab == 2) {   // un seau de braises et de lingots
    cv.fillTriangle(gx + 6, 136 + dy, gx + GAM_W - 6, 136 + dy, gx + GAM_W - 10, 164 + dy, p.gamF); cv.fillTriangle(gx + 6, 136 + dy, gx + 10, 164 + dy, gx + GAM_W - 10, 164 + dy, p.gamF);
    cv.drawLine(gx + 6, 136 + dy, gx + 10, 164 + dy, C(120, 120, 130)); cv.drawLine(gx + GAM_W - 6, 136 + dy, gx + GAM_W - 10, 164 + dy, C(120, 120, 130)); cv.drawFastHLine(gx + 6, 136 + dy, GAM_W - 12, C(150, 150, 160));
    for (int g = 0; g < 4; g++) cv.fillCircle(gx + 12 + g * 7, 135 + dy, 3, (((m / 220) + g) % 2) ? C(255, 150, 30) : C(255, 90, 20));
    cv.drawArc(gx + GAM_W / 2, 136 + dy, 14, 15, 200, 340, C(150, 150, 160));
  } else if (hab == 3) {   // un injecteur : colonne, buse, gouttes de nanoparticules
    cv.fillRect(gx + 12, 124 + dy, GAM_W - 24, 24, p.gamF); cv.drawRect(gx + 12, 124 + dy, GAM_W - 24, 24, p.gamB);
    cv.fillRect(gx + GAM_W / 2 - 3, 148 + dy, 6, 6, C(60, 100, 116));
    int q = (int)((m / 260) % 4); cv.fillCircle(gx + GAM_W / 2, 156 + dy + q * 2, 2, C(120, 255, 255));
    cv.fillRoundRect(gx, 160 + dy, GAM_W, 6, 3, p.gamF); cv.drawRoundRect(gx, 160 + dy, GAM_W, 6, 3, p.gamB);
    cv.fillCircle(gx + GAM_W / 2, 130 + dy, 2, ((m / 500) % 2) ? C(120, 255, 255) : C(0, 80, 100));
  } else {                 // ville néon : comme avant
    cv.fillRect(gx + 10, 126 + dy, GAM_W - 20, 22, C(30, 28, 60)); cv.drawRect(gx + 10, 126 + dy, GAM_W - 20, 22, p.gamB);
    cv.fillCircle(gx + GAM_W / 2, 132 + dy, 2, ((m / 600) % 2) ? C(80, 255, 140) : C(20, 80, 50));
    cv.fillRoundRect(gx, 150 + dy, GAM_W, 14, 5, p.gamF); cv.drawRoundRect(gx, 150 + dy, GAM_W, 14, 5, p.gamB);
    for (int g = 0; g < 4; g++) cv.fillCircle(gx + 9 + g * 9, 150 + dy, 2, C(80, 255, 140));
  }
}
static void boiteDessiner(int phase) {      // phase 0 : fond de la piece (mis en cache par fondAccueil) ; phase 1 : surcouche animee (meteo, croisillon, lit, gamelle)
  const int L = 320, H = 200;           // zone de la boîte (le bas est pour les boutons)
  const int ix = 52, iy = 36;
  int bx0 = ix + (int)parX, by0 = iy + (int)parY, bx1 = L - ix + (int)parX, by1 = H - iy + (int)parY, bw = bx1 - bx0, bh = by1 - by0;   // le fond se décale quand on penche : effet de profondeur
  const int hab = habEff();
  bool jour = R.actif[M_HEURE] && W.heureValide && !W.nuit;
  const HabPal pal = habPal(hab, jour);
  uint16_t cyan = C(0, 230, 255), rose = C(255, 40, 170);
  uint16_t mur = pal.mur, murCote = pal.murCote, sol = pal.sol, grille = pal.grille, arete = pal.arete;
  if (phase == 0) cv.fillScreen(C(6, 6, 16));
  // la vue du dehors : tout le mur du fond (ville) ou une fenêtre (laboratoire, atelier, chambre de confinement)
  int fx = bx0, fy = by0, fw = bw, fh = bh;
  if (hab != 0) {
   if (phase == 0) {
    cv.fillRect(bx0, by0, bw, bh, pal.fond);
    if (hab == 1) { const uint16_t lc = jour ? C(170, 185, 180) : C(96, 108, 104); for (int k = 0; k < bw; k += 14) cv.drawFastVLine(bx0 + k, by0, bh, lc); for (int k = 0; k < bh; k += 14) cv.drawFastHLine(bx0, by0 + k, bw, lc);
      for (int s = 0; s < 2; s++) { int sy = by0 + 70 + s * 30; cv.fillRect(bx0 + 110, sy, 90, 4, C(120, 90, 60)); for (int f = 0; f < 4; f++) cv.fillRoundRect(bx0 + 116 + f * 21, sy - 14, 9, 14, 3, (f + s) % 3 == 0 ? C(80, 255, 140) : ((f + s) % 3 == 1 ? C(255, 80, 180) : C(80, 160, 255))); }   // étagères de fioles
      cv.fillRect(bx0 + 6, by1 - 30, 96, 30, jour ? C(150, 160, 165) : C(80, 86, 90)); cv.fillRect(bx0 + 6, by1 - 32, 96, 3, C(90, 100, 110));      // la paillasse
      cv.fillRect(bx0 + 56, by1 - 46, 5, 14, C(60, 66, 76)); cv.fillRect(bx0 + 50, by1 - 36, 17, 4, C(60, 66, 76)); cv.fillRect(bx0 + 58, by1 - 54, 3, 10, C(30, 34, 42)); cv.fillCircle(bx0 + 56, by1 - 33, 3, C(120, 130, 150));      // un microscope
      cv.fillTriangle(bx0 + 80, by1 - 50, bx0 + 71, by1 - 33, bx0 + 89, by1 - 33, C(150, 220, 255)); cv.fillTriangle(bx0 + 80, by1 - 41, bx0 + 74, by1 - 34, bx0 + 86, by1 - 34, C(80, 255, 140)); }      // une fiole conique
    else if (hab == 2) { for (int r = 0; r < bh; r += 10) for (int k = ((r / 10) % 2) * 10; k < bw; k += 20) cv.drawRect(bx0 + k, by0 + r, 20, 10, jour ? C(80, 34, 24) : C(50, 22, 16));
      int fx2 = bx0 + 140, fy2 = by0 + 60;
      if (!jour) { cv.fillRoundRect(fx2 - 8, fy2 - 8, 72, 74, 12, C(86, 38, 22)); cv.fillRoundRect(fx2 - 4, fy2 - 4, 64, 66, 10, C(120, 52, 26)); }      // la nuit : le four éclaire la pièce
      cv.fillRoundRect(fx2, fy2, 56, 58, 6, C(60, 30, 26)); cv.fillRoundRect(fx2 + 10, fy2 + 18, 36, 30, 10, ((millis() / 200) % 2) ? C(255, 140, 30) : C(255, 90, 20));   // le four de la forge
      cv.fillRect(bx0 + 118, by0 + 6, 84, 3, C(40, 30, 28));      // la barre où pendent les outils
      cv.fillRect(bx0 + 128, by0 + 9, 3, 30, C(110, 70, 36)); cv.fillRect(bx0 + 121, by0 + 9, 17, 8, C(140, 142, 152));      // un marteau
      cv.drawLine(bx0 + 160, by0 + 9, bx0 + 155, by0 + 40, C(150, 152, 162)); cv.drawLine(bx0 + 160, by0 + 9, bx0 + 166, by0 + 40, C(150, 152, 162));      // des tenailles
      cv.drawLine(bx0 + 188, by0 + 9, bx0 + 188, by0 + 34, C(150, 152, 162)); cv.fillCircle(bx0 + 188, by0 + 37, 5, C(110, 112, 122));      // une louche
      { int ax = bx0 + 100, ay = by1 - 6; cv.fillRect(ax, ay - 6, 30, 6, C(54, 56, 64)); cv.fillRect(ax + 8, ay - 14, 14, 8, C(66, 68, 78)); cv.fillRect(ax + 2, ay - 22, 34, 8, C(92, 94, 106)); cv.fillTriangle(ax + 36, ay - 22, ax + 46, ay - 14, ax + 36, ay - 14, C(92, 94, 106)); cv.drawFastHLine(ax + 2, ay - 22, 34, C(150, 152, 165)); }   // une enclume
    }
    else {     // chambre de confinement : panneaux d'acier, joints lumineux, pupitre, tuyau
      const uint16_t jn = jour ? C(30, 56, 68) : C(20, 36, 44), vif = jour ? C(0, 150, 175) : C(0, 70, 85);
      for (int r = 0; r < bh; r += 16) for (int k = ((r / 16) % 2) * 12; k < bw; k += 24) cv.drawRect(bx0 + k, by0 + r, 24, 16, jn);
      cv.drawFastHLine(bx0, by0 + 72, bw, vif); cv.drawFastHLine(bx0, by0 + 73, bw, vif);      // un joint lumineux
      cv.fillRect(bx0 + 108, by0 + 12, 88, 46, C(6, 16, 22)); cv.drawRect(bx0 + 108, by0 + 12, 88, 46, vif);      // le pupitre : trois jauges de nanoparticules
      for (int k = 0; k < 3; k++) cv.drawRect(bx0 + 116 + k * 26, by0 + 18, 14, 28, jn);
      cv.fillRect(bx1 - 22, by0, 9, bh, C(36, 62, 74)); for (int k = 6; k < bh; k += 22) cv.fillRect(bx1 - 24, by0 + k, 13, 4, C(70, 110, 126));      // un tuyau d'alimentation
      cv.fillRect(bx0, by1 - 6, bw, 6, C(10, 10, 14)); for (int k = 0; k < bw; k += 14) cv.fillTriangle(bx0 + k, by1, bx0 + k + 7, by1, bx0 + k + 10, by1 - 6, jour ? C(255, 200, 0) : C(120, 94, 0));      // bande de danger
    }
   }
    fx = bx0 + 16; fy = by0 + 12; fw = 80; fh = 54;
  }
  if (phase == 0) {
  cv.fillRect(fx, fy, fw, fh, hab == 3 ? (jour ? C(8, 46, 66) : C(3, 8, 18)) : (jour ? C(30, 70, 130) : C(10, 8, 28)));
  if (hab == 3) {      // le hublot du confinement : une profondeur sombre traversée de lignes de balayage
    for (int k = 0; k < fh; k += 6) cv.drawFastHLine(fx, fy + k, fw, jour ? C(10, 70, 96) : C(6, 18, 34));
    for (int k = 0; k < 6; k++) cv.drawPixel(fx + 6 + (k * 37) % (fw - 10), fy + 4 + (k * 23) % (fh - 8), jour ? C(150, 255, 255) : C(60, 120, 160));
  } else if (jour) { int sx = fx + fw - 26, sy = fy + 18; cv.fillCircle(sx, sy, 8, C(255, 225, 90)); }
  else { int sx = fx + fw - 26, sy = fy + 18; cv.fillCircle(sx, sy, 7, C(225, 225, 255)); cv.fillCircle(sx + 4, sy - 2, 6, C(10, 8, 28)); }
  if (hab == 0) {
    static const uint8_t haut[9] = {50, 78, 40, 92, 62, 84, 46, 70, 56};
    for (int i = 0; i < 9; i++) {
      int bx = bx0 + 4 + i * 23, bhh = haut[i], by = by1 - bhh;
      cv.fillRect(bx, by, 20, bhh, jour ? C(40, 52, 96) : C(16, 14, 40)); cv.drawRect(bx, by, 20, bhh, jour ? C(90, 110, 170) : C(44, 32, 96));
      for (int f = 0; f < 6; f++) { int wx = bx + 3 + (f % 3) * 6, wy = by + 5 + (f / 3) * 10 + ((i * 7 + f * 3) % 4) * 6;
        if (wy < by1 - 6 && (jour ? ((i * 5 + f * 3) % 5 == 0) : (((i * 5 + f * 3 + (int)(millis() / 3000)) % 3) != 0))) cv.fillRect(wx, wy, 3, 4, ((i + f) % 2) ? C(255, 220, 90) : cyan); }
    }
    cv.drawRect(bx0 + 150, by0 + 8, 40, 12, rose); cv.drawFastHLine(bx0 + 154, by0 + 14, 32, rose);
  }
  }      // fin de la phase 0 (fond)
  if (phase == 1 && R.actif[M_METEO] && W.meteoValide) {      // le temps qu'il fait dehors
    int cm = W.codeMeteo, x0 = fx + 1, y0 = fy + 1, lw = fw - 2, lh = fh - 2; uint32_t tm = millis();
    bool nuages = (cm >= 1 && cm <= 3) || cm >= 45, pluie = (cm >= 51 && cm <= 67) || (cm >= 80 && cm <= 82) || cm >= 95, neige = (cm >= 71 && cm <= 77) || cm == 85 || cm == 86, brouillard = (cm == 45 || cm == 48);
    cv.setClipRect(fx + 1, fy + 1, fw - 2, fh - 2);      // sans le cadre : il est dans le fond en cache
    if (nuages) { uint16_t cn = jour ? C(200, 205, 225) : C(70, 70, 100); int n = (cm >= 3) ? 4 : 2; for (int k = 0; k < n; k++) { int cx = x0 + (int)((k * 67 + tm / 120) % (lw + 40)) - 20, cy = y0 + 12 + (k % 2) * 14; cv.fillCircle(cx, cy, 8, cn); cv.fillCircle(cx + 9, cy - 3, 10, cn); cv.fillCircle(cx + 19, cy, 8, cn); } }
    if (pluie) for (int k = 0; k < 18; k++) { int rx = x0 + (k * 37 + tm / 9) % max(1, lw), ry = y0 + (k * 23 + tm / 4) % max(1, lh); cv.drawLine(rx, ry, rx - 2, ry + 6, C(130, 170, 255)); }
    if (neige) for (int k = 0; k < 16; k++) { int rx = x0 + (k * 41 + (int)(6 * sinf(tm / 700.0f + k))) % max(1, lw), ry = y0 + (k * 29 + tm / 25) % max(1, lh); cv.fillCircle(rx, ry, 1, C(240, 245, 255)); }
    if (brouillard) for (int k = 0; k < 4; k++) cv.drawFastHLine(x0, y0 + 10 + k * (lh / 5), lw, C(150, 150, 170));
    if (cm >= 95 && (tm % 4000) < 140) cv.fillRect(x0, y0, lw, lh, C(220, 220, 255));
    cv.clearClipRect();
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_right); cv.setTextColor(C(255, 255, 255)); cv.drawString(String((int)roundf(W.temperature)) + " °C", fx + fw - 3, fy + 2); cv.setTextDatum(top_left);
  }
  if (hab == 1 || hab == 2) { if (phase == 0) cv.drawRect(fx, fy, fw, fh, C(220, 220, 230)); cv.drawFastVLine(fx + fw / 2, fy, fh, C(220, 220, 230)); }      // le croisillon est redessine apres la meteo
  else if (hab == 3 && phase == 0) { cv.drawRect(fx, fy, fw, fh, cyan); cv.drawRect(fx - 1, fy - 1, fw + 2, fh + 2, C(60, 100, 116)); for (int c = 0; c < 4; c++) cv.fillCircle(c & 1 ? fx + fw + 2 : fx - 3, c & 2 ? fy + fh + 2 : fy - 3, 2, C(150, 190, 205)); }      // le cadre du hublot, avec ses boulons
  if (phase == 0) {
  // les murs, le plafond et le sol : la boîte en profondeur
  cv.fillTriangle(0, 0, L, 0, bx1, by0, mur); cv.fillTriangle(0, 0, bx0, by0, bx1, by0, mur);
  cv.fillTriangle(0, H, L, H, bx1, by1, sol); cv.fillTriangle(0, H, bx0, by1, bx1, by1, sol);
  cv.fillTriangle(0, 0, 0, H, bx0, by1, murCote); cv.fillTriangle(0, 0, bx0, by0, bx0, by1, murCote);
  cv.fillTriangle(L, 0, L, H, bx1, by1, murCote); cv.fillTriangle(L, 0, bx1, by0, bx1, by1, murCote);
  for (int k = 0; k <= 8; k++) cv.drawLine(k * L / 8, H, bx0 + k * bw / 8, by1, grille);
  for (int j = 1; j <= 3; j++) { float t = j * j / 9.0f; int y = H + (int)((by1 - H) * t), xl = (int)(bx0 * t), xr = L + (int)((bx1 - L) * t); cv.drawLine(xl, y, xr, y, grille); }
  { const uint16_t lm = (hab == 0) ? C(28, 22, 60) : grille;
    for (int j = 1; j <= 3; j++) { float t = j / 4.0f; cv.drawLine((int)(bx0 * t), (int)(by0 * t), (int)(bx0 * t), H + (int)((by1 - H) * t), lm); cv.drawLine(L + (int)((bx1 - L) * t), (int)(by0 * t), L + (int)((bx1 - L) * t), H + (int)((by1 - H) * t), lm); } }   // les lignes des murs donnent la profondeur
  cv.drawRect(bx0, by0, bw, bh, (hab == 0 || hab == 3) ? cyan : arete);
  cv.drawLine(0, 0, bx0, by0, arete); cv.drawLine(L, 0, bx1, by0, arete);
  cv.drawLine(0, H, bx0, by1, arete); cv.drawLine(L, H, bx1, by1, arete);
  dessinerObjetMur();
  }
  if (phase == 1) {
  // le lit et la gamelle, au pied du mur du fond (un lit et une gamelle propres à chaque pièce)
  int lx = LIT_X + (int)(parX * 0.95f), gx = GAM_X + (int)(parX * 0.95f), dy = (int)(parY * 0.95f);
  litDessiner(hab, lx, dy, pal); gamelleDessiner(hab, gx, dy, pal);
  if (hab == 3) {      // les jauges du pupitre bougent, ses voyants clignotent (vert le jour, ambre la nuit)
    const uint32_t m = millis();
    for (int k = 0; k < 3; k++) { int hh = 4 + (int)(22 * (0.5f + 0.5f * sinf(m / 700.0f + k * 1.9f))); cv.fillRect(bx0 + 118 + k * 26, by0 + 44 - hh, 10, hh, jour ? C(0, 230, 255) : C(0, 110, 130)); }
    for (int k = 0; k < 4; k++) cv.fillCircle(bx0 + 120 + k * 12, by0 + 53, 2, (((m / 600) + k) % 4 == 0) ? C(255, 255, 255) : (jour ? C(60, 220, 120) : C(255, 170, 40)));
  }
  }
}
void dessinerBoite() { boiteDessiner(0); boiteDessiner(1); }


// Vue d'en haut (Core2 posé à plat) : on voit le sol de la pièce, le lit et la gamelle par-dessus.
void dessinerBoiteDessus() {
  const int hab = habEff(); const bool jour = R.actif[M_HEURE] && W.heureValide && !W.nuit;
  const HabPal pal = habPal(hab, jour);
  uint16_t cyan = C(0, 230, 255), rose = C(255, 40, 170), murC = pal.murCote;
  cv.fillScreen(C(6, 6, 16));
  cv.fillRect(4, 2, 312, 196, murC);
  cv.fillRect(14, 10, 292, 182, pal.sol);
  for (int k = 0; k <= 8; k++) cv.drawFastVLine(14 + k * 292 / 8, 10, 182, pal.grille);
  for (int k = 0; k <= 5; k++) cv.drawFastHLine(14, 10 + k * 182 / 5, 292, pal.grille);
  cv.drawRect(4, 2, 312, 196, hab == 0 ? rose : pal.arete); cv.drawRect(14, 10, 292, 182, hab == 3 ? pal.arete : (hab == 0 ? cyan : C(220, 220, 230)));
  bool sol = FA.forme >= 1;
  int lx = 160 + (int)((sol ? cibleSolX[1] : cibleX[1]) * 130), ly = 100 + (int)((sol ? cibleSolY[1] : cibleY[1]) * 80);
  int gx = 160 + (int)((sol ? cibleSolX[2] : cibleX[2]) * 130), gy = 100 + (int)((sol ? cibleSolY[2] : cibleY[2]) * 80);
  ly = min(ly, 174); gy = min(gy, 176);
  cv.fillRoundRect(lx - 26, ly - 15, 52, 30, 6, pal.litF); cv.drawRoundRect(lx - 26, ly - 15, 52, 30, 6, pal.litB);
  cv.fillRoundRect(lx + 10, ly - 11, 12, 22, 4, hab == 2 ? C(170, 60, 40) : C(200, 200, 255)); cv.drawFastVLine(lx - 4, ly - 13, 26, pal.litB);
  cv.fillCircle(gx, gy, 13, pal.gamF); cv.drawCircle(gx, gy, 13, pal.gamB); cv.drawCircle(gx, gy, 9, pal.gamB);
  for (int g = 0; g < 4; g++) cv.fillCircle(gx - 4 + (g % 2) * 8, gy - 4 + (g / 2) * 8, 2, hab == 2 ? C(255, 140, 30) : C(80, 255, 140));
}
void positionEcranBase(int& px, int& py, float& echelle) {
  const int L = 320, H = 200;
  bool sol = (FA.forme >= 1 && phase() != OEUF);
  if (vue == 1) { echelle = 0.8f; px = 160 + (int)(P.x * 130 + parX * 0.4f); py = 100 + (int)(P.y * 80 + parY * 0.4f); return; }
  if (sol) {        // sur le sol : plus il est au fond, plus il est petit et haut
    float d = constrain((P.y + 0.78f) / 1.56f, 0.0f, 1.0f); echelle = 1.0f - 0.38f * d;
    float demi = 160 - 52 * d; px = 160 + (int)(P.x / 0.78f * demi * 0.82f + parX * d);
    py = 197 - (int)(d * 33) + (int)(parY * d) - (int)(0.9f * 34.0f * echelle * tailleAge()); if (P.porte) py -= (int)(22 * echelle); return;
  }
  echelle = 1.0f - 0.45f * P.z;
  px = L / 2 + (int)(P.x * 110 * echelle + parX * 0.5f);
  py = H / 2 + (int)(P.y * 70 * echelle + parY * 0.5f);
}

// ---------- Animation de charge : il se branche, il prend le courant, il se sent bien ----------
uint32_t debutCharge = 0;
void effetChargeAvant(int px, int py, float e) {
  uint32_t t = millis();
  for (int k = 0; k < 3; k++) {
    int rr = (int)(40 * e) + k * 9 + (int)(4 * sinf(t / 200.0f + k));
    cv.drawEllipse(px, py, rr, (int)(rr * 0.9f), (k % 2) ? C(0, 230, 255) : C(255, 230, 60));
  }
}
void effetChargeApres(int px, int py, float e) {
  uint32_t t = millis();
  for (int i = 0; i < 10; i++) {          // le courant arrive vers lui
    float ph = fmodf(t / (phaseCharge == 2 ? 500.0f : 1600.0f) + i / 10.0f, 1.0f), a = i * 0.63f + t / 1500.0f, d = (1.0f - ph) * 78.0f;
    if (phaseCharge != 2 && (i % 2)) continue;          // en fin de charge, moins de courant arrive
    int x = px + (int)(cosf(a) * d), y = py + (int)(sinf(a) * d * 0.7f);
    cv.fillCircle(x, y, 2, (i % 2) ? C(255, 230, 60) : C(0, 230, 255));
  }
  int bx = px, by = py - (int)(52 * e) - (int)(4 * sinf(t / 180.0f));            // éclair au-dessus de la tête
  cv.fillTriangle(bx + 3, by - 9, bx - 5, by + 1, bx + 1, by + 1, C(255, 230, 60)); cv.fillTriangle(bx - 1, by, bx + 6, by, bx - 3, by + 11, C(255, 230, 60));
  if (t - debutCharge < 1300) {           // à l'instant du branchement : décharges depuis les coins
    for (int c = 0; c < 2; c++) {
      int sx = c ? 316 : 4, sy = 40, x0 = sx, y0 = sy;
      for (int s = 1; s <= 6; s++) { int x1 = sx + (px - sx) * s / 6 + (int)(random(-9, 9)), y1 = sy + (py - sy) * s / 6 + (int)(random(-9, 9)); if (s == 6) { x1 = px; y1 = py; } cv.drawLine(x0, y0, x1, y1, C(255, 255, 255)); x0 = x1; y0 = y1; }
    }
  }
}

void dessinerOeuf(int px, int py, float e) {
  uint32_t t = millis();
  int sec = (t / 400) % 2;
  int rx = (int)(26 * e), ry = (int)(34 * e);
  int dx = (P.attitude == ETOURDI || (P.ageMin >= 8)) ? (sec ? 2 : -2) : 0;   // il remue avant d'éclore
  uint16_t neon = C(0, 230, 255), rose = C(255, 40, 170);
  cv.fillEllipse(px + dx, py + 4, rx + 6, 6, C(40, 10, 60));
  cv.fillEllipse(px + dx, py, rx + 2, ry + 2, neon);
  cv.fillEllipse(px + dx, py, rx, ry, C(14, 16, 36));
  cv.drawLine(px + dx - rx / 2, py - ry / 2, px + dx - rx / 2, py, neon); cv.drawLine(px + dx - rx / 2, py, px + dx - rx / 4, py + ry / 3, neon);
  cv.drawLine(px + dx + rx / 2, py - ry / 3, px + dx + rx / 2, py + ry / 3, neon);
  cv.fillCircle(px + dx, py, max(3, (int)(6 * e + 2 * sinf(t / 300.0f))), rose);
  if (P.ageMin >= 6) {   // fissures lumineuses
    cv.drawLine(px + dx - 6, py - 6, px + dx, py + 2, rose); cv.drawLine(px + dx, py + 2, px + dx + 7, py - 4, rose);
    cv.drawLine(px + dx + 7, py - 4, px + dx + 12, py + 6, rose);
  }
}


// ---------- Outils de dessin communs ----------
float progGeste() { return constrain((millis() - debutGeste) / (float)max(1UL, (unsigned long)(finGeste - debutGeste)), 0.0f, 1.0f); }
uint16_t couleurHumeur(Attitude a, uint16_t def) {
  int i = (int)a; if (i < 0 || i >= 13) return def;
  const uint8_t* c = FA.cHum[i]; if (!c[0] && !c[1] && !c[2]) return def;
  return C(c[0], c[1], c[2]);
}
void epais(int x0, int y0, int x1, int y1, int w, uint16_t c) {      // trait épais (deux triangles)
  float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy); if (l < 1) return;
  float nx = -dy / l * w / 2.0f, ny = dx / l * w / 2.0f;
  cv.fillTriangle((int)(x0 + nx), (int)(y0 + ny), (int)(x0 - nx), (int)(y0 - ny), (int)(x1 + nx), (int)(y1 + ny), c);
  cv.fillTriangle((int)(x0 - nx), (int)(y0 - ny), (int)(x1 - nx), (int)(y1 - ny), (int)(x1 + nx), (int)(y1 + ny), c);
}
// Quand il s'énerve : de l'énergie jaillit vers le haut (blanc, puis orange, puis rouge).
void jetsEnergie(int cx, int yBase, float haut, int n, float ecartX) {
  uint32_t t = millis();
  for (int v = 0; v < n; v++) {
    int vx = cx + (int)((v - (n - 1) / 2.0f) * ecartX);
    for (int j = 0; j < 7; j++) {
      float ph = fmodf(t / 650.0f + j / 7.0f + v * 0.31f, 1.0f);
      int y = yBase - (int)(ph * (haut + 26)), x = vx + (int)(sinf(ph * 9.0f + v) * 4);
      uint16_t col = ph < 0.3f ? C(255, 255, 220) : (ph < 0.65f ? C(255, 170, 40) : C(220, 50, 30));
      cv.fillCircle(x, y, 1 + (int)((1.0f - ph) * 4), col);
    }
  }
}

// ---------- Personnage n°2 : Enclume (un bloc d'acier bleu, gros bras, poings carrés, il marche au sol) ----------
void dessinerOeufEnclume(int px, int py, float e) {        // son œuf à lui : un lingot d'acier riveté
  uint32_t t = millis(); int sec = (t / 350) % 2;
  int w = (int)(30 * e), h = (int)(36 * e), dx = (P.ageMin >= 8) ? (sec ? 2 : -2) : 0;
  uint16_t acier = C(90, 44, 40), bleu = C(255, 90, 40), clair = C(255, 210, 120);
  cv.fillEllipse(px + dx, py + h + 2, w + 6, 5, C(40, 10, 60));
  cv.fillRoundRect(px + dx - w, py - h, w * 2, h * 2, (int)(10 * e), acier); cv.drawRoundRect(px + dx - w, py - h, w * 2, h * 2, (int)(10 * e), bleu);
  for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) cv.fillRect(px + dx + i * (w - 6) - 2, py + j * (h - 6) - 2, 4, 4, clair);   // rivets
  cv.drawFastHLine(px + dx - w + 4, py, w * 2 - 8, bleu);
  int l = 3 + (int)(3 * (1 + sinf(t / 300.0f)));
  cv.fillRect(px + dx - l, py - h / 2 - l / 2, l * 2, l, clair);                          // lumière qui bat dedans
  if (P.ageMin >= 6) { cv.drawLine(px + dx - 8, py - 10, px + dx - 2, py + 4, clair); cv.drawLine(px + dx - 2, py + 4, px + dx + 9, py - 6, clair); }   // il se fend
}
void dessinerEnclume(int px, int py, float e) {      // 3.1.50 : Enclume, petit, trapu, rouge, colérique : un bloc de métal en fusion aux fissures rougeoyantes
  Phase ph = modeApercu ? ADULTE : phase();
  float u = 30.0f * e * tailleAge(); uint32_t t = millis();
  uint16_t neon = FA.couleurAuto ? C(220, 60, 35) : C(FA.r, FA.g, FA.b);
  if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
  const bool enerve = (P.attitude == ENERVE), charge = W.charge;
  const float pg = progGeste();
  float colere = enerve ? 1.0f : ((geste == G_EPAULES) ? sinf(pg * 3.14159f) : 0.0f);      // 0 calme, 1 hors de lui : plus rouge, plus de flammes
  if (colere > 0.0f) neon = mel565(neon, C(255, 25, 10), (int)(110 + 110 * colere + 30 * sinf(t / 90.0f)));
  if (ph == ANCIEN) neon = mel565(neon, C(150, 140, 140), 120);      // l'ancien a refroidi
  const uint16_t brun = C(36, 22, 24), croute = mel565(neon, brun, 205), chair = mel565(neon, brun, 140);
  const int pl = constrain(130 + (int)(55 * sinf(t / 300.0f)) + (int)(70 * colere), 0, 230);
  const uint16_t lave = mel565(neon, C(255, 235, 140), pl), noir = C(20, 10, 14), blanc = C(255, 255, 255);
  const bool assis = (geste == G_ASSIS) || (P.attitude == SOMMEIL), danse = !modeApercu && millis() < finDanse, marche = enMarche && !modeApercu && !assis;
  if (enerve) { px += random(-2, 3); py += random(-1, 2); }
  if (P.attitude == FROID) px += ((t / 60) % 2) ? 1 : -1;
  if (geste == G_EPAULES) px += ((t / 45) % 2) ? 2 : -2;                      // il tremble de rage
  float hs = constrain(1.0f - 0.6f * sqY + 0.25f * sqX, 0.55f, 1.3f) * (1.0f + 0.02f * sinf(t / 800.0f));
  float ws = constrain(1.0f + 0.45f * sqY - 0.5f * sqX, 0.75f, 1.35f);
  if (ph == BEBE) { hs *= 0.85f; ws *= 1.1f; }
  if (ph == ANCIEN) hs *= 0.92f;
  const int yPied = py + (int)(0.9f * u), feetH = max(3, (int)(0.18f * u)), hb = (int)(1.25f * u * hs), yBot = yPied - (assis ? 2 : feetH), yTop = yBot - hb;
  const int Wd = (int)(1.0f * u * ws), rc = max(4, (int)((ph == BEBE ? 0.5f : 0.3f) * u));
  const bool stomp = !assis && !modeApercu && ((geste == G_POINGS && P.x >= -0.55f) || (enerve && !marche));      // il tape du pied
  const int cote = ((t / (enerve ? 110 : 150)) % 2) ? 1 : -1;
  cv.fillEllipse(px, yPied + 2, (int)(Wd * 1.3f), max(3, (int)(6 * e)), C(40, 10, 60));
  if (colere > 0.12f || charge) {      // son DOS s'enflamme : des flammes sortent de derrière ses épaules (jamais sur la tête), plus hautes quand il est plus en colère
    const float k = charge ? 0.5f : colere;
    for (int j = 0; j < 6; j++) {
      const int s2 = (j & 1) ? 1 : -1, bx = px + s2 * (int)(Wd * (0.55f + 0.14f * (j / 2))), by = yTop + (int)(hb * 0.35f);
      const float h = u * (0.25f + 1.0f * k) * (0.6f + 0.4f * sinf(t / 110.0f + j * 1.7f)); const int w = max(3, (int)(0.2f * u));
      const int sw = (int)(4 * sinf(t / 90.0f + j));
      cv.fillTriangle(bx - w, by, bx + w, by, bx + sw + s2 * 2, by - (int)h, C(255, 110, 20));
      cv.fillTriangle(bx - w / 2, by, bx + w / 2, by, bx + sw, by - (int)(h * 0.65f), C(255, 215, 70));
    }
  }
  { const float ps = sinf(pasPhase);      // les pieds : courts et lourds
    for (int s2 = -1; s2 <= 1; s2 += 2) {
      const int fw = (int)(0.75f * u * ws), fx = px + s2 * (int)(0.5f * u * ws) + (assis ? s2 * (int)(0.25f * u) : 0);
      int up = (marche && ((s2 < 0) == (ps > 0))) ? (int)(4 * e * fabsf(ps)) : 0;
      if (danse && (int)((t / 300) % 2) == (s2 < 0 ? 0 : 1)) up = (int)(5 * e);
      if (stomp && s2 == cote) up = (int)(0.28f * u);
      cv.fillRoundRect(fx - fw / 2, yPied - feetH - up, fw, feetH, 3, chair); cv.drawRoundRect(fx - fw / 2, yPied - feetH - up, fw, feetH, 3, neon);
      if (stomp && s2 != cote) cv.drawEllipse(fx, yPied, fw / 2 + (int)((t / 30) % 8), 2 + (int)((t / 60) % 3), C(255, 140, 60));      // le sol tremble
    } }
  cv.fillRoundRect(px - Wd, yTop, Wd * 2, hb, rc, croute);      // le bloc : croûte sombre, cœur en fusion
  cv.fillRoundRect(px - Wd + 3, yTop + 3, Wd * 2 - 6, hb - 6, max(2, rc - 2), chair);
  cv.drawRoundRect(px - Wd, yTop, Wd * 2, hb, rc, neon); cv.drawRoundRect(px - Wd + 1, yTop + 1, Wd * 2 - 2, hb - 2, rc, neon);
  { static const float FS[4][8] = {{-0.8f, 0.2f, -0.6f, 0.4f, -0.75f, 0.6f, -0.5f, 0.8f}, {0.8f, 0.15f, 0.62f, 0.35f, 0.8f, 0.55f, 0.55f, 0.75f}, {0.05f, 0.62f, 0.2f, 0.8f, -0.05f, 0.95f, 0.0f, 0.95f}, {-0.35f, 0.58f, -0.2f, 0.7f, -0.38f, 0.8f, -0.38f, 0.8f}};      // les fissures
    const int nf = enerve ? 4 : (ph == BEBE ? 1 : (ph == ENFANT ? 2 : (ph == ADO ? 3 : (ph == ANCIEN ? 2 : 4)))), ep = max(1, (int)((0.07f + 0.05f * colere) * u));
    for (int c = 0; c < nf; c++) for (int s2 = 0; s2 < 3; s2++) epais(px + (int)(FS[c][s2 * 2] * Wd), yTop + (int)(FS[c][s2 * 2 + 1] * hb), px + (int)(FS[c][s2 * 2 + 2] * Wd), yTop + (int)(FS[c][s2 * 2 + 3] * hb), ep, lave);
  }
  if (ph == ADO) for (int i = -1; i <= 1; i += 2) cv.fillTriangle(px + i * Wd, yTop + 4, px + i * (Wd + (int)(0.22f * u)), yTop - (int)(0.08f * u), px + i * (Wd - (int)(0.2f * u)), yTop, lave);      // ado : épaulettes de métal pointues
  for (int vi = -1; vi <= 1; vi += 2) {      // deux petits conduits sur les épaules : la vapeur
    const int vx = px + vi * (int)(Wd * 0.62f); cv.fillRect(vx - 3, yTop - 4, 6, 5, noir); cv.drawRect(vx - 3, yTop - 4, 6, 5, neon);
    const int np = enerve ? 5 : ((geste == G_CROISE || P.attitude == PLUIE) ? 4 : (ph == BEBE ? 0 : 2));
    for (int k = 0; k < np; k++) { const float q = fmodf(t / (enerve ? 500.0f : 900.0f) + k / (float)np + (vi > 0 ? 0.4f : 0.0f), 1.0f);
      cv.fillCircle(vx + (int)(sinf(q * 6.0f + k) * 3), yTop - 6 - (int)(q * u * (enerve ? 1.3f : 0.9f)), 1 + (int)(q * (enerve ? 5 : 3)), mel565(C(225, 225, 235), C(70, 60, 80), (int)(q * 230))); }
  }
  { const int sy0 = yTop + (int)(hb * 0.5f), ex = (int)(Wd * 0.46f), eo = max(4, (int)((ph == BEBE ? 0.3f : 0.25f) * u)) + ((P.attitude == SURPRIS || P.attitude == PEUR) ? 1 : 0);      // visage : grands yeux bas, au niveau des épaules, qui disent l'humeur
    const int ey = sy0 + (int)(regardY * 2 * e), rg = (int)(regardX * eo * 0.4f), rgy = (int)(regardY * eo * 0.3f), bw = max(2, (int)(0.15f * u));
    const bool dort = (P.attitude == SOMMEIL) || ((t % 3600) < 110);
    const bool tris = (P.attitude == TRISTE || P.attitude == FROID), joie = (P.attitude == CONTENT || P.attitude == CHAUD), peur = (P.attitude == SURPRIS || P.attitude == PEUR);
    for (int s2 = -1; s2 <= 1; s2 += 2) {
      const int cx = px + s2 * ex, ox = cx + s2 * (eo + 1), ix = cx - s2 * (eo + 1);      // ox : côté extérieur, ix : côté du nez
      if (P.attitude == ETOURDI) { cv.fillCircle(cx, ey, eo, blanc); cv.drawLine(cx - eo, ey - eo, cx + eo, ey + eo, noir); cv.drawLine(cx - eo, ey + eo, cx + eo, ey - eo, noir); continue; }
      cv.fillCircle(cx, ey, eo, enerve ? C(255, 240, 150) : blanc); cv.drawCircle(cx, ey, eo, noir);
      if (!dort) {
        const int pr = peur ? max(2, eo / 3) : max(2, (eo * 55) / 100);
        cv.fillCircle(cx + rg, ey + rgy, pr, enerve ? C(210, 20, 10) : C(30, 20, 40)); cv.fillCircle(cx + rg, ey + rgy, max(1, pr / 2), noir);
        cv.fillCircle(cx + rg - pr / 3, ey + rgy - pr / 3, max(1, pr / 3), blanc); cv.drawPixel(cx + rg + pr / 3, ey + rgy + pr / 3, blanc);      // les reflets
      }
      if (dort) { cv.fillRect(cx - eo - 1, ey - eo - 1, eo * 2 + 3, eo + 1, chair); cv.fillRect(cx - eo, ey - eo + 1, eo * 2 + 1, eo, blanc); cv.fillCircle(cx, ey, eo, chair); epais(cx - eo, ey + 1, cx + eo, ey + 1, 2, noir); }      // paupière fermée
      else if (enerve) { cv.fillTriangle(ox, ey - eo - 2, ix, ey - eo - 2, ix, ey + eo / 4, chair); epais(ox, ey - eo - 2, ix, ey + eo / 4, bw, noir); }      // colère : la paupière tombe vers le nez
      else if (tris) { cv.fillTriangle(ox, ey - eo - 2, ix, ey - eo - 2, ox, ey + eo / 4, chair); epais(ix, ey - eo - 5, ox, ey - eo + 1, bw, noir); }      // tristesse : sourcils tombants
      else if (joie) { cv.fillRect(cx - eo - 1, ey + eo / 3, eo * 2 + 3, eo, chair); cv.drawArc(cx, ey + eo / 3, eo, eo + 2, 200, 340, noir); epais(ox, ey - eo - 3, ix, ey - eo - 5, bw, noir); }      // joie : joues remontées
      else if (peur) { epais(ox, ey - eo - 6, ix, ey - eo - 9, bw, noir); }      // peur : sourcils très hauts
      else { cv.fillRect(cx - eo - 1, ey - eo - 1, eo * 2 + 3, max(1, eo / 3), chair); epais(ox, ey - eo - 3, ix, ey - eo - 3, bw, noir); }
    }
    const int my = yTop + (int)(hb * 0.8f), mw = (int)(Wd * 0.5f);
    if (enerve) { cv.fillRect(px - mw, my, mw * 2, max(3, (int)(0.2f * u)), noir); for (int i = 0; i < 4; i++) cv.fillRect(px - mw + 2 + i * (mw / 2), my, max(2, mw / 3), 2, blanc); }
    else if (joie) cv.fillArc(px, my - 2, max(2, mw / 3), max(3, mw / 2), 20, 160, noir);
    else if (tris) cv.drawArc(px, my + 3, max(2, mw / 3), max(3, mw / 2), 200, 340, noir);
    else if (peur || P.attitude == AFFAME) cv.fillCircle(px, my, max(2, mw / 4), noir);
    else cv.drawFastHLine(px - mw / 2, my, mw, noir);
    if (P.attitude == SOMMEIL) { cv.setTextColor(C(220, 220, 255)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("z z", px + Wd - 6, yTop - 16); }
  }
  { const int sy = yTop + (int)(hb * 0.52f), br = max(6, (int)(0.55f * u)), hr = max(5, (int)(0.5f * u));      // TRÈS gros bras, presque plus gros que le corps ; mains énormes : 3 doigts devant, 1 pouce derrière
    const bool haut = enerve || charge || danse;
    for (int s2 = -1; s2 <= 1; s2 += 2) {
      const int sx = px + s2 * (Wd - (int)(0.05f * u)); int hx = sx + s2 * (int)(0.5f * u), hy = min(sy + (int)(1.0f * u), yPied - hr - 1);
      if (haut) { const bool alt = danse && ((int)((t / 300) % 2) == (s2 < 0 ? 0 : 1)); hx = sx + s2 * (int)(0.55f * u); hy = sy - (int)((alt ? 0.1f : 0.65f) * u) + (enerve ? (int)(3 * sinf(t / 55.0f + s2)) : 0); }
      else if (geste == G_CROISE) { hx = px - s2 * (int)(0.45f * u); hy = yTop + (int)(hb * 0.78f); }
      else if (geste == G_GRATTE && s2 > 0) { hx = px + (int)(0.5f * u); hy = yTop + 3; }
      else if (geste == G_POINGS && P.x < -0.55f && s2 < 0) { hx = sx - (int)((0.4f + 0.8f * fabsf(sinf(pg * 12.566f))) * u); hy = sy + (int)(0.2f * u); }      // à l'objet du mur : il cogne
      else if (stomp) hy -= (int)(0.15f * u);
      epais(sx, sy, hx, hy, br + 3, neon); epais(sx, sy, hx, hy, br, chair); epais(sx + s2 * 2, sy + 2, (sx + hx) / 2, (sy + hy) / 2, max(1, br / 6), lave);
      cv.fillCircle(hx - s2 * (int)(hr * 0.75f), hy - (int)(hr * 0.45f), max(3, hr / 2), chair); cv.drawCircle(hx - s2 * (int)(hr * 0.75f), hy - (int)(hr * 0.45f), max(3, hr / 2), neon);      // le pouce, derrière
      cv.fillCircle(hx, hy, hr, chair); cv.drawCircle(hx, hy, hr, neon); cv.drawCircle(hx, hy, hr - 1, neon);      // la paume
      for (int k = -1; k <= 1; k++) { const int fx = hx + k * (int)(hr * 0.62f), fy = hy + (int)(hr * 0.72f), fr = max(3, (int)(hr * 0.4f)); cv.fillCircle(fx, fy, fr, chair); cv.drawCircle(fx, fy, fr, neon); cv.drawPixel(fx, fy - fr / 2, lave); }      // les trois doigts devant
    }
  }
  if (enerve) for (int k = 0; k < 14; k++) {      // il crache de petits pixels carrés vers le haut
    const float q = fmodf(t / 650.0f + k * 0.0714f, 1.0f); const int pxk = px + (int)((((k * 37) % 100) - 50) / 50.0f * Wd * 0.95f + sinf(t / 100.0f + k) * 2), pyk = yTop + 2 - (int)(q * u * 1.8f), sz = max(2, (int)(0.07f * u) + (k % 3 == 0 ? 1 : 0));
    if (q < 0.92f) cv.fillRect(pxk, pyk, sz, sz, mel565(C(255, 235, 100), C(255, 50, 10), (int)(q * 255)));
  }
  if (P.attitude == PLUIE && !modeApercu) for (int i = 0; i < 8; i++) cv.drawLine(20 + (i * 41 + t / 8) % 280, 40 + (i * 29 + t / 5) % 120, 18 + (i * 41 + t / 8) % 280, 48 + (i * 29 + t / 5) % 120, C(130, 170, 255));
  if (charge && !modeApercu) for (int k = 0; k < 6; k++) cv.fillCircle(px + random(-(Wd + 8), Wd + 9), yTop + random(0, hb + 1), 1, C(255, 230, 90));
  if (P.attitude == ETOURDI) { for (int i = 0; i < 3; i++) { float a = t / 150.0f + i * 2.1f; cv.fillCircle(px + (int)(cosf(a) * 24), yTop - 12 + (int)(sinf(a) * 5), 3, C(255, 230, 90)); } }
  if (!modeApercu && millis() - poussiere < 350) { int k = (millis() - poussiere) / 40; for (int s2 = -1; s2 <= 1; s2 += 2) cv.drawCircle(px + s2 * (Wd + k * 2), yPied - 2, 2 + k, C(110, 100, 140)); }
  dessinerChapeau(px, yTop - 4, (int)(Wd * 0.7f));
}

void dessinerObjetEre(int x, int y, int ere, float e) {
  int r = max(4, (int)(9 * e)); uint16_t or_ = C(255, 200, 80), gris = C(170, 175, 190), bleu = C(80, 140, 255);
  switch (ere) {
    case 0: cv.fillEllipse(x, y - r, r, (int)(r * 1.2f), C(200, 110, 60)); cv.fillRect(x - r / 3, y - r * 3, r * 2 / 3, r, C(200, 110, 60)); cv.drawLine(x - r / 3, y - r * 3 + 2, x - r, y - r * 2, C(200, 110, 60)); cv.drawLine(x + r / 3, y - r * 3 + 2, x + r, y - r * 2, C(200, 110, 60)); cv.drawFastHLine(x - r, y - r, r * 2, C(90, 40, 20)); break;   // amphore
    case 1: cv.fillArc(x, y - r / 2, 0, r + 2, 180, 360, gris); cv.fillRect(x - r - 2, y - r / 2, r * 2 + 4, r / 2 + 2, gris); cv.drawFastHLine(x - r + 2, y - r / 2 - 2, r * 2 - 4, C(40, 40, 50)); cv.fillTriangle(x, y - r * 2 - 4, x - 3, y - r - 2, x + 3, y - r - 2, C(220, 40, 40)); break;                  // casque
    case 2: cv.fillRect(x - r, y - r / 2, r * 2, r / 2 + 2, C(120, 70, 40)); cv.drawLine(x, y - r / 2, x + r / 2, y - r * 2, or_); cv.fillTriangle(x + r / 2, y - r * 2, x + r * 2, y - r * 3, x + r * 2, y - r, or_); break;                                                                        // gramophone
    case 3: cv.fillRect(x - r, y - r * 2, r * 2, r * 2, bleu); cv.fillRect(x - r / 2, y - r * 2, r, r * 2 / 3, gris); cv.fillRect(x - r / 2, y - r / 2 - 2, r, r / 2, C(240, 240, 250)); break;                                                                                                       // disquette
    default: cv.fillRoundRect(x - r, y - r * 2, r * 2, r * 2, 3, gris); cv.fillRect(x - r + 3, y - r * 2 + 4, r * 2 - 6, r / 2, C(20, 20, 30)); cv.fillRect(x - r + 4, y - r * 2 + 5, 3, 3, C(255, 60, 60)); cv.fillRect(x + r - 7, y - r * 2 + 5, 3, 3, C(255, 60, 60)); cv.drawLine(x, y - r * 2, x, y - r * 3, gris); cv.fillCircle(x, y - r * 3, 2, C(255, 60, 60)); break;   // robot
  }
}
void dessinerPortail() {        // dessiné au fond de la pièce, avant le personnage
  uint32_t m = millis();
  if (m < portailFin) {
    int sx, sy; float e; ecranSol(PORTAIL_X, PORTAIL_Y, 26, sx, sy, e);
    float ouv = min(1.0f, (m - portailDebut) / 600.0f) * min(1.0f, (portailFin - m) / 600.0f);
    int rx = (int)(20 * ouv * e) + 1, ry = (int)(28 * ouv * e) + 1;
    for (int k = 0; k < 4; k++) { float a = m / 120.0f + k * 1.57f; uint16_t c = (k % 2) ? C(150, 80, 255) : C(0, 230, 255); cv.drawEllipse(sx, sy, max(1, rx - k * 3), max(1, ry - k * 4), c); cv.fillCircle(sx + (int)(cosf(a) * rx), sy + (int)(sinf(a) * ry), 2, C(255, 255, 255)); }
    cv.fillEllipse(sx, sy, max(1, rx - 12), max(1, ry - 16), C(20, 0, 50));
  } else {      // au repos : un anneau discret, un grain qui tourne (peu de dessin)
    int sx, sy; float e; ecranSol(PORTAIL_X, PORTAIL_Y, 26, sx, sy, e);
    const int rx = (int)(14 * e) + 1, ry = (int)(20 * e) + 1; const float a = m / 900.0f;
    cv.drawEllipse(sx, sy, rx, ry, C(70, 56, 130)); cv.drawEllipse(sx, sy, rx - 3, max(1, ry - 4), C(34, 28, 74)); cv.fillCircle(sx + (int)(cosf(a) * rx), sy + (int)(sinf(a) * ry), 1, C(0, 170, 210));
  }
  if (objT.actif) { int sx, sy; float e; ecranSol(objT.x, objT.y, objT.h, sx, sy, e); cv.fillEllipse(sx, sy + (int)(objT.h * e) + 2, (int)(10 * e), 3, C(40, 10, 60)); dessinerObjetEre(sx, sy, objT.ere, e); }
}
void dessinerOeufSavant(int px, int py, float e) {      // son œuf : une fiole de laboratoire qui bouillonne
  uint32_t t = millis(); int dx = (P.ageMin >= 8) ? (((t / 300) % 2) ? 2 : -2) : 0;
  int r = (int)(26 * e); uint16_t verre = C(170, 220, 255), liq = C(80, 255, 140);
  cv.fillEllipse(px + dx, py + r + 2, r + 6, 5, C(40, 10, 60));
  cv.fillCircle(px + dx, py + r / 3, r, C(20, 30, 50)); cv.fillRect(px + dx - r / 3, py - r, r * 2 / 3, r, C(20, 30, 50));
  cv.fillArc(px + dx, py + r / 3, 0, r - 3, 10, 170, liq);
  cv.drawCircle(px + dx, py + r / 3, r, verre); cv.drawRect(px + dx - r / 3, py - r, r * 2 / 3, r - 2, verre);
  cv.fillRect(px + dx - r / 3 - 2, py - r - 7, r * 2 / 3 + 4, 8, C(170, 110, 60));                                   // bouchon
  for (int i = 0; i < 4; i++) { float q = fmodf(t / 900.0f + i * 0.25f, 1.0f); cv.drawCircle(px + dx - 8 + i * 5, py + r - (int)(q * r * 1.2f), 2, C(200, 255, 220)); }   // bulles
  if (P.ageMin >= 6) { cv.drawLine(px + dx - 6, py - 4, px + dx + 2, py + 6, C(255, 255, 255)); cv.drawLine(px + dx + 2, py + 6, px + dx + 10, py - 2, C(255, 255, 255)); }
}
void dessinerSavant(int px, int py, float e) {
  Phase ph = modeApercu ? ADULTE : phase();
  float u = 34.0f * e * tailleAge(); uint32_t t = millis();
  uint16_t neon = FA.couleurAuto ? C(80, 255, 140) : C(FA.r, FA.g, FA.b);
  if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
  uint16_t blouse = C(235, 240, 250), ombreB = C(170, 180, 200), peau = (P.attitude == ENERVE) ? C(255, 150, 130) : C(255, 215, 180), pant = C(40, 40, 70), noir = C(20, 20, 30), cheveux = (ph == ANCIEN || ph == ADULTE) ? C(245, 245, 255) : C(200, 120, 60);
  bool charge = W.charge, enerve = P.attitude == ENERVE, vitre = !modeApercu && contreVitre && millis() < miroirFin;
  bool assis = P.attitude == SOMMEIL, danse = !modeApercu && millis() < finDanse, marche = enMarche && !modeApercu && !assis;
  float pg = progGeste();
  if (geste == G_EUREKA) py -= (int)(10 * e * sinf(pg * 3.14159f));
  if (enerve) px += random(-1, 2);
  bool bebe = (ph == BEBE);
  float tete = bebe ? 0.62f : 0.5f;                          // le bébé a une grosse tête
  int yPied = py + (int)(0.9f * u), hr = (int)(tete * u);
  int yTete = py - (int)(0.55f * u) + (assis ? (int)(0.5f * u) : 0) + (ph == ANCIEN ? (int)(0.08f * u) : 0);
  int yEpaule = yTete + hr - 2, yGenou = yPied - (int)(0.32f * u);
  cv.fillEllipse(px, yPied + 2, (int)(0.8f * u), max(3, (int)(5 * e)), C(40, 10, 60));
  // jambes et chaussures
  float ps = sinf(pasPhase);
  for (int s = -1; s <= 1; s += 2) {
    int lx = px + s * (int)(0.18f * u), up = (marche && ((s < 0) == (ps > 0))) ? (int)(3 * e * fabsf(ps)) : 0;
    if (assis) { cv.fillRect(lx - 3, yPied - 6, (int)(0.45f * u) * s, 5, pant); continue; }
    cv.fillRect(lx - (int)(0.08f * u), yGenou - up, (int)(0.16f * u) + 1, yPied - yGenou, pant);
    cv.fillRoundRect(lx - (int)(0.12f * u) + s * 2, yPied - 4 - up, (int)(0.28f * u), 5, 2, noir);
  }
  // blouse blanche (ouverte sur une chemise de sa couleur)
  int wb = (int)((bebe ? 0.38f : 0.42f) * u), wbas = (int)(0.55f * u), yBas = assis ? yPied - 4 : yGenou + 2;
  cv.fillTriangle(px - wb, yEpaule, px + wb, yEpaule, px - wbas, yBas, blouse); cv.fillTriangle(px + wb, yEpaule, px + wbas, yBas, px - wbas, yBas, blouse);
  cv.fillTriangle(px - (int)(0.12f * u), yEpaule, px + (int)(0.12f * u), yEpaule, px, yBas - (int)(0.2f * u), neon);
  cv.drawLine(px - wb, yEpaule, px - wbas, yBas, ombreB); cv.drawLine(px + wb, yEpaule, px + wbas, yBas, ombreB);
  if (!bebe) { int poX = px + (int)(0.22f * u), poY = yEpaule + (int)(0.3f * u); cv.drawRect(poX - 4, poY, 9, 7, ombreB); cv.drawFastVLine(poX - 2, poY - 4, 5, C(255, 60, 60)); cv.drawFastVLine(poX + 1, poY - 4, 5, C(60, 120, 255)); }   // stylos dans la poche
  // bras et mains (une main tient l'outil du geste)
  int mainR = max(2, (int)(0.1f * u));
  for (int s = -1; s <= 1; s += 2) {
    int sx = px + s * wb, sy = yEpaule + 3;
    int hx = px + s * (int)(0.55f * u), hy = yEpaule + (int)(0.55f * u) + (marche ? (int)(0.1f * u * ps * s) : (int)(2 * sinf(t / 600.0f + s)));
    if (vitre) { hx = px + s * (int)(0.5f * u); hy = yTete; }
    else if (charge || danse || geste == G_EUREKA) { bool haut = danse ? ((int)((t / 300) % 2) == (s < 0 ? 0 : 1)) : true; hx = px + s * (int)(0.55f * u); hy = haut ? yTete - hr : yEpaule + (int)(0.3f * u); }
    else if (enerve) { hx = px + s * (int)(0.6f * u); hy = yEpaule - (int)(0.1f * u) + (int)(3 * sinf(t / 60.0f + s)); }
    else if (s > 0 && geste == G_LOUPE) { hx = px + (int)(0.25f * u); hy = yTete; }
    else if (s > 0 && (geste == G_FIOLE || geste == G_PORTAIL || geste == G_NOTE)) { hx = px + (int)(0.45f * u); hy = yEpaule + (int)(0.3f * u); }
    else if (s < 0 && geste == G_NOTE) { hx = px + (int)(0.1f * u); hy = yEpaule + (int)(0.35f * u) + (int)(2 * sinf(t / 80.0f)); }
    epais(sx, sy, hx, hy, max(3, (int)(0.16f * u)), blouse);
    if (vitre) { int sz = (int)(0.3f * u); cv.fillRect(hx - sz / 2, hy - sz / 2, sz, sz, peau); cv.drawRect(hx - sz / 2 - 2, hy - sz / 2 - 2, sz + 4, sz + 4, C(150, 190, 230)); }
    else cv.fillCircle(hx, hy, mainR, peau);
    if (s > 0) {
      if (geste == G_FIOLE) {                       // il mélange une potion... qui finit en petite explosion
        int fx = hx, fy = hy - mainR - 6; cv.fillCircle(fx, fy + 4, 6, neon); cv.drawCircle(fx, fy + 4, 6, C(200, 230, 255)); cv.drawRect(fx - 2, fy - 6, 5, 7, C(200, 230, 255));
        for (int i = 0; i < 3; i++) { float q = fmodf(t / 400.0f + i * 0.33f, 1.0f); cv.drawCircle(fx - 3 + i * 3, fy - 6 - (int)(q * 14), 1 + (int)(q * 2), neon); }
        if (pg > 0.8f) { int k = (int)((pg - 0.8f) * 120); for (int i = 0; i < 5; i++) cv.fillCircle(fx + (int)(cosf(i * 1.25f) * k), fy - 8 + (int)(sinf(i * 1.25f) * k * 0.6f), 3 + k / 6, C(150, 150, 160)); }
      } else if (geste == G_PORTAIL) { cv.fillRect(hx - 3, hy - 9, 7, 10, C(60, 60, 80)); cv.fillCircle(hx, hy - 6, 2, ((t / 150) % 2) ? C(255, 60, 60) : C(80, 255, 140)); }   // sa télécommande
      else if (geste == G_NOTE) { cv.fillRect(px - (int)(0.05f * u), yEpaule + (int)(0.2f * u), (int)(0.4f * u), (int)(0.45f * u), C(200, 170, 120)); for (int i = 0; i < 3; i++) cv.drawFastHLine(px, yEpaule + (int)(0.3f * u) + i * 4, (int)(0.25f * u), C(60, 60, 80)); }   // bloc-notes
    }
  }
  // la tête
  cv.fillCircle(px, yTete, hr, peau);
  if (enerve) for (int s = -1; s <= 1; s += 2) { float q = fmodf(t / 300.0f, 1.0f); cv.fillCircle(px + s * (hr + 3 + (int)(q * 8)), yTete - (int)(q * 10), 2 + (int)(q * 3), C(240, 240, 250)); }   // fumée par les oreilles
  // les cheveux en pétard : ils poussent avec l'âge, se dressent quand il est branché
  int nbM = bebe ? 1 : (ph == ENFANT ? 4 : 9);
  for (int i = 0; i < nbM; i++) {
    float a = (nbM == 1) ? -1.57f : (-3.14159f + (i + 0.5f) * 3.14159f / nbM);
    if (ph == ANCIEN && fabsf(a + 1.57f) < 0.9f) continue;          // l'ancien est chauve sur le dessus
    float l = hr * ((ph == ENFANT) ? 0.35f : (ph == ADO ? 0.6f : 0.75f)) * (charge ? 1.5f : 1.0f);
    float aa = charge ? (a * 0.35f - 1.57f * 0.65f) : a + 0.15f * sinf(t / 250.0f + i);
    int bx = px + (int)(cosf(a) * hr * 0.85f), by = yTete + (int)(sinf(a) * hr * 0.85f);
    int ex = bx + (int)(cosf(aa) * l), ey = by + (int)(sinf(aa) * l);
    cv.fillTriangle(bx - (int)(sinf(a) * 4), by + (int)(cosf(a) * 4), bx + (int)(sinf(a) * 4), by - (int)(cosf(a) * 4), ex, ey, cheveux);
    if (charge && (t / 90 + i) % 3 == 0) cv.drawLine(ex, ey, ex + random(-5, 6), ey - 6, C(120, 220, 255));                  // étincelles dans les cheveux
  }
  // les yeux, derrière des lunettes rondes (adulte et ancien) ou des lunettes de labo (enfant, ado)
  int ey0 = yTete - hr / 6 + (int)(regardY * 2 * e), ex0 = (int)(hr * 0.42f), lr = max(3, (int)(hr * 0.32f));
  int rg = (int)(regardX * lr * 0.6f);
  bool grosYeux = vitre || geste == G_LOUPE;
  for (int s = -1; s <= 1; s += 2) {
    int cx = px + s * ex0, rr = (grosYeux && (vitre || s > 0)) ? lr * 3 / 2 : lr;
    if (ph == ADULTE || ph == ANCIEN) { cv.fillCircle(cx, ey0, rr, charge ? C(150, 230, 255) : C(235, 245, 255)); cv.drawCircle(cx, ey0, rr, noir); cv.drawCircle(cx, ey0, rr + 1, noir); }
    else if (!bebe) { cv.fillRoundRect(cx - rr, ey0 - rr, rr * 2, rr * 2, 3, C(200, 255, 220)); cv.drawRoundRect(cx - rr, ey0 - rr, rr * 2, rr * 2, 3, neon); }
    if (P.attitude == SOMMEIL || ((t % 3600) < 120)) cv.drawFastHLine(cx - rr / 2, ey0, rr, noir);
    else if (P.attitude == SURPRIS || P.attitude == PEUR) cv.drawCircle(cx, ey0, rr / 2, noir);
    else if (P.attitude == ETOURDI) { cv.drawLine(cx - 3, ey0 - 3, cx + 3, ey0 + 3, noir); cv.drawLine(cx - 3, ey0 + 3, cx + 3, ey0 - 3, noir); }
    else cv.fillCircle(cx + rg, ey0, max(1, rr / 3 + (rr > lr ? 1 : 0)), noir);
  }
  if (ph == ADULTE || ph == ANCIEN) cv.drawFastHLine(px - ex0 + lr, ey0, (ex0 - lr) * 2, noir);
  if (ph == ENFANT || ph == ADO) cv.fillRect(px - ex0 - lr, ey0 - 1, (ex0 + lr) * 2, 2, neon);      // l'élastique des lunettes de labo
  if (bebe) { cv.fillRoundRect(px - hr / 2, yTete - hr + 2, hr, hr / 3, 2, neon); }                  // petites lunettes de labo sur le front
  if (geste == G_LOUPE) { int lx = px + ex0, ly = ey0; cv.drawCircle(lx, ly, lr * 2, C(200, 160, 80)); cv.drawCircle(lx, ly, lr * 2 + 1, C(200, 160, 80)); epais(lx + lr * 2 - 2, ly + lr * 2 - 2, lx + lr * 3, ly + lr * 3, 3, C(140, 90, 50)); }
  // bouche et moustache
  int my = yTete + hr / 2;
  if (ph == ANCIEN) { cv.fillTriangle(px - hr / 2, my - 1, px, my - 4, px, my + 1, cheveux); cv.fillTriangle(px + hr / 2, my - 1, px, my - 4, px, my + 1, cheveux); }
  if (P.attitude == CONTENT || charge || geste == G_EUREKA || danse) cv.fillArc(px, my - 3, max(2, hr / 5), max(3, hr / 3), 20, 160, noir);
  else if (P.attitude == TRISTE) cv.drawArc(px, my + 4, max(2, hr / 5), max(3, hr / 4), 200, 340, noir);
  else if (P.attitude == SURPRIS || P.attitude == PEUR || P.attitude == AFFAME || millis() < finRepas) cv.fillCircle(px, my, max(2, hr / 6), noir);
  else if (enerve) cv.drawLine(px - hr / 4, my + 1, px + hr / 4, my - 1, noir);
  else cv.drawFastHLine(px - hr / 5, my, hr * 2 / 5, noir);
  if (geste == G_EUREKA) { int bx = px, by = yTete - hr - (int)(0.6f * u); cv.fillCircle(bx, by, (int)(0.2f * u), C(255, 240, 120)); cv.fillRect(bx - 3, by + (int)(0.15f * u), 7, 5, C(170, 170, 180)); for (int k = 0; k < 6; k++) { float a = k * 1.047f; cv.drawLine(bx + (int)(cosf(a) * 0.28f * u), by + (int)(sinf(a) * 0.28f * u), bx + (int)(cosf(a) * 0.4f * u), by + (int)(sinf(a) * 0.4f * u), C(255, 240, 120)); } }   // eurêka : une ampoule s'allume
  if (charge) for (int k = 0; k < 2; k++) { int bx = px + (k ? 1 : -1) * (int)(0.6f * u), by = yTete - hr; cv.drawLine(bx, by, bx + 4, by - 8, C(120, 220, 255)); cv.drawLine(bx + 4, by - 8, bx - 2, by - 12, C(120, 220, 255)); cv.drawLine(bx - 2, by - 12, bx + 3, by - 20, C(120, 220, 255)); }   // éclairs : il se recharge
  if (P.attitude == SOMMEIL) { cv.setTextColor(C(220, 220, 255)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("z z", px + hr, yTete - hr - 18); }
  if (P.attitude == PLUIE) { int fx = px + (int)(0.1f * u), fy = yTete - hr - (int)(0.25f * u); cv.fillTriangle(fx - (int)(0.6f * u), fy, fx + (int)(0.6f * u), fy, fx, fy - (int)(0.4f * u), C(200, 220, 240)); cv.drawLine(fx, fy - (int)(0.4f * u), fx, fy - (int)(0.55f * u), C(200, 220, 240));   // un entonnoir en guise de parapluie
    if (!modeApercu) for (int i = 0; i < 8; i++) cv.drawLine(20 + (i * 41 + millis() / 8) % 280, 40 + (i * 29 + millis() / 5) % 120, 18 + (i * 41 + millis() / 8) % 280, 48 + (i * 29 + millis() / 5) % 120, C(130, 170, 255)); }
  if (P.attitude == ETOURDI) { for (int i = 0; i < 3; i++) { float a = millis() / 150.0f + i * 2.1f; cv.fillCircle(px + (int)(cosf(a) * 20), yTete - hr - 8 + (int)(sinf(a) * 5), 3, C(255, 230, 90)); } }
  if (ph != ANCIEN || true) dessinerChapeau(px, yTete - hr + 2, hr);
}

#include "fluide.h"      // 3.1.48 : Nano, le personnage fluide (nanoparticules)
void dessinerOeufDe(int forme, int px, int py, float e) {      // l'œuf d'un personnage, quel qu'il soit
  if (forme == 1) dessinerOeufEnclume(px, py, e); else if (forme == 2) dessinerOeufSavant(px, py, e); else if (forme == 3) dessinerOeufFluide(px, py, e); else dessinerOeuf(px, py, e);
}
void dessinerBulle(int px, int py, float e);
// ---------- Les personnages vus d'en haut (Core2 posé à plat) ----------
void dessinerDessus(int px, int py, float e) {
  Phase ph = phase(); uint32_t t = millis();
  float u = 34.0f * e * tailleAge();
  int ombre = (FA.forme == 0) ? (int)(6 + 10 * P.z) : 3;          // Bulle vole : son ombre est plus loin
  if (FA.forme == 3) { dessinerFluideDessus(px, py, e); return; }      // Nano : un disque de grains qui tournent
  if (FA.forme == 1) {        // Enclume : le dessus du bloc, ses trois évents, ses deux gros poings
    uint16_t neon = FA.couleurAuto ? C(220, 60, 35) : C(FA.r, FA.g, FA.b); if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
    uint16_t mid = (neon >> 1) & 0x7BEF, dark = (neon >> 2) & 0x39E7;
    int Wd = (int)(0.95f * u), Hh = (int)(0.7f * u), fs = (int)(1.1f * u);      // de très gros poings
    cv.fillRoundRect(px - Wd + ombre, py - Hh + ombre, Wd * 2, Hh * 2, 6, C(30, 8, 46));
    float ps = enMarche ? sinf(pasPhase) : 0;
    for (int s = -1; s <= 1; s += 2) { int fy = py + (int)(Hh * 0.9f) + (int)(s * ps * 4 * e); cv.fillRoundRect(px + s * (int)(0.5f * u) - (int)(0.3f * u), fy, (int)(0.6f * u), (int)(0.25f * u), 3, mid); }   // les pieds dépassent devant
    for (int s = -1; s <= 1; s += 2) { int fx = px + s * (Wd + fs / 2 + 2), fy = py + (int)(s * ps * -5 * e) + (P.attitude == ENERVE ? (int)(4 * sinf(t / 60.0f + s)) : 0); cv.fillRoundRect(fx - fs / 2, fy - fs / 2, fs, fs, 5, neon); cv.fillRoundRect(fx - fs / 2 + 2, fy - fs / 2 + 2, fs - 4, fs - 4, 4, mid); for (int k = -1; k <= 1; k++) cv.fillCircle(fx + k * fs / 3, fy - fs / 2 + 1, max(2, fs / 6), neon); cv.fillCircle(fx - s * fs / 2, fy + fs / 4, max(2, fs / 5), neon); }      // 3 doigts devant, le pouce sur le côté
    cv.fillRoundRect(px - Wd, py - Hh, Wd * 2, Hh * 2, 6, mid); cv.drawRoundRect(px - Wd, py - Hh, Wd * 2, Hh * 2, 6, neon);
    if (P.attitude == ENERVE) for (int k = 0; k < 10; k++) { const float q = fmodf(t / 650.0f + k * 0.1f, 1.0f); cv.fillRect(px + (int)((((k * 37) % 100) - 50) / 50.0f * Wd * 0.9f), py - Hh - 2 - (int)(q * u), 3, 3, mel565(C(255, 235, 100), C(255, 50, 10), (int)(q * 255))); }      // pixels crachés
    int n = (ph == BEBE) ? 0 : (ph == ENFANT) ? 1 : (ph == ADO) ? 2 : 3;
    for (int i = 0; i < n; i++) { int vx = px + (int)((i - (n - 1) / 2.0f) * Wd * 0.55f); cv.fillRect(vx - 4, py - 4, 9, 9, dark); cv.drawRect(vx - 4, py - 4, 9, 9, neon); if (W.charge || P.attitude == ENERVE) cv.fillRect(vx - 2, py - 2, 5, 5, P.attitude == ENERVE ? C(255, 140, 40) : C(150, 225, 255)); }
  } else if (FA.forme == 2) {  // le Savant : ses épaules en blouse blanche et sa tête hérissée de cheveux blancs
    int hr = (int)(0.5f * u);
    cv.fillEllipse(px + ombre, py + ombre + hr / 2, (int)(0.7f * u), (int)(0.4f * u), C(30, 8, 46));
    cv.fillEllipse(px, py + hr / 2, (int)(0.7f * u), (int)(0.38f * u), C(235, 240, 250));
    float ps = enMarche ? sinf(pasPhase) : 0;
    for (int s = -1; s <= 1; s += 2) cv.fillCircle(px + s * (int)(0.75f * u), py + hr / 2 + (int)(s * ps * 4 * e), max(2, (int)(0.12f * u)), C(255, 215, 180));
    uint16_t ch = (ph == ADULTE || ph == ANCIEN) ? C(245, 245, 255) : C(200, 120, 60);
    int nb = ph == BEBE ? 1 : (ph == ENFANT ? 5 : 12);
    for (int i = 0; i < nb; i++) { float a = i * 6.283f / nb + 0.1f * sinf(t / 300.0f + i); float l = hr * (W.charge ? 1.0f : 0.6f); cv.fillTriangle(px + (int)(cosf(a + 0.3f) * hr * 0.7f), py + (int)(sinf(a + 0.3f) * hr * 0.7f), px + (int)(cosf(a - 0.3f) * hr * 0.7f), py + (int)(sinf(a - 0.3f) * hr * 0.7f), px + (int)(cosf(a) * (hr + l)), py + (int)(sinf(a) * (hr + l)), ch); }
    cv.fillCircle(px, py, hr, ph == ANCIEN ? C(255, 220, 190) : C(255, 215, 180));
    if (ph != ANCIEN && ph != BEBE) cv.fillCircle(px, py, hr * 2 / 3, ch);
    cv.drawLine(px - hr / 2, py + hr - 2, px + hr / 2, py + hr - 2, C(20, 20, 30));          // le bord de ses lunettes, côté visage
  } else {                     // Bulle : le dessus de sa coque, ses oreillettes et son antenne
    Phase p2 = ph; uint16_t neon = FA.couleurAuto ? ((p2 == BEBE) ? C(255, 80, 200) : (p2 == ENFANT) ? C(255, 170, 40) : (p2 == ADO) ? C(0, 220, 255) : (p2 == ADULTE) ? C(80, 255, 140) : C(190, 120, 255)) : C(FA.r, FA.g, FA.b);
    if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
    int r = (int)(34 * e * tailleAge());
    cv.fillRoundRect(px - r + ombre, py - r + ombre, r * 2, r * 2, r / 2, C(30, 8, 46));
    cv.fillRoundRect(px - r - 5, py - r / 3, 7, r * 2 / 3, 2, neon); cv.fillRoundRect(px + r - 2, py - r / 3, 7, r * 2 / 3, 2, neon);
    cv.fillRoundRect(px - r, py - r, r * 2, r * 2, r / 2, neon); cv.fillRoundRect(px - r + 4, py - r + 4, r * 2 - 8, r * 2 - 8, r / 2, C(20, 20, 44));
    cv.fillRect(px - r + 6, py + r - 8, r * 2 - 12, 4, C(80, 80, 140));                       // le haut de son écran-visage, côté avant
    cv.fillCircle(px, py, max(2, r / 6), ((t / 500) % 2) ? C(255, 40, 170) : neon);           // l'antenne, vue d'en haut
  }
}
void dessinerPersonnage(int px, int py, float e) {
  if (vue == 1 && !modeApercu && phase() != OEUF) { dessinerDessus(px, py, e); return; }
  if (phase() == OEUF && !modeApercu) { if (FA.forme == 1) dessinerOeufEnclume(px, py, e); else if (FA.forme == 2) dessinerOeufSavant(px, py, e); else if (FA.forme == 3) dessinerOeufFluide(px, py, e); else dessinerOeuf(px, py, e); }
  else if (FA.forme == 1) dessinerEnclume(px, py, e);
  else if (FA.forme == 2) dessinerSavant(px, py, e);
  else if (FA.forme == 3) dessinerFluide(px, py, e);
  else dessinerBulle(px, py, e);
}

void dessinerBulle(int px, int py, float e) {
  Phase ph = modeApercu ? ADULTE : phase();
  float taille = (ph == BEBE) ? 0.6f : (ph == ENFANT) ? 0.8f : (ph == ADO) ? 0.95f : (ph == ADULTE) ? 1.1f : 1.0f;
  int r = (int)(34 * e * taille);
  uint16_t neon = FA.couleurAuto ? ((ph == BEBE) ? C(255, 80, 200) : (ph == ENFANT) ? C(255, 170, 40) : (ph == ADO) ? C(0, 220, 255) : (ph == ADULTE) ? C(80, 255, 140) : C(190, 120, 255)) : C(FA.r, FA.g, FA.b);
  if (FA.humeurCouleur) neon = couleurHumeur(P.attitude, neon);
  uint32_t t = millis();
  float respire = 1.0f + 0.04f * sinf(t / 600.0f);
  float ecrase = (P.attitude == ETOURDI) ? 0.85f + 0.15f * sinf(t / 90.0f) : 1.0f;
  ecrase *= constrain(1.0f - 0.7f * sqY + 0.3f * sqX, 0.45f, 1.3f);      // il s'écrase en ressort au moment du choc
  if (geste == G_ETIRE) ecrase *= 1.0f + 0.2f * sinf(progGeste() * 3.14159f);
  float largeur = constrain(1.0f + 0.5f * sqY - 0.6f * sqX, 0.7f, 1.4f);
  int rx = (int)(r * respire * largeur), ry = (int)(r * 0.92f * ecrase);
  int coin = max(4, r / 3);
  cv.fillEllipse(px, py + ry + 2, rx, (int)(7 * e), C(40, 10, 60));              // ombre lumineuse
  cv.fillEllipse(px, py + ry + 2, rx - 6, (int)(4 * e), C(90, 20, 120));
  int ah = max(6, (int)(r * 0.5f));                                               // antenne qui clignote
  cv.drawLine(px, py - ry, px, py - ry - ah, neon);
  cv.fillCircle(px, py - ry - ah, max(2, r / 9), ((t / 500) % 2) ? C(255, 40, 170) : neon);
  cv.fillRoundRect(px - rx - 5, py - ry / 3, 7, max(8, ry / 2), 2, neon); cv.fillRoundRect(px + rx - 2, py - ry / 3, 7, max(8, ry / 2), 2, neon);   // oreillettes
  cv.fillRoundRect(px - rx / 2 - r / 5, py + ry - 3, r / 2, max(5, r / 5), 2, neon); cv.fillRoundRect(px + rx / 2 - r / 5, py + ry - 3, r / 2, max(5, r / 5), 2, neon);   // pieds
  cv.fillRoundRect(px - rx, py - ry, rx * 2, ry * 2, coin, neon);                // coque néon
  cv.fillRoundRect(px - rx + 3, py - ry + 3, rx * 2 - 6, ry * 2 - 6, coin, C(12, 12, 30));   // écran du visage
  // visage
  int yeuY = py - ry / 6 + (int)(regardY * 3 * e), ecart = rx / 2;
  bool clignote = (t % 3500) < 130;
  int ouvert = max(2, (int)(r * 0.17f));
  uint16_t pale = C(120, 120, 170);
  switch (P.attitude) {
    case SOMMEIL:
      cv.drawFastHLine(px - ecart - ouvert, yeuY, ouvert * 2, pale); cv.drawFastHLine(px + ecart - ouvert, yeuY, ouvert * 2, pale);
      cv.setTextColor(C(220, 220, 255)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("z z", px + rx / 2, py - ry - 10);
      break;
    case SURPRIS: case PEUR:
      cv.drawCircle(px - ecart, yeuY, ouvert + 3, neon); cv.drawCircle(px + ecart, yeuY, ouvert + 3, neon);
      cv.fillCircle(px - ecart, yeuY, 2, C(255, 255, 255)); cv.fillCircle(px + ecart, yeuY, 2, C(255, 255, 255));
      break;
    case ENERVE:
      cv.fillRoundRect(px - ecart - ouvert, yeuY - 1, ouvert * 2, ouvert + 2, 2, neon); cv.fillRoundRect(px + ecart - ouvert, yeuY - 1, ouvert * 2, ouvert + 2, 2, neon);
      epais(px - ecart - ouvert - 3, yeuY - ouvert - 5, px - ecart + ouvert + 2, yeuY - 3, 3, neon); epais(px + ecart + ouvert + 3, yeuY - ouvert - 5, px + ecart - ouvert - 2, yeuY - 3, 3, neon);
      break;
    case ETOURDI:
      cv.drawLine(px - ecart - 5, yeuY - 5, px - ecart + 5, yeuY + 5, neon); cv.drawLine(px - ecart - 5, yeuY + 5, px - ecart + 5, yeuY - 5, neon);
      cv.drawLine(px + ecart - 5, yeuY - 5, px + ecart + 5, yeuY + 5, neon); cv.drawLine(px + ecart - 5, yeuY + 5, px + ecart + 5, yeuY - 5, neon);
      break;
    default:
      if (W.charge && P.attitude != SURPRIS) {   // yeux heureux en ^ ^
        cv.drawLine(px - ecart - ouvert, yeuY + 3, px - ecart, yeuY - 3, neon); cv.drawLine(px - ecart, yeuY - 3, px - ecart + ouvert, yeuY + 3, neon);
        cv.drawLine(px + ecart - ouvert, yeuY + 3, px + ecart, yeuY - 3, neon); cv.drawLine(px + ecart, yeuY - 3, px + ecart + ouvert, yeuY + 3, neon);
      } else if (clignote || geste == G_BAILLE) { cv.drawFastHLine(px - ecart - ouvert, yeuY, ouvert * 2, neon); cv.drawFastHLine(px + ecart - ouvert, yeuY, ouvert * 2, neon); }
      else {
        int big = (P.attitude == ECOUTE) ? ouvert + 2 : ouvert;
        int reg = ((geste == G_REGARDE) ? (int)(ouvert * 0.9f * sinf((t - debutGeste) / 330.0f)) : 0) + (int)(regardX * ouvert * 0.9f);
        cv.fillRoundRect(px - ecart + reg - big, yeuY - big, big * 2, big * 2 + 3, 2, neon); cv.fillRoundRect(px + ecart + reg - big, yeuY - big, big * 2, big * 2 + 3, 2, neon);
        cv.fillRect(px - ecart - 1 + reg, yeuY - 2, 3, 3, C(255, 255, 255)); cv.fillRect(px + ecart - 1 + reg, yeuY - 2, 3, 3, C(255, 255, 255));
      }
  }
  int boucheY = py + ry / 3;
  if (geste == G_BAILLE) { int bo = 3 + (int)(6 * sinf(progGeste() * 3.14159f)); cv.fillEllipse(px, boucheY + 2, 6, bo, neon); }
  else if (millis() < finRepas) {   // il mange
    cv.fillEllipse(px, boucheY + 2, 7, 3 + ((t / 150) % 2) * 4, neon);
  } else switch (P.attitude) {
    case CONTENT: cv.fillArc(px, boucheY - 4, 6, 12, 20, 160, neon); break;
    case TRISTE: cv.fillArc(px, boucheY + 8, 6, 11, 200, 340, neon); break;
    case AFFAME: cv.fillEllipse(px, boucheY + 2, 7, 6, neon); cv.fillEllipse(px, boucheY + 4, 3, 2, C(255, 40, 170)); break;
    case SURPRIS: case PEUR: cv.fillEllipse(px, boucheY + 2, 5, 7, neon); break;
    case SOMMEIL: cv.drawFastHLine(px - 5, boucheY, 10, pale); break;
    case ENERVE: for (int i = 0; i < 4; i++) cv.drawLine(px - 10 + i * 5, boucheY + ((i % 2) ? 1 : 5), px - 5 + i * 5, boucheY + ((i % 2) ? 5 : 1), neon); break;
    default: if (W.charge) cv.fillArc(px, boucheY - 4, 6, 12, 20, 160, neon); else cv.fillArc(px, boucheY - 2, 5, 9, 40, 140, neon);
  }
  if (geste == G_CACHE) { cv.fillRoundRect(px - ecart - ouvert - 5, yeuY - ouvert - 4, ouvert * 2 + 10, ouvert * 2 + 10, 4, neon); cv.fillRoundRect(px + ecart - ouvert - 5, yeuY - ouvert - 4, ouvert * 2 + 10, ouvert * 2 + 10, 4, neon); }   // il se cache les yeux
  if (P.attitude == FROID) { cv.fillRect(px - rx, py + ry / 2, rx * 2, 7, C(230, 70, 70)); cv.fillRect(px + rx / 2, py + ry / 2, 7, 18, C(230, 70, 70)); }
  if (P.attitude == CHAUD) { cv.fillRect(px - ecart - ouvert - 3, yeuY - 4, ecart * 2 + ouvert * 2 + 6, 9, C(255, 40, 170)); cv.drawFastHLine(px - ecart - ouvert - 3, yeuY - 3, ecart * 2 + ouvert * 2 + 6, C(255, 255, 255)); }
  if (P.attitude == PLUIE) { cv.fillArc(px, py - ry - 18, 0, 36, 180, 360, C(230, 190, 60)); cv.drawLine(px, py - ry - 18, px, py - ry + 4, C(120, 120, 120));
    if (!modeApercu) for (int i = 0; i < 8; i++) cv.drawLine(20 + (i * 41 + millis() / 8) % 280, 40 + (i * 29 + millis() / 5) % 120, 18 + (i * 41 + millis() / 8) % 280, 48 + (i * 29 + millis() / 5) % 120, C(130, 170, 255));
    if (!modeApercu && W.codeMeteo >= 95 && (millis() % 5000) < 160) { cv.drawLine(250, 20, 238, 60, C(255, 255, 200)); cv.drawLine(238, 60, 252, 62, C(255, 255, 200)); cv.drawLine(252, 62, 240, 104, C(255, 255, 200)); } }   // orage : un éclair de temps en temps
  if (!modeApercu && P.attitude == FROID && W.codeMeteo >= 71 && W.codeMeteo <= 86) { for (int i = 0; i < 10; i++) cv.fillCircle(20 + (i * 37 + (int)(8 * sinf(millis() / 700.0f + i))) % 280, 30 + (i * 23 + millis() / 30) % 140, 2, C(240, 245, 255)); }   // neige
  if (P.attitude == ETOURDI) { for (int i = 0; i < 3; i++) { float a = millis() / 150.0f + i * 2.1f; cv.fillCircle(px + (int)(cosf(a) * 22), py - ry - 10 + (int)(sinf(a) * 5), 3, C(255, 230, 90)); } }
  dessinerChapeau(px, py - ry, rx);
  if (P.attitude == ENERVE) jetsEnergie(px, py - ry - ah, r * 0.9f, 2, r * 0.5f);   // l'énergie jaillit vers le haut
}

void dessinerBarre() {
  // boutons du bas : Nourrir | Gravité | Réglages
  cv.fillRect(0, 200, 320, 40, C(8, 8, 20)); cv.drawFastHLine(0, 200, 320, C(255, 40, 170));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center);
  const char* lib[3] = {"Nourrir", "Gravité", "Menu"};
  for (int i = 0; i < 3; i++) {
    int bx = 4 + i * 106;
    if (i == 1) {      // bouton coupé en deux : la gravité à gauche, le personnage à droite
      cv.fillRoundRect(bx, 204, 50, 32, 8, C(18, 20, 44)); cv.drawRoundRect(bx, 204, 50, 32, 8, C(0, 230, 255));
      cv.fillRoundRect(bx + 52, 204, 50, 32, 8, C(34, 20, 56)); cv.drawRoundRect(bx + 52, 204, 50, 32, 8, C(255, 40, 170));
      cv.setTextColor(C(240, 240, 255)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Gravité", bx + 25, 213);
      cv.fillCircle(bx + 25, 228, 4, W.gravite ? C(80, 255, 140) : C(255, 70, 90));
      cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("Perso", bx + 77, 220); continue;
    }
    cv.fillRoundRect(bx, 204, 102, 32, 8, C(18, 20, 44)); cv.drawRoundRect(bx, 204, 102, 32, 8, C(0, 230, 255));
    cv.setTextColor(C(240, 240, 255)); cv.drawString(lib[i], bx + 51, 220);
  }
  cv.setTextDatum(top_left);
}

void dessinerInfos() {
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(220, 225, 255));
  String h = String(NOMS_PHASES[phase()]); if (h.startsWith("Œ")) h = "Oeuf";
  if (phase() != OEUF) h = R.nom + " · " + h;
  cv.setTextDatum(top_left); cv.drawString(h, 4, 3);
  // jauges simples
  int x = 4, y = 18;
  auto jauge = [&](const char* nom, float v, uint16_t c) { cv.setTextColor(C(180, 185, 220)); cv.drawString(nom, x, y); cv.fillRect(x + 50, y + 2, 50, 7, C(50, 50, 80)); cv.fillRect(x + 50, y + 2, (int)(v / 2), 7, c); y += 12; };
  if (phase() != OEUF) { jauge("Faim", P.faim, C(240, 140, 80)); jauge("Joie", P.joie, C(250, 220, 90)); jauge("Énergie", P.energie, C(90, 200, 255)); }
  // icônes d'état en haut à droite (texte)
  cv.setTextDatum(top_right); int ry = 3;
  {   // la batterie est toujours affichée
    int bx = 292, by = ry; uint16_t cb = (W.batterie < 15 && !brancheUsb) ? C(255, 110, 110) : C(190, 240, 190), jaune = C(255, 230, 60);
    cv.drawRect(bx, by, 22, 11, cb); cv.fillRect(bx + 22, by + 3, 2, 5, cb);
    cv.fillRect(bx + 2, by + 2, (int)(18 * constrain(W.batterie, 0, 100) / 100.0f), 7, cb);
    if (W.charge) { cv.fillTriangle(bx + 12, by + 1, bx + 7, by + 6, bx + 12, by + 6, jaune); cv.fillTriangle(bx + 10, by + 5, bx + 15, by + 5, bx + 10, by + 10, jaune); }
    cv.setTextColor(cb); cv.drawString(String(W.batterie) + " %", 288, ry); ry += 14;
    if (W.charge) { cv.setTextColor(jaune); cv.drawString("En charge", 316, ry); ry += 14; }
  }
  if (R.actif[M_WIFI]) { cv.setTextColor(W.wifiOk ? C(190, 240, 190) : C(255, 160, 120)); cv.drawString(modeAcces ? "Réseau du Core2" : (W.wifiOk ? "Wi-Fi " + String(W.rssi) + " dBm" : (wifiCoupe ? String("Wi-Fi en veille") : String("Pas de Wi-Fi"))), 316, ry); ry += 14; }
  if (R.actif[M_METEO] && W.meteoValide) { cv.setTextColor(C(200, 220, 255)); cv.drawString(String((int)W.temperature) + " °C", 316, ry); ry += 14; }
  cv.setTextDatum(top_left);
  // bulle de message (frigo)
  if (R.actif[M_MESSAGES] && W.message.length() && (W.finMessage == 0 || millis() < W.finMessage)) {
    cv.fillRoundRect(30, 150, 260, 44, 10, C(250, 248, 230)); cv.drawRoundRect(30, 150, 260, 44, 10, C(120, 100, 60));
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(40, 30, 20)); cv.setTextDatum(middle_center);
    cv.drawString(W.message.substring(0, 36), 160, 172); cv.setTextDatum(top_left);
  } else if (parole.length() && millis() < finParole && page == 0) {
    cv.fillRoundRect(16, 160, 288, 30, 12, C(225, 245, 255)); cv.drawRoundRect(16, 160, 288, 30, 12, C(0, 150, 200));
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(20, 40, 70)); cv.setTextDatum(middle_center);
    cv.drawString(parole.substring(0, 34), 160, 175); cv.setTextDatum(top_left);
  }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center);
  if (W.batterie < 15 && !brancheUsb) { cv.setTextColor(C(255, 110, 110)); cv.drawString("Pile faible : branche-moi", 160, 3); }
  else if (versionDispo.length()) { cv.setTextColor(C(120, 255, 150)); cv.drawString("Mise à jour " + versionDispo + " : Réglages > Mise à jour", 160, 3); }
  else if (R.actif[M_HEURE] && W.heureValide) { struct tm th; if (getLocalTime(&th, 0)) { char hb[8]; snprintf(hb, sizeof(hb), "%02d:%02d", th.tm_hour, th.tm_min); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(0, 230, 255)); cv.drawString(hb, 160, 2); cv.setFont(&fonts::lgfxJapanGothic_12); } }
  cv.setTextDatum(top_left);
  if (infoDemarrage.length() && millis() - debutDemarrage < 12000) {
    cv.fillRoundRect(10, 92, 300, 38, 8, infoDemarrage.startsWith("Mis à jour") ? C(30, 110, 60) : C(120, 40, 40)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_center);
    cv.drawString(infoDemarrage.substring(0, 48), 160, 111); cv.setTextDatum(top_left);
  }
}

// ---------- Envoi de l'image par zones modifiees + mesure par ecran (3.1.31) ----------
// Avant : chaque image renvoyait TOUT l'ecran (320 x 240 x 2 octets = 153 600 octets, environ 31 ms de bus a 40 MHz), meme quand presque rien ne change.
// Maintenant : l'image precedente est gardee en PSRAM ; l'ecran est coupe en tuiles de 40 x 16 pixels ; seules les tuiles modifiees sont envoyees (rien du tout si rien n'a change).
// Quand l'ecran change presque entierement (plus de 75 % des tuiles), on envoie tout et on ne compare plus pendant 6 images (comparer ne rapporterait rien).
// Filet de securite : une rangee de tuiles est renvoyee de force toutes les 4 images (tout l'ecran toutes les 60 images), pour effacer tout reste eventuel.
static uint8_t* imgPrec = nullptr;
static bool imgPrecOk = false, imgEssaiAlloc = false, imgPousse = false;
static uint8_t imgPlein = 0, imgRotation = 0;
static uint16_t imgPct = 100;      // part de l'ecran envoyee a la derniere image (en %)
static uint32_t imgUs = 0;         // duree (comparaison + envoi) de la derniere image, en microsecondes
static int imgPageVue = -1;
// 3.1.76 : le bouton Menu, toujours dans le coin en haut à droite : un appui ramène à l'accueil (zone tactile 56 x 30)
static bool boutonMenuPage(int p) { return p == 1 || (p >= 5 && p <= 30 && p != 31 && p != 32 && p != 33 && p != 41) || (p >= 34 && p <= 40) || (p >= 44 && p <= 50); }
static void dessinerBoutonMenu() {
  cv.fillRoundRect(266, 1, 52, 20, 7, C(70, 50, 100)); cv.drawRoundRect(266, 1, 52, 20, 7, C(190, 170, 255));
  cv.fillRect(272, 7, 10, 2, C(255, 255, 255)); cv.fillRect(272, 11, 10, 2, C(255, 255, 255)); cv.fillRect(272, 15, 10, 2, C(255, 255, 255));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Menu", 300, 11); cv.setTextDatum(top_left);
}
static void invaliderImage() { imgPrecOk = false; }      // a appeler quand quelque chose a dessine directement sur l'ecran, hors de pousser()
static void pousser() {
  if (boutonMenuPage(page) && !veille) dessinerBoutonMenu();
  const uint32_t t0 = micros();
  imgPousse = true;
  uint8_t* cur = (uint8_t*)cv.getBuffer();
  const int bpp = cv.getColorDepth() >> 3;
  if (!cur || bpp < 1 || cv.width() != 320 || cv.height() != 240) { cv.pushSprite(0, 0); imgPct = 100; imgUs = micros() - t0; return; }
  const size_t pitch = (size_t)320 * bpp;
  if (!imgPrec && !imgEssaiAlloc) { imgEssaiAlloc = true; imgPrec = (uint8_t*)heap_caps_malloc(pitch * 240, MALLOC_CAP_SPIRAM); }
  if (page != imgPageVue) { imgPageVue = page; imgPrecOk = false; imgPlein = 0; }      // autre ecran : on repart d'une image complete
  if (!imgPrec || !imgPrecOk || imgPlein) {
    if (imgPlein) imgPlein--;
    cv.pushSprite(0, 0);
    if (imgPrec && !imgPlein) { memcpy(imgPrec, cur, pitch * 240); imgPrecOk = true; } else imgPrecOk = false;
    imgPct = 100; imgUs = micros() - t0; return;
  }
  const int TXP = 40, TYP = 16, NC = 8, NR = 15;
  const size_t tb = (size_t)TXP * bpp;
  uint8_t masque[NR]; int nT = 0;
  imgRotation++;
  const int forcee = (imgRotation & 3) == 0 ? (int)((imgRotation >> 2) % NR) : -1;
  for (int r = 0; r < NR; r++) {
    masque[r] = 0;
    for (int c = 0; c < NC; c++) {
      const size_t off = (size_t)r * TYP * pitch + (size_t)c * tb;
      const uint8_t* a = cur + off; uint8_t* b = imgPrec + off;
      bool diff = (r == forcee);
      if (!diff) for (int j = 0; j < TYP; j++) if (memcmp(a + (size_t)j * pitch, b + (size_t)j * pitch, tb)) { diff = true; break; }
      if (diff) { for (int j = 0; j < TYP; j++) memcpy(b + (size_t)j * pitch, a + (size_t)j * pitch, tb); masque[r] |= (uint8_t)(1u << c); nT++; }
    }
  }
  imgPct = (uint16_t)(nT * 100 / (NC * NR));
  if (nT == 0) { imgUs = micros() - t0; return; }
  if (nT * 4 > NC * NR * 3) { imgPlein = 6; imgPrecOk = false; cv.pushSprite(0, 0); imgUs = micros() - t0; return; }
  M5.Display.startWrite();
  for (int r = 0; r < NR;) {
    int r2 = r; while (r2 + 1 < NR && masque[r2 + 1] == masque[r]) r2++;      // rangees voisines identiques : un seul rectangle plus haut
    const uint8_t mk = masque[r];
    for (int c = 0; c < NC;) {
      if (!(mk & (1u << c))) { c++; continue; }
      int c1 = c; while (c1 + 1 < NC && (mk & (1u << (c1 + 1)))) c1++;
      M5.Display.setClipRect(c * TXP, r * TYP, (c1 - c + 1) * TXP, (r2 - r + 1) * TYP);
      cv.pushSprite(0, 0);
      c = c1 + 1;
    }
    r = r2 + 1;
  }
  M5.Display.clearClipRect(); M5.Display.endWrite();
  imgUs = micros() - t0;
}
// Mesure par ecran (hors mode Corbeaux, qui a ses propres compteurs) : lue dans /api/etat et /api/test (champs ecran*, ecrans)
struct EcranStat { float ms, msEnvoi, ecart; uint16_t pire, pireCourant, pct; uint32_t dernier, n; };
static EcranStat ST[40];
static const char* NOMS_ECRAN[36] = {"Accueil", "Reglages", "Wi-Fi : liste", "Wi-Fi : mot de passe", "Wi-Fi : connexion", "Materiel", "Menu", "Radar Wi-Fi", "Analyseur", "Detection",
  "Meteo", "Horloge", "Niveau", "Sonometre", "Lampe", "Apparence", "Reactions", "Caracteres", "Couleurs d'humeur", "Corps",
  "Menu jeux", "Jeu Attraper", "Jeu Memoire", "Jeu Pierre-feuille-ciseaux", "Menu perso", "Exercices du cerveau", "Exercice : calcul rapide", "Exercice : memoire des chiffres", "Exercice : deux coups avant", "Exercice : couleurs pieges",
  "Exercice : reflexes", "Matinale", "Corbeaux", "Dex des yeux", "Recevoir une mise a jour", "Mise a jour automatique"};
static const char* nomEcran(int p) { return (p >= 0 && p < 36) ? NOMS_ECRAN[p] : "?"; }
static void compterEcran(int p, uint32_t us) {
  if (p < 0 || p >= 40) return;
  EcranStat& s = ST[p]; const uint32_t now = millis(); const uint32_t ecart = now - s.dernier; s.dernier = now;
  const float ms = us / 1000.0f, env = imgUs / 1000.0f;
  if (s.n == 0 || ecart > 1500) { s.ms = ms; s.msEnvoi = env; s.pct = imgPct; s.ecart = 0; }
  else { s.ms += (ms - s.ms) * 0.1f; s.msEnvoi += (env - s.msEnvoi) * 0.1f; s.pct = (uint16_t)((int)s.pct + ((int)imgPct - (int)s.pct) / 8); s.ecart = (s.ecart == 0) ? (float)ecart : s.ecart + ((float)ecart - s.ecart) * 0.1f; }
  if ((uint16_t)ms > s.pireCourant) s.pireCourant = (uint16_t)ms;
  if ((++s.n % 100) == 0) { s.pire = s.pireCourant; s.pireCourant = 0; }
}
void pousserAccueil() {          // en hauteur, l'image tourne avec l'écran
  if (rotEcran == 0) { pousser(); return; }
  invaliderImage();      // image tournee : envoyee directement a l'ecran, la copie gardee n'est plus la bonne
  M5.Display.fillRect(0, 0, 70, 240, TFT_BLACK); M5.Display.fillRect(250, 0, 70, 240, TFT_BLACK);
  cv.pushRotateZoom(&M5.Display, 160, 120, (float)rotEcran, 0.75f, 0.75f);
}
static void sonInterrupteur() { uint8_t ck = pr::consommerClic(); if (ck && !veille && R.actif[M_SON]) bip(ck == 1 ? 1500 : 900, 16); }      // le clic de l'interrupteur
void changerPerso(int n) {      // passe à un autre personnage : la vie de l'ancien est rangée dans PS, celle du nouveau est reprise
  n = ((n % NB_PERSOS) + NB_PERSOS) % NB_PERSOS; if (n == R.perso || !arrive(n)) return;
  PSL[R.perso] = P; R.perso = n; P = PSL[n];
  P.attitude = NORMALE; P.finAttitude = 0; P.porte = false; P.vx = P.vy = 0; geste = G_AUCUN; parole = ""; finParole = 0;
  miroirFin = 0; murFin = 0; phasePrecVie = -1; prochainGeste = millis() + 8000;
  sauverPerso();
}
void renaissance(int c) {      // un personnage s'éteint : sa vie repart de zéro et il ressort comme un œuf du portail du Savant ; ses souvenirs restent dans le journal (plusieurs peuvent renaître en même temps)
  const bool suit = (c == R.perso);
  noterJournal(c, String(FI[c].nom) + " s'éteint, content. Il renaît !");
  noterJournal(c, String("Dernier souvenir : ") + histLigne(c, 5));
  { Perso& q = suit ? P : PSL[c]; q.ageMin = 0; q.faim = 20; q.joie = 70; q.energie = 80; q.attitude = NORMALE; q.finAttitude = 0; }
  sauverPerso(); CF[c].etat = CF_ABS;
  const bool vue2 = suit || (R.perso == 2 && !cafe && page == 0);
  if (suit) { cafe = false; if (c != 2) changerPerso(2); page = 0; objT.actif = false; }      // on voit la renaissance dans le laboratoire
  renaisT[c] = millis(); renaisSorte[c] = suit ? 0 : 3; portailDebut = renaisT[c]; portailFin = renaisT[c] + 7500;
  if (vue2) dire("Un œuf sort du portail !", 4500); if (!veille) jouer(S_RENAIS);
}
void arrivee(int c, int sorte) {      // un personnage arrive pour la première fois : Enclume par le portail du temps, Nano par un accident de laboratoire
  arrMasque |= (1 << c); prefs.putInt("arr", arrMasque);
  { Perso& q = (c == R.perso) ? P : PSL[c]; q.ageMin = 15; q.faim = 20; q.joie = 70; q.energie = 80; }
  if (sorte == 1) { noterJournal(c, String(FI[c].nom) + " arrive par le portail du temps ! On l'installe dans la forge."); }
  else { noterJournal(c, "Accident de labo : une fiole explose... et Nano, le liquide, prend vie !"); }
  sauverPerso(); CF[c].etat = CF_ABS;
  const bool suit = (page == 0 && !cafe);
  if (suit && R.perso != 2) changerPerso(2);
  renaisT[c] = millis(); renaisSorte[c] = sorte; if (sorte == 1) { portailDebut = renaisT[c]; portailFin = renaisT[c] + 7500; } else { vibrer(300); }
  if (suit) dire(sorte == 1 ? "Un nouveau vient du portail du temps !" : "Oups ! Une fiole a explosé... c'est vivant !", 5000);
  if (!veille) jouer(sorte == 1 ? S_PORTAIL : S_TRANSFORME);
}
void arriveesTick() {      // les arrivées suivent l'âge du Savant : Enclume quand il devient ado, Nano quand il est adulte
  static uint32_t d = 0; if (millis() - d < 2000) return; d = millis();
  if (!arrive(2) || enRenaissance(1) || enRenaissance(3)) return;
  const uint32_t a = (R.perso == 2) ? P.ageMin : PSL[2].ageMin;
  if (!arrive(1) && a >= FIN_PHASE_MIN[2]) arrivee(1, 1);
  else if (!arrive(3) && a >= FIN_PHASE_MIN[3]) arrivee(3, 2);
}
void arriveesCharger() {      // nouvelle partie : Bulle et le Savant seuls ; partie en cours : tous sont là et le journal raconte l'origine
  if (prefs.isKey("arr")) arrMasque = prefs.getInt("arr", 15);
  else if (prefs.isKey("perso") || prefs.isKey("pa0")) { arrMasque = 15; prefs.putInt("arr", 15); noterJournal(2, "Au début, le Savant est arrivé au labo avec Bulle, le robot déjà là."); noterJournal(1, "Enclume est venu par le portail du temps, installé dans la forge."); noterJournal(3, "Un accident de labo a créé Nano, le liquide."); }
  else { arrMasque = 5; prefs.putInt("arr", 5); noterJournal(2, "Le Savant arrive au labo avec Bulle, le robot qui était déjà là."); dire("Voici le Savant et Bulle, son robot !", 5000); }
  if (!arrive(R.perso)) { R.perso = 0; P = PSL[0]; }
}

// ---------- Glisser de pièce en pièce (3.1.49) : un glissement franc du doigt à gauche ou à droite sur le fond change de personnage et de pièce ----------
static M5Canvas snapAnc(&M5.Display);
static bool snapTente = false, snapOk = false;
static uint32_t trT0 = 0; static int trDir = 0;      // transition en cours : sens (+1 la pièce suivante entre par la droite, -1 par la gauche) et heure de départ
void changerPieceGlisse(int dir, int vers) {
  const int bp = cv.getColorDepth() >> 3; bool copie = false;
  if (rotEcran == 0 && cv.getBuffer()) {
    if (!snapTente) { snapTente = true; snapAnc.setColorDepth(cv.getColorDepth()); snapAnc.setPsram(true); snapOk = snapAnc.createSprite(320, 200); }
    if (snapOk && snapAnc.getBuffer()) { memcpy(snapAnc.getBuffer(), cv.getBuffer(), (size_t)320 * 200 * bp); copie = true; }      // l'image de la pièce qu'on quitte
  }
  const int nb = NB_PERSOS + 2, cur = (cafe && fonde) ? NB_PERSOS + 1 : (cafe ? NB_PERSOS : R.perso);      // les pièces : Bulle, Enclume, Savant, Nano, puis la cafétéria
  int cible = (vers >= 0) ? vers : cur + dir; cible = ((cible % nb) + nb) % nb;
  for (int k = 0; k < nb && cible < NB_PERSOS && !arrive(cible); k++) { if (vers >= 0 || dir == 0) return; cible = ((cible + dir) % nb + nb) % nb; }      // les pièces pas encore arrivées sont sautées
  if (cible == NB_PERSOS + 1) { cafe = true; fonde = true; } else if (cible == NB_PERSOS) { cafe = true; fonde = false; } else { cafe = false; fonde = false; changerPerso(cible); }
  sauverReglages();
  trDir = copie ? dir : 0; trT0 = millis(); bip(dir > 0 ? 700 : 600, 30);
}
static void composerGlisse() {      // la pièce suivante entre en coulissant : on assemble l'ancienne image (copie) et la nouvelle (dans cv), ligne par ligne
  if (!trDir) return;
  const float p = (millis() - trT0) / 380.0f; if (p >= 1.0f || !snapOk || !cv.getBuffer() || !snapAnc.getBuffer()) { trDir = 0; return; }
  const int bp = cv.getColorDepth() >> 3, vis = constrain((int)((1.0f - (1.0f - p) * (1.0f - p)) * 320.0f), 1, 319);
  uint8_t* nv = (uint8_t*)cv.getBuffer(); const uint8_t* an = (const uint8_t*)snapAnc.getBuffer(); const size_t ln = (size_t)320 * bp;
  for (int y = 0; y < 200; y++) {
    uint8_t* r = nv + y * ln; const uint8_t* o = an + y * ln;
    if (trDir > 0) { memmove(r + (size_t)(320 - vis) * bp, r, (size_t)vis * bp); memcpy(r, o + (size_t)vis * bp, (size_t)(320 - vis) * bp); }
    else { memmove(r, r + (size_t)(320 - vis) * bp, (size_t)vis * bp); memcpy(r + (size_t)vis * bp, o, (size_t)(320 - vis) * bp); }
  }
}
uint32_t parlerFin = 0;      // bouton micro « Parler » : pour l'instant le personnage dit « je t'écoute » ; la reconnaissance vocale viendra plus tard par le PC fixe
static void boutonParler() {
  const bool actif = millis() < parlerFin;
  cv.fillCircle(296, 178, 15, actif ? C(120, 40, 80) : C(40, 30, 80)); cv.drawCircle(296, 178, 15, C(255, 230, 120)); cv.drawCircle(296, 178, 14, C(255, 230, 120));
  cv.fillRoundRect(292, 169, 9, 14, 4, C(255, 255, 255)); cv.drawArc(296, 177, 6, 7, 20, 160, C(255, 255, 255)); cv.drawFastVLine(296, 184, 4, C(255, 255, 255)); cv.drawFastHLine(292, 188, 9, C(255, 255, 255));
  if (actif) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center); cv.setTextColor(C(255, 230, 120)); cv.drawString("Bientôt !", 296, 156); cv.setTextDatum(top_left); }
}
static void parlerAppui() { parlerFin = millis() + 3000; dire("Je t'écoute...", 3000); jouer(S_PARLER); }
static void pointsPieces() {      // petits points en bas : la pièce où l'on est (4 personnages, puis la cafétéria)
  const int cur = (cafe && fonde) ? NB_PERSOS + 1 : (cafe ? NB_PERSOS : R.perso);
  for (int i = 0; i <= NB_PERSOS + 1; i++) { const int x = 160 + (i * 2 - (NB_PERSOS + 1)) * 7; if (i < NB_PERSOS && !arrive(i)) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(120, 125, 150)); cv.drawString("?", x, 195); cv.setTextDatum(top_left); } else if (i == cur) { cv.fillCircle(x, 195, 3, C(255, 255, 255)); cv.drawCircle(x, 195, 4, C(0, 230, 255)); } else cv.fillCircle(x, 195, 2, i == NB_PERSOS ? C(230, 170, 90) : (i > NB_PERSOS ? C(120, 220, 120) : C(110, 120, 150))); }
}
int pageRetourRepas = 0;
// ---------- Cafétéria (3.1.51) : pièce commune où les personnages vont manger aux heures de repas, se rencontrer et se raconter leur journée ----------
int repasMin[3] = {450, 720, 1140};                     // petit-déjeuner 7 h 30, déjeuner 12 h, dîner 19 h (réglables, page 38)
static const char* const NOM_REPAS[3] = {"Petit-déjeuner", "Déjeuner", "Dîner"};
static int8_t cafeSieges[6];
static const int SG_X[6] = {46, 112, 208, 274, 80, 240}, SG_Y[6] = {112, 112, 112, 112, 152, 152};      // 3 places par table (deux au fond, une devant)
static uint32_t repasT0 = 0, cafeProchaine = 0, cafeFinTxt = 0, cafeDerTick = 0; static int repasNo = -1, repasCle = -1, cafeQui = -1, cafeDernier = -1, cafeNbJr = 0, soirEtape = 0;
static String cafeTxt;
static int tableDe(int s) { return (s < 2 || s == 4) ? 0 : 1; }
static uint32_t ageDe(int j) { return (j == R.perso) ? P.ageMin : PSL[j].ageMin; }
static int phaseDe(int j) { const uint32_t a = ageDe(j); for (int i = 0; i < 6; i++) if (a < FIN_PHASE_MIN[i]) return i; return 5; }
static float faimDe(int j) { return (j == R.perso) ? P.faim : PSL[j].faim; }
static bool cafeApte(int j) { return arrive(j) && phaseDe(j) >= 1 && !enRenaissance(j); }      // ni œuf, ni personnage en renaissance
bool cafeAbsentDeSaPiece(int j) { return repasT0 != 0 && j >= 0 && j < NMAX_PERSOS && CF[j].etat != CF_ABS; }
static void cafeCharger() { for (int i = 0; i < 3; i++) { char k[8]; snprintf(k, sizeof(k), "rep%d", i); repasMin[i] = constrain(prefs.getInt(k, repasMin[i]), 0, 1439); } }
static void cafeSauver() { for (int i = 0; i < 3; i++) { char k[8]; snprintf(k, sizeof(k), "rep%d", i); prefs.putInt(k, repasMin[i]); } }
static void cafeDit(int qui, const String& t, bool journal) {      // une bulle de dialogue au-dessus de celui qui parle (et une ligne dans le journal)
  cafeQui = qui; cafeTxt = t; cafeFinTxt = millis() + 4300; cafeDernier = qui;
  if (journal && cafeNbJr < 7) { cafeNbJr++; noterJournal(qui, t); }
}
void lancerRepas(int no) {      // l'heure du repas (no = 0, 1, 2) ou « À table ! » (no = -1)
  if (repasT0 != 0) return;
  int ordre[NMAX_PERSOS], n = 0;
  for (int j = 0; j < NB_PERSOS; j++) if (cafeApte(j)) ordre[n++] = j;
  if (n == 0) return;
  for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (faimDe(ordre[b]) > faimDe(ordre[a])) { int t = ordre[a]; ordre[a] = ordre[b]; ordre[b] = t; }      // les plus affamés arrivent d'abord
  repasT0 = millis(); repasNo = no; cafeNbJr = 0; soirEtape = 0; cafeQui = -1; cafeDernier = -1; cafeProchaine = repasT0 + 9000;
  for (int s = 0; s < 6; s++) cafeSieges[s] = -1;
  for (int j = 0; j < NMAX_PERSOS; j++) CF[j].etat = CF_ABS;
  for (int k = 0; k < n; k++) { CafeP& c = CF[ordre[k]]; c.etat = CF_PRET; c.t0 = repasT0 + 800 + k * 4500; c.siege = -1; c.x = 8; c.y = 150; c.bouchees = 0; c.dit = 0; c.colereFin = 0; }
  noterJournal(ordre[0], String(no >= 0 ? NOM_REPAS[no] : "À table") + " : " + FI[ordre[0]].nom + " arrive le premier");
  if (!veille && cafe && page == 0) jouer(S_CAFE);
}
static int choisirSiege(int j, bool force) {      // le meilleur siège selon les relations ; -1 si personne n'est à l'aise (il attend)
  int best = -1, bs = -9999;
  for (int s = 0; s < 6; s++) { if (cafeSieges[s] >= 0) continue;
    int sc = random(5);
    for (int s2 = 0; s2 < 6; s2++) { const int o = cafeSieges[s2]; if (o < 0) continue;
      const int aime = REL[j][o][RL_AMOUR] * 2 + REL[j][o][RL_AFF] / 2, hait = REL[j][o][RL_RIV] + REL[j][o][RL_PEUR] + REL[o][j][RL_RIV] / 2;
      if (tableDe(s) == tableDe(s2)) sc += 5 + aime / 2 - hait; else sc += (hait > 20 ? hait / 3 : 0) - REL[j][o][RL_AMOUR] / 3;
    }
    if (sc > bs) { bs = sc; best = s; } }
  if (!force && bs < -30) return -1;
  return best;
}
static void cafeNourr(int j, int x, int y, int reste) {      // sa nourriture à lui : piles (Bulle), boulons (Enclume), fioles (Savant), poussière lumineuse (Nano)
  const uint32_t t = millis();
  for (int i = 0; i < reste; i++) { const int xi = x - 7 + i * 7;
    if (j == 0) { cv.fillRect(xi, y - 8, 5, 9, C(70, 200, 90)); cv.fillRect(xi + 1, y - 10, 3, 2, C(220, 220, 220)); }
    else if (j == 1) { cv.fillCircle(xi + 2, y - 3, 3, C(160, 165, 180)); cv.fillCircle(xi + 2, y - 3, 1, C(50, 50, 60)); }
    else if (j == 2) { cv.fillRect(xi, y - 9, 4, 7, (i & 1) ? C(255, 120, 200) : C(120, 255, 140)); cv.fillCircle(xi + 2, y - 2, 3, (i & 1) ? C(255, 120, 200) : C(120, 255, 140)); }
    else { cv.fillCircle(xi + 2, y - 3 - (int)(sinf(t / 200.0f + i) * 2), 2, C(120, 240, 255)); cv.drawPixel(xi + 4, y - 7, C(255, 255, 255)); } }
}
static void cafeBulle(int x, int y, const String& s) {      // bulle de dialogue : une à trois lignes
  cv.setFont(&fonts::lgfxJapanGothic_12);
  String l[3]; int nl = 0; String reste = s;
  while (reste.length() > 0 && nl < 3) { if (reste.length() <= 26) { l[nl++] = reste; break; } int c = reste.lastIndexOf(' ', 26); if (c < 8) c = 26; l[nl++] = reste.substring(0, c); reste = reste.substring(c + (reste.charAt(c) == ' ' ? 1 : 0)); }
  int w = 0; for (int i = 0; i < nl; i++) w = max(w, (int)cv.textWidth(l[i])); w += 10; const int h = nl * 14 + 6;
  int bx = constrain(x - w / 2, 2, 318 - w), by = max(2, y - h);
  cv.fillRoundRect(bx, by, w, h, 6, C(255, 255, 250)); cv.drawRoundRect(bx, by, w, h, 6, C(60, 50, 80));
  cv.fillTriangle(x - 4, by + h - 1, x + 4, by + h - 1, x, by + h + 5, C(255, 255, 250));
  cv.setTextColor(C(30, 25, 50)); cv.setTextDatum(top_left); for (int i = 0; i < nl; i++) cv.drawString(l[i], bx + 5, by + 3 + i * 14);
}
static void cafeParle() {      // celui qui parle réagit à celui d'avant selon ce qu'il ressent pour lui, ou raconte sa vie
  int pos[NMAX_PERSOS], n = 0; for (int j = 0; j < NB_PERSOS; j++) if (CF[j].etat == CF_MANGE || CF[j].etat == CF_PARLE) pos[n++] = j;
  if (n == 0) return;
  struct tm th; const bool heure = W.heureValide && getLocalTime(&th, 0);
  if (soirEtape == 0 && repasNo == 2 && heure && millis() - repasT0 > 35000 && prefs.getInt("soir", -1) != th.tm_yday && n >= 2) {      // l'histoire du soir se raconte ici
    const int a = pos[th.tm_yday % n]; int b = pos[(th.tm_yday + 1) % n]; if (b == a) b = pos[(th.tm_yday + 1 + 1) % n];
    prefs.putInt("soir", th.tm_yday); soirEtape = 1;
    cafeDit(a, String("Ce soir : ") + CROISE[a] + "", false); noterJournal(a, String("à table, à ") + FI[b].nom + " : " + CROISE[a]);
    CF[a].dit = 3; cafeDernier = a; return;
  }
  int sp = pos[random(n)]; if (n > 1) { for (int g = 0; g < 6 && sp == cafeDernier; g++) sp = pos[random(n)]; }
  const int ph = phaseDe(sp); String nom = FI[sp].nom;
  if (cafeDernier >= 0 && cafeDernier != sp && (CF[cafeDernier].etat == CF_MANGE || CF[cafeDernier].etat == CF_PARLE) && random(100) < 70) {      // réaction à celui qui vient de parler
    const int o = cafeDernier; const String on = FI[o].nom; const int k = relDominante(sp, o);
    if (k == RL_AFF) { cafeDit(sp, String("Ha ha, bien dit, ") + on + " !", true); relAjouter(sp, o, RL_AFF, 1); if (!veille && cafe && page == 0) jouer(S_RIRE); }
    else if (k == RL_PEUR) { cafeDit(sp, String("O-oui... bien sûr, ") + on + "...", true); relAjouter(sp, o, RL_PEUR, -1); if (!veille && cafe && page == 0) jouer(S_PEUR); }
    else if (k == RL_RIV) { cafeDit(sp, String("Pff, n'importe quoi, ") + on + " !", true); relAjouter(sp, o, RL_RIV, 1); CF[sp].colereFin = millis() + 3500; CF[o].colereFin = millis() + 2500; if (!veille && cafe && page == 0) jouer(S_COLERE); }
    else if (k == RL_AMOUR) { cafeDit(sp, String("Euh... ") + on + "... c'est super !", true); relAjouter(sp, o, RL_AMOUR, 1); }
    else cafeDit(sp, String("Ah bon ? Raconte, ") + on + ".", true);
    return;
  }
  if (!(CF[sp].dit & 1)) { CF[sp].dit |= 1; cafeDit(sp, histLigne(sp, ph), true); return; }      // son histoire de vie
  if (!(CF[sp].dit & 2)) { CF[sp].dit |= 2; cafeDit(sp, String("Aujourd'hui : ") + CROISE[sp], true); return; }      // un souvenir croisé
  cafeDit(sp, String("Hmm, ") + NOURRITURE[sp] + ", c'est bon !", false);
}
static void cafeFin() {      // fin du repas : on a moins faim, un peu plus de joie, et ceux qui ont mangé ensemble se rapprochent
  for (int j = 0; j < NB_PERSOS; j++) if (CF[j].etat != CF_ABS) { Perso& q = (j == R.perso) ? P : PSL[j]; q.faim = max(0.0f, q.faim - 60); q.joie = min(100.0f, q.joie + 8); }
  for (int a = 0; a < NB_PERSOS; a++) for (int b = a + 1; b < NB_PERSOS; b++) if (CF[a].etat != CF_ABS && CF[b].etat != CF_ABS) { if (REL[a][b][RL_RIV] < 30) relAjouter(a, b, RL_AFF, 1); if (REL[b][a][RL_RIV] < 30) relAjouter(b, a, RL_AFF, 1); }
  for (int j = 0; j < NMAX_PERSOS; j++) CF[j].etat = CF_ABS;
  repasT0 = 0; cafeQui = -1; sauverPerso();
}
void cafetTick() {
  const uint32_t m = millis(); float dt = (m - cafeDerTick) / 1000.0f; cafeDerTick = m; if (dt > 0.2f) dt = 0.2f;
  if (repasT0 == 0) {
    static uint32_t verif = 0; if (m - verif < 5000) return; verif = m;
    struct tm th; if (!W.heureValide || !getLocalTime(&th, 0)) return;
    const int mn = th.tm_hour * 60 + th.tm_min;
    for (int i = 0; i < 3; i++) if (mn == repasMin[i] && repasCle != th.tm_yday * 3 + i) { repasCle = th.tm_yday * 3 + i; lancerRepas(i); break; }
    return;
  }
  const uint32_t el = m - repasT0;
  for (int j = 0; j < NB_PERSOS; j++) { CafeP& c = CF[j];
    if (c.etat == CF_ABS) continue;
    if (c.etat == CF_PRET && m >= c.t0) { c.etat = CF_ATTEND; c.t0 = m; c.x = 10; c.y = 150; }
    if (c.etat == CF_ATTEND) {
      const int s = choisirSiege(j, m - c.t0 > 12000);
      if (s >= 0) { if (m - c.t0 > 12000 && choisirSiege(j, false) < 0) c.colereFin = m + 4000; c.siege = s; cafeSieges[s] = j; c.etat = CF_ENTRE; }
      else if (c.colereFin < m && (m / 3000) % 4 == 0) c.colereFin = m + 700;      // il attend que l'autre parte, en grognant
    }
    else if (c.etat == CF_ENTRE) {
      const float tx = SG_X[c.siege], ty = SG_Y[c.siege], dx = tx - c.x, dy = ty - c.y, d = sqrtf(dx * dx + dy * dy);
      if (d < 3) { c.x = tx; c.y = ty; c.etat = CF_MANGE; c.t0 = m; c.bouchees = 0; }
      else { c.x += dx / d * 70 * dt; c.y += dy / d * 70 * dt; }
    }
    else if (c.etat == CF_MANGE) {
      if (m - c.t0 > 3200UL * 7) { c.etat = CF_PARLE; invRecompense(j, 3, 0); }
      else if ((m - c.t0) / 3200 > c.bouchees) { c.bouchees++; if (!veille && cafe && page == 0 && R.actif[M_SON]) jouer(S_MANGER); }
    }
    if (c.etat == CF_MANGE || c.etat == CF_PARLE) {
      for (int s2 = 0; s2 < 6; s2++) { const int o = cafeSieges[s2]; if (o < 0 || o == j || tableDe(s2) != tableDe(c.siege)) continue;
        if (REL[j][o][RL_PEUR] >= 50 && (CF[o].etat == CF_MANGE || CF[o].etat == CF_PARLE) && el < 90000) {      // il a peur de son voisin : il s'enfuit
          int libre = -1; for (int s = 0; s < 6; s++) if (cafeSieges[s] < 0 && tableDe(s) != tableDe(c.siege)) libre = s;
          cafeDit(j, "Aaah ! ... Je change de place !", true); relAjouter(j, o, RL_PEUR, 1); if (!veille && cafe && page == 0) jouer(S_PEUR);
          cafeSieges[c.siege] = -1; if (libre >= 0) { c.siege = libre; cafeSieges[libre] = j; c.etat = CF_ENTRE; c.colereFin = 0; } else { c.etat = CF_FUIT; c.siege = -1; }
          break; }
        if (c.colereFin < m && REL[j][o][RL_RIV] >= 40 && REL[o][j][RL_RIV] >= 40 && random(1000) < 3) { c.colereFin = m + 3000; CF[o].colereFin = m + 3000; cafeDit(j, "Grr ! Il faut qu'il soit juste là ?!", true); relAjouter(j, o, RL_RIV, 1); }
      }
    }
    if ((c.etat == CF_PART || c.etat == CF_FUIT) ) {
      const float dx = 8 - c.x, dy = 150 - c.y, d = sqrtf(dx * dx + dy * dy), v = (c.etat == CF_FUIT ? 130 : 70);
      if (d < 4) c.etat = CF_ABS; else { c.x += dx / d * v * dt; c.y += dy / d * v * dt; }
    }
    if (el > 100000 && (c.etat == CF_MANGE || c.etat == CF_PARLE || c.etat == CF_ENTRE || c.etat == CF_ATTEND)) { if (c.siege >= 0) { cafeSieges[c.siege] = -1; c.siege = -1; } c.etat = CF_PART; }
  }
  if (cafeQui >= 0 && m > cafeFinTxt) cafeQui = -1;
  if (m > cafeProchaine && el < 98000) { cafeProchaine = m + 5500; cafeParle(); }
  if (el > 100000) { bool reste = false; for (int j = 0; j < NB_PERSOS; j++) if (CF[j].etat == CF_PART || CF[j].etat == CF_FUIT) reste = true; if (!reste || el > 115000) cafeFin(); }
}
static void cafeDessinerQui(int j, int px, int py, int att, bool marche) {      // dessine le personnage j (échange temporaire de l'état global du personnage)
  const int sp = R.perso; const Perso sv = P; const Geste sg = geste; const bool sm = enMarche; const float rx = regardX, ry = regardY; const int sv2 = vue;
  if (j != sp) { R.perso = j; P = PSL[j]; }
  P.attitude = (Attitude)att; P.x = 0; P.y = 0; P.vx = 0; P.vy = 0; P.porte = false; geste = G_AUCUN; enMarche = marche; regardX = regardY = 0; vue = 0;
  if (marche) pasPhase += 0.33f;
  dessinerPersonnage(px, py, 0.5f);
  R.perso = sp; P = sv; geste = sg; enMarche = sm; regardX = rx; regardY = ry; vue = sv2;
}
static void dessinerCafe() {
  const bool nuit = (R.actif[M_HEURE] && W.nuit); const uint32_t t = millis();
  const uint16_t mur = nuit ? C(112, 78, 62) : C(238, 205, 150), sol = nuit ? C(78, 52, 40) : C(168, 118, 70), bois = nuit ? C(100, 62, 40) : C(140, 90, 50), clair = nuit ? C(150, 100, 60) : C(205, 150, 90);
  cv.fillRect(0, 0, 320, 200, mur); cv.fillRect(0, 84, 320, 116, sol);
  for (int y = 92; y < 200; y += 14) cv.drawFastHLine(0, y, 320, nuit ? C(62, 40, 32) : C(150, 100, 58));      // lames de parquet
  cv.drawFastHLine(0, 84, 320, bois); cv.fillRect(0, 80, 320, 4, bois);
  cv.fillRect(118, 10, 84, 52, bois); cv.fillRect(121, 13, 78, 46, nuit ? C(14, 18, 48) : C(140, 200, 255));      // la fenêtre : jour ou nuit
  if (nuit) { for (int i = 0; i < 9; i++) cv.drawPixel(124 + (i * 29) % 72, 16 + (i * 17) % 40, C(255, 255, 220)); cv.fillCircle(186, 26, 5, C(250, 245, 200)); }
  else { cv.fillCircle(132, 24, 7, C(255, 235, 120)); cv.fillEllipse(170, 30, 12, 5, C(255, 255, 255)); }
  cv.drawFastVLine(160, 13, 46, bois); cv.drawFastHLine(121, 36, 78, bois);
  cv.fillRoundRect(16, 14, 74, 44, 4, C(40, 60, 50)); cv.drawRoundRect(16, 14, 74, 44, 4, bois);      // le menu écrit à la craie
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(240, 240, 220)); cv.setTextDatum(top_left); cv.drawString("MENU", 38, 17); cv.drawString("piles  boulons", 21, 31); cv.drawString("fioles  poussière", 21, 44);
  cv.fillRect(0, 60, 14, 74, C(80, 48, 30)); cv.fillCircle(10, 98, 2, C(240, 200, 90));      // la porte
  cv.fillRect(210, 62, 108, 22, clair); cv.fillRect(210, 62, 108, 4, bois); cv.fillRect(206, 84, 112, 16, bois);      // le comptoir et ses plateaux
  for (int i = 0; i < 4; i++) { cv.fillRoundRect(220 + i * 24, 56, 18, 6, 2, C(200, 205, 215)); cv.drawRoundRect(220 + i * 24, 56, 18, 6, 2, C(120, 125, 140)); }
  for (int l = 0; l < 2; l++) { const int lx = l ? 250 : 80; cv.drawFastVLine(lx, 0, 12, C(60, 50, 40)); cv.fillTriangle(lx - 12, 22, lx + 12, 22, lx, 8, nuit ? C(255, 190, 90) : C(230, 170, 80));
    if (nuit) { cv.fillEllipse(lx, 138, 48, 14, C(120, 80, 40)); cv.fillCircle(lx, 24, 4, C(255, 245, 170)); } }
  if (noelActif()) noelDecorCafe();
  // personnages du fond, puis les tables, puis ceux de devant
  int ordre[NMAX_PERSOS], n = 0; for (int j = 0; j < NB_PERSOS; j++) if (CF[j].etat >= CF_ENTRE && CF[j].etat != CF_PRET) ordre[n++] = j;
  for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (CF[ordre[b]].y < CF[ordre[a]].y) { int tt = ordre[a]; ordre[a] = ordre[b]; ordre[b] = tt; }
  auto qui = [&](int j) {
    const CafeP& c = CF[j]; const bool marche = (c.etat == CF_ENTRE || c.etat == CF_PART || c.etat == CF_FUIT);
    int att = NORMALE; if (c.colereFin > t) att = ENERVE; else if (c.etat == CF_FUIT) att = PEUR; else if (cafeQui == j) att = CONTENT; else if (c.etat == CF_ATTEND) att = NORMALE;
    int py = (int)c.y; if (c.etat == CF_MANGE && ((t / 160) % 6) == 0) py += 2;
    if (c.etat == CF_FUIT) py -= (int)(fabsf(sinf(t / 60.0f)) * 5);
    if (c.etat == CF_PRET) return;
    cafeDessinerQui(j, (int)c.x, py, att, marche);
  };
  for (int i = 0; i < n; i++) if (CF[ordre[i]].y < 128) qui(ordre[i]);
  for (int tb = 0; tb < 2; tb++) { const int tx = tb ? 240 : 80, ty = 134; cv.fillRect(tx - 5, ty + 6, 10, 20, bois); cv.fillEllipse(tx, ty + 24, 18, 4, nuit ? C(50, 30, 24) : C(120, 80, 50));
    cv.fillEllipse(tx, ty, 50, 14, clair); cv.drawEllipse(tx, ty, 50, 14, bois); cv.drawEllipse(tx, ty + 1, 50, 14, bois);
    for (int s = 0; s < 6; s++) if (tableDe(s) == tb && cafeSieges[s] >= 0 && CF[cafeSieges[s]].etat >= CF_MANGE && CF[cafeSieges[s]].etat <= CF_PARLE) { const int j = cafeSieges[s], sx = (SG_X[s] + tx) / 2, sy = (s == 4 || s == 5) ? ty + 8 : ty - 4;
      cv.fillRoundRect(sx - 12, sy - 3, 24, 9, 3, C(205, 210, 220)); cv.drawRoundRect(sx - 12, sy - 3, 24, 9, 3, C(120, 125, 140));
      const int reste = (CF[j].etat == CF_PARLE) ? 0 : max(0, 3 - (int)CF[j].bouchees / 2); cafeNourr(j, sx, sy + 3, reste); } }
  for (int i = 0; i < n; i++) if (CF[ordre[i]].y >= 128) qui(ordre[i]);
  for (int a = 0; a < NB_PERSOS; a++) for (int b = a + 1; b < NB_PERSOS; b++) {      // les amoureux assis ensemble : des cœurs
    if (CF[a].etat < CF_MANGE || CF[a].etat > CF_PARLE || CF[b].etat < CF_MANGE || CF[b].etat > CF_PARLE) continue;
    if (tableDe(CF[a].siege) != tableDe(CF[b].siege) || (REL[a][b][RL_AMOUR] < 40 && REL[b][a][RL_AMOUR] < 40)) continue;
    const int hx = (int)(CF[a].x + CF[b].x) / 2, hy = (int)min(CF[a].y, CF[b].y) - 34 - (int)((t / 40) % 14);
    cv.fillCircle(hx - 2, hy, 2, C(255, 80, 120)); cv.fillCircle(hx + 2, hy, 2, C(255, 80, 120)); cv.fillTriangle(hx - 4, hy + 1, hx + 4, hy + 1, hx, hy + 6, C(255, 80, 120)); }
  for (int j = 0; j < NB_PERSOS; j++) if (CF[j].etat == CF_ATTEND && CF[j].colereFin > t) cafeBulle((int)CF[j].x + 6, (int)CF[j].y - 38, "J'attends mon tour...");
  if (cafeQui >= 0 && t < cafeFinTxt && CF[cafeQui].etat != CF_ABS) cafeBulle((int)CF[cafeQui].x, (int)CF[cafeQui].y - 34, cafeTxt);
  if (noelActif()) noelAvant();
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(C(60, 40, 30)); cv.drawString("Cafétéria", 4, 3);
  { String s; if (repasT0) s = String(repasNo >= 0 ? NOM_REPAS[repasNo] : "À table") + " en cours"; else { int best = 9999; int bi = 0; struct tm th; if (W.heureValide && getLocalTime(&th, 0)) { const int mn = th.tm_hour * 60 + th.tm_min; for (int i = 0; i < 3; i++) { int d = (repasMin[i] - mn + 1440) % 1440; if (d < best) { best = d; bi = i; } } s = String(NOM_REPAS[bi]) + " dans " + (best >= 60 ? String(best / 60) + " h " : String("")) + String(best % 60) + " min"; } }
    cv.setTextColor(C(90, 60, 40)); cv.drawString(s, 4, 17); }
  cv.fillRoundRect(8, 174, 78, 22, 8, repasT0 ? C(90, 90, 100) : C(200, 90, 40)); cv.drawRoundRect(8, 174, 78, 22, 8, C(255, 230, 120));
  cv.fillRoundRect(92, 174, 54, 22, 8, C(40, 60, 110)); cv.drawRoundRect(92, 174, 54, 22, 8, C(255, 230, 120));
  cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_center); cv.drawString("À table !", 47, 185); cv.drawString("Repas", 119, 185); cv.fillRoundRect(150, 174, 54, 22, 8, C(40, 90, 60)); cv.drawRoundRect(150, 174, 54, 22, 8, C(255, 230, 120)); cv.drawString("Jouer", 177, 185); cv.setTextDatum(top_left);
  dessinerBarre(); composerGlisse(); pointsPieces(); boutonParler();
  pousserAccueil();
}
void cafeToucher(const m5::touch_detail_t& tt) {
  static bool arme = false; static int sx = 0, sy = 0; static uint32_t st = 0;
  const int x = tt.x, y = tt.y; const uint32_t m = millis();
  if (tt.wasPressed()) {
    if (y >= 204) { int b = constrain((x - 4) / 106, 0, 2); if (b == 1 && x >= 161) { pageRetourPerso = 24; page = 24; bip(700, 40); } else actionBarre(b); return; }
    if (hypot(x - 296, y - 178) < 20) { parlerAppui(); return; }
    if (x >= 8 && x < 86 && y >= 174 && y < 196) { if (!repasT0) { lancerRepas(-1); bip(880, 60); } return; }
    if (x >= 92 && x < 146 && y >= 174 && y < 196) { pageRetourRepas = 0; page = 38; bip(700, 40); return; }
    if (x >= 150 && x < 204 && y >= 174 && y < 196) { jeuOuvrir(4, 0); return; }
    arme = true; sx = x; sy = y; st = m;
  }
  if (tt.isPressed() && arme) {
    const int dx = x - sx, dy = y - sy;
    if (abs(dx) >= 70 && abs(dy) < 35 && m - st < 450) { arme = false; changerPieceGlisse(dx < 0 ? 1 : -1); return; }
    if (m - st >= 450) arme = false;
  }
}
void dessinerRepas() {      // page 38 : heures des repas
  cadrePage("Heures des repas");
  cv.fillRoundRect(4, 208, 96, 26, 8, C(40, 60, 110)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Retour", 52, 221);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left);
  for (int i = 0; i < 3; i++) { const int y = 40 + i * 44;
    cv.setTextColor(C(255, 255, 255)); cv.drawString(NOM_REPAS[i], 14, y + 15);
    cv.fillRoundRect(170, y, 36, 30, 6, C(40, 60, 110)); cv.fillRoundRect(262, y, 36, 30, 6, C(40, 60, 110));
    cv.setTextDatum(middle_center); cv.drawString("-", 188, y + 14); cv.drawString("+", 280, y + 14);
    char b[8]; snprintf(b, sizeof(b), "%02d:%02d", repasMin[i] / 60, repasMin[i] % 60); cv.setTextColor(C(255, 230, 120)); cv.drawString(b, 234, y + 15); cv.setTextDatum(middle_left); }
  cv.fillRoundRect(90, 176, 140, 24, 8, repasT0 ? C(90, 90, 100) : C(200, 90, 40)); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("À table !", 160, 188); cv.setTextDatum(top_left);
}
void toucherRepas(int x, int y) {
  for (int i = 0; i < 3; i++) { const int yy = 40 + i * 44; if (y >= yy && y < yy + 30) {
    if (x >= 170 && x < 206) { repasMin[i] = (repasMin[i] + 1440 - 15) % 1440; cafeSauver(); bip(600, 25); }
    else if (x >= 262 && x < 298) { repasMin[i] = (repasMin[i] + 15) % 1440; cafeSauver(); bip(900, 25); } } }
  if (x >= 90 && x < 230 && y >= 176 && y < 200 && !repasT0) { lancerRepas(-1); page = 0; cafe = true; fonde = false; bip(880, 60); }
  if (y >= 206 && x < 104) { page = pageRetourRepas; bip(700, 40); }
}
// ---------- Croissance (3.1.53) : phase, progression vers la suivante, décompte ; pour Nano, la prochaine forme débloquée ----------
uint32_t infoCroissFin = 0;
String dureeTexte(uint32_t mn) { if (mn >= 1440) return String(mn / 1440) + " j " + String((mn % 1440) / 60) + " h"; if (mn >= 60) return String(mn / 60) + " h " + String(mn % 60) + " min"; return String(mn) + " min"; }
String croissanceDecompte(int j) { const int ph = phaseDe(j); if (ph >= 5) return String("Phase finale"); const uint32_t a = ageDe(j); return String("Évolue dans ") + dureeTexte(a >= FIN_PHASE_MIN[ph] ? 1 : FIN_PHASE_MIN[ph] - a); }
int croissanceProgres(int j) { const int ph = phaseDe(j); if (ph >= 5) return 100; const uint32_t d = ph == 0 ? 0 : FIN_PHASE_MIN[ph - 1], f = FIN_PHASE_MIN[ph], a = ageDe(j); return (int)constrain((long)(100UL * (a > d ? a - d : 0) / max(1UL, (unsigned long)(f - d))), 0L, 100L); }
String croissanceForme(int j) {      // Nano : ce qu'il saura faire à la phase suivante
  if (FI[j].forme != 3) return String(""); const int ph = phaseDe(j);
  if (ph <= 1) return String("Prochaine forme : serpent, vague, pointes"); if (ph == 2) return String("Prochaine forme : cube, oiseau"); if (ph == 3) return String("Prochaine forme : main, copie"); return String("");
}
void dessinerCroissance(int j, int x, int y) {      // bulle d'info : phase, barre de progression, décompte
  const int ph = phaseDe(j); const bool nano = croissanceForme(j).length() > 0; const int h = nano ? 62 : 48;
  cv.fillRoundRect(x, y, 240, h, 10, C(225, 245, 255)); cv.drawRoundRect(x, y, 240, h, 10, C(0, 150, 200));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(C(20, 40, 70));
  String n = String(FI[j].nom) + " · " + (ph == 0 ? "Œuf" : NOMS_PHASES[ph]); cv.drawString(n, x + 8, y + 5);
  cv.fillRoundRect(x + 8, y + 20, 224, 7, 3, C(170, 190, 215)); cv.fillRoundRect(x + 8, y + 20, max(3, 224 * croissanceProgres(j) / 100), 7, 3, C(60, 190, 110));
  cv.drawString(croissanceDecompte(j), x + 8, y + 30); if (nano) cv.drawString(croissanceForme(j), x + 8, y + 45);
}
// ---------- Vie dans les pièces et « Viens ! » (3.1.58) ----------
void viensCharger() { for (int i = 0; i < NMAX_PERSOS; i++) conf[i] = 30; conf[0] = 40; conf[1] = 15; conf[2] = 35; if (memTaille("conf") == sizeof(conf)) memLire("conf", conf, sizeof(conf)); }
static void confAjouter(int c, int d) {      // la confiance monte avec les bons gestes, baisse avec les mauvais ; les étapes sont notées dans le journal
  const int av = conf[c]; conf[c] = (uint8_t)constrain(av + d, 0, 100); confSale = true;
  if (av < 60 && conf[c] >= 60) noterJournal(c, String(FI[c].nom) + " te fait vraiment confiance !");
  else if (av < 30 && conf[c] >= 30) noterJournal(c, String(FI[c].nom) + " commence à t'apprécier.");
}
float viensK() {      // 0 : dans sa pièce ; 1 : en gros plan devant la vitre
  if (!viensFin) return 0; const uint32_t m = millis(); if (m >= viensFin) return 0;
  const float a = constrain((m - viensDebut) / 800.0f, 0.0f, 1.0f), b = constrain((viensFin - m) / 800.0f, 0.0f, 1.0f), k = min(a, b); return k * k * (3 - 2 * k);
}
void positionEcran(int& px, int& py, float& e) {
  positionEcranBase(px, py, e); const float k = viensK();
  if (k > 0.001f && vue != 1 && rotEcran == 0) { const int tx = 160 + (int)(P.x * 18), ty = 112; px += (int)((tx - px) * k); py += (int)((ty - py) * k); e += (1.65f - e) * k; }
}
void viensLancer() {
  if (phase() == OEUF || viensK() > 0 || cafe) return;
  static const uint8_t SEUIL[4] = {0, 10, 8, 5}; const int c = R.perso; const uint32_t m = millis();
  if (c < 4 && conf[c] < SEUIL[c]) { attitude(c == 1 ? ENERVE : PEUR, 2500); dire(c == 1 ? "Non ! Fiche-moi la paix !" : "Pas maintenant... je recule.", 3000); if (!veille) jouer(c == 1 ? S_COLERE : S_PEUR); return; }
  viensDebut = m; viensFin = m + 30000; geste = G_AUCUN; P.porte = false; finDanse = 0; actType = 0; dire(c == 1 ? "Mouais ? Quoi ?" : "Coucou ! Je viens !", 3000); bip(900, 40);
}
static void lancerG(int g, int ms) { geste = (Geste)g; debutGeste = millis(); finGeste = millis() + ms; }
static void viensGeste(int g) {      // g : 0 caresse, 1 chatouille, 2 pousse, 3 tient la main, 4 tape sur la vitre ; chacun réagit à sa façon selon sa confiance
  const int c = R.perso; const uint32_t m = millis(); static uint32_t derT[NMAX_PERSOS]; static int insist[NMAX_PERSOS];
  insist[c] = (m - derT[c] < 5000) ? insist[c] + 1 : 1; derT[c] = m; viensFin = max(viensFin, m + 12000); const int cf = conf[c], ins = insist[c];
  if (c == 0) {      // Bulle : adore les caresses, rit aux chatouilles
    if (g == 0) { caresser(); dire("Hihi, j'aime ça !", 2500); confAjouter(c, 2); }
    else if (g == 1) { attitude(CONTENT, 3000); dire("Hi hi hi ! Arrête !", 2500); if (!veille) jouer(S_RIRE); vibrer(30); confAjouter(c, 3); }
    else if (g == 2) { attitude(SURPRIS, 1200); dire("Oh !", 1500); confAjouter(c, -2); }
    else if (g == 3) { P.joie = min(100.0f, P.joie + 4); attitude(CONTENT, 3000); dire("On se tient la main !", 2500); confAjouter(c, 3); }
    else { dire("Toc toc ? Qui est là ?", 2000); confAjouter(c, 1); }
  } else if (c == 1) {      // Enclume : refuse au début, grogne, crache des pixels si on insiste, accepte un check quand la confiance est haute
    if (g == 0) { if (cf < 30) { attitude(ENERVE, 2800); dire(ins >= 3 ? "GRRR ! J'ai dit non !" : "Grr... touche pas !", 2200); if (!veille) jouer(S_COLERE); if (ins >= 3) confAjouter(c, -2); if (cf < 15 && ins >= 4) viensFin = min(viensFin, m + 900); } else { caresser(); dire("...mouais. Pas mal.", 2500); confAjouter(c, 1); } }
    else if (g == 1) { if (cf < 30) { attitude(ENERVE, 2500); dire("Pas touche, j'ai dit !", 2000); confAjouter(c, -3); } else { attitude(CONTENT, 2500); dire("Hé ! Pff... ha !", 2000); confAjouter(c, 1); } }
    else if (g == 2) { attitude(ENERVE, 2500); dire("Tu cherches la bagarre ?!", 2200); if (!veille) jouer(S_COLERE); confAjouter(c, -3); }
    else if (g == 3) { if (cf >= 60) { attitude(CONTENT, 3000); dire("Check !", 2500); P.joie = min(100.0f, P.joie + 8); vibrer(80); if (!veille) jouer(S_CHOC); confAjouter(c, 3); } else { attitude(ENERVE, 1800); dire("Lâche ma main !", 1800); confAjouter(c, -1); } }
    else dire(cf < 30 ? "Hé !" : "Tu veux un check ?", 2000);
  } else if (c == 2) {      // le Savant : analyse le doigt à la loupe, parfois agacé
    if (g == 0) { attitude(ECOUTE, 3000); dire("Hmm... un doigt. Fascinant.", 3000); lancerG(G_LOUPE, 2500); confAjouter(c, 1); }
    else if (g == 1) { if (ins >= 3) { attitude(ENERVE, 2000); dire("Un peu de sérieux, enfin !", 2500); confAjouter(c, -1); } else { attitude(CONTENT, 2000); dire("Ha ha ! Cela chatouille... noté.", 2500); confAjouter(c, 1); } }
    else if (g == 2) { attitude(ENERVE, 2200); dire("Attention à mes lunettes !", 2500); confAjouter(c, -2); }
    else if (g == 3) { dire("Pouls : normal. Merci !", 2500); confAjouter(c, 2); }
    else dire("Entrez !", 1800);
  } else {      // Nano : s'enroule autour du doigt, imite ta forme, se disperse si on tape fort
    if (g == 0) { attitude(CONTENT, 3000); lancerG(fluFormeOuverte(FL_SERPENT) ? G_SERPENT : G_NUAGE, 3000); dire("*s'enroule autour du doigt*", 2800); confAjouter(c, 2); }
    else if (g == 1) { lancerG(fluFormeOuverte(FL_COPIE) ? G_COPIE : G_NUAGE, 2800); dire("*imite ta forme*", 2500); confAjouter(c, 2); }
    else if (g == 2) { lancerG(G_NUAGE, 2500); dire("*se disperse*", 2200); confAjouter(c, -1); }
    else if (g == 3) { lancerG(fluFormeOuverte(FL_MAIN) ? G_MAIN : G_SERPENT, 3000); dire("*forme une main*", 2500); confAjouter(c, 2); }
    else dire("Blip !", 1500);
  }
}
bool viensToucher(const m5::touch_detail_t& t, int px, int py, float e) {      // consomme le toucher pendant le gros plan
  static bool actif = false, bouge = false, main2 = false; static uint32_t t0 = 0, derTap = 0; static int x0 = 0, y0 = 0, xp = 0, yp = 0, nTap = 0; static float trait = 0;
  const int x = t.x, y = t.y; const uint32_t m = millis();
  if (t.wasPressed()) {
    if (hypot(x - px, y - py) <= 90 * e * 0.8f + 20) { actif = true; bouge = false; main2 = false; t0 = m; x0 = xp = x; y0 = yp = y; trait = 0; viensTouchX = x; viensTouchY = y; viensTouchFin = m + 300; return true; }
    if (y < 204 && hypot(x - 296, y - 178) >= 20) { viensFin = min(viensFin, m + 700); return true; }      // un toucher ailleurs : il repart
    return false;
  }
  if (!actif) return false;
  if (t.isPressed()) {
    viensTouchX = x; viensTouchY = y; viensTouchFin = m + 200;
    if (hypot(x - x0, y - y0) > 14) bouge = true;
    if (bouge) { trait += hypot(x - xp, y - yp); xp = x; yp = y;
      if (trait > 70 && m - t0 < 350) { viensGeste(2); trait = -9999; }      // un geste vif : il est poussé
      else if (trait > 60 && trait < 9000) { viensGeste(0); trait = 0; } }      // un geste lent : caresse
    else if (!main2 && m - t0 > 1100) { main2 = true; viensGeste(3); }      // le doigt posé : on lui tient la main
    return true;
  }
  if (t.wasReleased()) { actif = false;
    if (!bouge && !main2 && m - t0 < 400) { if (m - derTap > 2500) nTap = 0; nTap++; derTap = m; if (nTap >= 4) { nTap = 0; viensGeste(1); } else viensGeste(4); }
    return true; }
  return true;
}
void dessinerViens() {
  const float k = viensK(); if (k < 0.5f) return; const int c = R.perso;
  cv.drawLine(14, 34, 60, 26, C(200, 215, 255)); cv.drawLine(20, 44, 44, 40, C(200, 215, 255)); cv.drawLine(300, 150, 260, 158, C(200, 215, 255));      // reflets sur la vitre
  cv.fillRoundRect(120, 26, 80, 8, 3, C(50, 40, 70)); cv.fillRoundRect(120, 26, max(2, conf[c] * 80 / 100), 8, 3, C(255, 90, 130)); cv.fillCircle(112, 30, 4, C(255, 90, 130));
  if (millis() < viensTouchFin) { cv.drawCircle(viensTouchX, viensTouchY, 12, C(255, 255, 255)); cv.drawCircle(viensTouchX, viensTouchY, 6, C(255, 230, 120)); }
}
void lancerActivite() {      // une petite occupation propre à chacun dans sa pièce
  const int c = R.perso; const uint32_t m = millis();
  if (P.energie < 35 && !(R.actif[M_HEURE] && W.nuit)) { attitude(SOMMEIL, 25000); dire("Petite sieste...", 3000); if (!veille) jouer(S_DORT); return; }
  actType = 0; actDebut = m; actFin = m + 9000;
  if (c == 0) { actType = 1 + random(3); if (actType == 1) dire("Je resserre une vis...", 3500); else if (actType == 2) { miroirFin = m + 9000; miroirX = 150 + random(40); miroirY = 5; dire("Les étoiles, là-haut...", 3500); } else { finDanse = m + 8000; attitude(CONTENT, 8000); dire("Un petit pas de danse !", 3000); } }
  else if (c == 1) { actType = 4 + random(3); finDanse = m + 8000; dire(actType == 4 ? "Pam ! Pam ! Le sac !" : (actType == 5 ? "Clang ! Je forge !" : "Hop ! Encore un !"), 3500); }
  else if (c == 2) { const int k = random(3); if (k == 0) { lancerG(G_FIOLE, 4000); dire("Une expérience !", 3000); } else if (k == 1) { lancerG(G_NOTE, 4000); dire("Je note tout ça...", 3000); } else { actType = 7; lancerG(G_LOUPE, 6000); dire("Au microscope...", 3500); } }
  else { lancerG(fluFormeOuverte(FL_COPIE) ? G_COPIE : G_NUAGE, 4000); dire("Je joue avec les objets !", 3500); }
}
void dessinerActivite(int px, int py, float e) {      // accessoires animés de ces occupations
  if (!actType || millis() > actFin) { actType = 0; return; } if (viensK() > 0.01f) return;
  const uint32_t t = millis(); const int s = (int)(40 * e);
  if (actType == 1) { const int x = px + s, y = py + (int)(10 * e); epais(x - 8, y + 8, x + 6, y - 6, 3, C(190, 195, 210)); cv.fillCircle(x + 7, y - 7, 5, C(190, 195, 210)); cv.fillCircle(x + 7, y - 7, 2, C(10, 12, 26)); if ((t / 120) % 2) for (int i = 0; i < 4; i++) cv.fillRect(x + random(-10, 12), y + random(-12, 6), 2, 2, C(255, 230, 90)); }
  else if (actType == 2) { for (int i = 0; i < 4; i++) { const int sx = px - 50 + i * 36, sy = 36 + (i * 13) % 20; if (((t / 300) + i) % 3) { cv.fillRect(sx - 1, sy - 4, 3, 9, C(255, 240, 150)); cv.fillRect(sx - 4, sy - 1, 9, 3, C(255, 240, 150)); } } }
  else if (actType == 4) { const int bx = px + (int)(72 * e); const float sw = sinf(t / 180.0f) * 12 * e; cv.drawFastVLine(bx, 22, py - 30 - 22, C(150, 150, 160)); cv.fillRoundRect(bx - 12 + (int)sw, py - 30, 24, (int)(46 * e), 9, C(160, 110, 70)); cv.drawRoundRect(bx - 12 + (int)sw, py - 30, 24, (int)(46 * e), 9, C(90, 60, 40)); }
  else if (actType == 5) { const int ax = px + (int)(72 * e), ay = py + (int)(26 * e); cv.fillRect(ax - 18, ay, 36, 8, C(80, 80, 100)); cv.fillTriangle(ax - 24, ay, ax + 24, ay, ax, ay - 12, C(110, 110, 130)); if ((t / 160) % 2) for (int i = 0; i < 6; i++) cv.fillRect(ax + random(-14, 15), ay - 8 - random(0, 18), 2, 2, C(255, 200, 60)); }
  else if (actType == 6) { const int by = py - (int)(50 * e) - (int)(fabsf(sinf(t / 260.0f)) * 10 * e), w = (int)(60 * e); cv.fillRect(px - w, by, w * 2, 4, C(200, 205, 215)); cv.fillRect(px - w - 6, by - 10, 8, 24, C(60, 60, 75)); cv.fillRect(px + w - 2, by - 10, 8, 24, C(60, 60, 75)); }
  else if (actType == 7) { const int mx = px + (int)(60 * e), my = py + (int)(22 * e); cv.fillRect(mx - 8, my + 6, 16, 4, C(70, 70, 90)); epais(mx, my + 6, mx + 4, my - 14, 4, C(150, 155, 170)); cv.fillCircle(mx + 4, my - 16, 4, C(230, 230, 240)); }
}
#include "mini_jeux.h"      // 3.1.53 : un jeu par personnage (après la cafétéria dont il réutilise le dessin des personnages)
#include "fondateurs.h"      // 3.1.60 : la civilisation miniature
static void dessinerPieceVide() {      // ABSENCE : personne dans la piece, lumiere eteinte, 4 images/s (traces de ce qui s'est passe + vie minimale)
  sonInterrupteur();
  pr::dessinerInterrupteur(cv, false, false);
  pr::dessinerTraces(cv, pr::absent() ? pr::tracesPendantAbsence() : pr::nbTraces, pr::absent() ? pr::graineAbsence() : pr::graine, 0.0f, GAM_X, (int)parX, (int)parY);
  pr::assombrir(cv, 0, 200, pr::niveauPiece());
  pr::dessinerNuit(cv);
  dessinerInfos(); dessinerBarre();
  composerGlisse(); pointsPieces();
  pousserAccueil();
}
// ---------- Fond de l'accueil en cache (3.1.32) ----------
// Avant : la piece entiere (fond, murs, grille, fenetre, objet du mur) etait redessinee a CHAQUE image (15 a 25 ms estimes, dans un sprite en PSRAM).
// Maintenant : le fond est dessine une fois puis recopie (un memcpy de 130 Ko) tant que rien n'a change ; seule la surcouche animee (meteo, croisillon, lit, gamelle) est redessinee a chaque image.
// Un nouveau fond n'est range en cache qu'apres deux images identiques de suite (si l'appareil penche en continu, aucun cout en plus).
static M5Canvas fondAcc(&M5.Display);
static bool fondAccTente = false, fondAccOk = false, fondAccValide = false;
static uint32_t fondAccSigC = 0, fondAccSigPrev = 0xFFFFFFFFu;
static const int FOND_ACC_H = 208;
static uint32_t boiteSig(bool dessus) {
  uint32_t h = 2166136261u;
#define HM_(v) h = (h ^ (uint32_t)(int32_t)(v)) * 16777619u
  const uint32_t m = millis();
  HM_(dessus ? 1 : 0); HM_(FA.forme); HM_(habEff());
  if (dessus) {
    const bool sol = FA.forme >= 1;
    int lx = 160 + (int)((sol ? cibleSolX[1] : cibleX[1]) * 130), ly = 100 + (int)((sol ? cibleSolY[1] : cibleY[1]) * 80);
    int gx = 160 + (int)((sol ? cibleSolX[2] : cibleX[2]) * 130), gy = 100 + (int)((sol ? cibleSolY[2] : cibleY[2]) * 80);
    ly = min(ly, 174); gy = min(gy, 176);
    HM_(lx); HM_(ly); HM_(gx); HM_(gy);
  } else {
    const int hab = habEff(); const bool jour = R.actif[M_HEURE] && W.heureValide && !W.nuit;
    HM_((int)floorf(parX * 4.0f)); HM_((int)floorf(parY * 4.0f)); HM_(jour ? 1 : 0);
    if (hab == 0 && !jour) HM_(m / 3000u);      // fenetres allumees des immeubles
    if (hab == 2) HM_((m / 200u) % 2u);      // le four de la forge
    if (FA.forme == 0) HM_(m / 400u);      // les etoiles du hublot
    else if (FA.forme == 1) { HM_((int)(sinf(sacAngle) * 46.0f)); HM_((int)(cosf(sacAngle) * 46.0f)); }      // le sac de frappe
    else if (FA.forme == 3) { HM_(m / 250u); HM_(lignesTableau < 6 ? lignesTableau : 6); }      // l'analyseur de Nano (sa courbe bouge)
    else HM_(lignesTableau < 6 ? lignesTableau : 6);      // les formules du tableau
  }
#undef HM_
  return h;
}
static void fondAccueil(bool dessus) {
  const uint32_t sig = boiteSig(dessus);
  const int bp = cv.getColorDepth() >> 3;
  if (fondAccOk && fondAccValide && sig == fondAccSigC && cv.getBuffer()) {
    memcpy(cv.getBuffer(), fondAcc.getBuffer(), (size_t)320 * FOND_ACC_H * bp);
    cv.fillRect(0, FOND_ACC_H, 320, 240 - FOND_ACC_H, C(6, 6, 16));
  } else {
    if (dessus) dessinerBoiteDessus(); else boiteDessiner(0);
    if (sig == fondAccSigPrev && cv.getBuffer()) {      // deux images identiques de suite : on garde ce fond
      if (!fondAccTente) { fondAccTente = true; fondAcc.setColorDepth(cv.getColorDepth()); fondAcc.setPsram(true); fondAccOk = fondAcc.createSprite(320, FOND_ACC_H); }
      if (fondAccOk) { memcpy(fondAcc.getBuffer(), cv.getBuffer(), (size_t)320 * FOND_ACC_H * bp); fondAccSigC = sig; fondAccValide = true; }
    }
  }
  fondAccSigPrev = sig;
  if (!dessus) boiteDessiner(1);
}
void dessinerAccueil() {
  if (cafe && fonde) { dessinerFond(); return; }
  if (cafe) { dessinerCafe(); return; }
  bool sol = (FA.forme >= 1 && phase() != OEUF), dessus = (vue == 1 && rotEcran == 0);
  fondAccueil(dessus);
  if (noelActif()) noelDecorPiece(dessus);
  int px, py; float e; positionEcran(px, py, e);
  const bool oeufP = (phase() == OEUF);      // un oeuf ne marche pas : seule la lumiere change
  if (!oeufP && (!pr::persoVisible() || cafeAbsentDeSaPiece(R.perso))) { dessinerPieceVide(); return; }      // presence : personne, piece vide
  if (!oeufP && (pr::enChemin() || pr::alInterrupteur())) { px = (int)pr::xScene((float)px); enMarche = pr::enChemin(); if (enMarche) pasPhase += 0.4f; }      // il entre (ou sort) en marchant jusqu'a l'interrupteur
  sonInterrupteur();
  uint32_t m = millis();
  bool miroir = m < miroirFin && phase() != OEUF;
  float rgx = miroir ? constrain((miroirX - px) / 90.0f, -1.0f, 1.0f) : 0, rgy = miroir ? constrain((miroirY - py) / 70.0f, -1.0f, 1.0f) : 0;
  regardX += (rgx - regardX) * 0.3f; regardY += (rgy - regardY) * 0.3f;
  if (tremble > 0.3f) { px += (int)(random(-100, 101) / 100.0f * tremble); py += (int)(random(-100, 101) / 100.0f * tremble); }
  if (m < finDanse) {
    if (sol) py -= (int)(4 * e * fabsf(sinf(m / 150.0f)));
    else { py -= (int)(12 * e * fabsf(sinf(m / 170.0f))); px += (int)(10 * e * sinf(m / 340.0f)); }
    if (!veille && m - dernierBipDanse > 600) { dernierBipDanse = m; jouer(S_REVEIL); }
  }
  else if (geste == G_SAUT && !sol) { float pr = constrain((m - debutGeste) / (float)max(1UL, (unsigned long)(finGeste - debutGeste)), 0.0f, 1.0f); py -= (int)(16 * e * sinf(pr * 3.14159f)); }
  if (W.charge && !sol) { py -= (int)(3 * fabsf(sinf(m / 250.0f))); effetChargeAvant(px, py, e); }
  bool pesanteur = R.actif[M_GRAVITE] && W.gravite;
  if (!sol && !pesanteur && !W.charge && !miroir) { int rr = (int)(30 * e) + (int)(3 * sinf(m / 400.0f)); cv.drawEllipse(px, py + (int)(46 * e), rr, 5, C(0, 230, 255)); cv.drawEllipse(px, py + (int)(46 * e), rr - 8, 3, C(255, 40, 170)); }   // anneau de lévitation
  if (!sol && m < finVol) { int fy = py + (int)(38 * e), l = 8 + (int)((m / 40) % 8); cv.fillTriangle(px - 14, fy, px - 6, fy, px - 10, fy + l, C(255, 200, 60)); cv.fillTriangle(px + 6, fy, px + 14, fy, px + 10, fy + l, C(255, 200, 60)); }   // petits réacteurs quand il vole
  if (habEff() == 1) dessinerPortail();      // le portail est permanent dans le laboratoire
  for (int j = 0; j < NB_PERSOS; j++) if (renaisT[j] && R.perso == 2 && m - renaisT[j] > 1500 && habEff() == 1) { int sx, sy; float e2; const float pr = constrain((m - renaisT[j] - 1500) / 4000.0f, 0.0f, 1.0f); ecranSol(PORTAIL_X + 0.4f * pr + 0.5f * j, PORTAIL_Y - 0.45f * pr, 14, sx, sy, e2); dessinerOeufDe(j, sx, sy - (int)(14 * e2), e2 * 0.6f); if (renaisSorte[j] == 2) for (int k = 0; k < 8; k++) cv.fillCircle(sx + (int)(cosf(k * 0.785f + m / 200.0f) * (10 + 14 * pr)), sy - 8 + (int)(sinf(k * 0.785f + m / 200.0f) * (10 + 14 * pr)), 2, C(255, 230, 90)); }      // l'œuf sort du portail
  dessinerObjets(false); invDessinerPiece(false, dessus); dessinerPersonnage(px, py, e); dessinerObjets(true); dessinerActivite(px, py, e); dessinerViens(); invDessinerPiece(true, dessus);
  if (miroir && contreVitre) {     // contre la vitre : sa buée, et pour Bulle ses mains à plat
    int bx = px, by = sol ? py - (int)(14 * e) : py + (int)(12 * e), rr = (int)(12 * e) + (int)(3 * sinf(m / 600.0f));
    for (int k = 0; k < 18; k++) { float a = k * 0.349f; cv.fillCircle(bx + (int)(cosf(a) * rr), by + (int)(sinf(a) * rr * 0.6f), 1, C(170, 190, 225)); }
    if (!sol) { int r = (int)(34 * e * 1.1f), sz = r / 2; for (int s2 = -1; s2 <= 1; s2 += 2) { int hx = px + s2 * (int)(r * 0.95f), hy = py - r / 6; cv.fillRect(hx - sz / 2, hy - sz / 2, sz, sz, C(150, 200, 255)); cv.drawRect(hx - sz / 2, hy - sz / 2, sz, sz, C(255, 255, 255)); for (int k = 1; k < 3; k++) cv.drawFastVLine(hx - sz / 2 + k * sz / 3, hy - sz / 2 + 1, sz - 2, C(90, 130, 200)); } }
  }
  if (m < finCaresse) {
    if (!sol) { for (int i = 0; i < 3; i++) { int hx = px - 22 + i * 22, hy = py - (int)(44 * e) - (int)((1500 - (finCaresse - m)) / 40) - (i % 2) * 6; cv.fillCircle(hx - 3, hy, 3, C(255, 60, 150)); cv.fillCircle(hx + 3, hy, 3, C(255, 60, 150)); cv.fillTriangle(hx - 6, hy + 1, hx + 6, hy + 1, hx, hy + 8, C(255, 60, 150)); } }   // petits cœurs
    else if (FA.forme == 3) { for (int i = 0; i < 6; i++) { int k = (int)((1500 - (finCaresse - m)) / 22) + i * 8; cv.fillCircle(px - 25 + i * 10, py - (int)(44 * e) - k, 1 + i % 3, C(150, 255, 255)); } }   // lui, il lâche des grains lumineux de contentement
    else if (FA.forme == 2) { for (int i = 0; i < 5; i++) { int k = (int)((1500 - (finCaresse - m)) / 25) + i * 9; cv.drawCircle(px - 20 + i * 10, py - (int)(40 * e) - k, 2 + i % 3, C(150, 255, 200)); } }   // lui, il fait des bulles de joie
    else { float u = 34.0f * e * tailleAge(); int top = py - (int)(0.85f * u); for (int i = 0; i < 3; i++) { int k = (int)((1500 - (finCaresse - m)) / 30) + i * 7; int hx = px + (i - 1) * (int)(0.5f * u), hy = top - k; cv.fillRect(hx - 3 - k / 10, hy - 3 - k / 10, 6 + k / 5, 6 + k / 5, C(180, 220, 255)); } }   // lui, il fume de contentement par ses évents
  }
  if (W.charge && !sol) effetChargeApres(px, py, e);
  if (brancheUsb && phase() != OEUF) {     // au-dessus de lui : la pile et ce que fait la charge
    int bx = px - 13, by = py - (int)(78 * e) - (sol ? (int)(10 * e) : 0); uint16_t cb = phaseCharge == 4 ? C(80, 255, 140) : (phaseCharge == 2 ? C(255, 230, 60) : C(0, 200, 255));
    cv.drawRect(bx, by, 24, 11, cb); cv.fillRect(bx + 24, by + 3, 2, 5, cb);
    int niv = phaseCharge == 4 ? 20 : (int)(20 * constrain(W.batterie, 0, 100) / 100.0f); if (phaseCharge == 2 && (m / 300) % 2) niv = min(20, niv + 3);
    cv.fillRect(bx + 2, by + 2, niv, 7, cb);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center); cv.setTextColor(cb);
    cv.drawString(phaseCharge == 4 ? "Pleine" : (phaseCharge == 2 ? "Charge à fond" : (phaseCharge == 3 ? "Ralentit (fin)" : (phaseCharge == 1 ? "Démarrage doux" : "Branché"))), px, by - 14); cv.setTextDatum(top_left);
  }
  if (m < finRepas && !dessus) for (int i = 0; i < 3; i++) cv.fillCircle(GAM_X + GAM_W / 2 + (i - 1) * 8, 146 - (int)((m / 90 + i * 5) % 14), 2, C(80, 255, 140));
  if (P.attitude == ENERVE) { uint16_t cr = ((m / 120) % 2) ? C(255, 40, 30) : C(140, 20, 20); cv.drawRect(0, 0, 320, 200, cr); cv.drawRect(1, 1, 318, 198, cr); }   // il voit rouge
  if (!dessus) {      // presence : interrupteur au mur, traces de l'absence, lumiere qui s'allume ou s'eteint
    const bool scene = (pr::etat != pr::PRESENT);
    pr::dessinerInterrupteur(cv, pr::lumOn, false);
    if (pr::nbTraces && pr::depuisArrivee() < 40.0f) pr::dessinerTraces(cv, pr::nbTraces, pr::graine, pr::depuisArrivee(), GAM_X, (int)parX, (int)parY);
    if (!oeufP && pr::alInterrupteur()) { cv.drawLine(px + (int)(14 * e), py - (int)(6 * e), 298, 92, C(235, 240, 250)); cv.drawLine(px + (int)(14 * e), py - (int)(5 * e), 298, 93, C(170, 180, 200)); }
    if (scene) { int nv = pr::niveauPiece(); if (nv < 2) nv = 2; pr::assombrir(cv, 0, 200, nv); }
    if (!oeufP && pr::alInterrupteur()) pr::dessinerInterrupteur(cv, pr::lumOn, true);
  }
  if (noelActif()) noelAvant();
  dessinerInfos(); dessinerBarre();
  if (millis() < infoCroissFin) dessinerCroissance(R.perso, 40, 28);
  cv.fillRoundRect(6, 122, 54, 22, 8, C(120, 60, 100)); cv.drawRoundRect(6, 122, 54, 22, 8, C(255, 230, 120)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Viens !", 33, 133); cv.setTextDatum(top_left);
  cv.fillRoundRect(6, 178, 80, 22, 8, C(20, 70, 110)); cv.drawRoundRect(6, 178, 80, 22, 8, C(120, 220, 255)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Télécommande", 46, 189); cv.setTextDatum(top_left);      // 3.1.82
  cv.fillRoundRect(6, 150, 54, 22, 8, C(40, 90, 60)); cv.drawRoundRect(6, 150, 54, 22, 8, C(255, 230, 120)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Jouer", 33, 161); cv.setTextDatum(top_left);
  invDessinerBouton(); if (noelActif()) noelBoutonPiece();
  composerGlisse(); pointsPieces(); boutonParler(); indicateurDonnees();
  pousserAccueil();
}

// ---------- Page de réglages à l'écran ----------
static bool direct = false, changerDirect = false, eco = false;
static bool wifiToujours = false;      // réglage Wi-Fi : économie (par défaut : Wi-Fi endormi ou coupé quand rien n'en a besoin ; la tuile « Mise à jour » le rallume 15 min) ou toujours actif ; clé mémoire wifitj ; eco = !wifiToujours
static uint32_t finMaj = 0;            // fin de la fenêtre « recevoir une mise à jour » (Wi-Fi éveillé 15 minutes)
static bool wifiDort() { return !wifiToujours && (int32_t)(millis() - finMaj) >= 0 && (eco || veille || !brancheUsb); }
void ouvrirRecevoir() {                // écran « Recevoir une mise à jour » : rallume le Wi-Fi tout de suite et le garde éveillé au moins 15 minutes
  finMaj = millis() + 900000UL; if ((int32_t)(finMaj - finBesoinNet) > 0) finBesoinNet = finMaj;
  WiFi.setSleep(false); changerDirect = true; page = 34;
}
void appliquerDirect() {
  WiFi.setHostname("core2-francais");
  if (direct || modeAcces) { WiFi.mode(WIFI_AP_STA); WiFi.softAP("Core2-francais", "core2fran"); }
  else { WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); }
  esp_wifi_set_country_code("FR", true);      // canaux 1 à 13 comme en France (certains téléphones utilisent le 12 ou le 13)
  if (nbConnus()) WiFi.begin(connuN[0].c_str(), connuM[0].c_str());
  WiFi.setSleep(wifiDort());     // économie : le Wi-Fi dort entre deux échanges (jamais si « Wi-Fi : actif »)
}
void reglerMatinale(bool v);
static String autonomieTexte() {      // autonomie estimée sur pile : capacité restante (500 mAh) / courant moyen tiré
  if (brancheUsb || consoMa < 8.0f || W.batterie < 0) return String("");
  float h = min(99.0f, (500.0f * constrain(W.batterie, 0, 100) / 100.0f) / consoMa); int hh = (int)h, mm = (int)((h - hh) * 60.0f);
  char b[24]; snprintf(b, sizeof(b), "  ~%d h %02d", hh, mm); return String(b);
}
static const char* LIB_COURTS[M_NB] = {"Météo", "Wi-Fi", "Son", "Batterie", "Heure", "Gravité", "Messages"};
static String codeMajCache; static bool codeMajOk = false;      // le code de mise a jour est lu en memoire une seule fois (avant : a chaque image des pages Reglages et Recevoir)
static const String& codeMajTexte() { if (!codeMajOk) { codeMajCache = prefs.getString("code", "666666"); codeMajOk = true; } return codeMajCache; }
void dessinerReglages() {
  cv.fillScreen(C(18, 20, 34)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(C(255, 255, 255));
  cv.drawString("Modules : touche = changer", 8, 6);
  cv.fillRoundRect(138, 3, 120, 17, 7, matVisible ? C(50, 130, 80) : C(90, 70, 110)); cv.setTextDatum(middle_center); cv.drawString(matVisible ? "Matinale : oui" : "Matinale : non", 198, 12); cv.setTextDatum(top_left);
  cv.setFont(&fonts::lgfxJapanGothic_16);
  for (int i = 0; i < M_NB; i++) {
    int bx = 6 + (i % 2) * 158, by = 24 + (i / 2) * 30;
    cv.fillRoundRect(bx, by, 152, 26, 8, R.actif[i] ? C(50, 130, 80) : C(120, 50, 60));
    cv.setTextDatum(middle_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(String(LIB_COURTS[i]) + (R.actif[i] ? " : oui" : " : non"), bx + 8, by + 13);
  }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  cv.fillRoundRect(164, 114, 74, 26, 8, C(50, 100, 150)); cv.drawString("Matériel", 201, 127);
  cv.fillRoundRect(242, 114, 74, 26, 8, C(50, 130, 80)); cv.drawString("Mise à jour", 279, 127);
  cv.fillCircle(306, 11, 5, (WiFi.status() == WL_CONNECTED) ? C(60, 220, 110) : C(230, 70, 60));      // état du Wi-Fi : vert = connecté, rouge = déconnecté
  cv.setTextDatum(top_left); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(190, 195, 230));
  String ip = (modeAcces || WiFi.status() != WL_CONNECTED) ? "192.168.4.1" : WiFi.localIP().toString();
  cv.drawString("Adresse : http://" + ip, 8, 148);
  cv.drawString("Version " VERSION_PROGRAMME "   Code maj : " + codeMajTexte(), 8, 164);
  cv.drawString(W.wifiOk ? "Wi-Fi connecté : " + WiFi.SSID() : ((direct || modeAcces) ? "Direct : Core2-francais" : "Pas de Wi-Fi"), 8, 180);
  cv.drawString("Pile " + String(W.batterie) + " %" + (brancheUsb ? String("  (branché)") : autonomieTexte()) + "  " + String(cacheCourantMa) + " mA", 8, 192);
  cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  cv.fillRoundRect(218, 142, 98, 14, 6, C(50, 100, 150)); cv.drawString("Réseaux...", 267, 149);
  cv.fillRoundRect(218, 158, 98, 14, 6, wifiToujours ? C(50, 130, 80) : C(120, 90, 40)); cv.drawString(wifiToujours ? "Wi-Fi : actif" : "Wi-Fi : éco", 267, 165);
  cv.fillRoundRect(218, 174, 98, 14, 6, vueDessusOn ? C(50, 130, 80) : C(90, 70, 110)); cv.drawString(vueDessusOn ? "Dessus : oui" : "Dessus : non", 267, 181);
  cv.fillRoundRect(218, 190, 98, 13, 6, ecoForte ? C(50, 130, 80) : C(90, 90, 40)); cv.drawString(ecoForte ? "Économie forte" : "Économie normale", 267, 196); cv.setTextDatum(top_left);
  cv.setFont(&fonts::lgfxJapanGothic_16);
  cv.fillRoundRect(4, 204, 102, 32, 8, C(52, 56, 96)); cv.setTextDatum(middle_center); cv.setTextColor(C(240, 240, 255)); cv.drawString("Retour", 55, 220);
  cv.fillRoundRect(112, 204, 98, 32, 8, (direct || modeAcces) ? C(50, 130, 80) : C(90, 70, 110)); cv.drawString((direct || modeAcces) ? "Direct : oui" : "Direct : non", 161, 220);
  cv.fillRoundRect(216, 204, 100, 32, 8, C(120, 60, 60)); cv.drawString("Redémarrer", 266, 220);
  cv.setTextDatum(top_left);
  pousser();
}


// ---------- Réglage du Wi-Fi directement sur l'écran du Core2 ----------
static Reseau listeR[24]; static int nbR = 0, decalR = 0;
static bool scanEnCours = false; static uint32_t debutScan = 0;
static String mdpSaisi, nomChoisi; static bool majKb = false, symbKb = false, voirMdp = true;
static uint32_t debutConn = 0; static int resultatConn = 0;      // 0 en cours, 1 réussi, 2 échec
static uint32_t derniereTouche = 0;
static int emplacement = 1;      // 1 = Wi-Fi de la maison, 2 = Wi-Fi du téléphone (partage de connexion)
static uint8_t scanEssais = 0;
static uint32_t scanDepart = 0;      // le scan demarre a cette heure (apres la deconnexion / entre deux essais) : plus de delay() qui fige l'ecran
void arreterReconnexion() { WiFi.setAutoReconnect(false); WiFi.disconnect(false, false); delay(150); }
void lancerScan() { if (WiFi.status() != WL_CONNECTED) { WiFi.setAutoReconnect(false); WiFi.disconnect(false, false); scanDepart = millis() + 150; } else scanDepart = 0; if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA); if (!scanDepart) { WiFi.scanDelete(); WiFi.scanNetworks(true, true); } scanEnCours = true; debutScan = millis(); nbR = 0; decalR = 0; scanEssais = 0; }
void lireScan() {
  if (scanDepart) { if ((int32_t)(millis() - scanDepart) < 0) return; scanDepart = 0; WiFi.scanDelete(); WiFi.scanNetworks(true, true); debutScan = millis(); return; }
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { if (millis() - debutScan > 15000) { scanEnCours = false; WiFi.setAutoReconnect(true); } return; }
  if (n <= 0) { if (scanEssais < 3) { scanEssais++; WiFi.scanDelete(); scanDepart = millis() + 200; debutScan = millis(); return; } scanEnCours = false; WiFi.setAutoReconnect(true); return; }
  scanEnCours = false; WiFi.setAutoReconnect(true);
  nbR = 0;
  for (int i = 0; i < n; i++) {
    String nom = WiFi.SSID(i); if (!nom.length()) continue;
    int j = -1; for (int k = 0; k < nbR; k++) if (listeR[k].nom == nom) j = k;
    if (j >= 0) { if (WiFi.RSSI(i) > listeR[j].dbm) { listeR[j].dbm = WiFi.RSSI(i); listeR[j].canal = WiFi.channel(i); } continue; }
    if (nbR < 24) { listeR[nbR].nom = nom; listeR[nbR].dbm = WiFi.RSSI(i); listeR[nbR].ferme = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN); listeR[nbR].canal = WiFi.channel(i); nbR++; }
  }
  for (int a = 0; a < nbR; a++) for (int b = a + 1; b < nbR; b++) if (listeR[b].dbm > listeR[a].dbm) { Reseau t = listeR[a]; listeR[a] = listeR[b]; listeR[b] = t; }
  WiFi.scanDelete();
}
void validerWifi() {
  if (emplacement == 2) { R.ssid2 = nomChoisi; R.mdp2 = mdpSaisi; } else { R.ssid = nomChoisi; R.motDePasse = mdpSaisi; }
  sauverReglages(); ajouterConnu(nomChoisi, mdpSaisi);
  WiFi.setAutoReconnect(true); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); delay(100);
  WiFi.disconnect(); WiFi.begin(nomChoisi.c_str(), mdpSaisi.c_str());
  debutConn = millis(); resultatConn = 0; page = 4;
}
static int construireClavier(Touche* t) {
  int n = 0;
  const char* ligne1 = symbKb ? "@#$%&*-_+=" : "azertyuiop";
  const char* ligne2 = symbKb ? "!?.,;:/()'" : "qsdfghjklm";
  const char* ligne3 = symbKb ? "~^<>\"|" : "wxcvbn";
  const char* lignes[4] = {"1234567890", ligne1, ligne2, ligne3};
  for (int r = 0; r < 3; r++) {
    for (int i = 0; i < 10; i++) { char c = lignes[r][i]; if (r > 0 && !symbKb && majKb) c = toupper(c); t[n++] = {i * 32, 44 + r * 31, 32, 29, String(c), (int)c}; }
  }
  t[n++] = {0, 137, 48, 29, symbKb ? "" : (majKb ? "MAJ" : "maj"), -1};
  for (int i = 0; i < 6; i++) { char c = ligne3[i]; if (!symbKb && majKb) c = toupper(c); t[n++] = {48 + i * 32, 137, 32, 29, String(c), (int)c}; }
  t[n++] = {240, 137, 80, 29, "Effacer", -2};
  t[n++] = {0, 168, 100, 29, symbKb ? "abc" : "#@!", -3};
  t[n++] = {104, 168, 212, 29, "espace", -4};
  t[n++] = {4, 202, 96, 34, "Annuler", -5};
  t[n++] = {108, 202, 100, 34, voirMdp ? "Masquer" : "Voir", -6};
  t[n++] = {216, 202, 100, 34, "Valider", -7};
  return n;
}
void dessinerWifi() {
  cv.fillScreen(C(18, 20, 34)); cv.setTextDatum(top_left); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255));
  if (page == 2) {
    if (scanEnCours) lireScan();
    cv.fillRoundRect(4, 1, 312, 19, 6, C(70, 76, 130));
    { static uint32_t tRech = 0; if (!scanEnCours && millis() - tRech > 15000) { tRech = millis(); if (nbR == 0 || millis() - debutScan > 15000) lancerScan(); } }
    cv.drawString(emplacement == 2 ? "Pour : le téléphone (touche ici pour changer)" : "Pour : la maison (touche ici pour changer)", 10, 4);
    if (scanEnCours) cv.drawString("Recherche des réseaux... (2,4 GHz seulement)", 8, 60);
    else if (!nbR) cv.drawString("Aucun réseau trouvé : touche « Chercher »", 8, 60);
    for (int i = 0; i < 5; i++) {
      int k = decalR + i; if (k >= nbR) break; int y = 22 + i * 34;
      bool connu = indexConnu(listeR[k].nom) >= 0, actuel = WiFi.status() == WL_CONNECTED && WiFi.SSID() == listeR[k].nom;
      cv.fillRoundRect(4, y, 312, 30, 8, actuel ? C(30, 90, 60) : (connu ? C(40, 70, 110) : C(40, 46, 86)));
      String n = listeR[k].nom; if (n.length() > 17) n = n.substring(0, 16) + "...";
      cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(n, 10, y + 15);
      int pc = constrain(2 * (listeR[k].dbm + 100), 0, 100);
      cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_right);
      cv.setTextColor(pc > 60 ? C(120, 255, 150) : (pc > 35 ? C(255, 220, 90) : C(255, 130, 110)));
      cv.drawString((actuel ? String("connecté  ") : (connu ? String("connu  ") : String(""))) + String(pc) + " %" + (listeR[k].ferme ? "" : "  ouvert"), 310, y + 15);
    }
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(240, 240, 255));
    cv.fillRoundRect(4, 204, 90, 32, 8, C(52, 56, 96)); cv.drawString("Retour", 49, 220);
    cv.fillRoundRect(98, 204, 62, 32, 8, C(52, 56, 96)); cv.drawString("Haut", 129, 220);
    cv.fillRoundRect(164, 204, 62, 32, 8, C(52, 56, 96)); cv.drawString("Bas", 195, 220);
    cv.fillRoundRect(230, 204, 86, 32, 8, C(50, 100, 150)); cv.drawString("Chercher", 273, 220);
  } else if (page == 3) {
    cv.drawString("Réseau : " + nomChoisi, 6, 3);
    cv.fillRoundRect(4, 17, 312, 24, 6, C(10, 12, 26));
    String aff = voirMdp ? mdpSaisi : String(); if (!voirMdp) for (size_t i = 0; i < mdpSaisi.length(); i++) aff += "*";
    if (aff.length() > 24) aff = "..." + aff.substring(aff.length() - 23);
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(aff + ((millis() / 500) % 2 ? "_" : ""), 10, 29);
    static Touche t[60]; static int n = 0; static int cleK = -1; { int ck = (majKb ? 1 : 0) | (symbKb ? 2 : 0) | (voirMdp ? 4 : 0); if (ck != cleK) { cleK = ck; n = construireClavier(t); } }      // le clavier n'est reconstruit que s'il change (60 touches avec leur texte a chaque image avant)
    cv.setTextDatum(middle_center);
    for (int i = 0; i < n; i++) {
      uint16_t col = t[i].code > 0 ? C(52, 56, 96) : (t[i].code == -7 ? C(50, 130, 80) : (t[i].code == -5 ? C(120, 60, 60) : C(70, 76, 130)));
      cv.fillRoundRect(t[i].x + 1, t[i].y + 1, t[i].w - 2, t[i].h - 2, 5, col);
      cv.setFont(t[i].code > 0 ? &fonts::lgfxJapanGothic_16 : &fonts::lgfxJapanGothic_12); cv.setTextColor(C(240, 240, 255));
      cv.drawString(t[i].lib, t[i].x + t[i].w / 2, t[i].y + t[i].h / 2);
    }
  } else {
    if (resultatConn == 0) { if (WiFi.status() == WL_CONNECTED) resultatConn = 1; else if (millis() - debutConn > 25000) resultatConn = 2; }
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(top_left); cv.setTextColor(C(255, 255, 255));
    cv.drawString("Réseau : " + nomChoisi, 10, 20);
    if (resultatConn == 0) { cv.drawString("Connexion en cours" + String("...").substring(0, (millis() / 400) % 4), 10, 60); }
    else if (resultatConn == 1) { cv.setTextColor(C(120, 255, 150)); cv.drawString("Connecté !", 10, 60); cv.setTextColor(C(255, 255, 255)); cv.drawString("Adresse : " + WiFi.localIP().toString(), 10, 90); cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Les mises à jour par Wi-Fi sont possibles.", 10, 120); }
    else { cv.setTextColor(C(255, 130, 110)); cv.drawString(WiFi.status() == WL_NO_SSID_AVAIL ? "Réseau introuvable" : "Échec de la connexion", 10, 60); cv.setTextColor(C(255, 255, 255)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString(WiFi.status() == WL_NO_SSID_AVAIL ? "Partage du téléphone : mets-le en 2,4 GHz." : "Vérifie le mot de passe, puis réessaie.", 10, 90); cv.drawString("Le Core2 ne voit pas le 5 GHz.", 10, 108); }
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center);
    cv.fillRoundRect(4, 204, 140, 32, 8, C(52, 56, 96)); cv.drawString(resultatConn == 2 ? "Réessayer" : "Réglages", 74, 220);
    cv.fillRoundRect(176, 204, 140, 32, 8, C(52, 56, 96)); cv.drawString("Accueil", 246, 220);
  }
  cv.setTextDatum(top_left);
  pousser();
}
void gererTactileWifi(bool appui, int x, int y) {
  if (!appui) return;
  if (page == 2) {
    if (y >= 204) {
      if (x < 96) page = 6;
      else if (x < 162) { if (decalR > 0) decalR--; }
      else if (x < 228) { if (decalR + 5 < nbR) decalR++; }
      else { lancerScan(); }
      bip(700, 40); return;
    }
    if (y < 21) { emplacement = (emplacement == 2) ? 1 : 2; bip(700, 40); return; }
    if (y >= 22 && y < 192) {
      int k = decalR + (y - 22) / 34;
      if (k < nbR) { nomChoisi = listeR[k].nom; int j = indexConnu(nomChoisi); mdpSaisi = j >= 0 ? connuM[j] : String(""); majKb = false; symbKb = false; bip(800, 50); if (j >= 0 || !listeR[k].ferme) validerWifi(); else page = 3; }
    }
  } else if (page == 3) {
    Touche t[60]; int n = construireClavier(t);
    for (int i = 0; i < n; i++) {
      if (x >= t[i].x && x < t[i].x + t[i].w && y >= t[i].y && y < t[i].y + t[i].h) {
        int c = t[i].code; bip(900, 25);
        if (c > 0) { if (mdpSaisi.length() < 63) mdpSaisi += (char)c; if (majKb && !symbKb) majKb = false; }
        else if (c == -1) majKb = !majKb;
        else if (c == -2) { if (mdpSaisi.length()) mdpSaisi.remove(mdpSaisi.length() - 1); }
        else if (c == -3) symbKb = !symbKb;
        else if (c == -4) { if (mdpSaisi.length() < 63) mdpSaisi += ' '; }
        else if (c == -5) page = 2;
        else if (c == -6) voirMdp = !voirMdp;
        else if (c == -7) validerWifi();
        return;
      }
    }
  } else {
    if (y >= 204) { if (x < 160) { if (resultatConn == 2) { mdpSaisi = ""; page = 3; } else page = 2; } else page = 0; bip(700, 40); }
  }
}

// ---------- Page « Matériel » : tout ce que le Core2 mesure, test du son, mise à jour par Internet ----------
void dessinerMateriel() {
  cv.fillScreen(C(18, 20, 34)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  float gx = 0, gy = 0, gz = 0; if (M5.Imu.isEnabled()) M5.Imu.getGyro(&gx, &gy, &gz);
  int y = 4;
  cv.setTextColor(C(0, 230, 255)); cv.drawString("Matériel du Core2 - version " VERSION_PROGRAMME, 8, y); y += 16;
  cv.setTextColor(C(255, 255, 255));
  String l;
  l = "Pile : " + String(W.batterie) + " %   " + String(cacheTensionMv) + " mV   " + String(cacheCourantMa) + " mA"; cv.drawString(l, 8, y); y += 15;
  l = brancheUsb ? "Courant : branché" : "Courant : sur pile"; if (W.charge) l += ", en charge"; cv.drawString(l, 8, y); y += 15;
  if (W.wifiOk) l = "Wi-Fi : " + WiFi.SSID() + "  (" + String(W.rssi) + " dBm)"; else l = "Wi-Fi : non connecté"; cv.drawString(l, 8, y); y += 15;
  if (W.wifiOk) l = "Adresse : " + WiFi.localIP().toString(); else l = (direct || modeAcces) ? "Adresse : 192.168.4.1 (Wi-Fi direct)" : "Adresse : aucune"; cv.drawString(l, 8, y); y += 15;
  l = "Maison : "; l += R.ssid.length() ? R.ssid : String("(aucun)"); cv.drawString(l, 8, y); y += 15;
  l = "Téléphone : "; l += R.ssid2.length() ? R.ssid2 : String("(aucun)"); cv.drawString(l, 8, y); y += 15;
  l = "Inclinaison : " + String(ax, 2) + "  " + String(ay, 2) + "  " + String(az, 2); cv.drawString(l, 8, y); y += 15;
  l = "Rotation : " + String((int)gx) + "  " + String((int)gy) + "  " + String((int)gz); cv.drawString(l, 8, y); y += 15;
  l = "Micro : niveau " + String((int)W.niveauSon); cv.drawString(l, 8, y); y += 15;
  l = "Mémoire libre : " + String(ESP.getFreeHeap() / 1024) + " ko"; cv.drawString(l, 8, y); y += 15;
  cv.setTextColor(C(120, 255, 150));
  if (versionDispo.length()) l = "Mise à jour disponible : " + versionDispo; else if (infoMaj.length()) l = infoMaj; else l = "Mise à jour : pas encore vérifié";
  cv.drawString(l, 8, y);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(240, 240, 255));
  cv.fillRoundRect(4, 204, 90, 32, 8, C(52, 56, 96)); cv.drawString("Retour", 49, 220);
  cv.fillRoundRect(98, 204, 96, 32, 8, C(52, 56, 96)); cv.drawString("Test son", 146, 220);
  cv.fillRoundRect(198, 204, 118, 32, 8, C(50, 130, 80)); cv.drawString(versionDispo.length() ? "Mettre à jour" : "Vérifier", 257, 220);
  cv.setTextDatum(top_left);
  pousser();
}

// ---------- Cadre commun des pages d'outils ----------
void cadrePage(const char* titre) {
  cv.fillScreen(C(10, 12, 26));
  cv.fillRect(0, 0, 320, 22, C(24, 28, 60)); cv.drawFastHLine(0, 22, 320, C(0, 230, 255));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left); cv.setTextColor(C(0, 230, 255)); cv.drawString(titre, 8, 11);
  cv.setTextDatum(top_left);
}
void boutonBas(int x, int w, const char* lib, uint16_t coul) {
  cv.fillRoundRect(x, 206, w, 30, 8, coul); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(lib, x + w / 2, 221); cv.setTextDatum(top_left);
}
#include "inventaire.h"      // 3.1.67 : un sac par personnage, objets, visiteurs, compagnons (page 45)
void dessinerRecevoir() {      // page 34 : tout ce qu'il faut pour envoyer une mise à jour depuis le PC, en grand
  cadrePage("Recevoir une mise à jour");
  const bool co = (WiFi.status() == WL_CONNECTED); const uint32_t m = millis();
  long reste = ((int32_t)(finMaj - m) > 0) ? (long)((finMaj - m) / 1000UL) : 0;
  cv.setTextDatum(top_left); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210));
  cv.drawString("Réseau Wi-Fi", 10, 27); cv.drawString("Adresse (sur le même réseau que le PC)", 10, 69); cv.drawString("Code de mise à jour", 10, 119);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(co ? C(255, 255, 255) : C(255, 160, 120));
  cv.drawString(co ? WiFi.SSID() : String("connexion en cours..."), 10, 42);
  cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextColor(co ? C(0, 230, 255) : C(110, 110, 130));
  cv.drawString(co ? WiFi.localIP().toString() : String("pas encore d'adresse"), 10, 83);
  cv.setTextColor(C(255, 220, 120)); cv.drawString(codeMajTexte(), 10, 133);
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); cv.drawString("ou  http://core2-francais.local", 10, 168);
  cv.setFont(&fonts::lgfxJapanGothic_16);
  if (co) { cv.setTextColor(C(120, 255, 150)); cv.drawString("Prêt : le Core2 répond", 10, 184); } else { cv.setTextColor(C(255, 190, 110)); cv.drawString("Connexion au Wi-Fi...", 10, 184); }
  char b[20]; snprintf(b, sizeof(b), "reste %ld:%02ld", reste / 60, reste % 60); cv.setTextDatum(top_right); cv.setTextColor(C(190, 195, 230)); cv.drawString(b, 312, 184);
  cv.setTextDatum(top_left);
  boutonBas(4, 150, "Retour", C(52, 56, 96)); boutonBas(160, 156, "Reconnecter", C(50, 130, 80));
  pousser();
}
// ---------- Page 35 : « Mise à jour automatique » (Réglages > Mise à jour) ----------
void changerCanal(bool test) {      // test = branche corbeau (par défaut), stable = branche main ; mémorisé
  canalTest = test; vientDeMaj = false; prefs.putBool("canalmaj", test);
  versionDispo = ""; urlBinDispo = ""; shaDispo = ""; tailleDispo = 0; notesMaj = ""; infoMaj = ""; etatVerif = 0; majVoulue = false; prochaineVerif = 0;      // on revérifie sur le nouveau canal
}
void ouvrirMajAuto() {      // rallume le Wi-Fi (15 min), se reconnecte et vérifie tout de suite s'il existe une version plus récente
  finMaj = millis() + 900000UL; if ((int32_t)(finMaj - finBesoinNet) > 0) finBesoinNet = finMaj;
  WiFi.setSleep(false); if (WiFi.status() != WL_CONNECTED) changerDirect = true;
  infoMaj = "";
  etatVerif = 0; majVoulue = false; prochaineVerif = 0; page = 35;
}
void lancerMajAuto() {      // bouton « Mettre à jour » : tout se fait seul (Wi-Fi, vérification, téléchargement, installation, redémarrage)
  if (!brancheUsb && W.batterie < 30) { infoMaj = "Pile trop faible (" + String(W.batterie) + " %) : branche le Core2 ou recharge-le (30 % minimum)."; etatVerif = 3; bip(300, 150); return; }
  finMaj = millis() + 900000UL; if ((int32_t)(finMaj - finBesoinNet) > 0) finBesoinNet = finMaj;
  WiFi.setSleep(false); if (WiFi.status() != WL_CONNECTED) changerDirect = true;
  dernierEchec = "";
  vientDeMaj = false; infoMaj = ""; dernierEchec = ""; etatVerif = 0;
  demandeMaj = true;      // 3.1.71 : redémarrage en mode mise à jour (Wi-Fi + connexion sécurisée seulement, mémoire intacte) : il vérifie puis installe s'il y a mieux
}
static void paragrapheMaj(const String& s, int x, int& y, int maxc, int pas, int maxl) {      // texte coupé aux espaces
  int deb = 0, l = 0;
  while (deb < (int)s.length() && l < maxl) {
    int fin = deb + maxc; if (fin >= (int)s.length()) fin = s.length();
    else { int k = s.lastIndexOf(' ', fin); if (k > deb) fin = k; }
    cv.drawString(s.substring(deb, fin), x, y); y += pas; l++; deb = fin; while (deb < (int)s.length() && (s[deb] == ' ' || s[deb] == '\n')) deb++;
  }
}
void dessinerMajAuto() {
  cadrePage("Mise à jour");
  const bool co = (WiFi.status() == WL_CONNECTED); const uint32_t m = millis();
  static bool vouluAvant = false;
  if (majVoulue && m - debutAttenteMaj > 150000) { majVoulue = false; etatVerif = 3; infoMaj = "Pas de réponse d'Internet après 150 s : vérifie ta box ou le partage du téléphone. " + memTexte() + "."; traceMaj(infoMaj); }
  if (vouluAvant && !majVoulue && !demandeMaj && !versionDispo.length() && (int32_t)(finMaj - m) > 15000 && !wifiToujours) finMaj = m + 15000;      // fini sans mise à jour : le Wi-Fi reprend son économie dans 15 s
  vouluAvant = majVoulue;
  cv.setTextDatum(middle_center); cv.setFont(&fonts::lgfxJapanGothic_12); cv.fillRoundRect(176, 3, 80, 17, 6, C(52, 56, 96)); cv.setTextColor(C(220, 225, 255)); cv.drawString("Envoi PC", 216, 12);
  cv.setTextDatum(top_left); cv.setTextColor(C(150, 160, 210));
  cv.drawString(String("Installée : ") + VERSION_PROGRAMME + "     Canal : " + (canalTest ? "test" : "stable"), 8, 27);
  cv.setFont(&fonts::lgfxJapanGothic_16);
  String l1; uint16_t c1;
  if (dernierEchec.length() && !majVoulue) { l1 = "Rien n'a été installé"; c1 = C(255, 150, 120); }
  else if (vientDeMaj && !majVoulue && !versionDispo.length() && etatVerif != 3) { l1 = "Mis à jour en " VERSION_PROGRAMME; c1 = C(120, 255, 150); }
  else if (majVoulue && !co) { l1 = "Connexion au Wi-Fi..."; c1 = C(255, 190, 110); }
  else if (majVoulue) { l1 = "Recherche en cours..."; c1 = C(255, 220, 120); }
  else if (versionDispo.length()) { l1 = "Disponible : " + versionDispo; c1 = C(120, 255, 150); }
  else if (!co) { l1 = "Connexion au Wi-Fi..."; c1 = C(255, 190, 110); }
  else if (etatVerif <= 1) { l1 = "Recherche d'une version..."; c1 = C(255, 220, 120); }
  else if (etatVerif == 2) { l1 = "À jour : version " VERSION_PROGRAMME; c1 = C(120, 255, 150); }
  else { l1 = "Rien n'a été installé"; c1 = C(255, 150, 120); }
  cv.setTextColor(c1); cv.drawString(l1, 8, 43);
  cv.setFont(&fonts::lgfxJapanGothic_12); int y = 65;
  if (dernierEchec.length() && !majVoulue) { cv.setTextColor(C(255, 190, 130)); paragrapheMaj(dernierEchec, 8, y, 48, 13, 8); }
  else if (versionDispo.length() && notesMaj.length()) { cv.setTextColor(C(0, 230, 255)); cv.drawString("Nouveautés :", 8, y); y += 14; cv.setTextColor(C(220, 225, 245)); String n = notesMaj; n.replace("\n", "  |  "); paragrapheMaj(n, 8, y, 48, 13, 6); }
  else if (infoMaj.length()) { cv.setTextColor(C(255, 190, 130)); paragrapheMaj(infoMaj, 8, y, 48, 13, 4); }
  else if (co && etatVerif == 2 && !versionDispo.length()) { cv.setTextColor(C(190, 195, 230)); cv.drawString("Rien de nouveau sur ce canal.", 8, y); }
  cv.setTextColor(C(150, 160, 210));
  { char b[48]; snprintf(b, sizeof(b), "Pile %d %%%s", W.batterie, brancheUsb ? " (branché)" : ((W.batterie < 30) ? " : trop faible, 30 % minimum" : "")); cv.setTextColor((!brancheUsb && W.batterie < 30) ? C(255, 130, 110) : C(150, 160, 210)); cv.drawString(b, 8, 172); }
  cv.setTextColor(C(150, 160, 210)); cv.drawString(co ? "Wi-Fi : " + WiFi.SSID() : String("Wi-Fi : pas encore connecté"), 8, 187);
  cv.setFont(&fonts::lgfxJapanGothic_16);
  boutonBas(4, 78, "Retour", C(52, 56, 96));
  boutonBas(86, 112, canalTest ? "Canal : test" : "Canal : stable", canalTest ? C(110, 70, 130) : C(50, 100, 150));
  boutonBas(202, 114, majVoulue ? "Recherche..." : (versionDispo.length() ? "Installer" : "Mettre à jour"), majVoulue ? C(90, 90, 100) : C(50, 150, 80));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.fillRoundRect(236, 178, 80, 22, 6, C(52, 56, 96)); cv.setTextDatum(middle_center); cv.setTextColor(C(220, 225, 255)); cv.drawString("Journal", 276, 189); cv.setTextDatum(top_left);
  pousser();
}
static int journalDecal = 0;
void dessinerJournalMaj() {      // page 49 : journal des mises à jour (le plus récent en haut), gardé même après un redémarrage
  cadrePage("Journal des mises à jour");
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  String j = journalLire(); static String lignes[80]; int n = 0, deb = 0;
  while (deb < (int)j.length() && n < 80) { int k = j.indexOf('\n', deb); if (k < 0) k = j.length(); if (k > deb) lignes[n++] = j.substring(deb, k); deb = k + 1; }      // ordre du temps
  if (journalDecal > n - 1) journalDecal = n > 0 ? n - 1 : 0;
  int y = 26;
  if (!n) { cv.setTextColor(C(190, 195, 230)); cv.drawString("Rien encore : aucune mise à jour n'a été tentée.", 6, y); }
  for (int i = n - 1 - journalDecal; i >= 0 && y < 190; i--) {      // le plus récent en haut
    const String& l = lignes[i]; const bool mauvais = l.indexOf("ECHEC") >= 0 || l.indexOf("RATE") >= 0 || l.indexOf("RETOUR") >= 0 || l.indexOf("refus") >= 0; const bool bon = l.indexOf("INSTALLEE") >= 0 || l.indexOf("REUSSI") >= 0;
    cv.setTextColor(mauvais ? C(255, 160, 130) : (bon ? C(120, 255, 150) : C(220, 225, 245)));
    paragrapheMaj(l, 6, y, 52, 12, 3); y += 2;
  }
  cv.setTextColor(C(150, 160, 210)); cv.drawString("haut = plus récent, bas = plus ancien", 6, 192);
  boutonBas(4, 92, "Retour", C(52, 56, 96)); boutonBas(104, 212, majAuto ? "Mises à jour auto : oui" : "Mises à jour auto : non", majAuto ? C(50, 150, 80) : C(110, 70, 70));
  pousser();
}
#include "noel.h"      // 3.1.69 : Noël (décor, bonnets, traîneau, jeu, sac, musiques)
#include "ecran_led.h"      // 3.1.47 : écran LED Bluetooth (page 36), prolongement du Core2
struct Tuile { const char* nom; int page; uint16_t coul; };
static const Tuile TUILES[] = {
  {"Matinale", 31, 0x8B00}, {"Accueil", 0, 0x2C6B}, {"Radar Wi-Fi", 7, 0x0A5F}, {"Analyseur", 8, 0x8A0F},
  {"Détection", 9, 0x021F}, {"Météo", 10, 0x0C7A}, {"Horloge", 11, 0x6A1F},
  {"Niveau", 12, 0x05EB}, {"Sonomètre", 13, 0xFB40}, {"Lampe", 14, 0x8420},
  {"Réglages", 1, 0x4A4F}, {"Matériel", 5, 0x3269}, {"Apparence", 15, 0xC1E8}, {"Jeux", 20, 0x2D6B}, {"Wi-Fi", 2, 0x03B5},
#if AVEC_CORBEAU
  {"Corbeaux", 32, 0x7000},
#endif
#if AVEC_SHARINGAN
  {"Dex", 33, 0x9000},
#endif
  {"Écran LED", 36, 0x04B2}, {"Carte SD", 44, 0x5B0C}, {"Fichiers", 50, 0x3B8C}, {"Noël", 46, 0xA0A4},
};
static const int NB_TUILES = sizeof(TUILES) / sizeof(TUILES[0]);
static int tuilesVis[24], nbVis = 0;
static int pasTuiles() { return nbVis > 18 ? 30 : 35; }      // 3.1.51 : au-delà de 6 rangées, les tuiles se resserrent un peu pour tenir à l'écran
static void listerTuiles() { nbVis = 0; for (int i = 0; i < NB_TUILES && nbVis < 24; i++) if (matVisible || TUILES[i].page != 31) tuilesVis[nbVis++] = i; }      // la Matinale est masquée tant que le réglage est coupé
#include "globe.h"      // 3.1.62 : le menu Globe
static int menuPage = 0;      // 3.1.76 : neuf tuiles de 100 x 48 par page, boutons < et > de 76 x 48 en bas
void dessinerMenu() {
  if (menuMode) { dessinerGlobe(); return; }
  cadrePage("Menu");
  listerTuiles();
  const int pages = max(1, (nbVis + 8) / 9); if (menuPage >= pages) menuPage = 0;
  cv.fillRoundRect(176, 2, 84, 18, 6, C(70, 50, 100)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Globe", 218, 11); cv.setTextDatum(top_left);
  for (int j = 0; j < 9; j++) {
    const int k = menuPage * 9 + j; if (k >= nbVis) break;
    const int i = tuilesVis[k]; const int c = j % 3, r = j / 3; const int x = 6 + c * 104, y = 26 + r * 52;
    cv.fillRoundRect(x, y, 100, 48, 8, TUILES[i].coul); cv.drawRoundRect(x, y, 100, 48, 8, C(120, 160, 220));
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(TUILES[i].nom, x + 50, y + 24);
  }
  cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  cv.fillRoundRect(4, 190, 76, 48, 10, pages > 1 ? C(52, 56, 96) : C(26, 28, 46)); cv.drawString("<", 42, 213);
  cv.fillRoundRect(240, 190, 76, 48, 10, pages > 1 ? C(52, 56, 96) : C(26, 28, 46)); cv.drawString(">", 278, 213);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(190, 200, 240)); cv.drawString(String("Page ") + (menuPage + 1) + " / " + pages, 160, 213);
  cv.setTextDatum(top_left); pousser();
}
void dessinerRadarWifi() {
  cadrePage("Radar Wi-Fi");
  if (scanEnCours) lireScan();
  int cx = 110, cy = 120, R0 = 86;
  for (int k = 1; k <= 3; k++) cv.drawCircle(cx, cy, R0 * k / 3, C(30, 70, 60));
  cv.drawFastHLine(cx - R0, cy, R0 * 2, C(30, 70, 60)); cv.drawFastVLine(cx, cy - R0, R0 * 2, C(30, 70, 60));
  float bal = (millis() % 3000) / 3000.0f * 6.283f;
  cv.drawLine(cx, cy, cx + (int)(cosf(bal) * R0), cy + (int)(sinf(bal) * R0), C(0, 230, 120));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  for (int i = 0; i < nbR && i < 12; i++) {
    float d = distanceWifi(listeR[i].dbm); float rr = constrain(d / 30.0f, 0.05f, 1.0f) * R0;
    float ang = (i * 2.399f);
    int x = cx + (int)(cosf(ang) * rr), y = cy + (int)(sinf(ang) * rr);
    uint16_t c = listeR[i].dbm > -60 ? C(120, 255, 150) : (listeR[i].dbm > -72 ? C(255, 220, 90) : C(255, 120, 110));
    cv.fillCircle(x, y, 3, c);
    String n = listeR[i].nom; if (n.length() > 8) n = n.substring(0, 8);
    int tx = 206, ty = 28 + i * 15; cv.setTextColor(c); cv.drawString(n, tx, ty);
    cv.setTextColor(C(150, 160, 200)); cv.drawString(String(d, d < 10 ? 1 : 0) + " m", 290, ty);
  }
  cv.setTextColor(C(150, 160, 200)); cv.drawString(String(nbR) + " réseaux - distance estimée", 6, 196);
  boutonBas(4, 100, "Menu", C(52, 56, 96)); boutonBas(214, 102, scanEnCours ? "..." : "Chercher", C(50, 100, 150));
  pousser();
}
void dessinerAnalyseur() {
  cadrePage("Analyseur réseau (observation)");
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  if (!sniffActif) {
    cv.setTextColor(C(220, 225, 255));
    cv.drawString("Observe le trafic Wi-Fi autour (comme un analyseur", 8, 34);
    cv.drawString("de réseau). Le Wi-Fi normal se met en pause pendant", 8, 50);
    cv.drawString("l'analyse, puis se reconnecte à l'arrêt.", 8, 66);
    boutonBas(4, 100, "Menu", C(52, 56, 96)); boutonBas(176, 140, "Démarrer l'analyse", C(50, 130, 80));
    pousser(); return;
  }
  uint32_t g = sniffType[0], co = sniffType[1], da = sniffType[2];
  cv.setTextColor(C(0, 230, 255)); cv.drawString("Canal écouté : " + String(canalSniff) + "   " + String(sniffParSeconde) + " trames/s", 8, 30);
  cv.setTextColor(C(255, 255, 255));
  cv.drawString("Gestion : " + String(g), 8, 50); cv.drawString("Contrôle : " + String(co), 8, 66); cv.drawString("Données : " + String(da), 8, 82);
  cv.drawString("Total : " + String(sniffTotal), 8, 98);
  cv.drawString("Activité par canal :", 8, 118);
  uint32_t mx = 1; for (int c = 1; c <= 13; c++) if (sniffCanal[c] > mx) mx = sniffCanal[c];
  for (int c = 1; c <= 13; c++) {
    int x = 8 + (c - 1) * 23, h = (int)(60.0f * sniffCanal[c] / mx); if (h < 1 && sniffCanal[c]) h = 1;
    cv.fillRect(x, 192 - h, 18, h, c == canalSniff ? C(0, 230, 120) : C(80, 120, 200));
    cv.setTextColor(C(150, 160, 200)); cv.drawString(String(c), x + 4, 194);
  }
  boutonBas(4, 100, "Menu", C(52, 56, 96)); boutonBas(176, 140, "Arrêter l'analyse", C(130, 60, 60));
  pousser();
}
void dessinerDetection() {
  cadrePage("Détection de mouvement (Wi-Fi)");
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left);
  if (!detection) {
    cv.setTextColor(C(220, 225, 255));
    cv.drawString("Repère un mouvement (une personne qui bouge) en", 8, 34);
    cv.drawString("mesurant les perturbations des ondes Wi-Fi autour.", 8, 50);
    cv.drawString("Le Wi-Fi se met en pause pendant la mesure.", 8, 66);
    cv.drawString("Ce n'est pas une image : c'est un détecteur.", 8, 82);
    boutonBas(4, 100, "Menu", C(52, 56, 96)); boutonBas(176, 140, "Démarrer", C(50, 130, 80));
    pousser(); return;
  }
  cv.fillRoundRect(8, 28, 304, 38, 8, mouvement ? C(120, 30, 40) : C(18, 48, 34));
  cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center);
  cv.setTextColor(mouvement ? C(255, 120, 120) : C(120, 255, 150));
  cv.drawString(mouvement ? "Mouvement détecté" : "Calme", 160, 47);
  cv.setTextDatum(top_left); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 200));
  cv.drawString("Canal " + String(canalDet) + "   agitation " + String(mvtNiveau, 1) + "  (repos " + String(mvtBase, 1) + ")", 8, 72);
  int base = 192;
  cv.drawFastHLine(8, base, 300, C(40, 60, 80));
  for (int i = 0; i < (int)sizeof(histMvt); i++) {
    int idx = (histMvtPos + i) % (int)sizeof(histMvt); int h = histMvt[idx];
    cv.drawFastVLine(8 + i, base - h, h, h > 40 ? C(255, 120, 110) : C(0, 200, 140));
  }
  boutonBas(4, 100, "Menu", C(52, 56, 96)); boutonBas(176, 140, "Arrêter", C(130, 60, 60));
  pousser();
}
void dessinerMeteoPage() {
  cadrePage("Météo");
  cv.setTextDatum(top_left);
  if (!W.meteoValide) { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(220, 225, 255)); cv.drawString(W.wifiOk ? "Récupération de la météo..." : "Pas de Wi-Fi : météo indisponible.", 10, 60); }
  else {
    const char* desc = "Ciel clair"; int c = W.codeMeteo;
    if (c == 0) desc = "Ciel dégagé"; else if (c <= 2) desc = "Peu nuageux"; else if (c == 3) desc = "Couvert";
    else if (c <= 48) desc = "Brouillard"; else if (c <= 57) desc = "Bruine"; else if (c <= 67) desc = "Pluie";
    else if (c <= 77) desc = "Neige"; else if (c <= 82) desc = "Averses"; else if (c <= 86) desc = "Averses de neige"; else desc = "Orage";
    cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(top_center); cv.setTextColor(C(0, 230, 255)); cv.drawString(String(W.temperature, 1) + " °C", 160, 50);
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(240, 240, 255)); cv.drawString(desc, 160, 92);
    cv.setTextDatum(top_left); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 200));
    cv.drawString("Lieu : " + String(R.lat, 2) + ", " + String(R.lon, 2) + "  (réglable dans Réglages)", 8, 150);
    cv.drawString("Mis à jour il y a " + String((millis() - W.derniereMeteo) / 60000) + " min", 8, 170);
  }
  boutonBas(4, 100, "Menu", C(52, 56, 96)); boutonBas(214, 102, "Actualiser", C(50, 100, 150));
  pousser();
}
void dessinerHorloge() {
  cadrePage("Horloge");
  struct tm t; bool ok = getLocalTime(&t, 0);
  cv.setTextDatum(top_center);
  if (ok) {
    char h[16]; snprintf(h, sizeof(h), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    cv.setFont(&fonts::lgfxJapanGothic_40); cv.setTextColor(C(0, 230, 255)); cv.drawString(h, 160, 40);
    static const char* J[] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
    char d[40]; snprintf(d, sizeof(d), "%s %02d/%02d/%04d", J[t.tm_wday], t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(240, 240, 255)); cv.drawString(d, 160, 92);
  } else { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 160, 120)); cv.drawString("Heure en attente du Wi-Fi...", 160, 60); }
  uint32_t ch = chronoMarche ? (millis() - chronoDebut) : chronoFige;
  char cbuf[20]; snprintf(cbuf, sizeof(cbuf), "%02lu:%02lu.%lu", (unsigned long)(ch / 60000), (unsigned long)((ch / 1000) % 60), (unsigned long)((ch / 100) % 10));
  cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextColor(C(255, 230, 90)); cv.drawString(String("Chrono ") + cbuf, 160, 128);
  cv.setTextDatum(top_left);
  boutonBas(4, 100, "Menu", C(52, 56, 96));
  boutonBas(112, 96, chronoMarche ? "Arrêter" : "Départ", chronoMarche ? C(130, 60, 60) : C(50, 130, 80));
  boutonBas(214, 102, "Remettre 0", C(52, 56, 96));
  pousser();
}
void dessinerNiveau() {
  cadrePage("Niveau à bulle");
  int cx = 160, cy = 120, R0 = 78;
  cv.drawCircle(cx, cy, R0, C(80, 120, 200)); cv.drawCircle(cx, cy, 14, C(80, 120, 200));
  cv.drawFastHLine(cx - R0, cy, R0 * 2, C(40, 60, 110)); cv.drawFastVLine(cx, cy - R0, R0 * 2, C(40, 60, 110));
  int bx = cx + (int)(constrain(ax, -1.0f, 1.0f) * R0), by = cy + (int)(constrain(ay, -1.0f, 1.0f) * R0);
  bool plat = fabs(ax) < 0.03f && fabs(ay) < 0.03f;
  cv.fillCircle(bx, by, 12, plat ? C(120, 255, 150) : C(0, 230, 255));
  float angle = atan2f(sqrtf(ax * ax + ay * ay), fabs(az)) * 57.3f;
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(top_left); cv.setTextColor(C(240, 240, 255));
  cv.drawString("Inclinaison : " + String(angle, 1) + " deg", 8, 30);
  cv.setTextColor(plat ? C(120, 255, 150) : C(150, 160, 200)); cv.drawString(plat ? "À plat" : "Penché", 8, 48);
  boutonBas(4, 100, "Menu", C(52, 56, 96));
  pousser();
}
void dessinerSonometre() {
  cadrePage("Sonomètre");
  histSon[histSonPos] = (uint8_t)constrain((int)(W.niveauSon / 40.0f), 0, 150); histSonPos = (histSonPos + 1) % 220;
  for (int i = 0; i < 220; i++) {
    int idx = (histSonPos + i) % 220; int h = histSon[idx]; if (h > 150) h = 150;
    uint16_t c = h > 110 ? C(255, 90, 90) : (h > 60 ? C(255, 220, 90) : C(120, 255, 150));
    cv.drawFastVLine(50 + i, 190 - h, h, c);
  }
  cv.drawFastHLine(50, 190, 220, C(60, 70, 120));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(top_left); cv.setTextColor(C(0, 230, 255));
  cv.drawString("Niveau : " + String((int)W.niveauSon), 8, 30);
  cv.setTextColor(C(150, 160, 200)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Micro - bruit autour", 8, 52);
  boutonBas(4, 100, "Menu", C(52, 56, 96));
  pousser();
}
void dessinerLampe() {
  int niv = lampeNiveau;
  cv.fillScreen(C(niv, niv, niv > 240 ? niv - 10 : niv));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_left); cv.setTextColor(C(40, 40, 40)); cv.drawString("Lampe - glisse pour régler", 8, 6);
  int bw = (int)(300.0f * niv / 255.0f); cv.fillRoundRect(10, 206, 300, 16, 6, C(180, 180, 180)); cv.fillRoundRect(10, 206, bw, 16, 6, C(90, 90, 90));
  cv.fillRoundRect(4, 180, 90, 20, 6, C(60, 60, 60)); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("Menu", 49, 190); cv.setTextDatum(top_left);
  pousser();
}

// ---------- Pages d'apparence : personnage, couleurs, corps, caractères, réactions (l'aperçu vivant est toujours visible à droite) ----------
static const uint8_t PAL[10][3] = {{0, 0, 0}, {220, 45, 40}, {255, 140, 30}, {255, 220, 60}, {70, 230, 120}, {0, 220, 255}, {70, 110, 255}, {170, 100, 255}, {255, 70, 170}, {235, 235, 255}};
static const char* NOMS_PAL[10] = {"Aucune", "Rouge", "Orange", "Jaune", "Vert", "Cyan", "Bleu", "Violet", "Rose", "Blanc"};
static const char* NOMS_MILIEU[4] = {"Air", "Eau", "Huile", "Miel"};
static const uint8_t VAL_MILIEU[4] = {0, 35, 60, 90}, VAL_POIDS[5] = {10, 30, 50, 70, 95}, VAL_GRAV[4] = {50, 100, 140, 200}, VAL_SAUT[4] = {0, 50, 100, 200}, VAL_REB[4] = {10, 33, 60, 90};
static const char* NOMS_0G[3] = {"Flotte", "Chute lente", "Lune"};
static const int HUMS[6] = {ENERVE, TRISTE, FROID, CHAUD, CONTENT, PEUR};
static const char* NOMS_HUM[6] = {"Énervé", "Triste", "Froid", "Chaud", "Content", "Peur"};
static int suivantVal(const uint8_t* tab, int n, int val) { int i = 0, d = 999; for (int k = 0; k < n; k++) { int dd = abs((int)tab[k] - val); if (dd < d) { d = dd; i = k; } } return tab[(i + 1) % n]; }
static int indexVal(const uint8_t* tab, int n, int val) { int i = 0, d = 999; for (int k = 0; k < n; k++) { int dd = abs((int)tab[k] - val); if (dd < d) { d = dd; i = k; } } return i; }
static int palIdx(const uint8_t* c) { for (int i = 1; i < 10; i++) if (PAL[i][0] == c[0] && PAL[i][1] == c[1] && PAL[i][2] == c[2]) return i; return 0; }

void dessinerApercu() {       // l'encadré toujours visible : le personnage vit pendant qu'on règle
  cv.fillRoundRect(200, 28, 116, 172, 8, C(10, 8, 28)); cv.drawRoundRect(200, 28, 116, 172, 8, C(0, 230, 255));
  cv.setClipRect(202, 30, 112, 168);
  modeApercu = true;
  dessinerPersonnage(258 + (int)(P.x * 14), 124 + (int)(P.y * 8), 0.62f);
  modeApercu = false;
  cv.clearClipRect();
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(190, 200, 240)); cv.setTextDatum(top_center); cv.drawString(FA.nom, 258, 32);
  { const int pr = croissanceProgres(R.perso); cv.fillRoundRect(208, 136, 100, 6, 3, C(50, 55, 90)); cv.fillRoundRect(208, 136, max(3, pr), 6, 3, C(60, 190, 110)); cv.setTextColor(C(170, 215, 190)); cv.drawString(croissanceDecompte(R.perso), 258, 143); const String nf = croissanceForme(R.perso); if (nf.length()) { cv.setTextColor(C(120, 230, 255)); cv.drawString(nf.startsWith("Prochaine forme : ") ? String("+ ") + nf.substring(17) : nf, 258, 156); } }
  cv.setTextDatum(top_left);
}
static void ligneRegl(int y, const char* lib, const String& val, const uint8_t* pas) {
  cv.fillRoundRect(4, y, 192, 23, 6, C(34, 38, 78)); cv.drawRoundRect(4, y, 192, 23, 6, C(0, 150, 200));
  cv.setTextDatum(middle_left); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(190, 200, 240)); cv.drawString(lib, 10, y + 12);
  cv.setTextDatum(middle_right); cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255));
  if (pas) { cv.fillRoundRect(172, y + 4, 20, 15, 3, (pas[0] || pas[1] || pas[2]) ? C(pas[0], pas[1], pas[2]) : C(60, 60, 80)); cv.drawRoundRect(172, y + 4, 20, 15, 3, C(255, 255, 255)); cv.drawString(val, 168, y + 12); }
  else cv.drawString(val, 190, y + 12);
  cv.setTextDatum(top_left);
}
void dessinerApparence() {
  cadrePage("Mon personnage");
  uint8_t cr[3] = {FA.r, FA.g, FA.b};
  ligneRegl(28, "Personnage", String(FA.nom), nullptr);
  ligneRegl(53, "Couleur", FA.couleurAuto ? String("Auto") : String(palIdx(cr) ? NOMS_PAL[palIdx(cr)] : "Autre"), FA.couleurAuto ? PAL[0] : cr);
  ligneRegl(78, "Couleur selon l'humeur", FA.humeurCouleur ? "Oui" : "Non", nullptr);
  ligneRegl(103, "Corps, poids, gravité", ">", nullptr);
  ligneRegl(128, "Caractères", ">", nullptr);
  ligneRegl(153, "Aime / déteste", ">", nullptr);
  ligneRegl(178, "Couleurs des humeurs", ">", nullptr);
  dessinerApercu(); boutonBas(4, 100, "Menu", C(52, 56, 96)); pousser();
}
void dessinerReactions() {
  cadrePage("Aime ou déteste ?");
  cv.setFont(&fonts::lgfxJapanGothic_12);
  for (int i = 0; i < EV_NB; i++) {
    int y = 28 + i * 15; int a = FA.aime[i];
    cv.fillRoundRect(4, y, 192, 14, 4, a > 0 ? C(30, 100, 60) : (a < 0 ? C(120, 40, 50) : C(40, 44, 80)));
    cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_left); cv.drawString(NOMS_EV[i], 8, y + 7);
    cv.setTextDatum(middle_right); cv.drawString(a > 0 ? "Aime" : (a < 0 ? "Déteste" : "Neutre"), 192, y + 7);
  }
  cv.setTextDatum(top_left); dessinerApercu(); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void dessinerCaracteres() {
  cadrePage("Caractères (0 à 100)");
  for (int i = 0; i < 5; i++) {
    int y = 34 + i * 34;
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left); cv.setTextColor(C(240, 240, 255)); cv.drawString(NOMS_CARACT[i], 6, y + 10);
    cv.fillRoundRect(84, y, 106, 20, 5, C(30, 34, 70)); cv.fillRoundRect(84, y, max(4, (int)(106 * FA.carac[i] / 100)), 20, 5, C(0, 170, 220));
    cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(String(FA.carac[i]), 137, y + 10);
  }
  cv.setTextDatum(top_left); dessinerApercu(); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void dessinerCouleursHumeur() {
  cadrePage("Couleur selon l'humeur");
  for (int i = 0; i < 6; i++) { const uint8_t* c = FA.cHum[HUMS[i]]; int pi = palIdx(c); bool aucune = !c[0] && !c[1] && !c[2]; ligneRegl(28 + i * 25, NOMS_HUM[i], aucune ? String("Aucune") : String(pi ? NOMS_PAL[pi] : "Autre"), c); }
  dessinerApercu(); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void dessinerCorps() {
  cadrePage("Corps : poids et gravité");
  ligneRegl(28, "Poids", String(FA.poids), nullptr);
  ligneRegl(53, "Milieu", NOMS_MILIEU[indexVal(VAL_MILIEU, 4, FA.milieu)], nullptr);
  ligneRegl(78, "Force de la gravité", String(FA.gravite) + " %", nullptr);
  ligneRegl(103, "Sans gravité", NOMS_0G[constrain(FA.mode0g, 0, 2)], nullptr);
  ligneRegl(128, "Saut", FA.saut == 0 ? String("Aucun") : String(FA.saut) + " %", nullptr);
  ligneRegl(153, "Rebond", String(FA.rebond), nullptr);
  if (FA.forme == 3) ligneRegl(178, "Finesse de Nano", fluFin == 0 ? "Fin" : (fluFin == 2 ? "Léger" : "Normal"), nullptr);
  else { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(190, 200, 240)); cv.drawString("Incline le Core2 pour voir l'effet", 6, 182); }
  dessinerApercu(); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void gererTactileApparence(const m5::touch_detail_t& t) {
  int x = t.x, y = t.y; bool clic = t.wasPressed();
  if (clic && page == 15) retourSous = 15;
  if (clic && y >= 206 && x < 104) { page = (page == 15) ? pageRetourPerso : retourSous; bip(700, 40); return; }
  Fiche& f = FA;
  if (page == 17) {
    if (t.isPressed() && x >= 80 && x <= 194) for (int i = 0; i < 5; i++) { int ry = 34 + i * 34; if (y >= ry - 4 && y < ry + 26) f.carac[i] = constrain((x - 84) * 100 / 106, 0, 100); }
    if (t.wasReleased()) sauverFiche(R.perso);
    return;
  }
  if (!clic || x >= 200) return;
  bool modif = false;
  if (page == 15) {
    int l = (y - 28) / 25;
    if (l == 0) { changerPerso(R.perso + 1); sauverReglages(); bip(880, 40); }
    else if (l == 1) { uint8_t cr[3] = {f.r, f.g, f.b}; int n = f.couleurAuto ? 1 : (palIdx(cr) + 1) % 10; if (!f.couleurAuto && palIdx(cr) == 0) n = 1; if (n == 0) f.couleurAuto = true; else { f.couleurAuto = false; f.r = PAL[n][0]; f.g = PAL[n][1]; f.b = PAL[n][2]; } modif = true; }
    else if (l == 2) { f.humeurCouleur = !f.humeurCouleur; modif = true; }
    else if (l == 3) { page = 19; bip(700, 40); }
    else if (l == 4) { page = 17; bip(700, 40); }
    else if (l == 5) { page = 16; bip(700, 40); }
    else if (l == 6) { page = 18; bip(700, 40); }
  } else if (page == 16) {
    int l = (y - 28) / 15;
    if (l >= 0 && l < EV_NB) { f.aime[l] = (f.aime[l] == 0) ? 1 : ((f.aime[l] > 0) ? -1 : 0); modif = true; forcerReaction = true; reagir(l); forcerReaction = false; }
  } else if (page == 18) {
    int l = (y - 28) / 25;
    if (l >= 0 && l < 6) { int a = HUMS[l]; int n = (palIdx(f.cHum[a]) + 1) % 10; f.cHum[a][0] = PAL[n][0]; f.cHum[a][1] = PAL[n][1]; f.cHum[a][2] = PAL[n][2]; modif = true; attitude((Attitude)a, 4000); }
  } else if (page == 19) {
    int l = (y - 28) / 25;
    if (l == 0) f.poids = suivantVal(VAL_POIDS, 5, f.poids);
    else if (l == 1) f.milieu = suivantVal(VAL_MILIEU, 4, f.milieu);
    else if (l == 2) f.gravite = suivantVal(VAL_GRAV, 4, f.gravite);
    else if (l == 3) f.mode0g = (f.mode0g + 1) % 3;
    else if (l == 4) f.saut = suivantVal(VAL_SAUT, 4, f.saut);
    else if (l == 5) f.rebond = suivantVal(VAL_REB, 4, f.rebond);
    else if (l == 6 && FA.forme == 3) { fluFin = (fluFin + 1) % 3; fluAuto = 1.0f; prefs.putUChar("fluf", fluFin); }      // finesse de Nano : fin, normal, léger
    if (l >= 0 && l < 6) modif = true;
  }
  if (modif) { sauverFiche(R.perso); bip(880, 40); }
}


// ---------- Objets dans la pièce : une balle légère et une caisse lourde, posées au sol ----------
// Elles glissent selon leur poids quand on penche, ne collent jamais au personnage, et se déplacent au doigt.
struct Objet { float x, y, vx, vy, m, reb; int rayon; bool caisse; };
Objet objs[2] = {{0.35f, -0.2f, 0, 0, 0.4f, 0.6f, 8, false}, {-0.4f, 0.35f, 0, 0, 2.5f, 0.1f, 12, true}};
int objTenu = -1;
void objetsPhysique(float dt) {
  if (copieVar == 2) { copieX = cibleSolX[2]; copieY = cibleSolY[2]; } else { const Objet& oc = objs[copieVar == 1 ? 1 : 0]; copieX = oc.x; copieY = oc.y; }      // la place de l'objet que Nano copie
  if (!R.objets || phase() == OEUF || veille) return;
  bool dessus = (vue == 1), pes = R.actif[M_GRAVITE] && W.gravite;
  float sx = -gxL, sz = dessus ? gyL : gzL, pente = sqrtf(sx * sx + sz * sz);
  static uint32_t secVu = 0; bool secoue = dernierSecouement != secVu && millis() - dernierSecouement < 200; if (secoue) secVu = dernierSecouement;
  for (int i = 0; i < 2; i++) {
    Objet& o = objs[i];
    if (i == objTenu) { o.vx = o.vy = 0; continue; }
    float seuil = o.caisse ? 0.4f : 0.06f;
    if (pes && pente > seuil) { float k = (pente - seuil) / pente * (o.caisse ? 3.0f : 7.0f); o.vx += sx * k * dt; o.vy += sz * k * dt; }
    if (secoue) { o.vx += random(-100, 101) / (o.m * 220.0f); o.vy += random(-100, 101) / (o.m * 220.0f); }
    float f = expf(-(o.caisse ? 6.0f : 0.9f) * dt); o.vx *= f; o.vy *= f;
    o.x += o.vx * dt; o.y += o.vy * dt;
    const float lim = 0.8f;
    if (o.x > lim) { o.x = lim; o.vx = -o.vx * o.reb; } if (o.x < -lim) { o.x = -lim; o.vx = -o.vx * o.reb; }
    if (o.y > lim) { o.y = lim; o.vy = -o.vy * o.reb; } if (o.y < -lim) { o.y = -lim; o.vy = -o.vy * o.reb; }
    if (FA.forme >= 1 && !P.porte) {             // le personnage au sol pousse les objets (il ne les attire jamais)
      float dx = o.x - P.x, dy = o.y - P.y, d = sqrtf(dx * dx + dy * dy), rr = 0.14f + o.rayon / 220.0f;
      if (d < rr && d > 0.001f) {
        float nx = dx / d, ny = dy / d, push = rr - d;
        if (o.caisse && masse() < 1.5f) { P.x -= nx * push; P.y -= ny * push; }        // un léger ne pousse pas la caisse
        else { o.x += nx * push; o.y += ny * push; float vn = (o.vx - P.vx) * nx + (o.vy - P.vy) * ny; if (vn < 0) { o.vx -= vn * nx * (1.0f + o.reb); o.vy -= vn * ny * (1.0f + o.reb); } }
      }
    }
  }
  { Objet &a = objs[0], &b = objs[1]; float dx = b.x - a.x, dy = b.y - a.y, d = sqrtf(dx * dx + dy * dy), rr = (a.rayon + b.rayon) / 200.0f;   // la balle rebondit sur la caisse
    if (d < rr && d > 0.001f) { float nx = dx / d, ny = dy / d, push = rr - d, ta = b.m / (a.m + b.m); a.x -= nx * push * ta; a.y -= ny * push * ta; b.x += nx * push * (1 - ta); b.y += ny * push * (1 - ta);
      float vn = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny; if (vn < 0) { float j = -(1.0f + 0.5f) * vn / (1 / a.m + 1 / b.m); a.vx -= j / a.m * nx; a.vy -= j / a.m * ny; b.vx += j / b.m * nx; b.vy += j / b.m * ny; } } }
}
void dessinerObjets(bool devant) {
  if (!R.objets || phase() == OEUF) return;
  bool sol = FA.forme >= 1, dessus = (vue == 1);
  const HabPal hp = habPal(habEff(), true);      // la balle et la caisse prennent les couleurs de la pièce
  for (int i = 0; i < 2; i++) {
    const Objet& o = objs[i];
    bool av = sol ? (o.y < P.y) : false; if (av != devant) continue;     // ce qui est plus près de la vitre passe devant
    int sx, sy; float e; ecranSol(o.x, o.y, 0, sx, sy, e); int r = max(3, (int)(o.rayon * e * 1.15f));
    uint16_t bord = (i == objTenu) ? C(255, 255, 255) : (o.caisse ? hp.caisseB : C(255, 255, 255));
    if (dessus) {        // vus d'en haut
      cv.fillEllipse(sx + 3, sy + 3, r, r, C(30, 8, 46));
      if (!o.caisse) { cv.fillCircle(sx, sy, r, hp.balle); cv.drawCircle(sx, sy, r, bord); cv.drawFastHLine(sx - r + 2, sy, r * 2 - 4, (hp.balle >> 1) & 0x7BEF); cv.fillCircle(sx - r / 3, sy - r / 3, 2, C(255, 255, 255)); }
      else { cv.fillRect(sx - r, sy - r, r * 2, r * 2, mel565(hp.caisseF, hp.caisseT, 100)); cv.drawRect(sx - r, sy - r, r * 2, r * 2, bord); cv.drawRect(sx - r + 3, sy - r + 3, r * 2 - 6, r * 2 - 6, hp.caisseX); cv.drawLine(sx - r + 3, sy - r + 3, sx + r - 3, sy + r - 3, hp.caisseX); }
    } else {             // vus de face, posés au sol, avec leur ombre
      cv.fillEllipse(sx, sy, r + 1, max(2, r / 4), C(40, 10, 60));
      if (!o.caisse) { int cy = sy - r; cv.fillCircle(sx, cy, r, hp.balle); cv.drawCircle(sx, cy, r, bord); cv.fillCircle(sx - r / 3, cy - r / 3, 2, C(255, 255, 255)); }
      else {
        int dpx = max(2, r / 3), dpy = max(2, r / 4);       // la face du dessus de la caisse donne le volume
        cv.fillTriangle(sx - r, sy - r * 2, sx + r, sy - r * 2, sx + r - dpx, sy - r * 2 - dpy, hp.caisseT); cv.fillTriangle(sx - r, sy - r * 2, sx - r - dpx, sy - r * 2 - dpy, sx + r - dpx, sy - r * 2 - dpy, hp.caisseT);
        cv.fillRect(sx - r, sy - r * 2, r * 2, r * 2, hp.caisseF); cv.drawRect(sx - r, sy - r * 2, r * 2, r * 2, bord);
        cv.drawLine(sx - r, sy - r * 2, sx + r, sy, hp.caisseX); cv.drawLine(sx + r, sy - r * 2, sx - r, sy, hp.caisseX);
      }
    }
  }
}

// ---------- Chapeaux (gagnés avec les points des jeux) ----------
static const char* NOMS_CHAPEAU[4] = {"Aucun", "Casquette", "Couronne", "Haut-de-forme"};
static const uint16_t SEUIL_CHAPEAU[4] = {0, 20, 60, 120};
void dessinerChapeau(int px, int yTop, int w) {
  if (noelActif()) { noelChapeau(px, yTop, w); return; }      // 3.1.69 : pendant Noël, bonnet de Père Noël pour tous
  int h = FA.chapeau;
  if (h == 0 && !modeApercu && R.actif[M_METEO] && W.meteoValide && W.temperature < 8) {     // il fait froid dehors : bonnet à pompon
    cv.fillArc(px, yTop + 2, 0, w * 2 / 3, 180, 360, C(220, 50, 60)); cv.fillRect(px - w * 2 / 3, yTop - 2, w * 4 / 3, 5, C(240, 240, 250));
    cv.fillCircle(px, yTop - w * 2 / 3, max(3, w / 6), C(240, 240, 250)); return;
  }
  if (h <= 0 || h > 3) return;
  uint16_t rose = C(255, 40, 170), or_ = C(255, 215, 80), nuit = C(30, 30, 56);
  if (h == 1) { cv.fillRoundRect(px - w * 2 / 3, yTop - w / 2, w * 4 / 3, w / 2 + 2, 4, rose); cv.fillRect(px - w * 2 / 3, yTop - 2, w * 2, 4, rose); }
  else if (h == 2) { cv.fillRect(px - w / 2, yTop - w / 3, w, w / 3 + 1, or_); for (int i = -1; i <= 1; i++) cv.fillTriangle(px + i * w / 2 - w / 6, yTop - w / 3, px + i * w / 2 + w / 6, yTop - w / 3, px + i * w / 2, yTop - w * 2 / 3, or_); }
  else { cv.fillRect(px - w / 2, yTop - w * 3 / 4, w, w * 3 / 4, nuit); cv.drawRect(px - w / 2, yTop - w * 3 / 4, w, w * 3 / 4, rose); cv.fillRect(px - w * 3 / 4, yTop - 3, w * 3 / 2, 4, nuit); cv.drawFastHLine(px - w / 2, yTop - w / 5, w, rose); }
}

// ---------- Jeux : Attraper, Mémoire, Pierre-feuille-ciseaux ----------
void gagner(int n) { points += n; prefs.putUInt("pts", points); }
struct Chute { float x, y, v; uint8_t type; bool actif; };
static Chute chutes[6];
static int jAScore = 0, jAVies = 3, jAEtat = 0; static uint32_t jAPrec = 0, jAProchain = 0; static float jAx = 160;
void jeuAttraperDepart() { memset(chutes, 0, sizeof(chutes)); jAScore = 0; jAVies = 3; jAEtat = 1; jAx = 160; jAPrec = millis(); jAProchain = millis() + 600; }
void dessinerJeuAttraper() {
  uint32_t m = millis(); float dt = constrain((m - jAPrec) / 1000.0f, 0.0f, 0.05f); jAPrec = m;
  cadrePage("Attraper les étincelles");
  if (jAEtat == 1) {
    auto t = M5.Touch.getDetail();
    if (t.isPressed() && t.y < 200) jAx += (t.x - jAx) * 0.35f; else jAx += (-gxL) * 180.0f * dt;     // le doigt, ou l'inclinaison du Core2
    jAx = constrain(jAx, 24.0f, 296.0f);
    if (m > jAProchain) {
      for (int i = 0; i < 6; i++) if (!chutes[i].actif) { chutes[i].x = random(20, 300); chutes[i].y = 30; chutes[i].v = 60 + jAScore * 3 + random(40); chutes[i].type = (random(100) < 25) ? 1 : 0; chutes[i].actif = true; break; }
      jAProchain = m + max(350, 900 - jAScore * 15);
    }
    for (int i = 0; i < 6; i++) if (chutes[i].actif) {
      Chute& c = chutes[i]; c.y += c.v * dt;
      if (c.y > 150 && c.y < 190 && fabsf(c.x - jAx) < 28) {
        if (c.type == 0) { jAScore++; attitude(CONTENT, 600); jouer(S_MANGER); } else { jAVies--; attitude(ETOURDI, 700); jouer(S_CHOC); vibrer(80); }
        c.actif = false;
      } else if (c.y > 200) { if (c.type == 0) jAVies--; c.actif = false; }
    }
    if (jAVies <= 0) { jAEtat = 2; gagner(jAScore); led::noterScore(5, jAScore, jAScore >= 10); jouer(S_PILE); attitude(FA.carac[3] >= 60 ? ENERVE : TRISTE, 2500); }
  }
  for (int i = 0; i < 6; i++) if (chutes[i].actif) {
    const Chute& c = chutes[i]; int cx = (int)c.x, cy = (int)c.y;
    if (c.type == 0) { cv.fillCircle(cx, cy, 7, C(80, 255, 140)); cv.fillCircle(cx, cy, 3, C(255, 255, 255)); }
    else { cv.fillCircle(cx, cy, 8, C(255, 50, 60)); cv.drawLine(cx - 4, cy - 4, cx + 4, cy + 4, C(255, 255, 255)); cv.drawLine(cx + 4, cy - 4, cx - 4, cy + 4, C(255, 255, 255)); }
  }
  modeApercu = true; dessinerPersonnage((int)jAx, 168, 0.5f); modeApercu = false;
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(top_right); cv.drawString("Score " + String(jAScore), 314, 28);
  for (int i = 0; i < 3; i++) cv.fillRoundRect(8 + i * 18, 30, 14, 12, 3, i < jAVies ? C(255, 60, 120) : C(60, 40, 60));
  cv.setTextDatum(middle_center);
  if (jAEtat != 1) {
    cv.fillRoundRect(40, 70, 240, 60, 10, C(24, 28, 70)); cv.drawRoundRect(40, 70, 240, 60, 10, C(0, 230, 255));
    cv.drawString(jAEtat == 0 ? "Verts : attrape. Rouges : évite." : "Fini ! +" + String(jAScore) + " points", 160, 90); cv.drawString("Touche l'écran pour jouer", 160, 112);
  }
  cv.setTextDatum(top_left); boutonBas(4, 100, "Jeux", C(52, 56, 96)); pousser();
}

static uint8_t jMSeq[30]; static int jMLen = 0, jMPos = 0, jMEtat = 0, jMStep = 0, jMLum = -1; static uint32_t jMT = 0;
static const uint8_t COUL_M[4][3] = {{0, 220, 255}, {255, 70, 170}, {70, 230, 120}, {255, 220, 60}};
static const int FREQ_M[4] = {440, 554, 660, 880};
void jeuMemoireDepart() { jMLen = 1; jMSeq[0] = random(4); jMPos = 0; jMEtat = 1; jMT = millis() + 600; jMStep = 0; jMLum = -1; }
void dessinerJeuMemoire() {
  uint32_t m = millis();
  cadrePage("Mémoire : répète la suite");
  if (jMEtat == 1 && m >= jMT) {
    if (jMLum < 0) { jMLum = jMSeq[jMStep]; jMT = m + 450; bip(FREQ_M[jMLum], 130); }
    else { jMLum = -1; jMStep++; jMT = millis() + 200; if (jMStep >= jMLen) { jMEtat = 2; jMPos = 0; } }
  } else if (jMEtat == 2 && jMLum >= 0 && m > jMT) jMLum = -1;
  for (int i = 0; i < 4; i++) {
    int x = 12 + (i % 2) * 152, y = 30 + (i / 2) * 84; bool allume = (jMLum == i);
    uint16_t c = C(COUL_M[i][0], COUL_M[i][1], COUL_M[i][2]);
    cv.fillRoundRect(x, y, 144, 78, 10, allume ? c : ((c >> 2) & 0x39E7)); cv.drawRoundRect(x, y, 144, 78, 10, c);
  }
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_center);
  String msg = jMEtat == 0 ? "Touche pour jouer" : (jMEtat == 1 ? "Regarde..." : (jMEtat == 2 ? "À toi ! (" + String(jMPos) + "/" + String(jMLen) + ")" : "Perdu ! +" + String(max(0, jMLen - 1)) + " points"));
  cv.drawString(msg, 214, 222);
  cv.setTextDatum(top_left); boutonBas(4, 100, "Jeux", C(52, 56, 96)); pousser();
}
void toucheMemoire(int x, int y) {
  if (jMEtat == 0 || jMEtat == 3) { jeuMemoireDepart(); return; }
  if (jMEtat != 2 || y < 30 || y >= 198) return;
  int i = (x >= 164 ? 1 : 0) + (y >= 114 ? 2 : 0);
  jMLum = i; jMT = millis() + 220; bip(FREQ_M[i], 110);
  if (i == jMSeq[jMPos]) {
    jMPos++;
    if (jMPos >= jMLen) { if (jMLen >= 29) { jMEtat = 3; gagner(jMLen); led::noterScore(6, jMLen, true); attitude(CONTENT, 3000); return; } jMSeq[jMLen++] = random(4); jMEtat = 1; jMStep = 0; jMT = millis() + 800; jMLum = -1; attitude(CONTENT, 1000); }
  } else { jMEtat = 3; gagner(max(0, jMLen - 1)); led::noterScore(6, max(0, jMLen - 1), jMLen - 1 >= 5); attitude(FA.carac[3] >= 60 ? ENERVE : TRISTE, 2500); jouer(S_PILE); }
}

static int jPJoueur = -1, jPCore = -1, jPSerie = 0;
void dessinerMain(int x, int y, int type, uint16_t c) {       // mains carrées : pierre, feuille, ciseaux
  uint16_t fonce = (c >> 2) & 0x39E7;
  if (type == 0) { cv.fillRect(x - 15, y - 13, 30, 28, c); for (int i = 1; i < 4; i++) cv.drawFastVLine(x - 15 + i * 7, y - 13, 12, fonce); }
  else if (type == 1) { cv.fillRect(x - 15, y, 30, 16, c); for (int i = 0; i < 4; i++) cv.fillRect(x - 15 + i * 8, y - 22, 6, 24, c); cv.fillRect(x - 21, y + 2, 6, 10, c); }
  else { epais(x - 4, y + 8, x - 14, y - 20, 7, c); epais(x + 4, y + 8, x + 14, y - 20, 7, c); cv.fillRect(x - 13, y + 4, 26, 14, c); cv.fillRect(x + 8, y - 4, 10, 8, c); }
}
static const char* NOMS_MAIN[3] = {"Pierre", "Feuille", "Ciseaux"};
void dessinerJeuPFC() {
  cadrePage("Pierre, feuille, ciseaux");
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  cv.drawString(FA.nom, 80, 36); cv.drawString("Toi", 240, 36);
  if (jPJoueur >= 0) {
    dessinerMain(80, 80, jPCore, C(255, 140, 60)); dessinerMain(240, 80, jPJoueur, C(0, 220, 255));
    int r = (jPJoueur - jPCore + 3) % 3;
    cv.setTextColor(r == 1 ? C(80, 255, 140) : (r == 2 ? C(255, 90, 90) : C(255, 230, 90)));
    cv.drawString(r == 1 ? "Gagné ! +2" : (r == 2 ? "Perdu..." : "Égalité +1"), 160, 118);
  } else cv.drawString("Choisis ta main", 160, 90);
  cv.setTextColor(C(190, 200, 240)); cv.drawString("Série : " + String(jPSerie), 160, 140);
  for (int i = 0; i < 3; i++) { int x = 6 + i * 104; cv.fillRoundRect(x, 152, 100, 50, 8, C(34, 38, 78)); cv.drawRoundRect(x, 152, 100, 50, 8, C(0, 150, 200)); dessinerMain(x + 50, 176, i, C(0, 220, 255)); }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255));
  for (int i = 0; i < 3; i++) cv.drawString(NOMS_MAIN[i], 56 + i * 104, 196);
  cv.setTextDatum(top_left); boutonBas(4, 100, "Jeux", C(52, 56, 96)); pousser();
}
void touchePFC(int x, int y) {
  if (y < 152 || y >= 204) return;
  int i = constrain((x - 6) / 104, 0, 2); jPJoueur = i; jPCore = random(3);
  int r = (i - jPCore + 3) % 3; bip(660 + i * 100, 60);
  led::noterScore(7, jPSerie + (r == 1 ? 1 : 0), r == 1);
  if (r == 1) { gagner(2); jPSerie++; attitude(CONTENT, 2500); } else if (r == 0) gagner(1); else { jPSerie = 0; attitude(FA.carac[3] >= 60 ? ENERVE : TRISTE, 2500); }
}

static const char* REVEILS[5] = {"", "06:30", "07:00", "07:30", "08:00"};
void dessinerMenuJeux() {
  cadrePage("Jeux et chapeaux");
  ligneRegl(28, "Attraper les étincelles", ">", nullptr);
  ligneRegl(53, "Mémoire (la suite)", ">", nullptr);
  ligneRegl(78, "Pierre, feuille, ciseaux", ">", nullptr);
  ligneRegl(103, "Chapeau", NOMS_CHAPEAU[constrain(FA.chapeau, 0, 3)], nullptr);
  ligneRegl(128, "Objets dans la pièce", R.objets ? "Oui" : "Non", nullptr);
  ligneRegl(153, "Réveil du matin", R.reveil.length() ? R.reveil : String("Non"), nullptr);
  ligneRegl(178, "Jeux des personnages", ">", nullptr);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 230, 90)); cv.drawString("Points : " + String(points), 112, 214);
  dessinerApercu(); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void gererTactileJeux(const m5::touch_detail_t& t) {
  int x = t.x, y = t.y; bool clic = t.wasPressed(); if (!clic) return;
  if (y >= 206 && x < 104) { page = (page == 20) ? pageRetourPerso : 20; bip(700, 40); return; }
  if (page == 20) {
    if (x >= 200) return;
    int l = (y - 28) / 25;
    if (l == 0) { jeuOuvrir(5, 20); }
    else if (l == 1) { jeuOuvrir(6, 20); }
    else if (l == 2) { jeuOuvrir(7, 20); }
    else if (l == 3) { int h = FA.chapeau; for (int k = 0; k < 4; k++) { h = (h + 1) % 4; if (points >= SEUIL_CHAPEAU[h]) break; } FA.chapeau = h; sauverFiche(R.perso); bip(880, 40); }
    else if (l == 4) { R.objets = !R.objets; sauverReglages(); bip(880, 40); }
    else if (l == 6) { page = 39; bip(700, 40); }
    else if (l == 5) { int k = 0; for (int i = 0; i < 5; i++) if (R.reveil == REVEILS[i]) k = i; R.reveil = REVEILS[(k + 1) % 5]; sauverReglages(); bip(880, 40); }
  }
  else if (page == 21) { if (jAEtat != 1) jeuAttraperDepart(); }
  else if (page == 22) toucheMemoire(x, y);
  else if (page == 23) touchePFC(x, y);
}

// ---------- Menu rapide du personnage (bouton « Perso » de l'accueil) ----------
void dessinerMenuPerso() {
  cadrePage("Mon personnage");
  static const char* L[8] = {"Changer de personnage", "Apparence et couleurs", "Habitat", "Caractère", "Ce qu'il aime", "Corps et gravité", "Jeux et chapeaux", "Exercices du cerveau"};
  for (int i = 0; i < 8; i++) ligneRegl(26 + i * 22, L[i], i == 0 ? String(FA.nom) : (i == 2 ? String(R.habitat < 0 ? "Auto" : NOMS_HABITAT[constrain(R.habitat, 0, NB_HABITATS - 1)]) : String(">")), nullptr);
  dessinerApercu(); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 230, 120)); cv.setTextDatum(top_center); cv.drawString("Journal >", 258, 172); cv.setTextColor(C(255, 190, 120)); cv.drawString("Repas >", 258, 188); cv.setTextDatum(top_left);
  boutonBas(4, 100, "Accueil", C(52, 56, 96)); pousser();
}

// ---------- Journal commun et relations (page 37, depuis Perso : toucher le cadre du personnage) ----------
static int jrDecal = 0;
static const uint16_t COUL_PERSO[4] = {0x07FF, 0xFD20, 0x47E0, 0x9E7F};      // cyan, orange, vert, bleu clair
static void iconeRel(int k, int x, int y) {      // petites icônes tracées : cœur (amour), éclair (rivalité), peur, sourire (affection)
  if (k == RL_AMOUR) { cv.fillCircle(x - 3, y - 2, 3, C(255, 70, 140)); cv.fillCircle(x + 3, y - 2, 3, C(255, 70, 140)); cv.fillTriangle(x - 6, y - 1, x + 6, y - 1, x, y + 6, C(255, 70, 140)); }
  else if (k == RL_PEUR) { cv.fillCircle(x, y, 6, C(120, 170, 255)); cv.fillRect(x - 1, y - 4, 3, 5, C(255, 255, 255)); cv.fillRect(x - 1, y + 2, 3, 2, C(255, 255, 255)); }
  else if (k == RL_RIV) { cv.fillTriangle(x + 2, y - 7, x - 4, y + 1, x + 1, y + 1, C(255, 220, 60)); cv.fillTriangle(x - 1, y, x + 4, y, x - 2, y + 7, C(255, 220, 60)); }
  else { cv.fillCircle(x, y, 6, C(90, 210, 120)); cv.fillCircle(x - 2, y - 2, 1, C(10, 40, 20)); cv.fillCircle(x + 2, y - 2, 1, C(10, 40, 20)); cv.drawArc(x, y, 2, 4, 20, 160, C(10, 40, 20)); }
}
void dessinerJournal() {
  cadrePage("Journal et relations");
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_left);
  int n = 0;
  for (int a = 0; a < NB_PERSOS && n < 6; a++) for (int b = 0; b < NB_PERSOS && n < 6; b++) {
    if (a == b) continue; const int k = relDominante(a, b); if (k < 0 || (k == RL_AFF && REL[a][b][k] < 60)) continue;
    const int cx = 12 + (n % 2) * 158, cy = 36 + (n / 2) * 20; iconeRel(k, cx, cy);
    cv.setTextColor(C(220, 225, 255)); cv.drawString(String(FI[a].nom) + " > " + FI[b].nom + " " + REL[a][b][k], cx + 12, cy); n++;
  }
  if (!n) { cv.setTextColor(C(150, 160, 210)); cv.drawString("Pas encore de relation marquée.", 8, 36); }
  cv.drawFastHLine(0, 98, 320, C(60, 70, 120));
  if (!jrN) { cv.setTextColor(C(150, 160, 210)); cv.drawString("Le journal est vide pour l'instant.", 8, 112); }
  for (int r = 0; r < 5; r++) {
    const int i = jrN - 1 - jrDecal - r; if (i < 0) break; const int y = 108 + r * 19, w = jr[i][0] - '0';
    cv.fillRect(4, y - 7, 4, 14, COUL_PERSO[constrain(w, 0, 3)]);
    cv.setTextColor(C(235, 238, 255)); cv.drawString((String(FI[constrain(w, 0, NMAX_PERSOS - 1)].nom) + " : " + (jr[i] + 1)).substring(0, 52), 12, y);
  }
  cv.setTextColor(C(120, 130, 180)); cv.drawString("Toucher en haut / en bas pour faire défiler", 112, 218);
  cv.setTextDatum(top_left); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}

// ---------- Exercices du cerveau, avec le Docteur Synapse ----------
struct Cerveau { uint16_t jour; uint8_t ex[5]; uint8_t libre; uint16_t jours[14]; uint8_t notes[14]; };
Cerveau CB;
uint16_t jourActuel() { struct tm th; if (W.heureValide && getLocalTime(&th, 0)) return (uint16_t)((th.tm_year % 100) * 366 + th.tm_yday + 1); return 1; }
void chargerCerveau() { memset(&CB, 0, sizeof(CB)); if (memTaille("cerv") == sizeof(Cerveau)) memLire("cerv", &CB, sizeof(CB)); }
int noteDuJour(const uint8_t* ex) { int n = 0, s = 0; for (int i = 0; i < 5; i++) if (ex[i]) { n++; s += ex[i]; } return n ? s / n : 0; }
void noteCerveau(int ex, int score) {
  uint16_t j = jourActuel();
  if (CB.jour != j) {                       // nouveau jour : la note d'hier part dans la courbe
    int nj = noteDuJour(CB.ex);
    if (CB.jour && nj) { for (int i = 0; i < 13; i++) { CB.jours[i] = CB.jours[i + 1]; CB.notes[i] = CB.notes[i + 1]; } CB.jours[13] = CB.jour; CB.notes[13] = nj; }
    CB.jour = j; memset(CB.ex, 0, 5);
  }
  if (ex >= 0 && ex < 5 && score > CB.ex[ex]) CB.ex[ex] = constrain(score, 1, 100);   // on garde le meilleur du jour
  memEcrire("cerv", &CB, sizeof(CB));
}
void dessinerSynapse(int cx, int cy, float e, int humeur) {      // un petit cerveau rose, lunettes rondes et blouse blanche
  uint32_t t = millis(); cy += (int)(3 * sinf(t / 500.0f));
  uint16_t rose = C(255, 150, 200), rosef = C(200, 90, 150), blanc = C(255, 255, 255), noir = C(20, 20, 30);
  cv.fillTriangle(cx - (int)(26 * e), cy + (int)(46 * e), cx + (int)(26 * e), cy + (int)(46 * e), cx, cy + (int)(12 * e), blanc);
  cv.fillRect(cx - (int)(26 * e), cy + (int)(46 * e), (int)(52 * e), (int)(8 * e), blanc);
  cv.drawLine(cx, cy + (int)(14 * e), cx, cy + (int)(54 * e), C(160, 160, 190));
  static const int8_t lx[7] = {-14, -4, 8, 16, -10, 4, 14}, ly[7] = {-6, -14, -12, -2, 6, 8, 6};
  int r = (int)(13 * e);
  for (int i = 0; i < 7; i++) cv.fillCircle(cx + (int)(lx[i] * e), cy + (int)(ly[i] * e), r, rose);
  cv.drawLine(cx, cy - (int)(24 * e), cx, cy - (int)(10 * e), rosef);
  cv.drawArc(cx - (int)(12 * e), cy - (int)(14 * e), (int)(6 * e), (int)(5 * e), 200, 340, rosef); cv.drawArc(cx + (int)(12 * e), cy - (int)(14 * e), (int)(6 * e), (int)(5 * e), 200, 340, rosef);
  int ey = cy - (int)(2 * e);
  bool clign = (t % 3000) < 120;
  for (int s = -1; s <= 1; s += 2) {
    int x = cx + s * (int)(9 * e);
    cv.fillCircle(x, ey, (int)(6 * e), blanc); cv.drawCircle(x, ey, (int)(7 * e), noir);
    if (clign) cv.drawFastHLine(x - 3, ey, 6, noir); else cv.fillCircle(x + (int)(2 * sinf(t / 900.0f)), ey, max(1, (int)(2 * e)), noir);
  }
  cv.drawLine(cx - (int)(2 * e), ey, cx + (int)(2 * e), ey, noir);
  int my = cy + (int)(10 * e);
  if (humeur == 1) cv.fillArc(cx, my - 3, 3, 7, 20, 160, rosef); else if (humeur == 2) cv.drawCircle(cx, my + 1, 3, rosef); else cv.drawFastHLine(cx - 4, my + 1, 8, rosef);
}
static const char* NOMS_EX[5] = {"Calcul rapide", "Mémoire des chiffres", "Deux coups avant", "Couleurs piégées", "Réflexes"};
static const char* INTRO_EX[5][2] = {
  {"10 calculs, le plus vite possible.", "Tape la réponse, puis OK."},
  {"Retiens les chiffres qui s'affichent,", "puis tape-les dans l'ordre."},
  {"Touche « Pareil ! » si la lettre est", "la même que deux lettres avant."},
  {"Touche la couleur de l'encre,", "pas le mot écrit."},
  {"Attends que l'écran devienne vert,", "puis touche le plus vite possible."}};
void dessinerMenuCerveau() {
  cadrePage("Exercices du cerveau");
  bool auj = (CB.jour == jourActuel());
  for (int i = 0; i < 5; i++) ligneRegl(26 + i * 22, NOMS_EX[i], (auj && CB.ex[i]) ? String(CB.ex[i]) : String("à faire"), nullptr);
  int nj = auj ? noteDuJour(CB.ex) : 0;
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 230, 90)); cv.setTextDatum(top_left);
  cv.drawString(nj ? "Note du jour : " + String(nj) : String("Note du jour : -"), 8, 140);
  cv.drawRect(8, 160, 188, 42, C(60, 70, 120));
  for (int i = 0; i < 14; i++) { int v = CB.notes[i]; if (!v) continue; int h = max(2, v * 36 / 100); cv.fillRect(12 + i * 13, 199 - h, 10, h, C(0, 200, 255)); }
  if (nj) { int h = max(2, nj * 36 / 100); cv.drawRect(12 + 13 * 13 + 13 - 13, 199 - h, 10, h, C(255, 230, 90)); }
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 200)); cv.drawString("Les 14 derniers jours", 12, 162);
  cv.fillRoundRect(200, 26, 116, 176, 8, C(10, 8, 28)); cv.drawRoundRect(200, 26, 116, 176, 8, C(0, 230, 255));
  dessinerSynapse(258, 92, 1.0f, nj >= 70 ? 1 : 0);
  static const char* CONSEILS[5][2] = {{"Un peu chaque", "jour, c'est mieux."}, {"Va vite,", "mais reste juste."}, {"On progresse dans", "ce qu'on pratique."}, {"Bouge et dors", "bien aussi !"}, {"Essaie de battre", "ton score d'hier."}};
  int c = (millis() / 6000) % 5;
  cv.setTextDatum(top_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("Docteur Synapse", 258, 30);
  cv.setTextColor(C(200, 220, 255)); cv.drawString(CONSEILS[c][0], 258, 164); cv.drawString(CONSEILS[c][1], 258, 180); cv.setTextDatum(top_left);
  boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
// état commun des exercices
static int cxEtat = 0, cxN = 0, cxErr = 0, cxScore = 0, cxMax = 0, cxEssai = 0, cxLen = 0, cxPos = 0, cxHit = 0, cxCibles = 0, cxFa = 0, cxMot = 0, cxEncre = 0, cxFlash = 0;
static uint32_t cxT0 = 0, cxT1 = 0, cxSomme = 0, cxFlashFin = 0, cxTemps[5];
static long cxRep = 0; static String cxSaisie, cxQuestion, cxDetail; static char cxSeq[32]; static bool cxRepondu = false;
static const char* MOTS_C[4] = {"ROUGE", "BLEU", "VERT", "JAUNE"};
static const uint8_t COUL_C[4][3] = {{230, 40, 40}, {40, 110, 255}, {40, 200, 80}, {250, 220, 40}};
void flashEx(bool bon) { cxFlash = bon ? 1 : 2; cxFlashFin = millis() + 300; bip(bon ? 1200 : 220, 70); }
void finExercice(int score, const String& detail) { cxScore = constrain(score, 1, 100); cxDetail = detail; cxEtat = 2; noteCerveau(page - 26, cxScore); bip(cxScore >= 60 ? 1320 : 440, 160); }
void nouveauCalcul() {
  int op = random(3); long a, b;
  if (op == 0) { a = random(2, 51); b = random(2, 50); cxRep = a + b; cxQuestion = String(a) + " + " + String(b); }
  else if (op == 1) { a = random(10, 100); b = random(1, a); cxRep = a - b; cxQuestion = String(a) + " - " + String(b); }
  else { a = random(2, 10); b = random(2, 10); cxRep = a * b; cxQuestion = String(a) + " × " + String(b); }
  cxSaisie = "";
}
void nouvelleSuite() { for (int i = 0; i < cxLen; i++) cxSeq[i] = '0' + random(10); cxSeq[cxLen] = 0; cxT1 = millis() + 700; cxSaisie = ""; cxN = 1; }
void nouvellesLettres() {
  const char* L = "BCDFGHJK";
  for (int i = 0; i < 24; i++) { if (i >= 2 && random(100) < 30) cxSeq[i] = cxSeq[i - 2]; else { char c; do { c = L[random(8)]; } while (i >= 2 && c == cxSeq[i - 2]); cxSeq[i] = c; } }
  cxPos = 0; cxT1 = millis() + 800; cxRepondu = false; cxHit = cxCibles = cxFa = 0;
}
void nouveauStroop() { cxMot = random(4); if (random(100) < 70) { do { cxEncre = random(4); } while (cxEncre == cxMot); } else cxEncre = cxMot; cxT1 = millis(); }
void departExercice() {
  cxEtat = 1; cxN = 0; cxErr = 0; cxT0 = millis(); cxSomme = 0; cxFlashFin = 0;
  if (page == 26) nouveauCalcul();
  else if (page == 27) { cxLen = 3; cxMax = 0; cxEssai = 0; nouvelleSuite(); }
  else if (page == 28) nouvellesLettres();
  else if (page == 29) nouveauStroop();
  else { cxEssai = 0; cxPos = 0; cxT1 = millis() + random(1500, 4000); }   // réflexes : 0 attendre, 1 vert, 2 trop tôt
}
static void dessinerPave() {
  cv.fillRoundRect(60, 80, 200, 30, 6, C(10, 12, 26)); cv.drawRoundRect(60, 80, 200, 30, 6, C(0, 230, 255));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(cxSaisie + (((millis() / 500) % 2) ? "_" : ""), 160, 95);
  static const char* T[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "Effacer", "OK"};
  for (int i = 0; i < 12; i++) {
    int x = 2 + (i % 6) * 53, y = 116 + (i / 6) * 44;
    cv.fillRoundRect(x, y, 51, 40, 6, i == 11 ? C(50, 130, 80) : (i == 10 ? C(120, 60, 60) : C(52, 56, 96)));
    cv.setFont(i >= 10 ? &fonts::lgfxJapanGothic_12 : &fonts::lgfxJapanGothic_16); cv.drawString(T[i], x + 25, y + 20);
  }
  cv.setTextDatum(top_left);
}
static int touchePave(int x, int y) { if (y < 116 || y >= 204) return -1; int i = ((y - 116) / 44) * 6 + constrain((x - 2) / 53, 0, 5); if (i < 9) return i + 1; if (i == 9) return 0; return i; }
void dessinerExercice() {
  int ex = page - 26; uint32_t m = millis();
  cadrePage(NOMS_EX[ex]);
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(C(255, 255, 255)); cv.setTextDatum(middle_center);
  if (cxEtat == 0) {
    dessinerSynapse(160, 70, 0.9f, 0);
    cv.setTextColor(C(255, 255, 255)); cv.drawString(INTRO_EX[ex][0], 160, 140); cv.drawString(INTRO_EX[ex][1], 160, 162);
    cv.setTextColor(C(120, 255, 150)); cv.drawString("Touche l'écran pour commencer", 160, 188);
  } else if (cxEtat == 2) {
    dessinerSynapse(250, 80, 0.9f, cxScore >= 60 ? 1 : 2);
    cv.setTextColor(C(255, 230, 90)); cv.setTextSize(2); cv.drawString(String(cxScore), 100, 70); cv.setTextSize(1);
    cv.setTextColor(C(255, 255, 255)); cv.drawString("sur 100", 100, 100); cv.drawString(cxDetail, 160, 150);
    cv.setTextColor(C(120, 255, 150)); cv.drawString("Touche l'écran pour rejouer", 160, 188);
  } else if (page == 26) {
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Calcul " + String(cxN + 1) + " / 10", 160, 32);
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextSize(2); cv.drawString(cxQuestion + " = ?", 160, 58); cv.setTextSize(1);
    dessinerPave();
  } else if (page == 27) {
    if (cxN == 1) {
      int32_t el = (int32_t)(m - cxT1); int i = el >= 0 ? el / 1100 : -1;
      cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Retiens " + String(cxLen) + " chiffres", 160, 32);
      if (i >= cxLen) { cxN = 2; cxSaisie = ""; }
      else if (i >= 0 && (el % 1100) < 850) { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextSize(4); cv.setTextColor(C(0, 230, 255)); cv.drawString(String(cxSeq[i]), 160, 115); cv.setTextSize(1); }
    }
    if (cxN == 2) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Tape les " + String(cxLen) + " chiffres dans l'ordre", 160, 40); dessinerPave(); }
  } else if (page == 28) {
    if (m >= cxT1 + 2500) {                    // fin d'une lettre : on compte
      bool cible = cxPos >= 2 && cxSeq[cxPos] == cxSeq[cxPos - 2];
      if (cible) { cxCibles++; if (cxRepondu) cxHit++; } else if (cxRepondu) cxFa++;
      cxPos++; cxRepondu = false; cxT1 += 2500;
      if (cxPos >= 24) { int non = max(1, 24 - cxCibles); int s = (int)(100.0f * ((float)cxHit / max(1, cxCibles) - (float)cxFa / non)); finExercice(s, String(cxHit) + " sur " + String(cxCibles) + " trouvées, " + String(cxFa) + " en trop"); }
    }
    if (cxEtat == 1) {
      cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Lettre " + String(min(cxPos + 1, 24)) + " / 24", 160, 32);
      cv.fillRoundRect(118, 44, 84, 84, 10, C(24, 28, 60)); cv.drawRoundRect(118, 44, 84, 84, 10, C(0, 230, 255));
      if (m >= cxT1 && m - cxT1 < 2000) { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextSize(4); cv.drawString(String(cxSeq[cxPos]), 160, 88); cv.setTextSize(1); }
      cv.fillRoundRect(60, 140, 200, 56, 12, cxRepondu ? C(40, 70, 50) : C(50, 130, 80)); cv.setFont(&fonts::lgfxJapanGothic_16); cv.drawString("Pareil !", 160, 168);
    }
  } else if (page == 29) {
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString(String(cxN + 1) + " / 20", 160, 32);
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextSize(3); cv.setTextColor(C(COUL_C[cxEncre][0], COUL_C[cxEncre][1], COUL_C[cxEncre][2])); cv.drawString(MOTS_C[cxMot], 160, 92); cv.setTextSize(1);
    for (int i = 0; i < 4; i++) { int x = 4 + i * 79; cv.fillRoundRect(x, 150, 75, 50, 8, C(COUL_C[i][0], COUL_C[i][1], COUL_C[i][2])); cv.drawRoundRect(x, 150, 75, 50, 8, C(255, 255, 255)); }
  } else {
    if (cxPos == 0 && m >= cxT1) { cxPos = 1; cxT0 = m; }
    if (cxPos == 2 && m >= cxT1) { cxPos = 0; cxT1 = m + random(1500, 4000); }
    uint16_t fond = cxPos == 1 ? C(30, 170, 70) : (cxPos == 2 ? C(200, 120, 30) : C(120, 30, 40));
    cv.fillRoundRect(8, 28, 304, 172, 12, fond);
    cv.setTextColor(C(255, 255, 255)); cv.drawString(cxPos == 1 ? "Touche !" : (cxPos == 2 ? "Trop tôt ! On recommence." : "Attends le vert..."), 160, 104);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.drawString("Essai " + String(min(cxEssai + 1, 5)) + " / 5" + (cxEssai ? "   dernier : " + String(cxTemps[cxEssai - 1]) + " ms" : String("")), 160, 180);
  }
  if (m < cxFlashFin) { uint16_t c = cxFlash == 1 ? C(80, 255, 140) : C(255, 60, 60); cv.drawRect(0, 23, 320, 181, c); cv.drawRect(1, 24, 318, 179, c); cv.drawRect(2, 25, 316, 177, c); }
  cv.setTextDatum(top_left); boutonBas(4, 100, "Retour", C(52, 56, 96)); pousser();
}
void toucheExercice(int x, int y) {
  if (y >= 206 && x < 104) { page = 25; cxEtat = 0; bip(700, 40); return; }
  if (cxEtat != 1) { if (y < 204) departExercice(); return; }
  uint32_t m = millis();
  if (page == 26 || (page == 27 && cxN == 2)) {
    int k = touchePave(x, y); if (k < 0) return;
    int maxL = (page == 26) ? 5 : cxLen;
    if (k <= 9) { if ((int)cxSaisie.length() < maxL) cxSaisie += char('0' + k); bip(900, 20); return; }
    if (k == 10) { if (cxSaisie.length()) cxSaisie.remove(cxSaisie.length() - 1); bip(600, 20); return; }
    if (!cxSaisie.length()) return;
    if (page == 26) {
      bool bon = cxSaisie.toInt() == cxRep; flashEx(bon); if (!bon) cxErr++;
      if (++cxN >= 10) { int s = (m - cxT0) / 1000; finExercice(100 - max(0, s - 15) * 2 - cxErr * 8, String(s) + " s, " + String(cxErr) + (cxErr > 1 ? " erreurs" : " erreur")); }
      else nouveauCalcul();
    } else {
      bool bon = (cxSaisie == String(cxSeq)); flashEx(bon);
      if (bon) { cxMax = cxLen; cxEssai = 0; if (cxLen >= 12) { finExercice(100, "Record : 12 chiffres"); return; } cxLen++; nouvelleSuite(); }
      else if (++cxEssai >= 2) finExercice((cxMax - 2) * 12, cxMax ? "Record : " + String(cxMax) + " chiffres" : String("Retente, ça vient !"));
      else nouvelleSuite();
    }
  } else if (page == 28) {
    if (y >= 140 && y < 196 && x >= 60 && x < 260 && !cxRepondu && m >= cxT1) { cxRepondu = true; flashEx(cxPos >= 2 && cxSeq[cxPos] == cxSeq[cxPos - 2]); }
  } else if (page == 29) {
    if (y < 150 || y >= 204) return;
    int i = constrain((x - 4) / 79, 0, 3); bool bon = (i == cxEncre); flashEx(bon); if (!bon) cxErr++;
    cxSomme += m - cxT1;
    if (++cxN >= 20) { int moy = cxSomme / 20; finExercice(100 - max(0, moy - 700) / 15 - cxErr * 5, String(moy) + " ms en moyenne, " + String(cxErr) + (cxErr > 1 ? " erreurs" : " erreur")); }
    else nouveauStroop();
  } else if (page == 30) {
    if (y >= 204) return;
    if (cxPos == 0) { cxPos = 2; cxT1 = m + 900; bip(220, 80); }
    else if (cxPos == 1) {
      cxTemps[cxEssai++] = m - cxT0; bip(1200, 40);
      if (cxEssai >= 5) { uint32_t s[5]; memcpy(s, cxTemps, sizeof(s)); for (int a = 0; a < 5; a++) for (int b = a + 1; b < 5; b++) if (s[b] < s[a]) { uint32_t q = s[a]; s[a] = s[b]; s[b] = q; } finExercice(100 - max(0, (int)s[2] - 200) / 4, "Ton temps : " + String(s[2]) + " ms"); }
      else { cxPos = 0; cxT1 = m + random(1500, 4000); }
    }
  }
}
void gererTactilePersoCerveau(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  int x = t.x, y = t.y;
  if (page == 24) {
    if (y >= 206 && x < 104) { page = 0; bip(700, 40); return; }
    if (x >= 200 && y >= 182 && y < 204) { pageRetourRepas = 24; page = 38; bip(700, 40); return; }
    if (x >= 200 && y >= 28 && y < 182) { jrDecal = 0; page = 37; bip(700, 40); return; }      // le cadre du personnage ouvre le journal
    if (x >= 200 || y < 26 || y >= 202) return;
    int l = (y - 26) / 22; bip(700, 40);
    if (l == 0) { changerPerso(R.perso + 1); sauverReglages(); return; }
    if (l == 2) { R.habitat = (R.habitat + 2) % (NB_HABITATS + 1) - 1; sauverReglages(); return; }      // Auto (la pièce du personnage) puis chaque pièce à la main
    static const int DEST[8] = {0, 15, 0, 17, 16, 19, 20, 25};
    pageRetourPerso = 24; retourSous = 24; page = DEST[l]; return;
  }
  if (page == 25) {
    if (y >= 206 && x < 104) { page = 24; bip(700, 40); return; }
    if (x >= 200 || y < 26 || y >= 136) return;
    page = 26 + (y - 26) / 22; cxEtat = 0; bip(700, 40); return;
  }
  toucheExercice(x, y);
}

// ---------- La Matinale des Sciences : écouter le flash, l'édition complète et chaque sujet, jour par jour ----------
#define MAT_BASE "https://hadesdray-crypto.github.io/matinale/"
class SortieM5 : public AudioOutput {        // le décodeur envoie le son au haut-parleur du Core2
 public:
  SortieM5(m5::Speaker_Class* hp, uint8_t canal) { _hp = hp; _canal = canal; }
  bool begin(void) override { return true; }
  bool ConsumeSample(int16_t s[2]) override {
    if (_n < TAILLE) { _tampon[_i][_n] = s[0]; _tampon[_i][_n + 1] = s[1]; _n += 2; return true; }
    flush(); return false;
  }
  void flush(void) override { if (_n) { _hp->playRaw(_tampon[_i], _n, hertz, true, 1, _canal); _i = (_i + 1) % 3; _n = 0; } }
  bool stop(void) override { flush(); _hp->stop(_canal); for (int k = 0; k < 3; k++) memset(_tampon[k], 0, sizeof(_tampon[k])); return true; }
 private:
  static constexpr size_t TAILLE = 640;
  m5::Speaker_Class* _hp; uint8_t _canal; int16_t _tampon[3][TAILLE]; size_t _n = 0, _i = 0;
};
class SourceFlux : public AudioFileSource {   // le son arrive d'Internet au fur et à mesure
 public:
  bool open(const char* url) override {
    _client.setInsecure(); _http.setTimeout(8000); _http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    if (!_http.begin(_client, url)) return false;
    if (_http.GET() != 200) { _http.end(); return false; }
    _taille = _http.getSize(); _flux = _http.getStreamPtr(); _pos = 0; _ouvert = true; return true;
  }
  uint32_t read(void* d, uint32_t len) override {
    if (!_ouvert) return 0; uint32_t n = 0, t0 = millis();
    while (n < len && millis() - t0 < 4000) {
      int av = _flux->available();
      if (av > 0) { int r = _flux->read((uint8_t*)d + n, min((uint32_t)av, len - n)); if (r > 0) { n += r; _pos += r; } }
      else if (!_http.connected() || (_taille > 0 && _pos >= _taille)) break; else vTaskDelay(1);
    }
    return n;
  }
  uint32_t readNonBlock(void* d, uint32_t len) override { if (!_ouvert) return 0; int av = _flux->available(); if (av <= 0) return 0; int r = _flux->read((uint8_t*)d, min((uint32_t)av, len)); if (r > 0) _pos += r; return r > 0 ? r : 0; }
  bool seek(int32_t, int) override { return false; }
  bool close() override { if (_ouvert) { _http.end(); _ouvert = false; } return true; }
  bool isOpen() override { return _ouvert; }
  uint32_t getSize() override { return _taille > 0 ? _taille : 0; }
  uint32_t getPos() override { return _pos; }
 private:
  WiFiClientSecure _client; HTTPClient _http; WiFiClient* _flux = nullptr; int32_t _taille = 0; uint32_t _pos = 0; bool _ouvert = false;
};
struct SujetMat { String t, s; int d; };
static SujetMat matSujets[30]; static int matNb = 0, matDecal = 0;
static String matJours[14]; static int matNbJours = 0, matJour = 0;
static String matFlash, matFull; static int matFlashD = 0, matFullD = 0;
volatile int matEtat = 0;                   // 0 rien, 1 chargement, 2 prêt, 3 erreur
static String matErreur, matUrl; static int matJouant = -1, matDuree = 0; static uint32_t matDebut = 0;
static String couperTexte(const String& s, int n) {        // coupe sans casser une lettre accentuée
  if ((int)s.length() <= n) return s; int i = n; while (i > 0 && (s[i] & 0xC0) == 0x80) i--; return s.substring(0, i) + "...";
}
static bool lireJson(const String& url, JsonDocument& d, JsonDocument* filtre) {
  WiFiClientSecure c; c.setInsecure(); HTTPClient h; h.setTimeout(8000);
  if (!h.begin(c, url)) return false;
  if (h.GET() != 200) { h.end(); return false; }
  DeserializationError e = filtre ? deserializeJson(d, h.getStream(), DeserializationOption::Filter(*filtre)) : deserializeJson(d, h.getStream());
  h.end(); return !e;
}
static void chargerMatinale(bool liste) {
  matEtat = 1;
  for (int k = 0; k < 40 && WiFi.status() != WL_CONNECTED; k++) vTaskDelay(pdMS_TO_TICKS(500));    // le Wi-Fi se rallume au besoin
  if (WiFi.status() != WL_CONNECTED) { matErreur = "Pas d'Internet : vérifie le Wi-Fi"; matEtat = 3; return; }
  if (liste || !matNbJours) {
    JsonDocument d; matNbJours = 0;
    if (lireJson(MAT_BASE "audio/index/jours.json", d, nullptr)) for (JsonVariant v : d["jours"].as<JsonArray>()) if (matNbJours < 14) matJours[matNbJours++] = v.as<String>();
    matJour = 0;
  }
  matNb = 0; matFlash = ""; matFull = ""; matDecal = 0;
  JsonDocument d;
  if (matNbJours && lireJson(String(MAT_BASE) + "audio/index/" + matJours[matJour] + "-court.json", d, nullptr)) {
    matFlash = d["flash"]["src"] | ""; matFlashD = d["flash"]["duree"] | 0; matFull = d["full"]["src"] | ""; matFullD = d["full"]["duree"] | 0;
    for (JsonObject o : d["sujets"].as<JsonArray>()) if (matNb < 30) { matSujets[matNb].t = o["t"] | ""; matSujets[matNb].s = o["s"] | ""; matSujets[matNb].d = o["d"] | 0; matNb++; }
  } else {                                   // en secours : la voix du jour seulement
    JsonDocument f; f["date"] = true; f["flash"]["src"] = true; f["flash"]["duration"] = true; f["full"]["src"] = true; f["full"]["duration"] = true;
    f["items"]["*"]["src"] = true; f["items"]["*"]["duration"] = true; f["items"]["*"]["chapters"][0]["title"] = true;
    if (!lireJson(MAT_BASE "audio/audio.json", d, &f)) { matErreur = "La Matinale ne répond pas"; matEtat = 3; return; }
    if (!matNbJours) { matJours[0] = d["date"] | "aujourd'hui"; matNbJours = 1; matJour = 0; }
    matFlash = d["flash"]["src"] | ""; matFlashD = (int)(d["flash"]["duration"] | 0.0f); matFull = d["full"]["src"] | ""; matFullD = (int)(d["full"]["duration"] | 0.0f);
    for (JsonPair p : d["items"].as<JsonObject>()) if (matNb < 30) { matSujets[matNb].t = p.value()["chapters"][0]["title"] | ""; matSujets[matNb].s = p.value()["src"] | ""; matSujets[matNb].d = (int)(p.value()["duration"] | 0.0f); matNb++; }
  }
  matEtat = 2;
}
static TaskHandle_t hTacheMat = nullptr; static volatile bool matArret = false;
static void libererString(String& s) { s.~String(); new (&s) String(); }      // rend vraiment la mémoire (affecter "" garde le tampon)
static void effacerDonneesMat() {      // efface tout ce que la Matinale gardait (listes de jours et de sujets, adresses, textes) et rend la mémoire
  matNb = 0; matNbJours = 0; matJour = 0; matDecal = 0; matFlashD = 0; matFullD = 0; matJouant = -1; matDuree = 0; matCommande = 0; matEtat = 0;
  for (int i = 0; i < 30; i++) { libererString(matSujets[i].t); libererString(matSujets[i].s); matSujets[i].d = 0; }
  for (int i = 0; i < 14; i++) libererString(matJours[i]);
  libererString(matFlash); libererString(matFull); libererString(matErreur); libererString(matUrl);
}
void tacheMatinale(void*) {
  AudioGeneratorMP3* gen = nullptr; SourceFlux* src = nullptr; AudioFileSourceBuffer* tamp = nullptr; SortieM5* sortie = nullptr;
  auto arreter = [&]() {
    if (gen) { if (gen->isRunning()) gen->stop(); delete gen; gen = nullptr; }
    if (tamp) { delete tamp; tamp = nullptr; } if (src) { src->close(); delete src; src = nullptr; }
    if (lectureEnCours) { lectureEnCours = false; M5.Speaker.end(); M5.Mic.begin(); WiFi.setSleep(wifiDort()); }
    matJouant = -1;
  };
  for (;;) {
    if (matArret) { arreter(); if (sortie) { delete sortie; sortie = nullptr; } effacerDonneesMat(); hTacheMat = nullptr; vTaskDelete(NULL); }      // Matinale mise de côté : la tâche et ses données disparaissent
    int c = matCommande;
    if (c == 3 || c == 4) { arreter(); if (c == 4) matCommande = 0; }
    if (c == 3) {
      matCommande = 0;
      for (int k = 0; k < 40 && WiFi.status() != WL_CONNECTED; k++) vTaskDelay(pdMS_TO_TICKS(500));
      src = new SourceFlux();
      if (WiFi.status() != WL_CONNECTED || !src->open((String(MAT_BASE) + matUrl).c_str())) { delete src; src = nullptr; matErreur = "Ce son ne se charge pas"; matJouant = -1; }
      else {
        WiFi.setSleep(false);
        tamp = new AudioFileSourceBuffer(src, 16384);
        if (!sortie) sortie = new SortieM5(&M5.Speaker, 7);
        M5.Mic.end(); M5.Speaker.begin(); M5.Speaker.setVolume(R.volume ? R.volume : 120);
        lectureEnCours = true; matDebut = millis();
        gen = new AudioGeneratorMP3();
        if (!gen->begin(tamp, sortie)) { matErreur = "Son illisible"; arreter(); }
      }
    }
    if (c == 1 || c == 2) { matCommande = 0; chargerMatinale(c == 1); }
    if (gen && gen->isRunning()) { if (!gen->loop()) arreter(); vTaskDelay(1); }
    else { if (gen) arreter(); vTaskDelay(pdMS_TO_TICKS(30)); }
  }
}
static void demarrerMatinale() { matArret = false; if (!hTacheMat) xTaskCreatePinnedToCore(tacheMatinale, "matinale", 16384, NULL, 2, &hTacheMat, 0); }
void reglerMatinale(bool v) {      // réglage « Afficher la Matinale » : coupé = tuile masquée, plus rien de téléchargé, données effacées, tâche arrêtée ; remis = elle redémarre et se met à jour à l'ouverture
  matVisible = v; prefs.putBool("matvis", v);
  if (v) demarrerMatinale(); else { matCommande = 4; if (hTacheMat) matArret = true; else effacerDonneesMat(); if (page == 31) page = 6; }
}
static String jourEnClair(const String& j) {
  static const char* JS[7] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
  static const char* MS[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"};
  if (j.length() != 10) return j;
  struct tm t = {}; t.tm_year = j.substring(0, 4).toInt() - 1900; t.tm_mon = j.substring(5, 7).toInt() - 1; t.tm_mday = j.substring(8, 10).toInt(); t.tm_hour = 12; mktime(&t);
  return String(JS[t.tm_wday % 7]) + " " + String(t.tm_mday) + " " + MS[constrain(t.tm_mon, 0, 11)];
}
void dessinerMatinale() {
  cadrePage("La Matinale des Sciences");
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center);
  bool plusVieux = matJour + 1 < matNbJours, plusRecent = matJour > 0;
  cv.fillRoundRect(4, 26, 44, 22, 6, plusVieux ? C(52, 56, 96) : C(26, 28, 46)); cv.setTextColor(C(255, 255, 255)); cv.drawString("<", 26, 37);
  cv.fillRoundRect(272, 26, 44, 22, 6, plusRecent ? C(52, 56, 96) : C(26, 28, 46)); cv.drawString(">", 294, 37);
  cv.setTextColor(C(0, 230, 255)); cv.drawString((matNbJours && matEtat != 1) ? jourEnClair(matJours[matJour]) : String("..."), 160, 37);
  if (matEtat == 1 || matEtat == 0) { cv.setTextColor(C(255, 255, 255)); cv.drawString("Chargement...", 160, 120); }
  else if (matEtat == 3) { cv.setTextColor(C(255, 130, 110)); cv.drawString(matErreur, 160, 110); cv.setTextColor(C(255, 255, 255)); cv.drawString("Touche ici pour réessayer", 160, 136); }
  else {
    int total = 2 + matNb;
    cv.setFont(&fonts::lgfxJapanGothic_12);
    for (int i = 0; i < 5; i++) {
      int k = matDecal + i; if (k >= total) break; int y = 52 + i * 25;
      bool joue = (k == matJouant && lectureEnCours);
      cv.fillRoundRect(4, y, 312, 23, 6, joue ? C(30, 100, 70) : (k < 2 ? C(44, 40, 96) : C(34, 38, 78)));
      String lib = (k == 0) ? "Le flash (" + String(max(1, (matFlashD + 30) / 60)) + " min)" : (k == 1) ? "Édition complète (" + String(max(1, (matFullD + 30) / 60)) + " min)" : String(k - 1) + ". " + couperTexte(matSujets[k - 2].t, 44);
      if ((k == 0 && !matFlash.length()) || (k == 1 && !matFull.length())) lib += " - absent";
      cv.setTextDatum(middle_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(lib, 10, y + 12);
      if (joue && matDuree > 0) { int w = constrain((int)((millis() - matDebut) / 10 / matDuree), 0, 300); cv.fillRect(10, y + 20, w, 2, C(120, 255, 150)); }
    }
    cv.setTextDatum(middle_center);
    if (matErreur.length() && !lectureEnCours) { cv.setTextColor(C(255, 130, 110)); cv.drawString(matErreur, 160, 172); }
  }
  // le son, toujours à portée de doigt
  cv.fillRoundRect(4, 178, 52, 26, 6, C(52, 56, 96)); cv.fillRoundRect(264, 178, 52, 26, 6, C(52, 56, 96));
  cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString("-", 30, 191); cv.drawString("+", 290, 191);
  cv.fillRoundRect(62, 184, 196, 14, 5, C(26, 28, 46)); cv.fillRoundRect(62, 184, max(6, R.volume * 196 / 255), 14, 5, C(80, 255, 140));
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(255, 255, 255)); cv.drawString("Son " + String(R.volume * 100 / 255) + " %", 160, 191);
  boutonBas(4, 100, "Accueil", C(52, 56, 96)); boutonBas(108, 64, "Haut", C(52, 56, 96)); boutonBas(176, 64, "Bas", C(52, 56, 96));
  boutonBas(244, 72, "Stop", lectureEnCours ? C(150, 50, 60) : C(52, 56, 96));
  cv.setTextDatum(top_left); pousser();
}
void toucheMatinale(int x, int y) {
  if (y >= 206) {
    if (x < 106) page = 0;
    else if (x < 174) { if (matDecal > 0) matDecal--; }
    else if (x < 242) { if (matDecal + 5 < 2 + matNb) matDecal++; }
    else matCommande = 4;
    bip(700, 40); return;
  }
  if (y >= 26 && y < 48) {
    if (x < 50 && matJour + 1 < matNbJours) { matJour++; matCommande = 2; }
    else if (x > 270 && matJour > 0) { matJour--; matCommande = 2; }
    return;
  }
  if (y >= 178 && y < 204) { if (x < 60) changerVolume(-16); else if (x > 260) changerVolume(16); else changerVolume(((x - 62) * 255 / 196) - R.volume); sauverReglages(); return; }
  if (matEtat == 3) { matErreur = ""; matCommande = matNbJours ? 2 : 1; return; }
  if (matEtat != 2 || y < 52 || y >= 177) return;
  int k = matDecal + (y - 52) / 25; if (k >= 2 + matNb) return;
  if (k == matJouant && lectureEnCours) { matCommande = 4; return; }
  String u = (k == 0) ? matFlash : (k == 1) ? matFull : matSujets[k - 2].s; if (!u.length()) return;
  matErreur = ""; matUrl = u; matJouant = k; matDuree = (k == 0) ? matFlashD : (k == 1) ? matFullD : matSujets[k - 2].d; matCommande = 3;
}

#if AVEC_CORBEAU
#include "corbeau.h"      // mode Corbeaux (page 32)
#else
#include "corbeau_min.h"      // 3.1.72 : sans corbeaux (petits outils du Dex seulement)
#endif
#if AVEC_SHARINGAN
#include "dex.h"          // Dex des yeux (page 33)
#else
static inline void dexDessiner() {}
static inline void dexToucher(const m5::touch_detail_t&) {}
static inline void dexQuitterDebut() {}
static inline bool dexQuitterEnCours() { return false; }
static inline void dexQuitterPas() {}
#endif
// ---------- Mesure des transitions et des blocages (3.1.32) ----------
// transMs : temps entre le changement d'ecran et la premiere image complete du nouvel ecran (pour les corbeaux : fin du chargement progressif) ;
// transGelMs : plus long tour de boucle (donc plus long gel de l'ecran) pendant la transition et la seconde et demie qui suit ; « transitions » : les 8 dernieres ; boucleMsMax : pire tour de boucle sur 5 s.
struct TransH { int8_t de, vers; uint16_t ms, gel; };
static TransH histTrans[8]; static uint8_t posTrans = 0, nbTrans = 0; static int8_t transSlot = -1;
static uint32_t transT0 = 0, transFinT = 0, transMs = 0, transGelMs = 0, transNb = 0, loopT0 = 0, boucleMsMax = 0;
static int transDe = -1, transVers = -1;
static int reveilF = 0;      // images restantes de l'animation de reveil de l'ecran (dessinee par la boucle : plus aucun blocage)
static void transDebut(int de, int vers) { transT0 = millis(); transFinT = 0; transDe = de; transVers = vers; transGelMs = 0; transSlot = -1; }
static void transNote(uint32_t dl) {
  if (!transT0 && !(transFinT && millis() - transFinT < 1500u)) return;
  if (dl > transGelMs) { transGelMs = dl; if (transSlot >= 0) histTrans[transSlot].gel = (uint16_t)(dl > 65535u ? 65535u : dl); }
}
static void transFin() {
  if (!transT0) return;
  transMs = millis() - transT0; transNb++;
  TransH& h = histTrans[posTrans]; transSlot = (int8_t)posTrans; posTrans = (uint8_t)((posTrans + 1) % 8); if (nbTrans < 8) nbTrans++;
  h.de = (int8_t)transDe; h.vers = (int8_t)transVers; h.ms = (uint16_t)(transMs > 65535u ? 65535u : transMs); h.gel = 0;
  transT0 = 0; transFinT = millis(); transNote(millis() - loopT0);
}
static void ajouterMesuresEcran(JsonDocument& d) {
  d["ecran"] = nomEcran(page); d["ecranNo"] = page;
  const EcranStat& c = ST[page < 40 && page >= 0 ? page : 0];
  d["ecranFps"] = (page == 32) ? cb::fpsMoy10 / 10.0f : (c.ecart > 0 ? 1000.0f / c.ecart : 0.0f);
  d["ecranMs"] = (page == 32) ? (float)cb::emaTot : c.ms;      // duree d'une image : dessin + envoi a l'ecran
  d["ecranMsEnvoi"] = (page == 32) ? (float)cb::emaPush : c.msEnvoi;      // dont comparaison + envoi a l'ecran
  d["ecranMsMax"] = (page == 32) ? (float)cb::msMax : (float)(c.pire ? c.pire : c.pireCourant);
  d["transMs"] = transMs; d["transGelMs"] = transGelMs; d["transNb"] = transNb; d["transDe"] = nomEcran(transDe); d["transVers"] = nomEcran(transVers); d["boucleMsMax"] = boucleMsMax;      // derniere transition d'ecran (ms), son plus long gel (ms), pire tour de boucle sur 5 s
  { JsonArray ta = d["transitions"].to<JsonArray>(); for (int i = 0; i < nbTrans; i++) { const TransH& t = histTrans[(posTrans + 8 - 1 - i) % 8]; JsonObject o = ta.add<JsonObject>(); o["de"] = nomEcran(t.de); o["vers"] = nomEcran(t.vers); o["ms"] = t.ms; o["gel"] = t.gel; } }
  d["ecranEnvoiPct"] = (page == 32) ? 0 : (int)c.pct;      // part de l'ecran renvoyee (100 = tout l'ecran)
  JsonObject o = d["ecrans"].to<JsonObject>();
  for (int p = 0; p < 36; p++) if (ST[p].n > 5) { JsonObject e = o[nomEcran(p)].to<JsonObject>(); e["fps"] = ST[p].ecart > 0 ? 1000.0f / ST[p].ecart : 0.0f; e["ms"] = ST[p].ms; e["envoi"] = ST[p].msEnvoi; e["max"] = ST[p].pire ? ST[p].pire : ST[p].pireCourant; e["pct"] = (int)ST[p].pct; }
}

#include "carte_sd.h"      // 3.1.54 : page Carte SD (page 44) : fichiers, musique, images, textes, mémoire
#include "coffre_sd.h"      // 3.1.74 : chronique et copie datée du monde sur la carte SD, route /api/coffre
#include "telecommande.h"      // 3.1.82 : Télécommande (page 51) : le personnage vit sur l'écran LED
void dessinerPage() {
  switch (page) {
    case 0: dessinerAccueil(); break;
    case 1: dessinerReglages(); break;
    case 5: dessinerMateriel(); break;
    case 34: dessinerRecevoir(); break;
    case 35: dessinerMajAuto(); break;
    case 49: dessinerJournalMaj(); break;
    case 36: led::dessinerPage(); break;
    case 51: telecoDessiner(); break;
    case 44: sdc::dessiner(); break;
    case 50: sdc::dessinerFichiers(); break;
    case 45: invDessinerPage(); break;
    case 46: case 47: case 48: noelDessinerToutesPages(); break;
    case 6: dessinerMenu(); break;
    case 7: dessinerRadarWifi(); break;
    case 8: dessinerAnalyseur(); break;
    case 9: dessinerDetection(); break;
    case 10: dessinerMeteoPage(); break;
    case 11: dessinerHorloge(); break;
    case 12: dessinerNiveau(); break;
    case 13: dessinerSonometre(); break;
    case 14: dessinerLampe(); break;
    case 15: dessinerApparence(); break;
    case 16: dessinerReactions(); break;
    case 17: dessinerCaracteres(); break;
    case 18: dessinerCouleursHumeur(); break;
    case 19: dessinerCorps(); break;
    case 20: dessinerMenuJeux(); break;
    case 21: dessinerJeuAttraper(); break;
    case 22: dessinerJeuMemoire(); break;
    case 23: dessinerJeuPFC(); break;
    case 24: dessinerMenuPerso(); break;
    case 37: dessinerJournal(); break;
    case 38: dessinerRepas(); break;
    case 39: dessinerMenuJeuxPerso(); break;
    case 40: dessinerJeuPerso(); break;
    case 41: dessinerFondHistoire(); break;
    case 31: dessinerMatinale(); break;
    case 32: corbeauDessiner(); break;
    case 33: dexDessiner(); break;
    case 25: dessinerMenuCerveau(); break;
    case 26: case 27: case 28: case 29: case 30: dessinerExercice(); break;
    default: dessinerWifi(); break;
  }
}
void ouvrirTuileGlobe(int i) { page = TUILES[i].page; if (page == 44) sdc::monte = -1; if (page == 50) sdc::telVu = false; pageRetourPerso = 6; retourSous = 15; if (page == 2) lancerScan(); if (page == 31 && matEtat != 2) matCommande = 1; bip(700, 40); }
void gererTactilePages(const m5::touch_detail_t& t) {
  bool clic = t.wasPressed();
  int x = t.x, y = t.y;
  if (page >= 15 && page <= 19) { gererTactileApparence(t); return; }
  if (page >= 20 && page <= 23) { gererTactileJeux(t); return; }
  if (page >= 24 && page <= 30) { gererTactilePersoCerveau(t); return; }
  if (page == 31) { if (clic) toucheMatinale(x, y); return; }
  if (page == 32) { corbeauToucher(t); return; }
  if (page == 33) { dexToucher(t); return; }
  if (page == 36) { led::toucher(t); return; }
  if (page == 51) { telecoToucher(t); return; }
  if (page == 38) { if (clic) toucherRepas(x, y); return; }
  if (page == 39 || page == 40) { jeuToucher(t); return; }
  if (page == 41) { toucherFondHistoire(x, y, clic); return; }
  if (page == 44) { sdc::toucher(t); return; }
  if (page == 50) { sdc::toucherFichiers(t); return; }
  if (page == 45) { invToucherPage(t); return; }
  if (page >= 46 && page <= 48) { noelToucherPage(t); return; }
  if (page == 37) { if (clic) { if (y >= 206) { if (x < 104) { page = 24; bip(700, 40); } } else if (y < 110) jrDecal = max(0, jrDecal - 3); else jrDecal = min(max(0, jrN - 5), jrDecal + 3); } return; }
  if (page == 6 && menuMode) { globeToucher(t); return; }
  if (page == 6) {
    if (!clic) return;
    if (y < 30 && x >= 172 && x < 262) { menuMode = 1; prefs.putUChar("menug", menuMode); bip(700, 40); return; }
    listerTuiles();
    const int pages = max(1, (nbVis + 8) / 9); if (menuPage >= pages) menuPage = 0;
    if (y >= 190) { if (pages > 1) { if (x < 84) menuPage = (menuPage + pages - 1) % pages; else if (x >= 236) menuPage = (menuPage + 1) % pages; } bip(700, 30); return; }
    for (int j = 0; j < 9; j++) { const int k = menuPage * 9 + j; if (k >= nbVis) break; const int c = j % 3, r = j / 3; const int tx = 6 + c * 104, ty = 26 + r * 52; if (x >= tx && x < tx + 100 && y >= ty && y < ty + 50) { ouvrirTuileGlobe(tuilesVis[k]); return; } }
    return;
  }
  if (page == 14) { if (clic && y >= 180 && y < 206 && x < 100) { page = 6; bip(700, 40); } else if (t.isPressed()) lampeNiveau = constrain((int)(255.0f * x / 320.0f), 10, 255); return; }
  if (!clic) return;
  bool bas = (y >= 206);
  if (page == 7) { if (bas && x < 104) page = 6; else if (bas) lancerScan(); }
  else if (page == 8) { if (bas && x < 104) page = 6; else if (bas) { if (sniffActif) arreterSniff(); else demarrerSniff(); } }
  else if (page == 9) { if (bas && x < 104) page = 6; else if (bas) { if (detection) arreterDetection(); else demarrerDetection(); } }
  else if (page == 10) { if (bas && x < 104) page = 6; else if (bas) { W.derniereMeteo = 0; W.meteoValide = false; } }
  else if (page == 11) { if (bas && x < 104) page = 6; else if (bas && x < 208) { if (chronoMarche) { chronoFige = millis() - chronoDebut; chronoMarche = false; } else { chronoDebut = millis() - chronoFige; chronoMarche = true; } } else if (bas) { chronoFige = 0; chronoDebut = millis(); chronoMarche = false; } }
  else if (page == 12) { if (bas && x < 104) page = 6; }
  else if (page == 13) { if (bas && x < 104) page = 6; }
  if (page == 6) bip(700, 40);
}

// ---------- Veille de l'écran ----------
// Économie de pile : sur pile, le Wi-Fi dort entre deux échanges ; écran éteint, le processeur ralentit aussi.
void appliquerEconomie() { WiFi.setSleep(wifiDort()); setCpuFrequencyMhz(veille ? 80 : ((palierEco >= 2 && ecoForte && !brancheUsb) ? 160 : 240)); }
static void appliquerPalier() {      // sur pile : la luminosité baisse par paliers quand personne ne touche (le toucher ou la secousse la rendent tout de suite)
  if (veille) return;
  int f = (palierEco == 0) ? 100 : (palierEco == 1 ? (ecoForte ? 55 : 75) : (ecoForte ? 25 : 45));
  M5.Display.setBrightness((uint8_t)max(8, (int)R.luminosite * f / 100)); appliquerEconomie();
}
void dessinerGriffes(int px, int py) { for (int i = 0; i < 3; i++) { int x = px - 36 + i * 24; cv.drawLine(x, py - 45, x + 14, py + 12, C(255, 60, 60)); cv.drawLine(x + 1, py - 45, x + 15, py + 12, C(255, 60, 60)); } }
void dessinerPerso1() { int px, py; float e; positionEcran(px, py, e); dessinerPersonnage(px, py, e); if (millis() < finGriffe) dessinerGriffes(px, py); }
// Bulle fait un petit salut de la main avant de s'endormir.
void saluerAuRevoir() {
  if (FA.forme >= 1) return;      // le salut de la main est le geste de Bulle
  int px, py; float e;
  for (int f = 0; f < 16; f++) {
    uint32_t t0 = millis();
    dessinerBoite(); positionEcran(px, py, e); dessinerPerso1();
    int ex = px + (int)(26 * e), ey = py - (int)(6 * e);
    float a = -1.15f + sinf(f * 0.85f) * 0.55f;
    int hx = ex + (int)(cosf(a) * 30 * e), hy = ey + (int)(sinf(a) * 30 * e);
    cv.drawLine(px + (int)(14 * e), py, ex, ey, C(0, 230, 255));
    cv.drawLine(ex, ey, hx, hy, C(0, 230, 255));
    cv.fillCircle(hx, hy, max(3, (int)(6 * e)), C(255, 210, 90));
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
    cv.drawString("A bientot !", 160, 28); cv.setTextDatum(top_left);
    pousser(); esp_task_wdt_reset();
    while (millis() - t0 < 55) delay(2);
  }
  bipAttendre(700, 80);
}
void endormirEcran() {
  if (!veille && page != 32 && page != 33) saluerAuRevoir();
  veille = true; M5.Display.setBrightness(0); M5.Display.sleep(); appliquerEconomie();
  if (!brancheUsb && !lectureEnCours) { if (M5.Speaker.isRunning()) { M5.Speaker.stop(); M5.Speaker.end(); } M5.Mic.end(); }      // écran éteint sur pile : micro et haut-parleur arrêtés (ils redémarrent à la demande)
}
// Reveil de l'ecran : l'anneau qui se resserre est maintenant dessine par la boucle (14 images a 30 images/s), au lieu de 8 images bloquantes de ~100 ms chacune (dessin + envoi + delay) = ~0,8 s d'ecran et de toucher figes.
static void reveilDessiner() {
  dessinerBoite(); dessinerPerso1();
  int px, py; float e; positionEcran(px, py, e);
  int f = 14 - reveilF; int r = 64 - f * 4; if (r > 0) { cv.drawCircle(px, py, r, C(0, 230, 255)); cv.drawCircle(px, py, r + 3, C(255, 40, 170)); }
  pousser();
}
void reveillerEcran() {
  veille = false; appliquerEconomie(); M5.Display.wakeup(); M5.Display.setBrightness(R.luminosite); activiteReelle();
  if (page != 32 && page != 33) reveilF = 14;
  jouer(S_REVEIL);
}

// ---------- Actions de la barre du bas (écran et boutons ronds sous l'écran) ----------
void nourrir() { led::evenement(led::EVL_NOURRI); invNourrirAuto(); P.joie = min(100.0f, P.joie + 3); attitude(CONTENT, 3000); finRepas = millis() + 4500; jouer(S_MANGER); invRecompense(R.perso, 2, 0); }      // 3.1.67 : il mange dans SON sac (sinon une maigre ration de secours)
void caresser() {
  static uint32_t derniere = 0; if (millis() - derniere < 500) return; derniere = millis();
  float jc = constrain(2.0f + (FA.carac[1] - 50) / 50.0f, 1.0f, 3.0f);
  led::evenement(led::EVL_CARESSE); P.joie = min(100.0f, P.joie + jc); attitude(CONTENT, 2500); finCaresse = millis() + 1500; jouer(S_CARESSE); invRecompense(R.perso, 1, 0);
  if (millis() > finParole && !(W.message.length() && (W.finMessage == 0 || millis() < W.finMessage))) dire(phrase(1), 2500);
  if (FA.carac[4] >= 60 && phase() != OEUF) { geste = G_CACHE; debutGeste = millis(); finGeste = millis() + 2200; }
  reagir(EV_CARESSE);
}
void actionBarre(int b) {
  if (b == 0) { if (phase() != OEUF) nourrir(); else bip(300, 60); }
  else if (b == 1) { W.gravite = !W.gravite; prefs.putBool("grav", W.gravite); jouer(S_GRAVITE); }
  else { page = 6; bip(700, 40); }
}
// Le son, partout : garder le doigt sur le bouton rond de droite = plus fort, sur celui de gauche = moins fort.
uint32_t finAffVolume = 0;
void changerVolume(int pas) {
  R.volume = constrain((int)R.volume + pas, 0, 255); M5.Speaker.setVolume(R.volume); finAffVolume = millis() + 1500;
  if (page == 32) corbeauSonVolume(); else if (!lectureEnCours) bip(900, 25);
}
void afficherVolume() {          // une barre en haut de l'écran, sur toutes les pages, quand on règle le son
  static bool barreVue = false;
  if (millis() > finAffVolume || veille) { if (barreVue) { barreVue = false; invaliderImage(); } return; }      // la barre disparait : l'image est renvoyee en entier une fois
  barreVue = true;
  M5.Display.fillRoundRect(60, 2, 200, 22, 6, TFT_BLACK); M5.Display.drawRoundRect(60, 2, 200, 22, 6, 0x07FF);
  M5.Display.setFont(&fonts::lgfxJapanGothic_12); M5.Display.setTextColor(TFT_WHITE, TFT_BLACK); M5.Display.setTextDatum(middle_left); M5.Display.drawString("Son", 66, 13);
  M5.Display.fillRect(96, 8, 150, 10, 0x2104); M5.Display.fillRect(96, 8, R.volume * 150 / 255, 10, 0x07E0);
}
void gererBoutons() {
  {   // appui long : régler le son (gauche moins fort, droite plus fort), sans déclencher l'autre action
    static uint32_t tRep = 0; static bool reglage = false; uint32_t m = millis();
    bool g = M5.BtnA.pressedFor(500), d = M5.BtnC.pressedFor(500);
    if ((g || d) && m - tRep > 120) { tRep = m; reglage = true; activiteReelle(); if (veille) reveillerEcran(); changerVolume(d ? 12 : -12); }
    if (reglage && !M5.BtnA.isPressed() && !M5.BtnC.isPressed()) { reglage = false; sauverReglages(); M5.BtnA.wasClicked(); M5.BtnC.wasClicked(); return; }
    if (reglage) return;
  }
  int b = M5.BtnA.wasClicked() ? 0 : (M5.BtnB.wasPressed() ? 1 : (M5.BtnC.wasClicked() ? 2 : -1));
  if (b < 0) return;
  activiteReelle();
  if (veille) { reveillerEcran(); return; }
  if (page == 0) { actionBarre(b); return; }
  bip(700, 40);        // sur les autres pages : gauche = retour, milieu = accueil, droite = réglages
  if (b == 0) page = (page == 34 || page == 35) ? 1 : (page == 49) ? 35 : (page >= 7) ? 6 : ((page == 3) ? 2 : ((page == 1 || page == 5 || page == 6) ? 0 : 1));
  else if (b == 1) page = 0;
  else page = 1;
}

// ---------- Tactile ----------
bool touchePerso = false; int xPrec = 0, yPrec = 0; uint32_t debutToucher = 0;
static int swX = 0, swY = 0; static uint32_t swT = 0; static bool swOk = false;      // glissement de pièce : départ du doigt, armé seulement depuis le fond ou le bord
void gererTactile() {
  auto t = M5.Touch.getDetail();
  if (t.wasPressed() || t.isPressed()) { activiteReelle(); nbTouch++; }
  if (t.y >= 240) { if (t.wasReleased()) { P.porte = false; touchePerso = false; } return; }   // zone des boutons ronds : gérée par gererBoutons()
  if (t.wasPressed() && boutonMenuPage(page) && t.x >= 262 && t.y < 30) { page = 0; bip(700, 40); return; }      // 3.1.76 : le bouton Menu ramène à l'accueil
  if (page == 5) {
    if (t.wasPressed() && t.y >= 204) {
      if (t.x < 96) page = 1;
      else if (t.x < 196) { jouer(S_MANGER); vibrer(200); }
      else demandeMaj = true;      // 3.1.71 : redémarrage en mode mise à jour
      bip(700, 40);
    }
    return;
  }
  if (page == 34) {      // Recevoir une mise à jour : Retour, ou Reconnecter (relance le Wi-Fi tout de suite et repart pour 15 minutes)
    if (t.wasPressed() && t.y >= 204) { if (t.x < 156) page = 1; else ouvrirRecevoir(); bip(700, 40); }
    return;
  }
  if (page == 49) {      // Journal des mises à jour : toucher le haut de la liste = plus récent, le bas = plus ancien ; Retour ; réglage automatique
    if (t.wasPressed()) {
      if (t.y >= 204) { if (t.x < 100) page = 35; else { majAuto = !majAuto; prefs.putBool("majauto", majAuto); if (majAuto && majAutoProchaine - millis() > 3600000UL) majAutoProchaine = millis(); jMaj(majAuto ? "mises a jour automatiques : activees" : "mises a jour automatiques : coupees"); } bip(700, 40); }
      else if (t.y < 120) { if (journalDecal > 0) journalDecal--; }
      else journalDecal++;
    }
    return;
  }
  if (page == 35) {      // Mise à jour automatique : Envoi PC (en haut), Retour, Canal test/stable, Mettre à jour
    if (t.wasPressed()) {
      if (t.y < 24 && t.x >= 170 && t.x < 262) { ouvrirRecevoir(); bip(700, 40); }
      else if (t.y >= 170 && t.y < 204 && t.x >= 230) { journalDecal = 0; page = 49; bip(700, 40); }
      else if (t.y >= 204) {
        if (t.x < 84) { if (!wifiToujours) finMaj = millis(); majVoulue = false; page = 1; bip(700, 40); }
        else if (t.x < 200) { changerCanal(!canalTest); bip(canalTest ? 880 : 440, 60); }
        else if (!majVoulue) { bip(880, 60); lancerMajAuto(); }
      }
    }
    return;
  }
  if (page >= 6) { gererTactilePages(t); return; }
  if (page >= 2) { gererTactileWifi(t.wasPressed(), t.x, t.y); return; }
  if (page == 1) {
    if (t.wasPressed()) {
      int x = t.x, y = t.y;
      for (int i = 0; i < M_NB; i++) { int bx = 6 + (i % 2) * 158, by = 24 + (i / 2) * 30; if (x >= bx && x < bx + 152 && y >= by && y < by + 26) { R.actif[i] = !R.actif[i]; sauverReglages(); bip(R.actif[i] ? 880 : 440, 60); } }
      if (y < 22 && x >= 138 && x < 260) { reglerMatinale(!matVisible); bip(matVisible ? 880 : 440, 60); }
      else if (x >= 164 && x < 240 && y >= 114 && y < 140) { page = 5; bip(700, 60); }
      else if (x >= 240 && y >= 114 && y < 140) { ouvrirMajAuto(); bip(880, 60); }
      else if (x >= 218 && y >= 142 && y < 158) { page = 2; lancerScan(); bip(700, 60); }
      else if (x >= 218 && y >= 158 && y < 174) { wifiToujours = !wifiToujours; eco = !wifiToujours; prefs.putBool("wifitj", wifiToujours); prefs.putBool("eco", eco); changerDirect = true; bip(wifiToujours ? 880 : 440, 60); }
      else if (x >= 218 && y >= 190 && y < 204) { ecoForte = !ecoForte; prefs.putUChar("econiv", ecoForte ? 1 : 0); appliquerPalier(); bip(ecoForte ? 880 : 440, 60); }      // Économie de batterie : normale / forte
      else if (x >= 218 && y >= 174 && y < 190) { vueDessusOn = !vueDessusOn; prefs.putBool("vdessus", vueDessusOn); if (!vueDessusOn) { vue = 0; rotEcran = 0; changeVue = true; } bip(vueDessusOn ? 880 : 440, 60); }      // interrupteur de la vue de dessus
      else if (y >= 204 && x < 108) { page = 0; }
      else if (y >= 204 && x < 212) { direct = !direct; prefs.putBool("direct", direct); changerDirect = true; bip(700, 60); }
      else if (y >= 204) { sauverPerso(); led::arretPropre(); esp_restart(); }
    }
    return;
  }
  int px, py; float e; positionEcran(px, py, e);
  uint32_t m = millis();
  int x = t.x, y = t.y;
  if (cafe && fonde) { fondToucher(t); return; }
  if (cafe) { cafeToucher(t); return; }
  if (viensK() > 0.6f && rotEcran == 0 && viensToucher(t, px, py, e)) return;      // gros plan : on touche le personnage derrière la vitre
  if (rotEcran) { float th = rotEcran * 0.0174533f, dx = x - 160, dy = y - 120; x = 160 + (int)((dx * cosf(th) + dy * sinf(th)) / 0.75f); y = 120 + (int)((-dx * sinf(th) + dy * cosf(th)) / 0.75f); }
  bool dehors = (x < 0 || x >= 320 || y < 0 || y >= 240);
  bool sol = (FA.forme >= 1 && phase() != OEUF);
  if (t.wasPressed() && !dehors) {
    if (y >= 204) { int b = constrain((x - 4) / 106, 0, 2); if (b == 1 && x >= 161) { pageRetourPerso = 24; page = 24; bip(700, 40); } else actionBarre(b); return; }
    if (hypot(x - 296, y - 178) < 20) { parlerAppui(); return; }      // le bouton micro « Parler »
    if (x >= 6 && x < 86 && y >= 178 && y < 202) { telecoOuvrir(); return; }      // 3.1.82 : le bouton « Télécommande »
    if (x >= 6 && x < 60 && y >= 122 && y < 146) { viensLancer(); return; }      // le bouton « Viens ! »
    if (x >= 6 && x < 60 && y >= 150 && y < 174) { jeuOuvrir(R.perso, 0); return; }      // le bouton « Jouer » : le jeu de ce personnage
    if (x >= 6 && x < 60 && y >= 94 && y < 118) { invOuvrir(); return; }      // 3.1.67 : le bouton « Sac » : l'inventaire de ce personnage
    if (noelActif() && x >= 6 && x < 60 && y >= 66 && y < 90) { noelOuvrir(); return; }      // 3.1.69 : le bouton « Noël »
    if (rotEcran == 0 && vue != 1 && noelToucherPiece(x, y)) return;      // le sapin
    if (rotEcran == 0 && vue != 1 && invToucherPiece(x, y)) return;      // objets au sol, visiteur, compagnons
    if (y >= 186 && y < 203 && abs(x - 160) <= 48) { for (int i = 0; i <= NB_PERSOS + 1; i++) if (abs(x - (160 + (i * 2 - (NB_PERSOS + 1)) * 7)) < 7 && i != R.perso && (i >= NB_PERSOS || arrive(i))) { changerPieceGlisse(i > R.perso ? 1 : -1, i); return; } }      // les points sont des boutons
    swOk = true; swX = x; swY = y; swT = m;      // armé ; désarmé si le doigt prend un objet, le personnage, le mur ou le portail
    int oSous = -1;
    if (R.objets) for (int i = 0; i < 2; i++) { int sx, sy; float e2; ecranSol(objs[i].x, objs[i].y, 0, sx, sy, e2); int r = max(6, (int)(objs[i].rayon * e2 * 1.15f)); int cy = (vue == 1) ? sy : sy - r; if (hypot(x - sx, y - cy) < r + 8) oSous = i; }
    bool surPerso = hypot(x - px, y - py) < 64 * e;
    if (oSous >= 0 && !(surPerso && hypot(x - px, y - py) < 30 * e)) { swOk = false; objTenu = oSous; xPrec = x; yPrec = y; }   // on prend la balle ou la caisse
    else if (surPerso) { swOk = (x < 18 || x > 302); touchePerso = true; debutToucher = m; xPrec = x; yPrec = y; }   // zone de toucher large : on l'attrape facilement
    else if (vue != 1 && x < 46 + (int)parX && y < 196 && phase() != OEUF) { swOk = false; murFin = m + 10000; murFait = false; bip(800, 40); }   // le mur de gauche
    else if (FA.forme == 2 && phase() != OEUF && [&]() { int sx, sy; float e2; ecranSol(PORTAIL_X, PORTAIL_Y, 26, sx, sy, e2); return hypot(x - sx, y - sy) < 30; }()) { swOk = false; ouvrirPortail(); geste = G_PORTAIL; debutGeste = m; finGeste = m + 1800; }   // toucher le fond : le portail s'ouvre
    else if (phase() != OEUF) { static uint32_t dt0 = 0; if (m - dt0 < 400) { viensLancer(); dt0 = 0; } else { dt0 = m; miroirFin = m + 6000; miroirX = x; miroirY = y; } }      // un double tapotement sur la vitre : « Viens ! »                          // un doigt sur la vitre : il vient voir
  }
  if (t.isPressed() && !dehors && swOk) {      // glissement franc : au moins 70 px à l'horizontale, presque droit (moins de 35 px de travers), en moins de 0,45 s
    const int dx = x - swX, dy = y - swY;
    if (abs(dx) >= 70 && abs(dy) < 35 && m - swT < 450) { swOk = false; touchePerso = false; objTenu = -1; P.porte = false; changerPieceGlisse(dx < 0 ? 1 : -1); return; }
    if (m - swT >= 450) swOk = false;
  }
  if (t.isPressed() && !dehors) {
    if (touchePerso) {
      // Doigt posé plus d'une demi-seconde : on le soulève et il suit le doigt. Sinon, frotter = caresse.
      if (!P.porte && m - debutToucher > 500) { P.porte = true; attitude(SURPRIS, 600); }
      if (P.porte) {
        if (sol && vue == 1 && rotEcran == 0) { P.x = constrain((x - 160) / 130.0f, -0.78f, 0.78f); P.y = constrain((y - 100) / 80.0f, -0.78f, 0.78f); }
        else if (sol) { float fy = y + 0.9f * 34 * 0.8f * tailleAge() + 18; float d = constrain((197 - fy) / 33.0f, 0.0f, 1.0f); P.y = d * 1.56f - 0.78f; P.x = constrain((x - 160) / ((160 - 52 * d) * 0.82f) * 0.78f, -0.78f, 0.78f); }
        else { P.x = constrain((x - 160) / (110.0f * (1.0f - 0.45f * P.z)), -0.78f, 0.78f); P.y = constrain((y - 100) / (70.0f * (1.0f - 0.45f * P.z)), -0.78f, 0.78f); }
        P.vx = (x - xPrec) / 10.0f; P.vy = (y - yPrec) / 10.0f; if (sol) { P.vx *= 0.1f; P.vy *= 0.1f; }
      } else if (abs(x - xPrec) + abs(y - yPrec) > 3) caresser();
      xPrec = x; yPrec = y;
    } else if (objTenu >= 0) {
      Objet& o = objs[objTenu];
      if (vue == 1) { o.x = constrain((x - 160) / 130.0f, -0.8f, 0.8f); o.y = constrain((y - 100) / 80.0f, -0.8f, 0.8f); }
      else { float d = constrain((197 - (y + o.rayon)) / 33.0f, 0.0f, 1.0f); o.y = d * 1.56f - 0.78f; o.x = constrain((x - 160 - parX * d) / ((160 - 52 * d) * 0.82f) * 0.78f, -0.8f, 0.8f); }
      o.vx = (x - xPrec) / 120.0f; o.vy = -(y - yPrec) / 60.0f; if (vue == 1) o.vy = -o.vy; xPrec = x; yPrec = y;
    } else if (m < miroirFin) { miroirX = x; miroirY = y; miroirFin = max(miroirFin, m + 3000); }
  }
  if (t.wasReleased()) {
    if (touchePerso && !P.porte) { caresser(); infoCroissFin = millis() + 3000; }       // un simple toucher = une caresse (il ne bouge plus)
    if (touchePerso && P.porte && sol) choc(1.6f, true);   // on le repose : boum
    P.porte = false; touchePerso = false; objTenu = -1;
  }
}

// Pile vide : on prévient, on enregistre, et on éteint proprement.
void arretPileVide() {
  sauverPerso(); prefs.putInt("pile", 0);
  M5.Display.wakeup(); M5.Display.setBrightness(120); M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setFont(&fonts::lgfxJapanGothic_16); M5.Display.setTextColor(TFT_WHITE); M5.Display.setTextDatum(middle_center);
  M5.Display.drawString("Pile vide.", 160, 100); M5.Display.drawString("Branche-moi pour me recharger.", 160, 130);
  delay(4000); M5.Power.powerOff();
}

// Mise à jour par Internet : le Core2 va chercher lui-même la nouvelle version (Wi-Fi de la maison ou partage du téléphone).
// Sécurités : HTTPS, adresse du dépôt vérifiée, pile >= 30 % ou branché, taille plausible, en-tête de programme ESP32 contrôlé AVANT d'écrire,
// empreinte SHA-256 publiée contrôlée AVANT d'activer le programme (obligatoire sur le canal test), rien n'est installé si un contrôle échoue.
static void ecranMaj(const String& titre, const String& ligne, uint16_t coul, int pct) {
  M5.Display.fillScreen(C(10, 12, 26)); M5.Display.setFont(&fonts::lgfxJapanGothic_16); M5.Display.setTextDatum(middle_center);
  M5.Display.setTextColor(C(0, 230, 255)); M5.Display.drawString(titre, 160, 36);
  M5.Display.setTextColor(coul); M5.Display.drawString(ligne, 160, 100);
  if (pct >= 0) { M5.Display.drawRoundRect(18, 128, 284, 26, 6, TFT_WHITE); if (pct > 0) M5.Display.fillRoundRect(20, 130, 280 * pct / 100, 22, 4, C(60, 220, 110)); }
  M5.Display.setTextDatum(top_left);
}
static void erreurMaj(const String& msg) {      // écran d'échec lisible, puis retour à la page de mise à jour
  infoMaj = msg; M5.Display.fillScreen(C(40, 12, 12)); M5.Display.setTextDatum(middle_center); M5.Display.setFont(&fonts::lgfxJapanGothic_16); M5.Display.setTextColor(C(255, 150, 130));
  M5.Display.drawString("Mise à jour impossible", 160, 30); M5.Display.setFont(&fonts::lgfxJapanGothic_12); M5.Display.setTextColor(TFT_WHITE);
  int y = 70, deb = 0; while (deb < (int)msg.length() && y < 180) { int fin = deb + 44; if (fin >= (int)msg.length()) fin = msg.length(); else { int k = msg.lastIndexOf(' ', fin); if (k > deb) fin = k; } M5.Display.drawString(msg.substring(deb, fin), 160, y); y += 16; deb = fin; while (deb < (int)msg.length() && msg[deb] == ' ') deb++; }
  M5.Display.setTextColor(C(180, 255, 190)); M5.Display.drawString("Rien n'a été changé : l'ancienne version reste.", 160, 215); M5.Display.setTextDatum(top_left);
  delay(4500); etatVerif = 3;
}
// Télécharge, contrôle et écrit le programme dans l'autre emplacement. Renvoie "" si tout est bon, sinon la raison de l'échec avec un code M1..M12 (rien n'est activé).
// 3.1.65 : l'effacement de l'emplacement se fait AVANT la connexion (avant, la connexion restait inactive 15 à 20 s et GitHub pouvait la couper), et si la connexion
// tombe en route, on se reconnecte et on reprend à l'octet où l'on en était (en-tête Range), jusqu'à 5 fois.
static String telechargerMaj(const String& url, const String& shaAttendu, uint32_t tailleAttendue, const String& titre) {
  const uint32_t totalPub = tailleAttendue;
  if (totalPub && (totalPub < 1000000 || totalPub > TAILLE_BIN_MAX)) return "Taille annoncée invalide : " + String(totalPub) + " octets (M1).";
  const esp_partition_t* cible = esp_ota_get_next_update_partition(NULL);      // 3.1.70 : l'emplacement qu'Update va écrire (le même appel)
  if (!cible) return "Aucun emplacement libre pour la nouvelle version : table de partitions sans second programme (M17).";
  traceMaj(String("emplacement ") + cible->label + " adresse 0x" + String((unsigned long)cible->address, HEX) + " taille " + String((unsigned long)cible->size) + " octets");
  if (totalPub && cible->size < totalPub) return "Emplacement trop petit : " + String((unsigned long)cible->size) + " octets pour un programme de " + String((unsigned long)totalPub) + " (M18).";
  uint8_t* buf = (uint8_t*)malloc(4096); if (!buf) return "Pas assez de mémoire pour télécharger (M2, " + memTexte() + ").";
  uint8_t prem[16] = {0};      // les 16 premiers octets : Update les garde de côté et ne les écrit qu'à la fin (un programme à moitié écrit ne démarre jamais)
  mbedtls_sha256_context sha; mbedtls_sha256_init(&sha); mbedtls_sha256_starts(&sha, 0);
  String err; size_t fait = 0, total = totalPub; bool debute = false; int dernier = -1;
  auto abandon = [&](const String& e) { if (debute) Update.abort(); mbedtls_sha256_free(&sha); free(buf); return e; };
  if (total) {      // taille connue : on prépare (et on efface) l'emplacement tout de suite
    ecranMaj(titre, "Préparation de l'emplacement...", TFT_WHITE, 0); traceMaj("Update.begin " + String(total));
    if (!Update.begin(total, U_FLASH)) return abandon(String("Pas de place pour l'installer : ") + Update.errorString() + " (M3, code " + String(Update.getError()) + ").");
    debute = true;
  }
  for (int tentative = 1; tentative <= 5 && fait < (total ? total : 0xFFFFFFFFu); tentative++) {
    WiFiClientSecure client; client.setInsecure(); client.setTimeout(20);
    HTTPClient http; http.setTimeout(20000); http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    if (!http.begin(client, url)) { err = "Connexion au serveur impossible (M4)."; delay(1500); continue; }
    if (fait > 0) { http.addHeader("Range", "bytes=" + String((unsigned long)fait) + "-"); }
    traceMaj("telechargement tentative " + String(tentative) + " a partir de l'octet " + String((unsigned long)fait));
    int code = http.GET();
    if (code != 200 && code != 206) { err = (code > 0) ? "Le serveur a répondu " + String(code) + " (M5)." : "Pas de connexion sécurisée : " + HTTPClient::errorToString(code) + " (M5, " + String(code) + ", " + memTexte() + ")."; http.end(); traceMaj(err); delay(2000 * tentative); continue; }
    if (fait > 0 && code != 206) { http.end(); return abandon("Le serveur ne sait pas reprendre un téléchargement coupé (M6, code " + String(code) + "). Réessaie."); }
    int32_t restant = http.getSize();
    if (fait == 0) {
      if (restant < 1000000 || (uint32_t)restant > TAILLE_BIN_MAX) { http.end(); return abandon("Taille du fichier invalide (" + String(restant) + " octets, M7)."); }
      if (total && (uint32_t)restant != total) { http.end(); return abandon("La taille reçue (" + String(restant) + ") ne correspond pas à celle annoncée (" + String(total) + ", M8)."); }
      if (!total) total = restant;
    } else if (restant > 0 && (size_t)restant != total - fait) { http.end(); return abandon("Reprise incohérente (M9)."); }
    WiFiClient* st = http.getStreamPtr();
    if (fait == 0) {
      ecranMaj(titre, "Téléchargement 0 %", TFT_WHITE, 0);
      size_t lu = 0; uint32_t t0 = millis();
      while (lu < 40 && millis() - t0 < 20000) { int n = st->available(); if (n > 0) lu += st->readBytes(buf + lu, (size_t)((int)(40 - lu) < n ? (int)(40 - lu) : n)); else delay(5); }
      if (lu < 40) { err = "Le fichier n'arrive pas (connexion trop lente, M10)."; http.end(); continue; }
      if (buf[0] != 0xE9 || buf[12] != 0 || buf[13] != 0 || buf[1] < 1 || buf[1] > 16 || buf[32] != 0x32 || buf[33] != 0x54 || buf[34] != 0xCD || buf[35] != 0xAB) { http.end(); return abandon("Ce fichier n'est pas un programme du Core2 : refusé (M11)."); }
      if (!debute) { if (!Update.begin(total, U_FLASH)) { http.end(); return abandon(String("Pas de place pour l'installer : ") + Update.errorString() + " (M3, code " + String(Update.getError()) + ")."); } debute = true; }
      memcpy(prem, buf, 16); mbedtls_sha256_update(&sha, buf, 40);
      if (Update.write(buf, 40) != 40) { http.end(); return abandon(String("Écriture impossible : ") + Update.errorString() + " (M12, code " + String(Update.getError()) + ")."); }
      fait = 40;
    }
    uint32_t derniereOctet = millis(); err = "";
    while (fait < total) {
      int dispo = st->available();
      if (dispo > 0) {
        size_t reste = total - fait; size_t n = (size_t)dispo; if (n > 4096) n = 4096; if (n > reste) n = reste;
        n = st->readBytes(buf, n);
        if (n == 0) { delay(2); continue; }
        mbedtls_sha256_update(&sha, buf, n);
        if (Update.write(buf, n) != n) { http.end(); return abandon(String("Écriture impossible : ") + Update.errorString() + " (M12, code " + String(Update.getError()) + ")."); }
        fait += n; derniereOctet = millis();
        int p = (int)(100LL * fait / total);
        if (p != dernier) { dernier = p; M5.Display.fillRect(0, 84, 320, 32, C(10, 12, 26)); M5.Display.setFont(&fonts::lgfxJapanGothic_16); M5.Display.setTextDatum(middle_center); M5.Display.setTextColor(TFT_WHITE); M5.Display.drawString("Téléchargement " + String(p) + " %", 160, 100); M5.Display.fillRoundRect(20, 130, 280 * p / 100, 22, 4, C(60, 220, 110)); M5.Display.setTextDatum(top_left); }
      } else {
        if (!http.connected() && !st->available()) { err = "La connexion s'est coupée à " + String((unsigned long)(100ULL * fait / total)) + " % (M13)."; break; }
        if (millis() - derniereOctet > 20000) { err = "Le téléchargement est bloqué à " + String((unsigned long)(100ULL * fait / total)) + " % (M14)."; break; }
        delay(2);
      }
    }
    http.end();
    if (fait < total) { traceMaj(err + " reprise dans 2 s"); ecranMaj(titre, "Connexion coupée, reprise...", C(255, 220, 120), (int)(100ULL * fait / total)); delay(2000); }
  }
  if (fait < total) return abandon((err.length() ? err : String("Téléchargement incomplet")) + " Après 5 essais, " + String((unsigned long)fait) + " / " + String((unsigned long)total) + " octets.");
  unsigned char res[32]; mbedtls_sha256_finish(&sha, res); mbedtls_sha256_free(&sha);
  ecranMaj(titre, "Vérification du fichier...", TFT_WHITE, 100);
  char hex[65]; for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", res[i]);
  if (shaAttendu.length() && !shaAttendu.equalsIgnoreCase(String(hex))) { traceMaj(String("sha recu ") + hex + " attendu " + shaAttendu); Update.abort(); free(buf); return "Le fichier reçu n'est pas celui qui a été publié (empreinte " + String(hex).substring(0, 8) + " au lieu de " + shaAttendu.substring(0, 8) + ", M15). Réessaie dans 5 minutes."; }
  // 3.1.70 : relecture de la mémoire flash AVANT de basculer : ce qui est écrit doit avoir la même empreinte que ce qui a été reçu (les 16 premiers octets, pas encore écrits, sont ajoutés à la main)
  {
    mbedtls_sha256_context s2; mbedtls_sha256_init(&s2); mbedtls_sha256_starts(&s2, 0); mbedtls_sha256_update(&s2, prem, 16);
    bool lu = true; int pRel = -1;
    for (size_t off = 16; off < total; off += 4096) {
      size_t n = total - off; if (n > 4096) n = 4096;
      if (esp_partition_read(cible, off, buf, n) != ESP_OK) { lu = false; break; }
      mbedtls_sha256_update(&s2, buf, n);
      int p2 = (int)(100ULL * off / total); if (p2 / 10 != pRel) { pRel = p2 / 10; ecranMaj(titre, "Relecture " + String(p2) + " %", TFT_WHITE, p2); }
    }
    unsigned char r2[32]; mbedtls_sha256_finish(&s2, r2); mbedtls_sha256_free(&s2);
    if (!lu) { Update.abort(); free(buf); return "Relecture de la mémoire flash impossible (M19)."; }
    if (memcmp(res, r2, 32) != 0) { traceMaj("relecture : empreinte differente"); Update.abort(); free(buf); return "Ce qui est écrit dans la mémoire du Core2 n'est pas identique au fichier reçu (M19). Rien n'est activé."; }
    traceMaj("relecture flash : empreinte identique");
  }
  ecranMaj(titre, "Installation...", TFT_WHITE, 100);
  if (!Update.end(true)) { String e = String("Installation refusée : ") + Update.errorString() + " (M16, code " + String(Update.getError()) + ")."; Update.abort(); free(buf); return e; }
  {   // contrôle final : les 16 premiers octets sont bien écrits et le prochain démarrage se fera bien sur le nouvel emplacement
    uint8_t d16[16] = {0}; const bool ok16 = (esp_partition_read(cible, 0, d16, 16) == ESP_OK && memcmp(d16, prem, 16) == 0);
    const esp_partition_t* boot = esp_ota_get_boot_partition(); free(buf);
    if (!ok16 || boot != cible) { esp_ota_set_boot_partition(esp_ota_get_running_partition()); return String("Contrôle final raté après l'installation (M20) : l'ancienne version reste active."); }
  }
  return "";
}
// ---------- 3.1.71 : MODE MISE A JOUR AU DEMARRAGE ----------
// Cause réelle des échecs par Wi-Fi (lue sur l'appareil) : « connection refused (-1) » = la connexion sécurisée (mbedTLS) ne peut pas s'établir, la mémoire interne
// est trop basse et fragmentée (plus gros bloc 18 ko, la connexion en demande environ 40 ko). Solution : le programme écrit un drapeau en mémoire et redémarre ;
// au démarrage, si le drapeau est là, RIEN d'autre n'est lancé que l'écran minimal + le Wi-Fi + la connexion sécurisée (ni Bluetooth, ni serveur web, ni images, ni corbeaux, ni météo).
static void lancerMajLeger(uint8_t raison) {      // raison : 1 demandée (bouton, page web), 2 vérification automatique
  jMaj(String("redemarrage en mode mise a jour (") + (raison == 1 ? "demande" : "verification auto") + ") : " + memTexte());
  ecranMaj("Mise à jour", "Redémarrage en mode mise à jour...", TFT_WHITE, -1);
  sauverPerso();
  prefs.putInt("mmtry", 0); prefs.putUChar("mmaj", raison);      // drapeau + compteur d'essais (garde-fou : 3 essais maximum, puis démarrage normal)
  majEnCours = true;
  delay(700); led::arretPropre(); esp_restart();
}
void majDepuisInternet() {
  demandeMaj = false; etatVerif = 3;
  const bool autoMode = majAutoLancee; majAutoLancee = false;
  if (!autoMode) majEssai = 0;      // une demande à la main repart d'un compteur à zéro ; une reprise automatique continue le sien
  auto refus = [&](const String& m) { infoMaj = m; dernierEchec = m; traceMaj("refus : " + m); jMaj("refus : " + m); led::pauserPourMaj(false); majProchainEssai = millis() + 600000UL; };
  if (!brancheUsb && W.batterie < 30) { refus("Pile trop faible (" + String(W.batterie) + " %) : branche le Core2 ou recharge-le (30 % minimum)."); return; }
  if (veille && !autoMode) reveillerEcran();
  lancerMajLeger(autoMode ? 2 : 1); return;
  if (!urlBinDispo.length() || WiFi.status() != WL_CONNECTED) { refus("Mise à jour impossible : pas d'Internet (WiFi " + String((int)WiFi.status()) + ", adresse " + String(urlBinDispo.length() ? "ok" : "vide") + ")."); return; }
  if (!urlBinDispo.startsWith(DEBUT_BIN)) { refus("Adresse du programme refusée."); return; }
  if (canalTest && !empreinteValide(shaDispo)) { refus("Pas d'empreinte de sécurité : mise à jour refusée."); return; }
  if (!brancheUsb && W.batterie < 30) { refus("Pile trop faible (" + String(W.batterie) + " %) : branche le Core2 ou recharge-le (30 % minimum)."); return; }
  const String cible = versionDispo, titre = "Mise à jour " + versionDispo;
  majEssai++;
  { const esp_partition_t* run = esp_ota_get_running_partition(); const esp_partition_t* nxt = esp_ota_get_next_update_partition(NULL);
    jMaj(String("installation de ") + cible + (autoMode ? " (auto)" : " (demandee)") + " essai " + String(majEssai) + "/5, " + memTexte() + ", signal " + String(WiFi.RSSI()) + " dBm, pile " + String(W.batterie) + " %");
    jMaj(String("partitions : active ") + (run ? run->label : "?") + " " + String(run ? (unsigned long)(run->size / 1024) : 0UL) + " Ko, cible " + (nxt ? nxt->label : "AUCUNE") + " " + String(nxt ? (unsigned long)(nxt->size / 1024) : 0UL) + " Ko, programme " + String((unsigned long)tailleDispo / 1024) + " Ko"); }
  sauverPerso();
  ecranMaj(titre, "Préparation...", TFT_WHITE, 0);
  traceMaj("mise a jour vers " + cible + " : debut");
  majEnCours = true;             // météo et autres connexions sécurisées en pause : toute la mémoire sert au téléchargement
  setCpuFrequencyMhz(240);       // plein régime : le chiffrement de la connexion est lent à 80 ou 160 MHz
  if (lectureEnCours) { matCommande = 4; delay(600); }      // la Matinale ne lit plus
  corbeauSurveillerCache(true);  // les images gardées en mémoire par les corbeaux sont rendues
  led::pauserPourMaj(true);      // Bluetooth de l'écran LED coupé : toute sa mémoire sert à la connexion sécurisée
  serveur.stop();                // serveur web arrêté pendant l'installation (relancé en cas d'échec)
  delay(300); traceMaj("memoire liberee");
  if (grosBloc() < 45000) jMaj(String("memoire tres juste avant la connexion : ") + memTexte());
  ecranMaj(titre, "Connexion au serveur...", TFT_WHITE, 0);
  WiFi.setSleep(false);
  esp_task_wdt_delete(NULL);
  String err = telechargerMaj(urlBinDispo, shaDispo, tailleDispo, titre);
  esp_task_wdt_add(NULL);
  if (!err.length()) {
    prefs.putInt("essais", 0); prefs.putString("majok", cible);      // au prochain démarrage : « Mis à jour en X.Y.Z »
    prefs.putString("majessai", cible); prefs.putString("majprec", VERSION_PROGRAMME);      // le nouveau programme passe un autotest avant d'être gardé
    jMaj(String("INSTALLEE : ") + cible + ", empreinte verifiee (reception et relecture flash), redemarrage");
    ecranMaj(titre, "Installée. Redémarrage...", C(120, 255, 150), 100);
    traceMaj("installee, redemarrage"); delay(1200); led::arretPropre(); esp_restart();
  }
  majEnCours = false; appliquerEconomie();
  dernierEchec = err; traceMaj("ECHEC : " + err);
  jMaj(String("ECHEC essai ") + String(majEssai) + "/5 : " + err);
  if (majEssai < 5) { majProchainEssai = millis() + 30000UL * majEssai; jMaj(String("nouvel essai dans ") + String(30 * majEssai) + " s"); }
  else { majProchainEssai = millis() + 3600000UL; jMaj("5 essais rates : arret jusqu'a la prochaine verification (1 h)"); }
  serveur.begin(); led::pauserPourMaj(false);
  erreurMaj(err + " " + memTexte() + ".");
  if (!wifiToujours) finMaj = millis() + 60000UL;      // on garde le Wi-Fi une minute de plus pour pouvoir réessayer
  if (!autoMode && page != 5) page = 35;
}


// Appelé tout au début de setup() quand le drapeau est présent : ne revient JAMAIS (se termine toujours par un redémarrage).
static void modeMajLeger(uint8_t raison, int essai) {
  esp_task_wdt_delete(NULL);
  canalTest = prefs.getBool("canalmaj", true);
  brancheUsb = M5.Power.getVBUSVoltage() > 4000; const int bat = M5.Power.getBatteryLevel();
  M5.Display.setBrightness(160); setCpuFrequencyMhz(240);
  const String titre = "Mise à jour";
  jMaj(String("MODE MISE A JOUR au demarrage (") + (raison == 1 ? "demande" : "auto") + ") essai " + String(essai) + "/3, " + memTexte());
  auto fin = [&](const String& res, bool recommencer) {      // résultat noté, drapeau effacé (ou gardé pour un nouvel essai), redémarrage
    modeLegerRes = res; prefs.putString("mmres", res.substring(0, 140)); jMaj("demarrage leger : " + res);
    if (recommencer && essai < 3) { delay(3000); esp_restart(); }
    prefs.putUChar("mmaj", 0); prefs.putInt("mmtry", 0); prefs.putBool("mmfait", true);
    if (recommencer) prefs.putString("mmerr", res.substring(0, 140));
    delay(800); esp_restart();
  };
  ecranMaj(titre, "Mode mise à jour : Wi-Fi...", TFT_WHITE, -1);
  WiFi.persistent(false); WiFi.setHostname("core2-francais"); WiFi.mode(WIFI_STA); WiFi.setSleep(false);
  bool co = false;
  for (int i = 0; i < NB_CONNUS && !co; i++) {
    if (!connuN[i].length()) continue;
    ecranMaj(titre, "Wi-Fi : " + connuN[i], TFT_WHITE, -1);
    WiFi.disconnect(); delay(100); WiFi.begin(connuN[i].c_str(), connuM[i].c_str());
    for (uint32_t t0 = millis(); millis() - t0 < 15000 && WiFi.status() != WL_CONNECTED;) delay(100);
    co = (WiFi.status() == WL_CONNECTED);
  }
  if (!co) { fin("pas de Wi-Fi (" + String(nbConnus()) + " reseau(x) connu(s)) : " + memTexte(), true); return; }
  jMaj(String("Wi-Fi connecte (") + WiFi.SSID() + ", " + String(WiFi.RSSI()) + " dBm) : " + memTexte());
  ecranMaj(titre, "Recherche d'une nouvelle version...", TFT_WHITE, -1);
  const bool ok = verifierVersion();
  if (!ok) { fin("verification HTTPS ratee : " + infoMaj, true); return; }
  jMaj(String("verification HTTPS reussie : ") + (versionDispo.length() ? versionDispo + " disponible" : String("a jour (") + VERSION_PROGRAMME + ")") + " | " + memTexte());
  if (!versionDispo.length()) { ecranMaj(titre, String("À jour (") + VERSION_PROGRAMME + ")", C(120, 255, 150), -1); delay(1200); fin(String("a jour (") + VERSION_PROGRAMME + "), verification HTTPS reussie", false); return; }
  if (!urlBinDispo.startsWith(DEBUT_BIN) || (canalTest && !empreinteValide(shaDispo))) { fin("adresse ou empreinte refusee", false); return; }
  if (raison == 2 && versionDispo == majRefusee) { fin(versionDispo + " refusee plus tot : pas installee toute seule", false); return; }
  if (!brancheUsb && bat < 30) { fin("pile trop faible (" + String(bat) + " %) : pas d'installation", false); return; }
  const String cible = versionDispo, t2 = "Mise à jour " + versionDispo;
  jMaj(String("installation de ") + cible + " (demarrage leger), " + memTexte() + ", signal " + String(WiFi.RSSI()) + " dBm, pile " + String(bat) + " %");
  ecranMaj(t2, "Connexion au serveur...", TFT_WHITE, 0);
  const String err = telechargerMaj(urlBinDispo, shaDispo, tailleDispo, t2);
  if (!err.length()) {
    prefs.putInt("essais", 0); prefs.putString("majok", cible); prefs.putString("majessai", cible); prefs.putString("majprec", VERSION_PROGRAMME);
    prefs.putUChar("mmaj", 0); prefs.putInt("mmtry", 0); prefs.putString("mmres", ("installee : " + cible).substring(0, 140));
    jMaj(String("INSTALLEE : ") + cible + ", empreinte verifiee (reception et relecture flash), redemarrage");
    ecranMaj(t2, "Installée. Redémarrage...", C(120, 255, 150), 100); delay(1200); esp_restart();
  }
  fin("ECHEC installation : " + err, true);
}

// ---------- 3.1.70 : mise à jour automatique (vérification toutes les heures, installation quand le Core2 est inactif, reprises) et autotest ----------
static void majAutoTick(uint32_t m) {
  if (demandeMaj || majVoulue || majEnCours) return;
  if (majAuto) {
    if (!majAutoVerif && (int32_t)(m - majAutoProchaine) >= 0) {      // vérification : au démarrage (après 30 s), puis toutes les heures
      if (majAutoEchecMem || grosBloc() < 55000) {      // 3.1.71 : mémoire trop juste pour la connexion sécurisée : vérification (et installation) en démarrage léger, seulement quand le Core2 est inactif
        const bool inactifV = veille || (int32_t)(m - derniereVraie) > 180000;
        if (inactifV && (brancheUsb || W.batterie >= 30) && !majEnEssai && page != 35 && page != 5) { majAutoEchecMem = false; majAutoProchaine = m + 3600000UL; jMaj(String("verification auto : demarrage leger (") + memTexte() + ")"); lancerMajLeger(2); return; }
        majAutoProchaine = m + 30000UL; return;
      }
      majAutoVerif = true; majAutoDebut = m; majAutoProchaine = m + 3600000UL; if (majEssai >= 5) majEssai = 0; prochaineVerif = 0;
    }
    if (majAutoVerif && (int32_t)(m - majAutoDebut) > 120000) { majAutoVerif = false; prochaineVerif = 0xFFFFFFFFUL; majAutoProchaine = m + 600000UL; jMaj("verification auto : pas de Wi-Fi ou pas de reponse en 2 min, nouvel essai dans 10 min"); }
  }
  if (!versionDispo.length() || !urlBinDispo.length() || majAutoVerif || majEnEssai || (page == 35 && majEssai == 0) || versionDispo == majRefusee || majEssai >= 5) return;
  const bool reprise = (majEssai > 0);      // après un échec : on réessaie sans attendre l'inactivité
  const bool inactif = veille || (int32_t)(m - derniereVraie) > 180000;      // personne n'a touché le Core2 depuis 3 minutes (ou l'écran dort)
  if (!(reprise || (majAuto && inactif)) || (int32_t)(m - majProchainEssai) < 0 || !(brancheUsb || W.batterie >= 30)) return;
  if (W.wifiOk && WiFi.status() == WL_CONNECTED) { majAutoLancee = true; demandeMaj = true; if (!reprise) jMaj(String("Core2 inactif : installation automatique de ") + versionDispo + " lancee"); }
  else if (majAuto && !majAutoVerif && (int32_t)(m - majAutoProchaine) < -600000L) majAutoProchaine = m;      // Wi-Fi éteint (sur pile) : on le rallume en revérifiant tout de suite
}
// Autotest du programme tout juste installé (45 s après le démarrage) : écran, mémoire, Wi-Fi, Bluetooth. Réussi : le programme est gardé. Raté : retour à l'ancienne version.
static void majAutotest() {
  static bool fait = false;
  if (fait || !majEnEssai || millis() - debutDemarrage < 45000) return;
  fait = true;
  const bool ecranOk = (((M5.Display.width() == 320 && M5.Display.height() == 240) || (M5.Display.width() == 240 && M5.Display.height() == 320)) && cv.width() == 320 && cv.height() == 240);
  const uint32_t libre = ESP.getFreeHeap(), bloc = grosBloc();
  const bool memOk = (libre > 30000 && bloc > 12000);
  const bool wifiOk = (WiFi.getMode() != WIFI_OFF) || wifiCoupe || led::memTient;      // la radio est lancée (ou coupée volontairement pour l'économie ou la mémoire du Bluetooth)
  const bool btOk = true;      // un Bluetooth qui manque de mémoire n'est PAS une raison de revenir en arrière (l'ancienne version a le même défaut) : seulement noté
  const bool btInit = led::bleInit; const bool btVoulu = led::voulu;
  const String rap = String("ecran ") + (ecranOk ? "ok" : "ECHEC") + ", memoire " + String(libre / 1024) + " Ko (bloc " + String(bloc / 1024) + ") " + (memOk ? "ok" : "ECHEC") + ", Wi-Fi " + (W.wifiOk ? "connecte" : (wifiOk ? "radio ok" : "ECHEC")) + ", Bluetooth " + (!btVoulu ? "non utilise" : (btInit ? "ok" : "non initialise (note)"));
  if (ecranOk && memOk && wifiOk && btOk) {
    esp_ota_mark_app_valid_cancel_rollback();
    prefs.putString("majessai", ""); prefs.putInt("essais", 0); majEnEssai = false;
    jMaj(String("AUTOTEST REUSSI ") + VERSION_PROGRAMME + " : " + rap + " : programme garde");
    return;
  }
  jMaj(String("AUTOTEST RATE ") + VERSION_PROGRAMME + " : " + rap);
  const esp_partition_t* autre = esp_ota_get_next_update_partition(esp_ota_get_running_partition()); uint8_t mg = 0;
  prefs.putString("majrefus", VERSION_PROGRAMME); prefs.putString("majessai", ""); majRefusee = VERSION_PROGRAMME; majEnEssai = false;
  if (autre && esp_partition_read(autre, 0, &mg, 1) == ESP_OK && mg == 0xE9) {
    jMaj(String("RETOUR a l'ancienne version ") + prefs.getString("majprec", "?"));
    prefs.putInt("essais", 0); sauverPerso(); delay(300); led::arretPropre();
    if (esp_ota_set_boot_partition(autre) == ESP_OK) esp_restart();
    jMaj("retour impossible : l'ancienne version n'a pas pu etre reactivee");
  } else jMaj("pas d'ancienne version a retrouver : le programme est garde");
}

// ---------- Serveur web (réglages + mise à jour sans câble) ----------
String jsonEtat() {
  JsonDocument d;
  ajouterFiche(d);
  d["nom"] = R.nom; d["version"] = VERSION_PROGRAMME; d["phase"] = NOMS_PHASES[phase()]; d["ageMin"] = P.ageMin; d["evolue"] = croissanceDecompte(R.perso); d["progres"] = croissanceProgres(R.perso); d["formeSuivante"] = croissanceForme(R.perso);
  d["faim"] = (int)P.faim; d["joie"] = (int)P.joie; d["energie"] = (int)P.energie;
  d["batterie"] = W.batterie; d["charge"] = W.charge; d["wifi"] = W.wifiOk; d["rssi"] = W.rssi;
  d["temperature"] = W.temperature; d["meteo"] = W.codeMeteo; d["gravite"] = W.gravite;
  d["message"] = W.message; d["lat"] = R.lat; d["lon"] = R.lon; d["luminosite"] = R.luminosite; d["volume"] = R.volume;
  d["ssid"] = R.ssid; d["ssid2"] = R.ssid2; d["reseauActif"] = W.wifiOk ? WiFi.SSID() : String(""); d["direct"] = (direct || modeAcces); d["eco"] = !wifiToujours; d["wifiToujours"] = wifiToujours; d["dessus"] = vueDessusOn; d["presence"] = presenceOn; d["econf"] = ecoForte; d["matvis"] = matVisible;
  d["veille"] = veille; d["branche"] = brancheUsb; d["majDispo"] = versionDispo;
  ajouterMesuresEcran(d);
  JsonObject m = d["modules"].to<JsonObject>();
  for (int i = 0; i < M_NB; i++) m[CLES_MODULES[i]] = R.actif[i];
  String s; serializeJson(d, s); return s;
}

void ajouterFiche(JsonDocument& d) {
  d["perso"] = R.perso; d["habitat"] = R.habitat; d["objets"] = R.objets; d["reveil"] = R.reveil; d["points"] = points;
  JsonArray np = d["persos"].to<JsonArray>(); for (int i = 0; i < NB_PERSOS; i++) np.add(String(FI[i].nom));
  Fiche& f = FA; JsonObject fo = d["fiche"].to<JsonObject>(); char hx[8];
  snprintf(hx, sizeof(hx), "%02x%02x%02x", f.r, f.g, f.b); fo["couleur"] = String(hx); fo["auto"] = f.couleurAuto; fo["humeurcol"] = f.humeurCouleur; fo["nom"] = String(f.nom);
  JsonArray c = fo["carac"].to<JsonArray>(); for (int i = 0; i < 5; i++) c.add(f.carac[i]);
  JsonArray a = fo["aime"].to<JsonArray>(); for (int i = 0; i < EV_NB; i++) a.add(f.aime[i]);
  JsonArray h = fo["hum"].to<JsonArray>();
  for (int i = 0; i < 13; i++) { if (!f.cHum[i][0] && !f.cHum[i][1] && !f.cHum[i][2]) h.add("none"); else { snprintf(hx, sizeof(hx), "%02x%02x%02x", f.cHum[i][0], f.cHum[i][1], f.cHum[i][2]); h.add(String(hx)); } }
  fo["poids"] = f.poids; fo["milieu"] = f.milieu; fo["gravite"] = f.gravite; fo["saut"] = f.saut; fo["rebond"] = f.rebond; fo["mode0g"] = f.mode0g; fo["chapeau"] = f.chapeau;
}
void autoriserCors() { serveur.sendHeader("Access-Control-Allow-Origin", "*"); }

void appliquerReglagesWeb() {
  for (int i = 0; i < M_NB; i++) if (serveur.hasArg(CLES_MODULES[i])) R.actif[i] = serveur.arg(CLES_MODULES[i]) == "1";
  if (serveur.hasArg("nom")) { String n = serveur.arg("nom"); n.trim(); if (n.length() && n.length() < 16) R.nom = n; }
  if (serveur.hasArg("ssid") && serveur.arg("ssid").length()) R.ssid = serveur.arg("ssid");
  if (serveur.hasArg("mdp") && serveur.arg("mdp").length()) R.motDePasse = serveur.arg("mdp");
  if (serveur.hasArg("ssid2") && serveur.arg("ssid2").length()) R.ssid2 = serveur.arg("ssid2");
  if (serveur.hasArg("mdp2") && serveur.arg("mdp2").length()) R.mdp2 = serveur.arg("mdp2");
  if (serveur.hasArg("oublier2")) { oublierConnu(R.ssid2); R.ssid2 = ""; R.mdp2 = ""; }
  if (serveur.hasArg("reveil")) { if (veille) reveillerEcran(); activiteReelle(); }
  if (serveur.hasArg("lat")) R.lat = serveur.arg("lat").toFloat();
  if (serveur.hasArg("lon")) R.lon = serveur.arg("lon").toFloat();
  if (serveur.hasArg("lum")) { R.luminosite = constrain(serveur.arg("lum").toInt(), 10, 255); if (!veille) M5.Display.setBrightness(R.luminosite); }
  if (serveur.hasArg("vol")) R.volume = constrain(serveur.arg("vol").toInt(), 0, 255);
  if (serveur.hasArg("gravite")) { W.gravite = serveur.arg("gravite") == "1"; prefs.putBool("grav", W.gravite); }
  if (serveur.hasArg("message")) { W.message = serveur.arg("message"); W.finMessage = serveur.hasArg("duree") ? millis() + serveur.arg("duree").toInt() * 1000UL : 0; }
  if (serveur.hasArg("nouveaucode") && serveur.arg("nouveaucode").length() >= 3) { prefs.putString("code", serveur.arg("nouveaucode")); codeMajOk = false; }      // 3.1.48 : sans accolades, le code en cache était relu à chaque réglage reçu
  if (serveur.hasArg("direct")) { direct = serveur.arg("direct") == "1"; prefs.putBool("direct", direct); changerDirect = true; }
  if (serveur.hasArg("eco")) { eco = serveur.arg("eco") == "1"; wifiToujours = !eco; prefs.putBool("eco", eco); prefs.putBool("wifitj", wifiToujours); changerDirect = true; }
  if (serveur.hasArg("econf")) { ecoForte = serveur.arg("econf") == "1"; prefs.putUChar("econiv", ecoForte ? 1 : 0); appliquerPalier(); }
  if (serveur.hasArg("matinale")) reglerMatinale(serveur.arg("matinale") == "1");
  if (serveur.hasArg("canal")) { String c = serveur.arg("canal"); if (c == "test" || c == "stable") changerCanal(c == "test"); }      // canal de mise à jour
  if (serveur.hasArg("dessus")) { vueDessusOn = serveur.arg("dessus") == "1"; prefs.putBool("vdessus", vueDessusOn); if (!vueDessusOn) { vue = 0; rotEcran = 0; changeVue = true; } }
  if (serveur.hasArg("repos")) { int v = serveur.arg("repos").toInt(); reposNiv = (uint8_t)(v < 0 ? 0 : (v > 2 ? 2 : v)); prefs.putUChar("repos", reposNiv); }      // ralentissement au repos : 0 jamais, 1 apres 5 min, 2 apres 15 min
  if (serveur.hasArg("predateur")) {      // 3.1.36 : envoie tout de suite un predateur (mode Corbeaux ouvert) : rapace, hibou ou renard (ou 1, 2, 3)
    String p = serveur.arg("predateur"); p.toLowerCase();
    const int kd = (p == "rapace" || p == "1") ? 1 : ((p == "hibou" || p == "2") ? 2 : ((p == "renard" || p == "3") ? 3 : 0));
    const int r = kd ? cb::natEnvoyer(kd) : 5;
    static const char* const MS[6] = {"ok : le predateur arrive", "ignore : un predateur est deja la", "pas de cible visible pour celui-la", "impossible maintenant (mode Corbeaux ferme, visite, absence, chargement)", "allegement automatique : predateur coupe", "predateur inconnu (rapace, hibou ou renard)"};
    predEnvoiMsg = MS[r > 5 ? 5 : r];
  }
  if (serveur.hasArg("presence")) { presenceOn = serveur.arg("presence") == "1"; prefs.putBool("pres", presenceOn); }      // presence / absence automatique
  if (serveur.hasArg("perso")) changerPerso(constrain(serveur.arg("perso").toInt(), 0, NB_PERSOS - 1));
  { Fiche& f = FA; bool mf = false;
    if (serveur.hasArg("couleur")) { String c = serveur.arg("couleur"); c.replace("#", ""); if (c == "auto") f.couleurAuto = true; else if (c.length() == 6) { long v = strtol(c.c_str(), nullptr, 16); f.r = (v >> 16) & 255; f.g = (v >> 8) & 255; f.b = v & 255; f.couleurAuto = false; } mf = true; }
    if (serveur.hasArg("humeurcol")) { f.humeurCouleur = serveur.arg("humeurcol") == "1"; mf = true; }
    for (int i = 0; i < 5; i++) { String k = "carac" + String(i); if (serveur.hasArg(k)) { f.carac[i] = constrain(serveur.arg(k).toInt(), 0, 100); mf = true; } }
    for (int i = 0; i < EV_NB; i++) { String k = "aime" + String(i); if (serveur.hasArg(k)) { f.aime[i] = constrain(serveur.arg(k).toInt(), -1, 1); mf = true; } }
    for (int i = 0; i < 13; i++) { String k = "hum" + String(i); if (serveur.hasArg(k)) { String c = serveur.arg(k); c.replace("#", ""); if (c.length() != 6) { f.cHum[i][0] = f.cHum[i][1] = f.cHum[i][2] = 0; } else { long v = strtol(c.c_str(), nullptr, 16); f.cHum[i][0] = (v >> 16) & 255; f.cHum[i][1] = (v >> 8) & 255; f.cHum[i][2] = v & 255; } mf = true; } }
    auto num = [&](const char* k, uint8_t& d, int lo, int hi) { if (serveur.hasArg(k)) { d = constrain(serveur.arg(k).toInt(), lo, hi); mf = true; } };
    num("poids", f.poids, 0, 100); num("milieu", f.milieu, 0, 100); num("gravite", f.gravite, 0, 200); num("saut", f.saut, 0, 200); num("rebond", f.rebond, 0, 100); num("mode0g", f.mode0g, 0, 2);
    if (serveur.hasArg("chapeau")) { int h = constrain(serveur.arg("chapeau").toInt(), 0, 3); if (points >= SEUIL_CHAPEAU[h]) { f.chapeau = h; mf = true; } }
    if (serveur.hasArg("pnom")) { String n = serveur.arg("pnom"); n.trim(); if (n.length() && n.length() < 15) { strncpy(f.nom, n.c_str(), 15); f.nom[15] = 0; mf = true; } }
    if (mf) sauverFiche(R.perso);
  }
  if (serveur.hasArg("reveilheure")) { String r = serveur.arg("reveilheure"); R.reveil = (r.length() == 5) ? r : String(""); }
  if (serveur.hasArg("habitat")) R.habitat = constrain(serveur.arg("habitat").toInt(), -1, NB_HABITATS - 1);      // -1 = Auto (la pièce du personnage)
  if (serveur.hasArg("objets")) R.objets = serveur.arg("objets") == "1";
  if (serveur.hasArg("nourrir")) nourrir();
  if (serveur.hasArg("caresser")) caresser();
  sauverReglages();
}

static bool majOk = true, codeOk = false;
void demarrerServeur() {
  serveur.on("/", HTTP_GET, []() { serveur.send_P(200, "text/html; charset=utf-8", PAGE_WEB); });
  serveur.on("/api/noel", HTTP_GET, []() { autoriserCors(); if (serveur.hasArg("r")) { const int r = serveur.arg("r").toInt(); if (r >= 0 && r <= 2) { noelReglage = (uint8_t)r; prefs.putUChar("noelr", noelReglage); noelT = 0; } } serveur.send(200, "application/json; charset=utf-8", noelApi()); });      // 3.1.69 : état de Noël (?r=0 Auto, 1 Toujours, 2 Jamais)
  serveur.on("/api/inv", HTTP_GET, []() { autoriserCors(); serveur.send(200, "application/json; charset=utf-8", invApi()); });      // 3.1.67 : sacs, visiteurs, compagnons (lecture et essais)
  serveur.on("/api/coffre", HTTP_GET, []() { autoriserCors(); if (serveur.hasArg("archiver")) cofsd::demande = true; serveur.send(200, "application/json; charset=utf-8", cofsd::api()); });      // 3.1.74 : état du coffre (mémoire interne, réglages, carte SD) ; ?archiver=1 : copie sur la carte tout de suite
  serveur.on("/api/etat", HTTP_GET, []() { autoriserCors(); serveur.send(200, "application/json; charset=utf-8", jsonEtat()); });
  serveur.on("/api/reglages", HTTP_POST, []() {
    autoriserCors(); appliquerReglagesWeb();
    bool reseau = (serveur.hasArg("ssid") && serveur.arg("ssid").length()) || (serveur.hasArg("ssid2") && serveur.arg("ssid2").length());
    serveur.send(200, "application/json; charset=utf-8", jsonEtat());
    if (reseau) { delay(300); sauverPerso(); led::arretPropre(); esp_restart(); }
  });
  serveur.on("/api/predateur", HTTP_GET, []() { autoriserCors(); appliquerReglagesWeb(); serveur.send(200, "application/json; charset=utf-8", jsonEtat()); });      // 3.1.36 : /api/predateur?predateur=rapace|hibou|renard
  serveur.on("/api/reglages", HTTP_OPTIONS, []() { autoriserCors(); serveur.sendHeader("Access-Control-Allow-Headers", "*"); serveur.send(204); });
  serveur.on("/api/maj", HTTP_POST, []() {
    autoriserCors();
    if (!codeOk) { serveur.send(403, "text/plain; charset=utf-8", "Code de mise à jour incorrect : rien n'a changé."); return; }
    serveur.send(majOk ? 200 : 500, "text/plain; charset=utf-8", majOk ? "Mise à jour reçue. Le Core2 redémarre. S'il ne démarre pas bien, il reprend tout seul l'ancienne version." : "La mise à jour a échoué : rien n'a changé.");
    if (majOk) { delay(400); sauverPerso(); led::arretPropre(); esp_restart(); }
  }, []() {
    HTTPUpload& u = serveur.upload();
    if (u.status == UPLOAD_FILE_START) {
      codeOk = serveur.arg("code") == prefs.getString("code", "666666");
      majOk = codeOk; if (!codeOk) return;
      M5.Display.fillScreen(TFT_BLACK); M5.Display.setFont(&fonts::lgfxJapanGothic_16); M5.Display.setTextColor(TFT_WHITE); M5.Display.drawString("Mise à jour en cours...", 20, 100);
      esp_task_wdt_reset();
      WiFi.setAutoReconnect(false); if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(false, false); WiFi.setSleep(false); Update.abort();
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) majOk = false;
    }
    else if (u.status == UPLOAD_FILE_WRITE) { esp_task_wdt_reset(); if (majOk && Update.write(u.buf, u.currentSize) != u.currentSize) majOk = false; }
    else if (u.status == UPLOAD_FILE_END) { if (!(majOk && Update.end(true))) majOk = false; else prefs.putInt("essais", 0); }
    else if (u.status == UPLOAD_FILE_ABORTED) { Update.abort(); majOk = false; WiFi.setAutoReconnect(true); }
  });
  serveur.on("/api/retour", HTTP_POST, []() {      // retour arrière demandé à la main
    autoriserCors();
    if (serveur.arg("code") != prefs.getString("code", "666666")) { serveur.send(403, "text/plain; charset=utf-8", "Code incorrect."); return; }
    const esp_partition_t* autre = esp_ota_get_next_update_partition(esp_ota_get_running_partition());
    uint8_t mg = 0;
    if (autre && esp_partition_read(autre, 0, &mg, 1) == ESP_OK && mg == 0xE9) { serveur.send(200, "text/plain; charset=utf-8", "Retour à l'ancienne version..."); delay(300); esp_ota_set_boot_partition(autre); led::arretPropre(); esp_restart(); }
    else serveur.send(409, "text/plain; charset=utf-8", "Il n'y a pas d'ancienne version.");
  });
  serveur.on("/api/majinternet", HTTP_POST, []() {      // le Core2 va chercher lui-même la nouvelle version sur Internet
    autoriserCors();
    if (serveur.arg("code") != prefs.getString("code", "666666")) { serveur.send(403, "text/plain; charset=utf-8", "Code incorrect."); return; }
    demandeMaj = true; serveur.send(200, "text/plain; charset=utf-8", "Le Core2 redémarre en mode mise à jour : il vérifie sur Internet puis installe s'il y a mieux (regarde l'écran).");      // 3.1.71
  });
  serveur.on("/api/maj", HTTP_GET, []() {      // 3.1.70 : état de la mise à jour, partitions et journal (lecture seule, sans code)
    autoriserCors(); JsonDocument d;
    d["version"] = VERSION_PROGRAMME; d["canal"] = canalTest ? "test" : "stable"; d["auto"] = majAuto; d["disponible"] = versionDispo; d["etatVerif"] = (int)etatVerif; d["info"] = infoMaj; d["dernierEchec"] = dernierEchec;
    d["essai"] = (int)majEssai; d["enCours"] = (bool)majEnCours; d["enEssai"] = majEnEssai; d["versionRefusee"] = majRefusee; d["prochaineVerifSecondes"] = (int32_t)(majAutoProchaine - millis()) / 1000; d["tailleMaxBinaire"] = (uint32_t)TAILLE_BIN_MAX; d["memoire"] = memTexte(); d["memoireDemarrage"] = memDemarrage; d["demarrageLeger"] = modeLegerRes; d["tlsPsram"] = tlsPsram; d["blocsPsram"] = extmemOn; d["blocInterne"] = grosBloc(); d["drapeauMaj"] = (int)prefs.getUChar("mmaj", 0);
    const esp_partition_t* run = esp_ota_get_running_partition(); const esp_partition_t* nxt = esp_ota_get_next_update_partition(NULL);
    if (run) { d["active"] = run->label; d["tailleActive"] = run->size; esp_ota_img_states_t st; if (esp_ota_get_state_partition(run, &st) == ESP_OK) d["etatOta"] = (int)st; }
#ifdef CONFIG_APP_ROLLBACK_ENABLE
    d["retourMateriel"] = true;
#else
    d["retourMateriel"] = false;      // le chargeur de démarrage n'a pas le retour arrière matériel : le retour se fait par le programme (autotest, plantages)
#endif
    if (nxt) { d["cible"] = nxt->label; d["tailleCible"] = nxt->size; }
    { JsonArray pa = d["partitions"].to<JsonArray>(); esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);
      for (; it; it = esp_partition_next(it)) { const esp_partition_t* q = esp_partition_get(it); JsonObject o = pa.add<JsonObject>(); o["nom"] = q->label; o["type"] = (int)q->type; o["sousType"] = (int)q->subtype; o["adresse"] = q->address; o["taille"] = q->size; } }
    { JsonArray ja = d["journal"].to<JsonArray>(); const String j = journalLire(); std::vector<String> v; int deb = 0; while (deb < (int)j.length()) { int k = j.indexOf('\n', deb); if (k < 0) k = j.length(); if (k > deb) v.push_back(j.substring(deb, k)); deb = k + 1; } for (int i = (int)v.size() - 1; i >= 0; i--) ja.add(v[i]); }      // le plus récent en premier
    String r; serializeJson(d, r); serveur.send(200, "application/json; charset=utf-8", r);
  });
  serveur.on("/api/capteurs", HTTP_GET, []() {          // pour se servir du Core2 comme capteur ou manette depuis le téléphone
    autoriserCors(); JsonDocument d; float gx = 0, gy = 0, gz = 0; if (M5.Imu.isEnabled()) M5.Imu.getGyro(&gx, &gy, &gz);
    auto t = M5.Touch.getDetail();
    d["ax"] = ax; d["ay"] = ay; d["az"] = az; d["gx"] = gx; d["gy"] = gy; d["gz"] = gz; d["son"] = (int)W.niveauSon;
    d["boutonGauche"] = M5.BtnA.isPressed(); d["boutonMilieu"] = M5.BtnB.isPressed(); d["boutonDroit"] = M5.BtnC.isPressed();
    d["appui"] = t.isPressed(); d["x"] = t.x; d["y"] = t.y; d["pile"] = W.batterie; d["branche"] = brancheUsb;
    String r; serializeJson(d, r); serveur.send(200, "application/json; charset=utf-8", r);
  });
  serveur.on("/api/ondes", HTTP_GET, []() {          // mesures des ondes Wi-Fi, pour une autre application
    autoriserCors(); JsonDocument d;
    d["detection"] = detection; d["mouvement"] = mouvement; d["agitation"] = mvtNiveau; d["repos"] = mvtBase; d["canal"] = canalDet; d["rssiMaison"] = W.rssi;
    JsonArray h = d["historique"].to<JsonArray>(); for (int i = 0; i < (int)sizeof(histMvt); i++) h.add(histMvt[(histMvtPos + i) % (int)sizeof(histMvt)]);
    JsonArray ca = d["canaux"].to<JsonArray>(); for (int c = 1; c <= 13; c++) ca.add(sniffCanal[c]);
    String r; serializeJson(d, r); serveur.send(200, "application/json; charset=utf-8", r);
  });
  serveur.on("/api/reseaux", HTTP_GET, []() {
    autoriserCors(); arreterReconnexion(); int n = WiFi.scanNetworks(false, true); if (n <= 0) { delay(300); n = WiFi.scanNetworks(false, true); } WiFi.setAutoReconnect(true); JsonDocument d; JsonArray a = d.to<JsonArray>();
    for (int i = 0; i < n && i < 30; i++) {
      String nom = WiFi.SSID(i); if (!nom.length()) continue;
      bool deja = false; for (JsonObject o : a) if (nom == o["nom"].as<String>()) deja = true;
      if (deja) continue;
      JsonObject o = a.add<JsonObject>(); o["nom"] = nom; o["dbm"] = WiFi.RSSI(i); o["ferme"] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN); o["canal"] = WiFi.channel(i);
    }
    WiFi.scanDelete(); String r; serializeJson(d, r); serveur.send(200, "application/json; charset=utf-8", r);
  });
  serveur.on("/api/test", HTTP_GET, []() {
    autoriserCors(); JsonDocument d;
    d["version"] = VERSION_PROGRAMME; d["wifiMaison"] = (WiFi.status() == WL_CONNECTED); d["reseau"] = WiFi.SSID(); d["reseau1"] = R.ssid; d["reseau2"] = R.ssid2;
    d["pourcent"] = W.batterie; d["parTension"] = pourcentTension(pileLissee); d["veille"] = veille; d["branche"] = brancheUsb; d["majDispo"] = versionDispo; d["infoMaj"] = infoMaj; d["canalMaj"] = canalTest ? "test" : "stable"; d["ip"] = WiFi.localIP().toString();
    d["signal"] = WiFi.RSSI(); d["telephonesSurWifiDirect"] = WiFi.softAPgetStationNum(); d["memoireLibre"] = ESP.getFreeHeap(); d["blocInterne"] = grosBloc(); d["memoireDemarrage"] = memDemarrage;
    d["secondesDepuisDemarrage"] = millis() / 1000; d["economieForte"] = ecoForte; d["presence"] = presenceOn; d["repos"] = reposNiv; d["absence"] = cb::cbAbsent; d["palierEco"] = palierEco; d["consoMa"] = (int)consoMa; d["matinaleVisible"] = matVisible; d["cpuMHz"] = (int)getCpuFrequencyMhz();
    ajouterMesuresEcran(d);
#if AVEC_CORBEAU
    d["fps"] = cb::fpsMoy10 / 10.0f; d["fpsmin"] = cb::fpsMin; d["msimage"] = cb::emaTot; d["msmax"] = cb::msMax; d["cbCadenceMax"] = (cb::OP.cad == 0 ? 20 : (cb::OP.cad == 1 ? 25 : 30)); d["cbAllegement"] = cb::qMin ? 2 : (cb::qDeg ? 1 : 0); d["cbEcran80MHz"] = cb::ecr80;
  d["natEnvoi"] = predEnvoiMsg; d["natPredateur"] = (int)cb::nat::PD.kind; d["natPhase"] = (int)cb::nat::PD.ph; d["natSteles"] = cb::nat::SV.nMort; d["natBlessures"] = cb::nat::SV.nBless; d["natCoups"] = cb::nat::SV.nPred; d["natVivants"] = cb::nat::pretN ? cb::nat::vivTot() : 0; d["natReel"] = cb::nat::RN.real; d["natCapa"] = cb::nat::RN.capa; d["nbMax"] = cb::nbMax; d["nbEffectif"] = cb::OP.nb; d["natMort"] = cb::nat::RN.mort;
  d["cbImagesParSeconde"] = cb::fps; d["cbMsImage"] = cb::msDessin; d["cbMsLogique"] = cb::emaMaj; d["cbMsFond"] = cb::emaCmp; d["cbMsDessin"] = cb::emaEnt; d["cbMsEcran"] = cb::emaPush; d["cbMsCorbeaux"] = cb::emaCorb; d["cbQualite"] = cb::OP.q; d["cbLumiere"] = cb::OP.hor;
#endif
    d["uptimeMs"] = millis(); d["prEtat"] = pr::etat; d["prAbsMs"] = pr::absent() ? (uint32_t)(millis() - pr::debAbsence) : 0; d["derniereAct"] = derniereActivite; d["dbgM"] = dbgM; d["dbgAct"] = dbgAct; d["touchers"] = nbTouch; d["clicsPwr"] = nbClicPwr; d["sommeilClic"] = nbSommeilClic; d["sommeilTimeout"] = nbSommeilTimeout; d["veille"] = veille; d["page"] = page;
    d["pileMv"] = M5.Power.getBatteryVoltage(); d["usbMv"] = M5.Power.getVBUSVoltage(); d["courantMa"] = M5.Power.getBatteryCurrent(); d["niveau"] = M5.Power.getBatteryLevel(); d["etatCharge"] = (int)M5.Power.isCharging(); d["puce"] = (int)M5.Power.getType();
    { JsonObject a = d["axp"].to<JsonObject>(); static const uint8_t regs[] = {0x00, 0x01, 0x12, 0x18, 0x22, 0x27, 0x30, 0x61, 0x62, 0x63, 0x64, 0x69};
      for (uint8_t r : regs) { char k[8]; snprintf(k, sizeof(k), "r%02X", r); a[k] = (int)M5.In_I2C.readRegister8(0x34, r, 400000); } }
    const esp_partition_t* autre = esp_ota_get_next_update_partition(esp_ota_get_running_partition()); uint8_t mg = 0;
    d["ancienneVersionDisponible"] = (autre && esp_partition_read(autre, 0, &mg, 1) == ESP_OK && mg == 0xE9);
    String r; serializeJson(d, r); serveur.send(200, "application/json; charset=utf-8", r);
  });
  led::routes();      // 3.1.47 : /api/led/...
  sdc::routes();      // 3.1.76 : /api/fichiers (Téléchargements sur la carte SD)
  led::routesMedia();      // 3.1.81 : photos et GIF de la carte SD
  serveur.begin();
  MDNS.addService("http", "tcp", 80);
}

// ---------- Heure et météo toujours à jour (3.1.52) : horloge matérielle BM8563 + petite connexion rapide sur pile ----------
static void cbSntp(struct timeval* tv) { sntpSyncMs = millis(); sntpNouveau = true; }
static int64_t joursCivil(int y, int m, int d) { y -= (m <= 2); const int64_t era = (y >= 0 ? y : y - 399) / 400; const int64_t yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; return era * 146097 + doe - 719468; }
void lireHorlogeMaterielle() {      // au démarrage : l'heure est bonne tout de suite, même sans réseau
  syncEpoch = prefs.getUInt("sync", 0);
  if (!M5.Rtc.isEnabled()) return;
  const auto d = M5.Rtc.getDateTime();
  if (d.date.year < 2025 || d.date.year > 2099 || d.date.month < 1 || d.date.month > 12 || d.date.date < 1 || d.date.date > 31) return;      // pas plausible : on ne s'en sert pas
  const time_t ep = (time_t)(joursCivil(d.date.year, d.date.month, d.date.date) * 86400LL + d.time.hours * 3600 + d.time.minutes * 60 + d.time.seconds);
  struct timeval tv = {ep, 0}; settimeofday(&tv, nullptr); W.heureValide = true;
}
void ecrireHorlogeMaterielle() {      // après une synchro Internet réussie : on range l'heure exacte dans l'horloge matérielle
  const time_t n = time(nullptr); if (n < 1700000000) return;
  syncEpoch = (uint32_t)n; prefs.putUInt("sync", syncEpoch);
  if (!M5.Rtc.isEnabled()) return;
  struct tm u; gmtime_r(&n, &u); M5.Rtc.setDateTime(&u);
}
bool donneesVieilles(int quoi) {      // 1 = heure, 2 = météo : plus de 6 h sans mise à jour
  const uint32_t m = millis();
  if (quoi == 1) { const time_t n = time(nullptr); if (n < 1700000000 || syncEpoch == 0) return m > 300000UL; return (uint32_t)n > syncEpoch && (uint32_t)n - syncEpoch > 21600UL; }
  if (!W.meteoValide) return m > 300000UL;
  return m - W.derniereMeteo > 21600000UL;
}
void indicateurDonnees() {      // petit signe discret en bas à gauche
  const bool h = donneesVieilles(1), me = donneesVieilles(2); if (!h && !me) return;
  cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(bottom_left); cv.setTextColor(C(230, 170, 70));
  cv.drawString(h && me ? "! heure, météo ?" : (h ? "! heure ?" : "! météo ?"), 4, 192); cv.setTextDatum(top_left);
}
void demarrerReseau() {
  direct = prefs.getBool("direct", false); presenceOn = prefs.getBool("pres", true); reposNiv = prefs.getUChar("repos", 1); if (reposNiv > 2) reposNiv = 1; wifiToujours = prefs.getBool("wifitj", false); eco = !wifiToujours;      // Wi-Fi à la demande (économie) par défaut
  cafeCharger(); jeuCharger(); viensCharger(); menuMode = prefs.getUChar("menug", 0); if (menuMode > 2) menuMode = 0; fluFin = constrain(prefs.getUChar("fluf", 1), 0, 2); vueDessusOn = prefs.getBool("vdessus", false); canalTest = prefs.getBool("canalmaj", true);      // canal de mise à jour : test par défaut
  ecoForte = prefs.getUChar("econiv", 1) != 0; matVisible = prefs.getBool("matvis", false);
  WiFi.setHostname("core2-francais");
  WiFi.setAutoReconnect(true); WiFi.persistent(false);
  if (!nbConnus()) modeAcces = true;
  appliquerDirect();
  sntp_set_time_sync_notification_cb(cbSntp);
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
  lireHorlogeMaterielle();
}

// ---------- Programme principal ----------
#include <mbedtls/platform.h>
#pragma weak mbedtls_platform_set_calloc_free
extern "C" void heap_caps_malloc_extmem_enable(size_t limit) __attribute__((weak));
static void* tlsCalloc(size_t n, size_t t) { void* p = heap_caps_calloc(n, t, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); if (!p) p = heap_caps_calloc(n, t, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); return p; }
static void tlsFree(void* p) { heap_caps_free(p); }
static String memEtapes;      // 3.1.72 : memoire interne libre / plus gros bloc (Ko) apres chaque etape du demarrage, lue dans /api/maj (memoireDemarrage)
static void memPoint(const char* n) { memEtapes += String(n) + " " + String(ESP.getFreeHeap() / 1024) + "/" + String(grosBloc() / 1024) + "; "; }
void setup() {
  mtxJournal = xSemaphoreCreateMutex();
  uint8_t mmFlag = 0; { Preferences pp; if (pp.begin("core2fran", true)) { mmFlag = pp.getUChar("mmaj", 0); pp.end(); } }      // 3.1.71 : drapeau « mode mise à jour au démarrage »
  auto cfg = M5.config();
  if (mmFlag) { cfg.internal_mic = false; cfg.internal_spk = false; }      // mode léger : ni micro ni haut-parleur
  M5.begin(cfg); memPoint("M5");
  // courant de charge : la puce arrivait avec 0 mA, la pile ne se chargeait donc pas
  M5.In_I2C.writeRegister8(0x34, 0x61, 4, 400000);      // pré-charge : 4 x 25 = 100 mA
  M5.In_I2C.writeRegister8(0x34, 0x62, 8, 400000);      // charge normale : 200 mA
  // (le bouton marche/arrêt garde le comportement standard de la bibliothèque : ne pas toucher à ses registres)
  debutDemarrage = millis();
  brancheUsb = M5.Power.getVBUSVoltage() > 4000;
  M5.Display.setBrightness(160);
  if (mmFlag) {      // MODE MISE A JOUR : rien d'autre que l'écran, le Wi-Fi et la connexion sécurisée
    chargerReglages(); majRefusee = prefs.getString("majrefus", "");
    const int t = prefs.getInt("mmtry", 0);
    if (t >= 3) { prefs.putUChar("mmaj", 0); prefs.putInt("mmtry", 0); prefs.putBool("mmfait", true); jMaj("garde-fou : 3 demarrages legers sans fin, retour au demarrage normal"); delay(300); esp_restart(); }
    prefs.putInt("mmtry", t + 1); modeMajLeger(mmFlag, t + 1);
    delay(500); esp_restart();      // (ne revient pas)
  }
  chargerReglages(); cof::demarrer(); memPoint("coffre"); fluReserver();
#if AVEC_CORBEAU
  cb::reserver();      // 3.1.75 : les tableaux des corbeaux, en PSRAM, avant tout usage
#endif
  chargerFiches(); chargerPerso(); chargerCerveau(); arriveesCharger();      // 3.1.74 : le coffre s'ouvre avant de charger la vie du monde
  majAuto = prefs.getBool("majauto", true); majAutoProchaine = millis() + 30000UL;      // 3.1.70 : première vérification automatique 30 s après le démarrage
  if (prefs.getBool("mmfait", false)) { prefs.putBool("mmfait", false); majAutoProchaine = millis() + 3600000UL; }      // 3.1.71 : on sort d'un démarrage léger : prochaine vérification dans 1 h
  modeLegerRes = prefs.getString("mmres", ""); { String me = prefs.getString("mmerr", ""); if (me.length()) { dernierEchec = me; prefs.putString("mmerr", ""); } }
  W.gravite = prefs.getBool("grav", true);
  M5.Display.setBrightness(R.luminosite);
  gererDemarrageSecurise();
  { esp_task_wdt_config_t cw = {}; cw.timeout_ms = 15000; cw.idle_core_mask = 0; cw.trigger_panic = true; esp_task_wdt_reconfigure(&cw); esp_task_wdt_add(NULL); }   // chien de garde : si la boucle reste bloquée 15 s, redémarrage
  cv.setColorDepth(16); cv.setPsram(true);
  if (!cv.createSprite(320, 240)) { cv.setColorDepth(8); cv.createSprite(320, 240); }
  memPoint("reglages+ecran"); M5.Mic.begin(); memPoint("micro");
  led::init();      // écran LED : réglages gardés, Bluetooth seulement s'il a déjà été demandé (3.1.69 : AVANT le Wi-Fi, quand la mémoire rapide est encore entière)
  led::attendreInitBle(2500); memPoint("bluetooth");
  demarrerReseau(); demarrerServeur(); memPoint("reseau+serveur");
  xTaskCreatePinnedToCore(tacheMeteo, "meteo", 8192, NULL, 1, NULL, 0);
  if (matVisible) demarrerMatinale(); else effacerDonneesMat();      // Matinale mise de côté : aucune tâche (16 Ko de pile gardés libres), aucune donnée
  // 3.1.71 : APRÈS l'initialisation du Bluetooth et du Wi-Fi (qui ont besoin de mémoire interne) : mbedTLS et tous les blocs de 4 Ko et plus vont en PSRAM
  if (mbedtls_platform_set_calloc_free) { mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree); tlsPsram = true; }
  if (heap_caps_malloc_extmem_enable) { heap_caps_malloc_extmem_enable(2048); extmemOn = true; }      // 3.1.72 : seuil 4096 -> 2048 (moins de blocs moyens en mémoire interne, moins de fragmentation)
  memPoint("fin"); memDemarrage = String("interne ") + String(ESP.getFreeHeap() / 1024) + " ko, plus gros bloc " + String(grosBloc() / 1024) + " ko, PSRAM " + String(ESP.getFreePsram() / 1024) + " ko, TLS PSRAM " + (tlsPsram ? "oui" : "non") + ", blocs 4 ko PSRAM " + (extmemOn ? "oui" : "non") + ", etapes (libre/gros bloc Ko) : " + memEtapes;
  Serial.println("[demarrage] " + memDemarrage);
}

static uint32_t reposDelai() {      // 0 = jamais de ralentissement (USB, charge, ou reglage Jamais) ; sinon delai sans geste avant la vie minimale et la baisse de cadence
  if (brancheUsb || reposNiv == 0) return 0;
  return reposNiv == 1 ? 300000UL : 900000UL;
}
static uint32_t delaiVeilleEcran() {      // sur pile : l'ecran ne s'eteint pas avant que le ralentissement ait eu lieu (corbeaux et accueil animes : 3 minutes de plus)
  uint32_t b = ecoForte ? 150000u : 300000u;
  if (page == 32 || page == 33) { const uint32_t rd = reposNiv == 0 ? 1500000u : (reposNiv == 1 ? 300000u : 900000u); if (rd + 180000u > b) b = rd + 180000u; }
  return b;
}
static int ecoPalier() {      // 0 plein régime ; 1 : 30 s sans toucher (60 s en mode normal) ; 2 : 60 s (120 s) ; seulement sur pile
  if (brancheUsb || veille || sniffActif || detection || page == 34 || page == 35 || page == 11 || page == 13 || lectureEnCours) return 0;
  const uint32_t rd = reposDelai(); if (!rd) return 0;      // 3.1.26 : jamais de baisse de cadence ni de luminosite tant que personne n'a laisse l'appareil tranquille tres longtemps (5 min par defaut) ET qu'il est sur pile
  uint32_t d = millis() - derniereVraie, a = rd, b = rd + (ecoForte ? 60000u : 120000u);
  return d > b ? 2 : (d > a ? 1 : 0);
}

static void ledMemoireTick() {      // 3.1.69 : libère de la mémoire rapide à la demande de la tâche Bluetooth (serveur web, puis Wi-Fi), et rend tout après
  static int etatMem = 0; static bool wifiAvant = false;
  const int d = led::demandeMem;
  if (d > etatMem) {
    if (!demandeMaj && !majVoulue) {
      if (d >= 1 && etatMem < 1) serveur.stop();
      if (d >= 2 && etatMem < 2 && WiFi.softAPgetStationNum() == 0) { wifiAvant = !wifiCoupe; WiFi.setAutoReconnect(false); WiFi.disconnect(true); WiFi.mode(WIFI_OFF); W.wifiOk = false; wifiCoupe = true; led::memTient = true; }
    }
    etatMem = d; led::memPrete = true;
  } else if (d == 0 && etatMem > 0) {
    led::memTient = false; serveur.begin(); if (etatMem >= 2 && wifiAvant) changerDirect = true; wifiAvant = false; etatMem = 0;
  }
}
void loop() {
  M5.update();
  esp_task_wdt_reset();
  sonPomper();
  static uint32_t tLent = 0, tSon = 0, tDessin = 0, tPhysique = millis();
  uint32_t m = millis();
  loopT0 = m; bool dessineBoucle = false;
  if (finVibre && m > finVibre) { finVibre = 0; M5.Power.setVibration(0); }
  if (m - tLent > 2000) {
    tLent = m;
    bool avantUsb = brancheUsb; brancheUsb = M5.Power.getVBUSVoltage() > 4000;
    cacheTensionMv = (int)M5.Power.getBatteryVoltage(); cacheCourantMa = (int)M5.Power.getBatteryCurrent();
    { static uint32_t tSerie = 0; if (m - tSerie > 30000) { tSerie = m; Serial.printf("[energie] pourcent=%d pile=%dmV usb=%dmV courant=%dmA charge=%d veille=%d\n", W.batterie, cacheTensionMv, (int)M5.Power.getVBUSVoltage(), cacheCourantMa, (int)W.charge, (int)veille); } }      // trace rare : un Serial.printf bloque la boucle une dizaine de ms
    moduleBatterie();
    corbeauSurveillerCache(page == 34 || page == 35 || demandeMaj);      // le fond et le paysage des corbeaux gardes en memoire sont rendus si la memoire manque ou apres 15 min
    { float ma = -(float)cacheCourantMa; if (brancheUsb) consoMa = 0; else { if (ma < 0) ma = 0; consoMa = (consoMa == 0) ? ma : consoMa * 0.85f + ma * 0.15f; } }
    if (M5.In_I2C.readRegister8(0x34, 0x62, 400000) != 8) { M5.In_I2C.writeRegister8(0x34, 0x61, 4, 400000); M5.In_I2C.writeRegister8(0x34, 0x62, 8, 400000); }
    if (brancheUsb != avantUsb) appliquerEconomie();
    if (brancheUsb && !avantUsb) { if (veille) reveillerEcran(); activiteReelle(); if (FA.aime[EV_COURANT] < 0) reagir(EV_COURANT); else dire(phrase(6), 3500); }       // on le branche : l'écran se rallume
    if (!veille && brancheUsb && M5.Display.getBrightness() < R.luminosite) M5.Display.setBrightness(R.luminosite);
    { static bool alerte = false;
      if (!brancheUsb && W.batterie < 15) { if (!alerte) { alerte = true; if (!veille) jouer(S_PILE); } } else if (brancheUsb || W.batterie > 20) alerte = false; }
    { static int vide = 0;        // pile vide depuis 10 secondes : arrêt propre
      if (!brancheUsb && pileLissee > 2500 && pileLissee < 3250) vide++; else vide = 0;
      if (vide >= 5) arretPileVide(); }
    moduleWifi();
    if (R.actif[M_HEURE]) moduleHeure();
  }
  pr::actif = presenceOn; { const uint32_t rd = reposDelai(); pr::delaiAbs = rd ? rd : 2000000000UL; }
  pr::tick(page == 0 || page == 32, page == 32 && corbeauOccupe());      // presence : la scene avance (entree, sortie, absence)
  if (page != 0) pr::consommerClic();
  bool clicMarche = M5.BtnPWR.wasClicked();
  if (clicMarche) { nbClicPwr++; activiteReelle(); }
  gererBoutons();
  if (veille) {
    // écran éteint : deux appuis rapprochés sur l'écran, ou un appui court sur le bouton marche/arrêt, le rallument
    auto t = M5.Touch.getDetail();
    if (t.wasPressed() && t.y < 240) reveillerEcran();   // un simple toucher reveille l ecran
    if (clicMarche && veille) reveillerEcran();
    palierEco = 0;
    { static float iaX = 0, iaY = 0, iaZ = 0; static uint32_t tImu = 0; if (m - tImu > 60 && M5.Imu.isEnabled()) { tImu = m; float x, y, z; M5.Imu.getAccel(&x, &y, &z); if (veille && iaX != 0 && fabsf(x - iaX) + fabsf(y - iaY) + fabsf(z - iaZ) > seuilSecousse * 1.5f && m - dernierSecouement > 1500) { reveillerEcran(); } iaX = x; iaY = y; iaZ = z; } }      // une vraie secousse réveille aussi l'écran
    tPhysique = m;
  } else {
    if (clicMarche && (int32_t)(millis() - derniereActivite) > 1500) { nbSommeilClic++; endormirEcran(); }   // le toucher n'eteint jamais l'ecran : seul le bouton power, et seulement sans toucher en cours
    if (R.actif[M_SON] && (palierEco < 2 || !ecoForte) && m - tSon > (palierEco ? 1000u : 250u)) { tSon = m; moduleSon(); }
    else if (!brancheUsb && ecoForte && palierEco >= 2 && M5.Mic.isEnabled() && !M5.Speaker.isRunning() && !lectureEnCours) M5.Mic.end();      // longue inactivité sur pile : le micro s'arrête
    debutModule(M_GRAVITE);
    float dt = (m - tPhysique) / 1000.0f; tPhysique = m; if (dt > 0.1f) dt = 0.1f;
    physique(dt); objetsPhysique(dt);
    finModule();
    if (reveilF == 0) gererTactile();      // pendant l'animation de reveil (0,5 s) le toucher est ignore, comme avant
    if (page != pageAvant) { transDebut(pageAvant, page); invaliderImage(); if (pageAvant == 32) corbeauQuitterDebut(); if (pageAvant == 33) dexQuitterDebut(); if (pageAvant == 8 && sniffActif) arreterSniff(); if (pageAvant == 9 && detection) arreterDetection(); pageAvant = page; }
    if (sniffActif) { if (m - dernierHop > 300) { dernierHop = m; canalSniff = canalSniff % 13 + 1; esp_wifi_set_channel(canalSniff, WIFI_SECOND_CHAN_NONE); } if (m - sniffDerniereSec > 1000) { sniffDerniereSec = m; sniffParSeconde = sniffTotal - sniffDernierTotal; sniffDernierTotal = sniffTotal; } }
    if (detection && m - detDerniere > 500) {
      detDerniere = m;
      long sm = sRssiSum, sq = sRssiSq; int n = sRssiN; sRssiSum = 0; sRssiSq = 0; sRssiN = 0;
      float ec = 0;
      if (n > 4) { double moy = (double)sm / n; double var = (double)sq / n - moy * moy; ec = var > 0 ? (float)sqrt(var) : 0; }
      mvtNiveau = mvtNiveau * 0.5f + ec * 0.5f;
      if (mvtNiveau < mvtBase) mvtBase = mvtBase * 0.95f + mvtNiveau * 0.05f;
      else mvtBase = mvtBase * 0.997f + mvtNiveau * 0.003f;
      float dev = mvtNiveau - mvtBase;
      mouvement = (dev > 2.5f && n > 8);
      int h = (int)constrain(dev * 14.0f, 0.0f, 86.0f);
      histMvt[histMvtPos] = (uint8_t)h; histMvtPos = (histMvtPos + 1) % (int)sizeof(histMvt);
    }
    { int p = ecoPalier(); if (p != palierEco) { palierEco = p; appliquerPalier(); } }
    uint32_t periode = (page == 32 ? cb::periodeMs() : (page == 33 ? 18u : 33u));
    if (palierEco == 1 && periode < 66) periode = 66; else if (palierEco >= 2 && periode < 125) periode = 125;      // personne ne touche : 15 images/s, puis 8
    if (page == 0 || page == 32) periode = pr::periode(periode);      // presence : en absence 4 images/s (la scene d'entree ou de sortie garde la cadence normale)
    if (!veille) {
      if (reveilF > 0 && (page == 32 || page == 33)) reveilF = 0;
      if (page == 32) {      // corbeaux : cadence fixe (pas de dérive : 30 images/s tiennent vraiment 30 images/s quand le dessin suit) ; s'il prend du retard on repart de maintenant
        const uint32_t ecoule = m - tDessin;
        if (ecoule >= periode || corbeauChargement()) { tDessin = (ecoule < periode * 2u) ? tDessin + periode : m; dessinerPage(); afficherVolume(); dessineBoucle = true; if (transT0 && corbeauPret()) transFin(); }      // pendant le chargement progressif : une etape par tour de boucle, sans attendre la cadence
      } else {      // autres ecrans : 30 images/s a pas fixe (la cadence ne derive plus : 33 ms entre deux images, pas 33 ms + le temps de dessin) ; mesure par ecran
        const uint32_t ecoule = m - tDessin;
        if (ecoule >= periode) {
          tDessin = (ecoule < periode * 2u) ? tDessin + periode : m;
          if (reveilF > 0) { reveilDessiner(); reveilF--; }
          else { imgPousse = false; const uint32_t u0 = micros(); dessinerPage(); if (imgPousse) compterEcran(page, micros() - u0); if (transT0) transFin(); }
          afficherVolume(); dessineBoucle = true;
        }
      }
    }
    if (sniffActif || detection || page == 11 || page == 13 || ((page == 34 || page == 35) && (int32_t)(finMaj - m) > 0) || (page >= 21 && page <= 31) || page == 47 || lectureEnCours) activite();
    if (!veille && !brancheUsb && (int32_t)(millis() - ((page == 32 || page == 33) && !lectureEnCours ? derniereVraie : derniereActivite)) > (int32_t)delaiVeilleEcran()) { nbSommeilTimeout++; endormirEcran(); }   // 5 min sans aucun toucher : veille (calcul signe pour ne jamais confondre un toucher avec un depassement)
  }
  if ((dessineBoucle || veille) && corbeauQuitterEnCours() && page != 32) corbeauQuitterPas();      // la fermeture des corbeaux se fait APRES l'affichage du nouvel ecran, une etape par tour de boucle
  else if ((dessineBoucle || veille) && dexQuitterEnCours() && page != 33) dexQuitterPas();
  if (page == 31 && !matVisible) page = 6;
  vieDuPerso(); cafetTick(); fondTick(); invTick(); noelTick();
  ledMemoireTick();
  {   // reconnexion automatique : toutes les 12 s sans Wi-Fi, on cherche les réseaux et on prend le réseau connu qui capte le mieux
    static uint32_t tWifi = 0; static bool rechFond = false; static uint32_t debFond = 0;
    bool libre = !wifiCoupe && page != 32 && !(page >= 2 && page <= 4) && page != 7 && page != 8 && page != 9 && !sniffActif && !detection && !scanEnCours && !demandeMaj && nbConnus() > 0;
    if (W.wifiOk || WiFi.status() == WL_CONNECTED) { tWifi = m; if (rechFond) { WiFi.scanDelete(); rechFond = false; } }
    else if (libre && !rechFond && m - tWifi > 12000) {
      tWifi = m; WiFi.setAutoReconnect(false); WiFi.disconnect(false, false); delay(50);
      if (WiFi.scanNetworks(true, true) == WIFI_SCAN_FAILED) { WiFi.scanDelete(); essaiReseau++; int k = essaiReseau % max(1, nbConnus()); WiFi.setAutoReconnect(true); WiFi.begin(connuN[k].c_str(), connuM[k].c_str()); }
      else { rechFond = true; debFond = m; }
    }
    if (rechFond) {
      int n = WiFi.scanComplete();
      if (n >= 0 || m - debFond > 12000) {
        int best = -1, bestDbm = -200;
        for (int i = 0; i < n; i++) { int j = indexConnu(WiFi.SSID(i)); if (j >= 0 && WiFi.RSSI(i) > bestDbm) { best = j; bestDbm = WiFi.RSSI(i); } }
        WiFi.scanDelete(); rechFond = false; tWifi = m; WiFi.setAutoReconnect(true);
        if (best >= 0) WiFi.begin(connuN[best].c_str(), connuM[best].c_str());
      }
    }
  }
  {   // plus de réseau depuis 1 min 30 (box redémarrée, signal tombé) : on relance toute la radio ; l'adresse « core2-francais.local » est réannoncée après chaque reconnexion
    static uint32_t tPerdu = 0; static bool mdns = false, etaitCo = false; const bool co = (WiFi.status() == WL_CONNECTED);
    if (co || !wifiToujours || modeAcces) tPerdu = m;
    else if (nbConnus() && !wifiCoupe && !scanEnCours && !demandeMaj && !(page >= 2 && page <= 4) && m - tPerdu > 90000) { tPerdu = m; changerDirect = true; }
    if (co && (!mdns || !etaitCo)) { if (mdns) MDNS.end(); mdns = MDNS.begin("core2-francais"); if (mdns) MDNS.addService("http", "tcp", 80); }
    etaitCo = co;
  }
  if (changerDirect) { changerDirect = false; appliquerDirect(); }
  majAutoTick(m);
  if (demandeMaj) { majDepuisInternet(); invaliderImage(); }
  {   // Internet seulement quand il sert : branché il reste connecté ; sur pile, le Wi-Fi s'éteint dès qu'on n'en a plus besoin
    static uint32_t debutAttente = 0, pauseMeteo = 0;
    bool meteoDue = R.actif[M_METEO] && (!W.meteoValide || m - W.derniereMeteo > (brancheUsb ? 30UL : (ecoForte ? 180UL : 60UL)) * 60000UL);
    if (sntpNouveau) { sntpNouveau = false; ecrireHorlogeMaterielle(); }
    if (!brancheUsb && !rapideActif && m >= rapideProchaine) { rapideActif = true; rapideDebut = m; rapideFin = m + 45000; rapideNtp = false; }      // petite connexion rapide : heure + météo
    if (rapideActif) {
      if (W.wifiOk && !rapideNtp) { rapideNtp = true; configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com"); }      // relance la synchro de l'heure maintenant
      const bool fait = sntpSyncMs >= rapideDebut && sntpSyncMs && W.derniereMeteo >= rapideDebut && W.derniereMeteo;
      if (fait || m > rapideFin || brancheUsb) { rapideActif = false; rapideProchaine = m + (fait ? 3UL * 3600000UL : 30UL * 60000UL); }      // réussi : prochaine dans 3 h ; sinon dans 30 min
    }
    bool besoin = rapideActif || brancheUsb || direct || modeAcces || sniffActif || detection || (page >= 2 && page <= 5) || (page >= 7 && page <= 10) || page == 31 || lectureEnCours || matCommande || demandeMaj || majVoulue || majAutoVerif || majEnCours || (majEssai > 0 && majEssai < 5 && versionDispo.length()) || m < finBesoinNet || (meteoDue && m > pauseMeteo) || wifiToujours || m < finMaj;      // Wi-Fi toujours actif : jamais coupé
    if (led::memTient) besoin = false;      // 3.1.69 : le Wi-Fi reste éteint le temps que le Bluetooth s'initialise
    if (besoin) {
      if (wifiCoupe) { wifiCoupe = false; WiFi.mode(WIFI_STA); debutAttente = m; }
      if (meteoDue && !W.wifiOk && !brancheUsb && m - debutAttente > 120000 && m > finBesoinNet) pauseMeteo = m + 30UL * 60000UL;   // aucun réseau : on réessaiera dans 30 min
    } else if (!wifiCoupe) { wifiCoupe = true; WiFi.disconnect(true); WiFi.mode(WIFI_OFF); W.wifiOk = false; }
  }
  serveur.handleClient();
  led::tick(); led::serie(); telecoTick();      // écran LED : jamais bloquant (le Bluetooth vit dans sa propre tâche)
  sdc::tick();      // carte SD : la musique suivante quand une piste est finie
  cofsd::tick();      // 3.1.74 : chronique et copie du monde sur la carte SD (un fichier par tour, jamais pendant une musique)
  validerSiStable(); majAutotest();
  { static uint32_t bCourant = 0, bT0 = 0; const uint32_t dl = millis() - m; if (dl > bCourant) bCourant = dl; if (millis() - bT0 > 5000u) { bT0 = millis(); boucleMsMax = bCourant; bCourant = 0; } transNote(dl); }      // duree du tour de boucle (sans l'attente finale)
  delay(veille ? 40 : ((brancheUsb || (page == 32 && palierEco == 0)) ? (page == 32 && !brancheUsb ? 2 : 1) : (palierEco >= 2 ? 25 : (palierEco == 1 ? 12 : 4))));      // corbeaux en plein régime : attente courte (2 ms sur pile) pour ne pas retarder l'image suivante
}
// 3.1.50
