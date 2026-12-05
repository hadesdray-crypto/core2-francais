#pragma once
// histoire.h : histoires de vie, journal commun et relations entre personnages (3.1.50).
// Tout est rangé dans des tableaux de NMAX_PERSOS (8) personnages : ajouter un personnage ne demande que ses lignes de texte et sa fiche.
// Inclus dans le programme principal après la structure Perso, la fiche FI et les réglages (prefs, R).
#include <M5Unified.h>

// ---------- vie en mémoire de chaque personnage (celui qu'on voit est P ; les autres sont ici, figés ou à la cafétéria) ----------
static Perso PSL[NMAX_PERSOS];

// ---------- journal commun ----------
#define JR_N 60
#define JR_L 56
static char (*jr)[JR_L] = nullptr;      // jr[i][0] = numéro du personnage ('0'..), puis le texte ; 3.1.74 : en PSRAM (3,4 Ko de mémoire rapide rendus)
#define JR_OCTETS ((size_t)JR_N * JR_L)
static bool jrPret() { if (!jr) { jr = (char (*)[JR_L])ps_calloc(JR_N, JR_L); if (!jr) jr = (char (*)[JR_L])calloc(JR_N, JR_L); } return jr != nullptr; }
static int jrN = 0; static bool jrSale = false; static uint32_t jrT = 0;
static void sauverJournal() { if (jr) { memEcrire("jrnl", jr, JR_OCTETS); prefs.putInt("jrn", jrN); } cof::chroniqueVider(); jrSale = false; }      // 3.1.74 : le bloc va dans le coffre, les lignes nouvelles dans la chronique
static void chargerJournal() {
  jrN = 0; if (!jrPret()) return; memset(jr, 0, JR_OCTETS);
  if (memTaille("jrnl") == JR_OCTETS) { memLire("jrnl", jr, JR_OCTETS); while (jrN < JR_N && jr[jrN][0]) jrN++; }      // 3.1.74 : le nombre de lignes se lit dans le bloc lui-même
}
static void noterJournal(int who, const String& t) {
  if (!jr) return;
  if (jrN >= JR_N) { memmove(jr[0], jr[1], (size_t)(JR_N - 1) * JR_L); jrN = JR_N - 1; }
  memset(jr[jrN], 0, JR_L); jr[jrN][0] = (char)('0' + constrain(who, 0, NMAX_PERSOS - 1)); strncpy(jr[jrN] + 1, t.c_str(), JR_L - 2); jrN++;
  cof::chronique(FI[constrain(who, 0, NMAX_PERSOS - 1)].nom, t.c_str());      // 3.1.74 : la ligne est aussi gardée pour toujours (chronique)
  jrSale = true; jrT = millis();
}

// ---------- relations : REL[a][b][k] = ce que a ressent pour b (0 à 100) : affection, peur, rivalité, amour ----------
enum { RL_AFF = 0, RL_PEUR, RL_RIV, RL_AMOUR, RL_NB };
static uint8_t REL[NMAX_PERSOS][NMAX_PERSOS][RL_NB]; static bool relSale = false;
static void relDefauts() {      // départ : tous s'apprécient un peu ; Nano a peur d'Enclume, Enclume et le Savant se chamaillent, Bulle est amoureux de Nano, le Savant l'adore
  memset(REL, 0, sizeof(REL));
  for (int a = 0; a < NMAX_PERSOS; a++) for (int b = 0; b < NMAX_PERSOS; b++) if (a != b) REL[a][b][RL_AFF] = 25;
  REL[3][1][RL_PEUR] = 60; REL[1][2][RL_RIV] = 45; REL[2][1][RL_RIV] = 45; REL[0][3][RL_AMOUR] = 55; REL[0][3][RL_AFF] = 50; REL[2][3][RL_AFF] = 75; REL[3][2][RL_AFF] = 50;
}
static void relCharger() { relDefauts(); if (memTaille("rel") == sizeof(REL)) memLire("rel", REL, sizeof(REL)); }
static void relSauver() { memEcrire("rel", REL, sizeof(REL)); relSale = false; }
static void relAjouter(int a, int b, int k, int d) {      // évolue lentement : on ajoute de petits pas
  if (a < 0 || b < 0 || a >= NMAX_PERSOS || b >= NMAX_PERSOS || a == b || k < 0 || k >= RL_NB) return;
  int v = (int)REL[a][b][k] + d; REL[a][b][k] = (uint8_t)constrain(v, 0, 100); relSale = true; jrT = millis();
}
static int relDominante(int a, int b) {      // le sentiment le plus fort de a envers b (-1 si rien de marqué)
  int best = -1, bv = 34;
  for (int k = 0; k < RL_NB; k++) { int v = REL[a][b][k]; if (k == RL_AFF) v = v * 3 / 4 + 0; if (v > bv) { bv = v; best = k; } }
  return best;
}
static void histoireTick() { if ((jrSale || relSale) && millis() - jrT > 20000) { if (jrSale) sauverJournal(); if (relSale) relSauver(); } }

// ---------- histoires de vie : une phrase par âge (bébé, enfant, ado, adulte, ancien), 34 signes au plus pour la bulle ----------
static const char* const HIST[NMAX_PERSOS][6] = {
  {"", "Oh, la pluie sur ma vitre !", "Un jour, j'irai voir les étoiles.", "Le hublot, c'est ma porte secrète.", "Je veille sur Nano, il est fragile.", "Les étoiles... je les connais bien."},
  {"", "Pff. Pourquoi tout est dur ?", "Je frappe, donc je suis fort !", "Plus solide que tout le monde !", "Je protège le Savant, grrr.", "Frapper moins... câliner plus."},
  {"", "Mon premier eurêka !", "Encore cassé... passionnant !", "Je note TOUT dans mon carnet.", "Le portail me ramène des trésors.", "J'écris mes mémoires."},
  {"", "Je suis né d'une goutte de fiole.", "Je copie Bulle, il rit.", "Quelle est ma vraie forme ?", "J'invente mes propres formes !", "Toutes mes formes... un souvenir."}};
static const char* const CROISE[NMAX_PERSOS] = {"Enclume a fait vibrer la pièce !", "le Savant a fait exploser sa fiole", "Nano a copié mon microscope !", "j'ai copié la balle de Bulle !"};
static const char* const NOURRITURE[NMAX_PERSOS] = {"des piles", "des boulons", "des fioles", "de la poussière lumineuse"};
static const char* histLigne(int i, int ph) { if (i < 0 || i >= NMAX_PERSOS || ph < 1 || ph > 5) return ""; const char* s = HIST[i][ph]; return s ? s : ""; }
