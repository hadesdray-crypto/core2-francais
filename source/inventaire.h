#pragma once
// inventaire.h (3.1.67) : un sac par personnage (nourriture et objets), des objets propres à chaque univers, des visiteurs et des compagnons.
// Inclus dans le programme principal après boutonBas (utilise cv, cadrePage, pousser, R, P, PSL, REL, noterJournal, dire, jouer...).
// Mémoire : un seul bloc de 240 octets dans les préférences (clé « invd »), gardé après un redémarrage et une mise à jour.
#include <M5Unified.h>
#include <ArduinoJson.h>

#define INV_N 50                       // objets différents par personnage
enum { INV_NOURR = 0, INV_DECOR, INV_CADEAU, INV_JEU };
#define INV_PIECE 1                    // peut apparaître dans la pièce
#define INV_GAGNE 2                    // peut se gagner (jeux, caresses, croissance, repas, compagnons)
struct InvObj { const char* nom; uint8_t cat, rar, src; };
#define INV_O(n, c, r, s) {n, c, r, s}

// 12 nourritures, 16 décors, 12 cadeaux, 10 objets de jeu par personnage. rar : 0 commun, 1 peu commun, 2 rare, 3 légendaire.
static const InvObj INV_OBJ[NB_PERSOS][INV_N] = {
  {   // Bulle : robot de la ville néon, pas content, piles, étoiles, pluie sur le Velux
    INV_O("Pile alcaline", 0, 0, 3), INV_O("Pile rechargeable", 0, 1, 3), INV_O("Batterie néon", 0, 2, 3), INV_O("Condensateur sucré", 0, 1, 3),
    INV_O("Fil de cuivre", 0, 0, 3), INV_O("Huile de graissage", 0, 0, 3), INV_O("Cube de lithium", 0, 2, 2), INV_O("Soupe de boulons", 0, 1, 3),
    INV_O("Soucoupe de lait", 0, 1, 3), INV_O("Éclair en bocal", 0, 3, 2), INV_O("Diode sucrée", 0, 1, 3), INV_O("Miettes de biscuit", 0, 0, 3),
    INV_O("Néon rose", 1, 0, 1), INV_O("Guirlande de LED", 1, 0, 1), INV_O("Poster de fusée", 1, 0, 1), INV_O("Mini antenne", 1, 0, 1),
    INV_O("Rideau de hublot", 1, 1, 1), INV_O("Plante en plastique", 1, 0, 1), INV_O("Lampe à lave", 1, 1, 3), INV_O("Casque cabossé", 1, 0, 1),
    INV_O("Seau sous le Velux", 1, 0, 1), INV_O("Parapluie percé", 1, 0, 1), INV_O("Horloge arrêtée", 1, 1, 1), INV_O("Étoile en alu", 1, 0, 3),
    INV_O("Affiche de concert", 1, 1, 1), INV_O("Tapis de câbles", 1, 0, 1), INV_O("Boule à neige", 1, 2, 3), INV_O("Radio grésillante", 1, 1, 1),
    INV_O("Étoile filante", 2, 3, 2), INV_O("Fleur de circuit", 2, 1, 3), INV_O("Carte postale du ciel", 2, 1, 2), INV_O("Engrenage doré", 2, 2, 2),
    INV_O("Médaille de grognon", 2, 1, 2), INV_O("Bouquet de fils", 2, 0, 3), INV_O("Coeur en alu", 2, 1, 2), INV_O("Lettre pour Nano", 2, 2, 2),
    INV_O("Cristal de pluie", 2, 2, 3), INV_O("Lunette de poche", 2, 1, 2), INV_O("Chaussette orpheline", 2, 0, 3), INV_O("Disque triste", 2, 1, 2),
    INV_O("Filet à étoiles", 3, 1, 2), INV_O("Aimant de poche", 3, 0, 3), INV_O("Lunettes de visée", 3, 1, 2), INV_O("Ressort de saut", 3, 1, 2),
    INV_O("Bouclier de fortune", 3, 1, 2), INV_O("Boussole stellaire", 3, 2, 2), INV_O("Gant antistatique", 3, 0, 3), INV_O("Sablier cassé", 3, 0, 3),
    INV_O("Fusée de poche", 3, 2, 2), INV_O("Étoile porte-bonheur", 3, 3, 2)
  }, {   // Enclume : forge, fer, braise, colère
    INV_O("Boulon rouillé", 0, 0, 3), INV_O("Lingot tiède", 0, 1, 3), INV_O("Charbon ardent", 0, 1, 3), INV_O("Limaille épicée", 0, 0, 3),
    INV_O("Rivet salé", 0, 0, 3), INV_O("Soupe de fonte", 0, 1, 3), INV_O("Écrou fourré", 0, 1, 3), INV_O("Barre au miel", 0, 0, 3),
    INV_O("Braise en bocal", 0, 2, 3), INV_O("Clou à la braise", 0, 0, 3), INV_O("Lave en bouteille", 0, 3, 2), INV_O("Pain de forge", 0, 1, 3),
    INV_O("Tisonnier", 1, 0, 1), INV_O("Enclume miniature", 1, 1, 1), INV_O("Chaîne suspendue", 1, 0, 1), INV_O("Bouclier cabossé", 1, 0, 1),
    INV_O("Pancarte ATTENTION", 1, 0, 1), INV_O("Torche de forge", 1, 0, 1), INV_O("Tête de taureau", 1, 1, 3), INV_O("Tapis en tôle", 1, 1, 1),
    INV_O("Cloche de forge", 1, 1, 1), INV_O("Soufflet fendu", 1, 0, 1), INV_O("Épée sans pointe", 1, 0, 1), INV_O("Gants brûlés", 1, 0, 1),
    INV_O("Brique signée", 1, 0, 1), INV_O("Râtelier", 1, 1, 3), INV_O("Cendrier géant", 1, 0, 1), INV_O("Étendard rouge", 1, 2, 3),
    INV_O("Pépite d'acier bleu", 2, 3, 2), INV_O("Médaille de la forge", 2, 1, 2), INV_O("Fer à cheval", 2, 1, 3), INV_O("Poing d'argent", 2, 2, 2),
    INV_O("Rose en fer forgé", 2, 2, 2), INV_O("Bracelet de rivets", 2, 0, 3), INV_O("Épingle de bronze", 2, 0, 3), INV_O("Coeur de braise", 2, 2, 2),
    INV_O("Écaille de dragon", 2, 3, 2), INV_O("Couteau forgé", 2, 1, 2), INV_O("Pierre de foudre", 2, 2, 3), INV_O("Grande clé rouillée", 2, 2, 2),
    INV_O("Marteau léger", 3, 0, 3), INV_O("Gants de forge", 3, 1, 2), INV_O("Tablier de cuir", 3, 1, 2), INV_O("Pince longue", 3, 0, 3),
    INV_O("Métronome de fer", 3, 1, 2), INV_O("Seau d'eau froide", 3, 1, 3), INV_O("Lunettes de soudeur", 3, 0, 3), INV_O("Poudre de fer", 3, 0, 3),
    INV_O("Gong d'acier", 3, 2, 2), INV_O("Marteau du maître", 3, 3, 2)
  }, {   // Savant fou : laboratoire, fioles, portail du temps
    INV_O("Fiole sucrée", 0, 0, 3), INV_O("Gélule de vitamine", 0, 0, 3), INV_O("Sandwich de labo", 0, 0, 3), INV_O("Bonbon fluo", 0, 1, 3),
    INV_O("Café de cornue", 0, 1, 3), INV_O("Éprouvette de lait", 0, 0, 3), INV_O("Biscuit atomique", 0, 1, 3), INV_O("Gelée d'éprouvette", 0, 1, 3),
    INV_O("Thé de Pétri", 0, 0, 3), INV_O("Élixir de réveil", 0, 2, 3), INV_O("Soupe périodique", 0, 1, 3), INV_O("Pomme de Newton", 0, 3, 2),
    INV_O("Bécher fleuri", 1, 0, 1), INV_O("Schéma du cerveau", 1, 0, 1), INV_O("Globe terrestre", 1, 1, 1), INV_O("Squelette en carton", 1, 0, 1),
    INV_O("Lampe à bulles", 1, 1, 3), INV_O("Microscope de poche", 1, 1, 1), INV_O("Tableau périodique", 1, 0, 1), INV_O("Blouse brodée", 1, 1, 1),
    INV_O("Boule de plasma", 1, 2, 3), INV_O("Système solaire", 1, 1, 1), INV_O("Mini bobine Tesla", 1, 2, 1), INV_O("Livre poussiéreux", 1, 0, 1),
    INV_O("Cornue décorative", 1, 0, 1), INV_O("Horloge à rebours", 1, 1, 3), INV_O("Cactus sous cloche", 1, 0, 1), INV_O("Fossile d'ammonite", 1, 2, 1),
    INV_O("Fragment du portail", 2, 3, 2), INV_O("Pièce romaine", 2, 2, 2), INV_O("Plume de dodo", 2, 2, 2), INV_O("Cristal de quartz", 2, 1, 3),
    INV_O("Carnet doré", 2, 1, 2), INV_O("Boussole du temps", 2, 2, 2), INV_O("Médaille d'eurêka", 2, 1, 2), INV_O("Lunettes rondes", 2, 0, 3),
    INV_O("Oeuf de pierre", 2, 2, 2), INV_O("Fiole de lumière", 2, 1, 3), INV_O("Clé en ivoire", 2, 1, 2), INV_O("Parchemin ancien", 2, 1, 2),
    INV_O("Loupe", 3, 0, 3), INV_O("Sablier de mémoire", 3, 1, 2), INV_O("Fiole colorée", 3, 0, 3), INV_O("Pipette précise", 3, 0, 3),
    INV_O("Carnet de notes", 3, 1, 2), INV_O("Lunettes de labo", 3, 0, 3), INV_O("Formule secrète", 3, 2, 2), INV_O("Chronomètre", 3, 1, 2),
    INV_O("Gants anti-acide", 3, 0, 3), INV_O("Pierre philosophale", 3, 3, 2)
  }, {   // Nano : liquide, nanoparticules, vagues, chambre de confinement
    INV_O("Poussière lumineuse", 0, 0, 3), INV_O("Goutte d'eau pure", 0, 0, 3), INV_O("Sel de mer", 0, 0, 3), INV_O("Perle de rosée", 0, 1, 3),
    INV_O("Brume sucrée", 0, 0, 3), INV_O("Nuage en flacon", 0, 1, 3), INV_O("Gel mentholé", 0, 0, 3), INV_O("Grain de lumière", 0, 1, 3),
    INV_O("Spore brillante", 0, 1, 3), INV_O("Sirop de vague", 0, 1, 3), INV_O("Nectar d'étoile", 0, 2, 3), INV_O("Écume de lait", 0, 2, 3),
    INV_O("Bulle d'air captive", 1, 0, 1), INV_O("Lampe à vagues", 1, 1, 1), INV_O("Galet poli", 1, 0, 1), INV_O("Algue de verre", 1, 0, 1),
    INV_O("Bocal de brume", 1, 1, 3), INV_O("Cristal de glace", 1, 1, 1), INV_O("Miroir d'eau", 1, 1, 1), INV_O("Mobile de gouttes", 1, 0, 1),
    INV_O("Boussole de marée", 1, 1, 1), INV_O("Sablier d'eau", 1, 1, 1), INV_O("Fontaine de poche", 1, 2, 3), INV_O("Mini tourbillon", 1, 2, 1),
    INV_O("Corail lumineux", 1, 1, 1), INV_O("Lanterne de mer", 1, 1, 1), INV_O("Rideau de bulles", 1, 0, 1), INV_O("Reflet piégé", 1, 2, 1),
    INV_O("Perle noire", 2, 3, 2), INV_O("Larme d'arc-en-ciel", 2, 2, 2), INV_O("Étoile de mer", 2, 1, 3), INV_O("Bouteille à message", 2, 1, 2),
    INV_O("Coquillage chantant", 2, 1, 2), INV_O("Goutte de lune", 2, 2, 2), INV_O("Bague d'écume", 2, 1, 2), INV_O("Coeur de glace", 2, 2, 2),
    INV_O("Ancre miniature", 2, 0, 3), INV_O("Plume d'ondine", 2, 2, 2), INV_O("Fiole de marée", 2, 1, 3), INV_O("Éclat d'aurore", 2, 3, 2),
    INV_O("Moule en cube", 3, 0, 3), INV_O("Moule en étoile", 3, 0, 3), INV_O("Miroir déformant", 3, 1, 2), INV_O("Calque de formes", 3, 0, 3),
    INV_O("Lentille d'eau", 3, 1, 2), INV_O("Ombre chinoise", 3, 0, 3), INV_O("Pâte liquide", 3, 1, 2), INV_O("Aimant de fluide", 3, 1, 2),
    INV_O("Prisme", 3, 2, 2), INV_O("Forme parfaite", 3, 3, 2)
  }
};

// capacité du sac : chacun selon son caractère (Bulle : petite soute de robot grincheux, Enclume : sac de forge, le Savant : armoire de labo,
// Nano : un liquide qui s'étale partout, presque sans limite)
static const uint16_t INV_CAP[NB_PERSOS] = {24, 40, 80, 999};
static const char* const INV_CAP_TXT[NB_PERSOS] = {"petite soute de robot", "sac de forge solide", "armoire de labo", "presque sans fond"};
static const char* const INV_CAT[4] = {"Nourriture", "Décor", "Cadeau", "Jeu"};
static const char* const INV_RAR[4] = {"Commun", "Peu commun", "Rare", "Légendaire"};
static const uint8_t INV_GOUT[NB_PERSOS] = {INV_CADEAU, INV_NOURR, INV_DECOR, INV_JEU};      // ce que chacun aime recevoir (double effet sur la confiance)
static const char* const INV_MERCI[NB_PERSOS] = {"Pff... merci. C'est joli.", "Hmpf. Pas mal. Merci.", "Fascinant ! Je le note !", "Ça brille ! Je le copie !"};
static const char* const INV_MANGE[NB_PERSOS] = {"Pff... ça recharge.", "Grr... bon, c'est bon.", "Savoureux. Je note.", "Glou ! Je grossis !"};
static const char* const INV_RAMASSE[NB_PERSOS] = {"Encore un truc...", "Hmpf. À moi.", "Pour ma collection !", "Oh ! Ça brille !"};

// ---------- visiteurs et compagnons : trois par personnage, deux peuvent rester ----------
struct InvVis { const char* nom; uint8_t arch, var, rar, adopt, aime, cond, a[3], b[3]; const char *tArr, *tNourri, *tAdopte; };
// arch : 0 quadrupède (var 0 chat, 1 lézard, 2 chien, 3 souris), 1 oiseau (0 pigeon, 1 hibou, 2 mouette), 2 lueur (0 goutte, 1 luciole, 2 étincelle), 3 poisson, 4 escargot
// rar : 1 assez fréquent, 2 rare, 3 très rare ; adopt : 1 = peut devenir compagnon ; aime : numéro de l'objet préféré ; cond : 0 aucune, 1 pluie, 2 nuit
static const InvVis INV_VIS[NB_PERSOS][3] = {
  { {"Chat de gouttière", 0, 0, 2, 1, 8, 1, {125, 125, 138}, {255, 205, 130}, "Un chat ?! Sous mon Velux ?!", "Pff... tiens. La dernière, hein.", "Bon... il peut rester. Au sec."},
    {"Pigeon néon", 1, 0, 1, 1, 11, 0, {150, 170, 255}, {255, 70, 170}, "Un pigeon. Il a l'air miteux.", "Tiens. Ne le dis à personne.", "Il reste. Je dis rien. Pff."},
    {"Luciole électrique", 2, 1, 3, 0, 255, 2, {255, 255, 120}, {200, 230, 255}, "Oh... une luciole électrique.", "Brille encore un peu.", "Elle m'a laissé un souvenir."} },
  { {"Salamandre de braise", 0, 1, 2, 1, 2, 0, {255, 120, 40}, {255, 220, 80}, "Grr ! Un lézard dans ma braise !", "Mange. Hmpf. Pas mal, hein ?", "Il reste. C'est MON lézard."},
    {"Chien de ferraille", 0, 2, 1, 1, 11, 0, {135, 138, 150}, {200, 90, 60}, "Un chien ? Il est rouillé !", "Tiens, mon pain. Doucement !", "Bon chien. Il garde la forge."},
    {"Étincelle farceuse", 2, 2, 3, 0, 255, 0, {255, 170, 60}, {255, 255, 200}, "Une étincelle ! Elle me nargue !", "Hé ! Reviens, joueuse !", "Ha ! Elle m'a laissé un cadeau."} },
  { {"Souris blanche", 0, 3, 1, 1, 2, 0, {240, 240, 246}, {255, 170, 190}, "Une souris ! Un cobaye volontaire !", "Eurêka ! Elle adore ça !", "Ma première assistante de labo !"},
    {"Escargot de verre", 4, 0, 2, 1, 8, 0, {160, 230, 220}, {190, 150, 240}, "Un escargot de verre ! Fascinant !", "Je note : il mange lentement.", "Il s'installe au labo. Parfait."},
    {"Hibou de passage", 1, 1, 3, 0, 255, 2, {150, 112, 72}, {200, 170, 120}, "Un hibou ! Il lit mes notes ?!", "Hou ! Il a compris la formule.", "Il m'a laissé une plume. Merci !"} },
  { {"Goutte jumelle", 2, 0, 1, 1, 3, 0, {120, 230, 255}, {255, 255, 255}, "Une goutte ? Elle est comme moi !", "Je partage ! Plop !", "On fait des vagues ensemble !"},
    {"Poisson-lanterne", 3, 0, 2, 1, 7, 0, {255, 190, 60}, {255, 120, 40}, "Un poisson dans mon bassin !", "Il brille plus fort. Wouah !", "Il nage avec moi. Super !"},
    {"Mouette d'écume", 1, 2, 3, 0, 255, 0, {240, 245, 250}, {110, 120, 140}, "Une mouette ! Elle sent la mer !", "Elle chante ! Ploc ploc !", "Elle m'a laissé un coquillage."} }
};

// ---------- état en mémoire (et dans les préférences) ----------
struct InvSave { uint8_t ver; uint8_t q[NB_PERSOS][INV_N]; uint8_t dec[NB_PERSOS][3]; uint8_t eq[NB_PERSOS]; uint8_t ami[NB_PERSOS][3]; uint8_t vu[NB_PERSOS]; uint8_t comp[NB_PERSOS]; uint8_t res[NB_PERSOS]; };
static InvSave invS;
static bool invSale = false; static uint32_t invSaleT = 0;
char invGainTxt[48] = "";            // dernier objet gagné (écran de fin de jeu)
static char invJeuTxt[40] = "";

static int invTotal(int p) { int s = 0; for (int i = 0; i < INV_N; i++) s += invS.q[p][i]; return s; }
static void invMarquer() { invSale = true; invSaleT = millis(); }
void invSauver() { if (!invSale) return; prefs.putBytes("invd", &invS, sizeof(invS)); invSale = false; }
static void invInitial() {
  memset(&invS, 0, sizeof(invS)); invS.ver = 1;
  for (int p = 0; p < NB_PERSOS; p++) { invS.q[p][0] = 3; invS.q[p][1] = 1; invS.eq[p] = 255; for (int s = 0; s < 3; s++) invS.dec[p][s] = 255; }
}
void invCharger() {
  if (prefs.getBytesLength("invd") == sizeof(invS)) { prefs.getBytes("invd", &invS, sizeof(invS)); if (invS.ver == 1) return; }
  invInitial(); invSale = true; invSauver();
}
static bool invAjouter(int p, int i, int n = 1) {
  if (p < 0 || p >= NB_PERSOS || i < 0 || i >= INV_N) return false;
  if (invTotal(p) + n > (int)INV_CAP[p] || (int)invS.q[p][i] + n > 99) return false;
  invS.q[p][i] += n; invMarquer(); return true;
}
static uint16_t invCoulRar(int r) { static const uint8_t T[4][3] = {{205, 210, 225}, {120, 235, 140}, {110, 170, 255}, {255, 210, 80}}; r = constrain(r, 0, 3); return C(T[r][0], T[r][1], T[r][2]); }
static uint16_t invCoulCat(int c) { static const uint8_t T[4][3] = {{255, 170, 70}, {190, 130, 255}, {255, 110, 170}, {80, 220, 255}}; c = constrain(c, 0, 3); return C(T[c][0], T[c][1], T[c][2]); }
static uint16_t invCoulPerso(int p) { static const uint8_t T[4][3] = {{0, 255, 255}, {255, 165, 0}, {70, 255, 0}, {150, 200, 255}}; p = constrain(p, 0, 3); return C(T[p][0], T[p][1], T[p][2]); }

// ---------- petits messages dans la pièce ----------
static char invToast[56] = ""; static uint32_t invToastFin = 0; static uint16_t invToastCoul = 0xFFFF;
static void invDire(const char* t, int rar) { strncpy(invToast, t, sizeof(invToast) - 1); invToast[sizeof(invToast) - 1] = 0; invToastFin = millis() + 3600; invToastCoul = invCoulRar(rar); }
static int16_t invCoeurX = 0, invCoeurY = 0; static uint32_t invCoeurFin = 0;
static void invCoeur(int x, int y) { invCoeurX = x; invCoeurY = y; invCoeurFin = millis() + 1400; }

static bool invPluie() { const int c = W.codeMeteo; return R.actif[M_METEO] && W.meteoValide && ((c >= 51 && c <= 67) || (c >= 80 && c <= 82) || c >= 95); }
static bool invNuit() { return R.actif[M_HEURE] && W.heureValide && W.nuit; }

// ---------- gains ----------
static int invTirer(int p, int srcMask, int catPref, int rarMax) {
  static const uint8_t PO[4] = {60, 28, 10, 2};
  int w[INV_N]; int tot = 0;
  for (int i = 0; i < INV_N; i++) { const InvObj& o = INV_OBJ[p][i]; w[i] = 0; if ((o.src & srcMask) && o.rar <= rarMax) w[i] = PO[o.rar] * ((catPref >= 0 && o.cat == catPref) ? 3 : 1); tot += w[i]; }
  if (tot <= 0) return -1;
  int r = random(tot); for (int i = 0; i < INV_N; i++) { if (r < w[i]) return i; r -= w[i]; }
  return -1;
}
static bool invEnPiece() { return page == 0 && !cafe && !veille; }
// source : 0 jeu (force 0 à 2), 1 caresse, 2 repas, 3 cafétéria, 4 croissance, 5 compagnon, 6 visiteur
void invRecompense(int p, int source, int force) {
  if (p < 0 || p >= NB_PERSOS) return;
  static const uint8_t CH[7] = {0, 7, 15, 45, 100, 100, 100};
  int chance = CH[constrain(source, 0, 6)];
  if (source == 0) chance = force >= 2 ? 100 : (force == 1 ? 70 : 35);
  if (random(100) >= chance) return;
  int catPref = -1, rarMax = 1;
  switch (source) {
    case 0: catPref = random(2) ? INV_JEU : INV_CADEAU; rarMax = 1 + constrain(force, 0, 2); break;
    case 1: catPref = random(2) ? INV_CADEAU : INV_NOURR; break;
    case 2: case 3: catPref = INV_NOURR; break;
    case 4: catPref = INV_CADEAU; rarMax = 3; break;
    case 5: break;
    default: rarMax = 2; break;
  }
  const int i = invTirer(p, INV_GAGNE, catPref, rarMax); if (i < 0) return;
  const InvObj& o = INV_OBJ[p][i]; char b[56];
  if (invAjouter(p, i)) {
    snprintf(b, sizeof(b), "Gagné : %s", o.nom); snprintf(invGainTxt, sizeof(invGainTxt), "Objet gagné : %s", o.nom);
    if (o.rar >= 2) noterJournal(p, String("Trouvé : ") + o.nom);
  } else { snprintf(b, sizeof(b), "Sac plein : %s perdu", o.nom); snprintf(invGainTxt, sizeof(invGainTxt), "Sac plein : %s perdu", o.nom); }
  if (p == R.perso && invEnPiece()) invDire(b, o.rar);
}

// ---------- apparitions d'objets dans la pièce ----------
struct InvApp { bool on; uint8_t idx; int16_t x, y; uint32_t fin; };
static InvApp invApp[2];
static uint32_t invProchApp = 0, invProchVis = 0, invProchComp = 0, invProchGrogne = 0;
static void invApparaitre() {
  const int p = R.perso; int k = -1; for (int j = 0; j < 2; j++) if (!invApp[j].on) { k = j; break; }
  if (k < 0 || invTotal(p) >= (int)INV_CAP[p]) return;
  const int i = invTirer(p, INV_PIECE, -1, 3); if (i < 0) return;
  invApp[k].on = true; invApp[k].idx = i; invApp[k].x = 80 + random(200); invApp[k].y = 148 + random(34); invApp[k].fin = millis() + 40000;
  if (invApp[k].y > 176 && invApp[k].x > 270) invApp[k].x = 250;      // loin du bouton micro
}
static void invRamasser(int k) {
  const int p = R.perso, i = invApp[k].idx; const InvObj& o = INV_OBJ[p][i]; char b[56];
  if (invAjouter(p, i)) {
    invApp[k].on = false; snprintf(b, sizeof(b), "+ %s", o.nom); invDire(b, o.rar); bip(900 + o.rar * 200, 40);
    if (o.rar >= 2 || random(4) == 0) dire(o.rar >= 2 ? (const char*)"Oh ! Une belle trouvaille !" : INV_RAMASSE[p], 2600);
    if (o.rar >= 2) noterJournal(p, String("Trouvé : ") + o.nom);
  } else { invDire("Sac plein ! Fais de la place.", 0); bip(300, 60); }
}

// ---------- dessin d'une icône d'objet (forme selon la catégorie, anneau selon la rareté) ----------
static void invIcone(int cat, int idx, int rar, int cx, int cy, int r) {
  static const uint8_t T[8][3] = {{240, 120, 90}, {240, 190, 80}, {130, 220, 120}, {90, 200, 230}, {150, 130, 245}, {240, 120, 200}, {200, 205, 215}, {255, 150, 60}};
  const uint16_t c1 = C(T[idx & 7][0], T[idx & 7][1], T[idx & 7][2]), c2 = mel565(c1, 0xFFFF, 120), ring = invCoulRar(rar);
  if (cat == INV_NOURR) { cv.fillCircle(cx, cy, r, c1); cv.fillCircle(cx - r / 3, cy - r / 3, max(1, r / 3), c2); cv.drawCircle(cx, cy, r, ring); }
  else if (cat == INV_DECOR) {
    cv.fillRoundRect(cx - r, cy - r, 2 * r, 2 * r, max(2, r / 3), c1);
    if (idx % 3 == 0) cv.fillCircle(cx, cy, r / 2, c2); else if (idx % 3 == 1) cv.fillTriangle(cx - r / 2, cy + r / 2, cx + r / 2, cy + r / 2, cx, cy - r / 2, c2); else cv.fillRect(cx - r / 2, cy - r / 6, r, max(2, r / 3), c2);
    cv.drawRoundRect(cx - r, cy - r, 2 * r, 2 * r, max(2, r / 3), ring);
  } else if (cat == INV_CADEAU) {
    cv.fillTriangle(cx - r, cy, cx + r, cy, cx, cy - r, c1); cv.fillTriangle(cx - r, cy, cx + r, cy, cx, cy + r, mel565(c1, 0, 70));
    cv.drawLine(cx - r, cy, cx, cy - r, ring); cv.drawLine(cx, cy - r, cx + r, cy, ring); cv.drawLine(cx + r, cy, cx, cy + r, ring); cv.drawLine(cx, cy + r, cx - r, cy, ring);
    cv.drawPixel(cx - r / 3, cy - r / 3, 0xFFFF);
  } else {
    cv.fillCircle(cx, cy, r, c1); cv.fillCircle(cx, cy, r * 2 / 3, C(10, 12, 26)); cv.fillCircle(cx, cy, r / 3, c2); cv.drawCircle(cx, cy, r, ring);
    cv.drawFastHLine(cx - r - 1, cy, 3, ring); cv.drawFastHLine(cx + r - 1, cy, 3, ring); cv.drawFastVLine(cx, cy - r - 1, 3, ring); cv.drawFastVLine(cx, cy + r - 1, 3, ring);
  }
}

// ---------- dessin des visiteurs et compagnons (petits personnages dessinés en formes simples) ----------
static void invSprite(int arch, int var, int x, int y, float sc, uint16_t c1, uint16_t c2, int dir, uint32_t t) {
  const int d = dir >= 0 ? 1 : -1;
  auto S = [&](float v) { return (int)(v * sc + 0.5f); };
  const uint16_t noir = C(10, 10, 16), jaune = C(255, 200, 60);
  if (arch == 0) {
    const bool lez = (var == 1), souris = (var == 3), chat = (var == 0);
    const int bw = S(lez ? 10 : 9), bh = S(lez ? 3.5f : 5), by = y - S(lez ? 4 : 6.5f), pas = (int)(2.0f * sinf(t / 110.0f)), tw = (int)(3.0f * sinf(t / 260.0f));
    if (lez) { cv.drawLine(x - d * bw, by, x - d * (bw + S(6)), by + S(1) + tw / 2, c1); cv.drawLine(x - d * (bw + S(6)), by + S(1) + tw / 2, x - d * (bw + S(11)), by - S(1), c2); }
    else if (souris) cv.drawLine(x - d * bw, by, x - d * (bw + S(8)), by + S(2) + tw, c2);
    else { cv.drawLine(x - d * bw, by - 1, x - d * (bw + S(5)), by - S(7) + tw, c1); cv.drawLine(x - d * bw, by, x - d * (bw + S(5)), by - S(6) + tw, c1); }
    const int ly = by + bh - 1, lh = max(2, y - ly + 1);
    cv.fillRect(x - S(6) + pas, ly, S(2) + 1, lh, c1); cv.fillRect(x - S(2) - pas, ly, S(2) + 1, lh, c1); cv.fillRect(x + S(3) + pas, ly, S(2) + 1, lh, c1); cv.fillRect(x + S(6) - pas, ly, S(2) + 1, lh, c1);
    cv.fillEllipse(x, by, bw, bh, c1);
    if (chat || var == 2) cv.fillEllipse(x, by + bh / 3, bw * 2 / 3, max(1, bh / 2), c2);
    const int hx = x + d * (bw - S(1)), hy = by - S(lez ? 1 : 4), hr = S(lez ? 3.5f : 4.5f);
    cv.fillCircle(hx, hy, hr, c1);
    if (chat) { for (int e = -1; e <= 1; e += 2) { const int ex = hx + e * S(2.5f); cv.fillTriangle(ex - S(2), hy - S(3), ex, hy - S(7.5f), ex + S(2), hy - S(3), c1); } }
    else if (var == 2) { for (int e = -1; e <= 1; e += 2) cv.fillEllipse(hx + e * S(4), hy - S(1), S(1.5f) + 1, S(3), c2); }
    else if (souris) { for (int e = -1; e <= 1; e += 2) { cv.fillCircle(hx + e * S(3), hy - S(4), S(2.5f), c1); cv.fillCircle(hx + e * S(3), hy - S(4), max(1, S(1.3f)), c2); } cv.fillCircle(hx + d * S(4), hy + 1, max(1, S(1)), c2); }
    cv.fillCircle(hx + d * S(2), hy - S(1), max(1, S(1)), noir);
  } else if (arch == 1) {
    const bool hib = (var == 1), mou = (var == 2);
    const int ry = y - S(hib ? 9 : 7), bw2 = S(hib ? 6 : 7), bh2 = S(hib ? 8 : 6), bat = (int)(3.0f * sinf(t / 140.0f));
    cv.drawFastVLine(x - S(2), ry + bh2 - 1, y - ry - bh2 + 2, jaune); cv.drawFastVLine(x + S(2), ry + bh2 - 1, y - ry - bh2 + 2, jaune);
    cv.fillTriangle(x - d * S(6), ry, x - d * S(13), ry + S(2), x - d * S(6), ry + S(4), c2);
    cv.fillEllipse(x, ry, bw2, bh2, c1);
    cv.fillEllipse(x - d * S(2), ry + bat / 2, S(4), S(3) + 1, c2);
    if (hib) {
      const int hy = ry - S(7);
      cv.fillEllipse(x, hy, S(6), S(5), c1); cv.fillTriangle(x - S(6), hy - S(2), x - S(4), hy - S(8), x - S(2), hy - S(4), c1); cv.fillTriangle(x + S(6), hy - S(2), x + S(4), hy - S(8), x + S(2), hy - S(4), c1);
      for (int e = -1; e <= 1; e += 2) { cv.fillCircle(x + e * S(2.5f), hy, S(2.2f), 0xFFFF); cv.fillCircle(x + e * S(2.5f) + d, hy, max(1, S(1)), noir); }
      cv.fillTriangle(x - 1, hy + S(2), x + 1, hy + S(2), x, hy + S(4), jaune);
    } else {
      const int hx = x + d * S(5), hy = ry - S(7);
      cv.fillCircle(hx, hy, S(4), c1); cv.fillTriangle(hx + d * S(3), hy - 1, hx + d * S(7), hy + 1, hx + d * S(3), hy + 2, mou ? C(255, 150, 50) : jaune);
      cv.fillCircle(hx + d * S(1), hy - S(1), max(1, S(1)), noir);
    }
  } else if (arch == 2) {
    const int fy = y - S(22) + (int)(3.0f * sinf(t / 320.0f));
    if (var == 0) {
      cv.fillCircle(x, fy + S(2), S(6), c1); cv.fillTriangle(x - S(5), fy, x + S(5), fy, x, fy - S(9), c1); cv.fillCircle(x - S(2), fy, max(1, S(1.5f)), c2);
      cv.fillCircle(x - S(2), fy + S(3), max(1, S(1)), noir); cv.fillCircle(x + S(2), fy + S(3), max(1, S(1)), noir);
    } else if (var == 1) {
      const bool on = ((t / 300) % 3) != 0;
      cv.drawCircle(x, fy, S(9), mel565(c1, 0, 150)); cv.drawCircle(x, fy, S(6), mel565(c1, 0, 80));
      cv.fillEllipse(x - S(4), fy - S(3), S(4), max(1, S(2)), c2); cv.fillEllipse(x + S(4), fy - S(3), S(4), max(1, S(2)), c2);
      cv.fillCircle(x, fy, S(3), on ? c1 : mel565(c1, 0, 140));
    } else {
      const int r = S(7) + (int)(2.0f * sinf(t / 90.0f));
      cv.drawLine(x - r, fy, x + r, fy, c1); cv.drawLine(x, fy - r, x, fy + r, c1);
      cv.drawLine(x - r / 2, fy - r / 2, x + r / 2, fy + r / 2, c2); cv.drawLine(x - r / 2, fy + r / 2, x + r / 2, fy - r / 2, c2); cv.fillCircle(x, fy, S(2) + 1, 0xFFFF);
    }
  } else if (arch == 3) {
    const int fy = y - S(20) + (int)(4.0f * sinf(t / 400.0f)), tw = (int)(2.0f * sinf(t / 120.0f)), bw = S(9), bh = S(5);
    cv.fillTriangle(x - d * bw, fy, x - d * (bw + S(6)), fy - S(4) + tw, x - d * (bw + S(6)), fy + S(4) + tw, c2);
    cv.fillEllipse(x, fy, bw, bh, c1);
    cv.fillCircle(x + d * S(5), fy - S(1), max(2, S(1.6f)), 0xFFFF); cv.fillCircle(x + d * S(5) + d, fy - S(1), max(1, S(0.8f)), noir);
    const uint16_t lum = C(255, 240, 150);
    cv.drawLine(x + d * S(3), fy - bh, x + d * S(8), fy - S(12), c2); cv.drawCircle(x + d * S(8), fy - S(13), S(5), mel565(lum, 0, 150)); cv.fillCircle(x + d * S(8), fy - S(13), S(2.5f) + 1, lum);
  } else {
    const int sy = y - S(3);
    cv.fillEllipse(x, sy, S(9), max(2, S(3)), c1); cv.fillCircle(x + d * S(9), sy - S(3), S(3), c1);
    cv.drawLine(x + d * S(9), sy - S(5), x + d * S(11), sy - S(9), c1); cv.drawLine(x + d * S(8), sy - S(5), x + d * S(8), sy - S(9), c1); cv.fillCircle(x + d * S(11), sy - S(9), 1, noir); cv.fillCircle(x + d * S(8), sy - S(9), 1, noir);
    cv.fillCircle(x - d * S(1), sy - S(6), S(6), c2); cv.drawCircle(x - d * S(1), sy - S(6), S(6), mel565(c2, 0, 100)); cv.drawCircle(x - d * S(1), sy - S(6), max(1, S(3)), mel565(c2, 0, 100));
  }
}
static void invSpriteVis(int p, int v, int x, int y, float sc, int dir, uint32_t t) {
  const InvVis& d = INV_VIS[p][v];
  invSprite(d.arch, d.var, x, y, sc, C(d.a[0], d.a[1], d.a[2]), C(d.b[0], d.b[1], d.b[2]), dir, t);
}

// ---------- visiteur du moment (celui du personnage affiché) ----------
static struct { int8_t v; int8_t perso; uint8_t etat, nourri; float x, xc; int8_t dir; uint32_t fin, der; } invV = {-1, -1, 0, 0, 0, 0, 1, 0, 0};
#define INV_SOL 177
static void invVisiteurFin() { invV.v = -1; }
static void invVisiteurLancer(int v) {
  const int p = R.perso; if (v < 0 || v > 2 || invV.v >= 0) return;
  const InvVis& d = INV_VIS[p][v];
  invV.v = v; invV.perso = p; invV.etat = 0; invV.nourri = 0; invV.dir = random(2) ? 1 : -1; invV.x = invV.dir > 0 ? -20.0f : 340.0f; invV.xc = 110.0f + random(130); invV.der = millis(); invV.fin = 0;
  invV.dir = (invV.xc > invV.x) ? 1 : -1;
  invS.vu[p] |= (uint8_t)(1 << v); invMarquer();
  dire(d.tArr, 4500); attitude(SURPRIS, 2200); if (!veille) jouer(S_PARLER);
  noterJournal(p, String(d.nom) + " est passé");
}
static int invFavori(int p, const InvVis& d, int* gain) {      // l'objet qu'on lui donne : son préféré s'il y en a, sinon la nourriture la moins précieuse
  if (d.aime < INV_N && invS.q[p][d.aime] > 0) { *gain = 2; return d.aime; }
  int best = -1; for (int i = 0; i < INV_N; i++) if (INV_OBJ[p][i].cat == INV_NOURR && invS.q[p][i] > 0 && (best < 0 || INV_OBJ[p][i].rar < INV_OBJ[p][best].rar)) best = i;
  *gain = 1; return best;
}
static void invAdopter(int p, int v) {
  const InvVis& d = INV_VIS[p][v];
  invS.comp[p] |= (uint8_t)(1 << v); invMarquer();
  dire(d.tAdopte, 5000); attitude(CONTENT, 4000); if (!veille) jouer(S_RIRE);
  noterJournal(p, String(d.nom) + " reste avec " + FI[p].nom);
  char b[56]; snprintf(b, sizeof(b), "%s est ton compagnon !", d.nom); invDire(b, 3);
}
static void invNourrirVisiteur() {
  const int p = R.perso, v = invV.v; if (v < 0 || invV.perso != p || invV.etat == 2 || invV.nourri >= 2) return;
  const InvVis& d = INV_VIS[p][v]; int g = 0; const int i = invFavori(p, d, &g);
  if (i < 0) { dire("Je n'ai rien à lui donner...", 2800); bip(300, 60); return; }
  invS.q[p][i]--; invV.nourri++; if (invS.ami[p][v] < 9) invS.ami[p][v] += g; invMarquer();
  P.joie = min(100.0f, P.joie + 4); invCoeur((int)invV.x, INV_SOL - 36); bip(1000, 40); if (!veille) jouer(S_MANGER);
  if (d.adopt && invS.ami[p][v] >= 3) { invAdopter(p, v); invVisiteurFin(); return; }
  if (!d.adopt) {      // un passant : il laisse un cadeau, remercie et repart
    dire(d.tAdopte, 4200); invRecompense(p, 6, 2); invV.etat = 2; invV.dir = (invV.x < 160) ? -1 : 1; return;
  }
  dire(d.tNourri, 3200); invV.fin = millis() + 14000;
}
static int invNbComp(int p) { int n = 0; for (int v = 0; v < 3; v++) if (invS.comp[p] & (1 << v)) n++; return n; }
static int invCompX(int k, uint32_t m) { return 118 + k * 92 + (int)(22.0f * sinf(m / 2600.0f + k * 1.7f)); }
static int invCompDir(int k, uint32_t m) { return cosf(m / 2600.0f + k * 1.7f) >= 0 ? 1 : -1; }
static int invCompNo(int p, int k) { int n = 0; for (int v = 0; v < 3; v++) if (invS.comp[p] & (1 << v)) { if (n == k) return v; n++; } return -1; }

// ---------- toucher dans la pièce : objets au sol, visiteur, compagnons ----------
bool invToucherPiece(int x, int y) {
  const uint32_t m = millis(); const int p = R.perso;
  for (int k = 0; k < 2; k++) if (invApp[k].on && hypot(x - invApp[k].x, y - invApp[k].y) < 24) { invRamasser(k); return true; }
  if (invV.v >= 0 && invV.perso == p && invV.etat != 2 && abs(x - (int)invV.x) < 28 && y > INV_SOL - 46 && y < INV_SOL + 10) { invNourrirVisiteur(); return true; }
  for (int k = 0; k < invNbComp(p); k++) if (abs(x - invCompX(k, m)) < 26 && y > INV_SOL - 44 + k * 5 && y < INV_SOL + 12 + k * 5) {
    const int v = invCompNo(p, k); P.joie = min(100.0f, P.joie + 1); invCoeur(invCompX(k, m), INV_SOL - 36 + k * 5); bip(1100, 30);
    char b[56]; snprintf(b, sizeof(b), "%s se laisse caresser", INV_VIS[p][v].nom); invDire(b, 1); return true;
  }
  return false;
}

// ---------- dessin dans la pièce ----------
void invDessinerBouton() {
  cv.fillRoundRect(6, 94, 54, 22, 8, C(110, 80, 20)); cv.drawRoundRect(6, 94, 54, 22, 8, C(255, 230, 120)); cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255));
  cv.drawString("Sac", 33, 105); cv.setTextDatum(top_left);
}
void invDessinerPiece(bool devant, bool dessus) {
  if (dessus) return;
  const uint32_t m = millis(); const int p = R.perso; if (p < 0 || p >= NB_PERSOS) return;
  if (!devant) {
    // le décor posé : trois places sur le mur du fond
    static const int16_t DX[3] = {86, 128, 246}, DY[3] = {106, 92, 108};
    for (int s = 0; s < 3; s++) { const int i = invS.dec[p][s]; if (i < INV_N) invIcone(INV_OBJ[p][i].cat, i, INV_OBJ[p][i].rar, DX[s], DY[s], 9); }
    if (p == 0 && phase() != OEUF) {      // le Velux de Bulle : une fenêtre de toit qui goutte quand il pleut
      const bool pl = invPluie(), nuit = invNuit(); const int ox = (int)(parX * 0.25f), oy = (int)(parY * 0.2f), vx = 240 + ox, vy = 44 + oy;
      cv.fillRect(vx, vy, 46, 14, pl ? C(70, 80, 105) : (nuit ? C(10, 14, 40) : C(120, 170, 220)));
      cv.drawRect(vx, vy, 46, 14, C(190, 192, 205)); cv.drawFastVLine(vx + 23, vy, 14, C(190, 192, 205)); cv.drawFastHLine(vx, vy + 7, 46, C(150, 152, 170));
      if (pl) {
        for (int k = 0; k < 4; k++) cv.drawFastVLine(vx + 5 + k * 11, vy + 1 + (int)((m / 70 + k * 3) % 8), 4, C(150, 200, 255));
        bool seau = false; for (int s = 0; s < 3; s++) if (invS.dec[0][s] == 20) seau = true;
        const int gx = 262 + ox, gy = 152;
        for (int k = 0; k < 2; k++) {      // deux gouttes qui tombent du Velux jusqu'au sol (ou dans le seau)
          const int tt = (int)((m + k * 480) % 1100), fy = vy + 14 + (tt * (gy - vy - 14)) / 1100, fx = gx - 6 + k * 12;
          cv.fillCircle(fx, fy, 1, C(140, 200, 255)); cv.drawFastVLine(fx, fy - 3, 3, C(110, 170, 240));
        }
        if (seau) { cv.fillTriangle(gx - 12, gy + 2, gx + 12, gy + 2, gx - 9, gy + 15, C(150, 155, 170)); cv.fillTriangle(gx + 12, gy + 2, gx + 9, gy + 15, gx - 9, gy + 15, C(150, 155, 170)); cv.drawFastHLine(gx - 12, gy + 2, 25, C(220, 225, 240)); cv.fillRect(gx - 10, gy + 3, 21, 2, C(60, 130, 210)); }
        else { const int rr = 10 + (int)((m / 200) % 4); cv.fillEllipse(gx, gy + 10, 12, 3, C(40, 90, 150)); cv.drawEllipse(gx, gy + 10, rr, 3, C(120, 180, 240)); }
      }
    }
    return;
  }
  const int p2 = p;
  // objets au sol
  for (int k = 0; k < 2; k++) if (invApp[k].on) {
    const InvApp& a = invApp[k]; if (a.fin - m < 6000 && ((m / 200) & 1)) continue;      // il clignote avant de disparaître
    const InvObj& o = INV_OBJ[p2][a.idx]; const int by = a.y + (int)(2.0f * sinf(m / 260.0f + k));
    cv.drawCircle(a.x, by, 12 + (int)((m / 150) % 3), mel565(invCoulRar(o.rar), 0, 120)); invIcone(o.cat, a.idx, o.rar, a.x, by, 7);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center); cv.setTextColor(invCoulRar(o.rar)); cv.drawString(o.nom, constrain((int)a.x, 50, 270), by + 12); cv.setTextDatum(top_left);
  }
  // compagnons
  const int nc = invNbComp(p2);
  for (int k = 0; k < nc; k++) { const int v = invCompNo(p2, k); if (v >= 0) invSpriteVis(p2, v, invCompX(k, m), INV_SOL + k * 5, 1.15f, invCompDir(k, m), m); }
  // visiteur
  if (invV.v >= 0 && invV.perso == p2) invSpriteVis(p2, invV.v, (int)invV.x, INV_SOL, 1.3f, invV.dir, m);
  if (m < invCoeurFin) { const int hy = invCoeurY - (int)((1400 - (invCoeurFin - m)) / 40); cv.fillCircle(invCoeurX - 3, hy, 3, C(255, 60, 150)); cv.fillCircle(invCoeurX + 3, hy, 3, C(255, 60, 150)); cv.fillTriangle(invCoeurX - 6, hy + 1, invCoeurX + 6, hy + 1, invCoeurX, hy + 8, C(255, 60, 150)); }
  if (m < invToastFin) {
    cv.setFont(&fonts::lgfxJapanGothic_12); const int w = min(300, (int)cv.textWidth(invToast) + 16);
    cv.fillRoundRect(160 - w / 2, 28, w, 18, 8, C(10, 12, 26)); cv.drawRoundRect(160 - w / 2, 28, w, 18, 8, invToastCoul);
    cv.setTextDatum(middle_center); cv.setTextColor(invToastCoul); cv.drawString(invToast, 160, 37); cv.setTextDatum(top_left);
  }
}

// ---------- vie du sac : apparitions, visiteurs, compagnons, sauvegarde ----------
void invTick() {
  const uint32_t m = millis();
  if (invSale && m - invSaleT > 8000) invSauver();
  const int p = R.perso;
  for (int k = 0; k < 2; k++) if (invApp[k].on && (int32_t)(m - invApp[k].fin) > 0) invApp[k].on = false;
  const bool salle = (invEnPiece() && p >= 0 && p < NB_PERSOS && arrive(p) && phase() != OEUF && pr::persoVisible());
  if (invV.v >= 0 && (!salle || invV.perso != p)) invVisiteurFin();
  static bool init = false;
  if (!init) { init = true; invProchApp = m + 40000; invProchVis = m + 60000; invProchComp = m + 600000UL + random(300000); invProchGrogne = m + 30000; }
  if (!salle) { if ((int32_t)(invProchApp - m) < 20000) invProchApp = m + 20000; return; }
  if ((int32_t)(m - invProchApp) > 0) { invProchApp = m + 60000 + random(90000); invApparaitre(); }
  // le visiteur bouge : il entre, reste un moment, puis repart
  if (invV.v >= 0) {
    const float dt = min(0.2f, (m - invV.der) / 1000.0f); invV.der = m;
    if (invV.etat == 0) { const float dx = invV.xc - invV.x; if (fabsf(dx) < 3) { invV.etat = 1; invV.fin = m + 30000; } else { invV.dir = dx > 0 ? 1 : -1; invV.x += invV.dir * 48.0f * dt; } }
    else if (invV.etat == 1) { if ((int32_t)(m - invV.fin) > 0) { invV.etat = 2; invV.dir = (invV.x < 160) ? -1 : 1; } }
    else { invV.x += invV.dir * 60.0f * dt; if (invV.x < -30 || invV.x > 350) invVisiteurFin(); }
  } else if ((int32_t)(m - invProchVis) > 0) {
    invProchVis = m + 20000;
    for (int v = 0; v < 3; v++) {
      const InvVis& d = INV_VIS[p][v]; if (invS.comp[p] & (1 << v)) continue;
      int ch = d.rar == 1 ? 280 : (d.rar == 2 ? 110 : 42);      // sur 10000 à chaque contrôle (toutes les 20 s) : environ 12 min, 30 min, 80 min
      const bool ok = (d.cond == 0) || (d.cond == 1 && invPluie()) || (d.cond == 2 && invNuit());
      if (d.cond != 0) ch = ok ? ch * 3 : max(2, ch / 10);
      if (random(10000) < ch) { invVisiteurLancer(v); break; }
    }
  }
  // les compagnons rapportent un petit cadeau de temps en temps
  if (invNbComp(p) > 0 && (int32_t)(m - invProchComp) > 0) {
    invProchComp = m + 600000UL + random(300000); const int v = invCompNo(p, random(invNbComp(p)));
    const uint32_t av = invToastFin; invRecompense(p, 5, 1);
    if (invToastFin != av && v >= 0) { char b[56]; snprintf(b, sizeof(b), "%s t'a rapporté ça", INV_VIS[p][v].nom); dire(b, 3000); }
  }
  // Bulle grogne quand son Velux goutte
  if (p == 0 && (int32_t)(m - invProchGrogne) > 0) {
    invProchGrogne = m + 360000UL + random(240000);
    if (invPluie() && m > finParole) { bool seau = false; for (int s = 0; s < 3; s++) if (invS.dec[0][s] == 20) seau = true; dire(seau ? "Le seau tient bon. Pff." : "Le Velux goutte encore !", 4000); }
  }
}

// ---------- repas : le sac de chaque personnage nourrit ce personnage ----------
static int invEffetFaim(int rar) { return 18 + rar * 12; }
bool invNourrirAuto() {      // appelé par le bouton Nourrir : mange la nourriture la plus commune du sac ; sinon une maigre ration de secours
  const int p = R.perso; int best = -1;
  for (int i = 0; i < INV_N; i++) if (INV_OBJ[p][i].cat == INV_NOURR && invS.q[p][i] > 0 && (best < 0 || INV_OBJ[p][i].rar < INV_OBJ[p][best].rar)) best = i;
  if (best < 0) { P.faim = max(0.0f, P.faim - 12); dire("Sac vide : ration de secours...", 3000); return false; }
  invS.q[p][best]--; if (invS.eq[p] == best && invS.q[p][best] == 0) invS.eq[p] = 255; invMarquer();
  const InvObj& o = INV_OBJ[p][best]; P.faim = max(0.0f, P.faim - invEffetFaim(o.rar)); P.joie = min(100.0f, P.joie + 3 + o.rar * 3);
  char b[56]; snprintf(b, sizeof(b), "Mange : %s", o.nom); invDire(b, o.rar); return true;
}
int invBonusJeu(int p) {
  invJeuTxt[0] = 0; if (p < 0 || p >= NB_PERSOS) return 0;
  const int i = invS.eq[p]; if (i >= INV_N || invS.q[p][i] == 0) { invS.eq[p] = 255; return 0; }
  const InvObj& o = INV_OBJ[p][i]; const int b = (o.rar == 3) ? 3 : (o.rar == 2 ? 2 : 1);
  invS.q[p][i]--; if (invS.q[p][i] == 0) invS.eq[p] = 255; invMarquer();
  snprintf(invJeuTxt, sizeof(invJeuTxt), "%s : +%d vie%s", o.nom, b, b > 1 ? "s" : ""); return b;
}
const char* invJeuApercu(int p) { if (p < 0 || p >= NB_PERSOS) return ""; const int i = invS.eq[p]; return (i < INV_N && invS.q[p][i] > 0) ? INV_OBJ[p][i].nom : ""; }

// ---------- écran d'inventaire (page 45) ----------
static int invEt = 0, invFiltre = 0, invDecal = 0, invSel = 0, invN = 0; static uint8_t invListe[INV_N];
static char invMsg[72] = ""; static uint16_t invMsgCoul = 0xFFFF; static uint32_t invMsgFin = 0;
static void invMsgDire(const char* t, uint16_t c) { strncpy(invMsg, t, sizeof(invMsg) - 1); invMsg[sizeof(invMsg) - 1] = 0; invMsgCoul = c; invMsgFin = millis() + 4500; }
void invOuvrir() { invEt = 0; invFiltre = 0; invDecal = 0; invMsg[0] = 0; page = 45; bip(700, 40); }
static void invCalcListe() {
  const int p = R.perso; invN = 0;
  for (int i = 0; i < INV_N; i++) if (invS.q[p][i] > 0 && (invFiltre == 0 || INV_OBJ[p][i].cat == invFiltre - 1)) invListe[invN++] = i;
  if (invDecal > max(0, invN - 4)) invDecal = max(0, invN - 4);
}
static void invBtn(int x, int y, int w, int h, const char* l, uint16_t f, uint16_t b, bool grand) {
  cv.fillRoundRect(x, y, w, h, 8, f); cv.drawRoundRect(x, y, w, h, 8, b); cv.setFont(grand ? &fonts::lgfxJapanGothic_16 : &fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(255, 255, 255)); cv.drawString(l, x + w / 2, y + h / 2); cv.setTextDatum(top_left);
}
static void invTexteUsage(int p, int i, char* b, size_t n) {
  const InvObj& o = INV_OBJ[p][i];
  if (o.cat == INV_NOURR) snprintf(b, n, "Se mange : faim moins %d", invEffetFaim(o.rar));
  else if (o.cat == INV_DECOR) snprintf(b, n, "Se pose dans la pièce (3 places)");
  else if (o.cat == INV_CADEAU) snprintf(b, n, "À offrir (confiance +%d) ou à poser", 7 + o.rar * 4);
  else snprintf(b, n, "S'utilise dans ton jeu : +%d vie%s", o.rar == 3 ? 3 : (o.rar == 2 ? 2 : 1), o.rar >= 2 ? "s" : "");
}
void invDessinerPage() {
  const int p = R.perso; if (p < 0 || p >= NB_PERSOS) { page = 0; return; }
  if (invMsg[0] && millis() > invMsgFin) invMsg[0] = 0;
  invCalcListe(); char b[80];
  if (invEt == 0) {
    snprintf(b, sizeof(b), "Sac de %s", FI[p].nom); cadrePage(b);
    const int tot = invTotal(p), cap = INV_CAP[p];
    cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_right); cv.setTextColor(tot >= cap ? C(255, 110, 100) : C(255, 230, 120));
    snprintf(b, sizeof(b), "%d / %d", tot, cap); cv.drawString(b, 312, 11); cv.setTextDatum(top_left);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); snprintf(b, sizeof(b), "Capacité : %d (%s)", cap, INV_CAP_TXT[p]); cv.drawString(b, 8, 25);
    cv.fillRect(8, 40, 304, 4, C(30, 34, 72)); cv.fillRect(8, 40, (int)(304L * min(tot, cap) / cap), 4, tot >= cap ? C(255, 90, 80) : C(80, 220, 140));
    static const char* const FT[5] = {"Tout", "Manger", "Décor", "Cadeau", "Jeu"};
    for (int f = 0; f < 5; f++) invBtn(8 + f * 61, 48, 59, 28, FT[f], f == invFiltre ? C(0, 120, 160) : C(30, 34, 72), f == invFiltre ? C(255, 230, 120) : C(70, 75, 120), false);
    for (int r = 0; r < 4; r++) {
      const int y = 80 + r * 31, k = invDecal + r;
      if (k >= invN) { cv.drawRoundRect(8, y, 252, 29, 8, C(30, 34, 60)); continue; }
      const int i = invListe[k]; const InvObj& o = INV_OBJ[p][i];
      cv.fillRoundRect(8, y, 252, 29, 8, C(30, 34, 72)); cv.drawRoundRect(8, y, 252, 29, 8, invCoulRar(o.rar));
      invIcone(o.cat, i, o.rar, 26, y + 14, 9);
      cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left); cv.setTextColor(invCoulRar(o.rar)); cv.drawString(o.nom, 44, y + 15);
      cv.setTextDatum(middle_right); cv.setTextColor(C(255, 230, 120)); snprintf(b, sizeof(b), "x%d", invS.q[p][i]); cv.drawString(b, 252, y + 15); cv.setTextDatum(top_left);
      if (invS.eq[p] == i) { cv.fillCircle(252, y + 5, 3, C(80, 220, 255)); }
    }
    if (!invN) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(C(150, 160, 210)); cv.drawString("Rien ici. Ramasse les objets qui apparaissent !", 134, 120); cv.setTextDatum(top_left); }
    invBtn(266, 80, 46, 60, "", invDecal > 0 ? C(0, 100, 140) : C(30, 34, 60), C(70, 75, 120), false); cv.fillTriangle(289, 94, 277, 118, 301, 118, invDecal > 0 ? C(255, 255, 255) : C(90, 95, 130));
    const bool bas = invDecal + 4 < invN;
    invBtn(266, 144, 46, 60, "", bas ? C(0, 100, 140) : C(30, 34, 60), C(70, 75, 120), false); cv.fillTriangle(289, 190, 277, 166, 301, 166, bas ? C(255, 255, 255) : C(90, 95, 130));
    boutonBas(4, 100, "Retour", C(52, 56, 96)); boutonBas(108, 100, "Amis", C(40, 90, 70)); boutonBas(212, 104, "Pièce", C(90, 60, 110));
  } else if (invEt == 1) {
    const int i = invSel; const InvObj& o = INV_OBJ[p][i];
    cadrePage(o.nom); invIcone(o.cat, i, o.rar, 296, 11, 8);
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(invCoulRar(o.rar)); snprintf(b, sizeof(b), "%s - %s - en stock : %d", INV_CAT[o.cat], INV_RAR[o.rar], invS.q[p][i]); cv.drawString(b, 8, 28);
    cv.setTextColor(C(220, 225, 255)); invTexteUsage(p, i, b, sizeof(b)); cv.drawString(b, 8, 45);
    cv.setTextColor(C(150, 160, 210)); cv.drawString((o.src & INV_PIECE) ? ((o.src & INV_GAGNE) ? "Se ramasse dans la pièce ou se gagne" : "Se ramasse dans la pièce") : "Se gagne en jouant et en vivant", 8, 61);
    if (invS.eq[p] == i) { cv.setTextColor(C(80, 220, 255)); cv.drawString("Prêt pour ton jeu", 200, 28); }
    const bool nm = (o.cat == INV_NOURR), nd = (o.cat == INV_DECOR || o.cat == INV_CADEAU), nj = (o.cat == INV_JEU);
    invBtn(8, 80, 150, 44, "Manger", nm ? C(150, 80, 30) : C(30, 32, 50), nm ? C(255, 230, 120) : C(60, 62, 90), true);
    invBtn(162, 80, 150, 44, "Décorer", nd ? C(100, 60, 150) : C(30, 32, 50), nd ? C(255, 230, 120) : C(60, 62, 90), true);
    invBtn(8, 128, 150, 44, "Offrir", C(150, 50, 100), C(255, 230, 120), true);
    invBtn(162, 128, 150, 44, invS.eq[p] == i ? "Retirer du jeu" : "Pour le jeu", nj ? C(0, 110, 150) : C(30, 32, 50), nj ? C(255, 230, 120) : C(60, 62, 90), true);
    if (invMsg[0]) { cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(middle_center); cv.setTextColor(invMsgCoul); cv.drawString(invMsg, 160, 190); cv.setTextDatum(top_left); }
    boutonBas(4, 100, "Retour", C(52, 56, 96)); boutonBas(108, 100, "Lâcher 1", C(110, 40, 40));
  } else if (invEt == 2) {
    const int i = invSel; const InvObj& o = INV_OBJ[p][i];
    snprintf(b, sizeof(b), "Offrir : %s", o.nom); cadrePage(b);
    int r = 0;
    for (int j = 0; j < NB_PERSOS; j++) {
      if (j == p || !arrive(j)) continue;
      const int y = 30 + r * 56; r++;
      cv.fillRoundRect(8, y, 304, 50, 10, C(30, 34, 72)); cv.drawRoundRect(8, y, 304, 50, 10, invCoulPerso(j)); cv.fillRect(8, y + 8, 6, 34, invCoulPerso(j));
      cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_left); cv.setTextColor(C(255, 255, 255)); cv.drawString(FI[j].nom, 24, y + 15);
      cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); snprintf(b, sizeof(b), "Aime : %s%s", INV_CAT[INV_GOUT[j]], INV_GOUT[j] == o.cat ? "  (double effet !)" : ""); cv.drawString(b, 24, y + 36);
      cv.setTextDatum(middle_right); cv.setTextColor(C(255, 230, 120)); snprintf(b, sizeof(b), "Affection %d", REL[j][p][RL_AFF]); cv.drawString(b, 304, y + 15); cv.setTextDatum(top_left);
    }
    if (!r) { cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextDatum(middle_center); cv.setTextColor(C(150, 160, 210)); cv.drawString("Personne d'autre n'est arrivé.", 160, 110); cv.setTextDatum(top_left); }
    boutonBas(4, 100, "Retour", C(52, 56, 96));
  } else if (invEt == 3) {
    snprintf(b, sizeof(b), "Amis de %s", FI[p].nom); cadrePage(b);
    for (int v = 0; v < 3; v++) {
      const InvVis& d = INV_VIS[p][v]; const int y = 28 + v * 58; const bool vu = (invS.vu[p] >> v) & 1, comp = (invS.comp[p] >> v) & 1;
      cv.fillRoundRect(8, y, 304, 54, 10, C(30, 34, 72)); cv.drawRoundRect(8, y, 304, 54, 10, comp ? C(255, 210, 80) : C(70, 75, 120));
      if (vu) invSpriteVis(p, v, 44, y + 48, 1.5f, 1, millis()); else { cv.setFont(&fonts::lgfxJapanGothic_24); cv.setTextDatum(middle_center); cv.setTextColor(C(90, 95, 130)); cv.drawString("?", 44, y + 27); cv.setTextDatum(top_left); }
      cv.setFont(&fonts::lgfxJapanGothic_16); cv.setTextColor(vu ? C(255, 255, 255) : C(120, 125, 150)); cv.drawString(vu ? d.nom : "Visiteur inconnu", 84, y + 6);
      cv.setFont(&fonts::lgfxJapanGothic_12);
      if (comp) { cv.setTextColor(C(255, 210, 80)); cv.drawString("Compagnon : il vit dans la pièce", 84, y + 30); }
      else if (!vu) { cv.setTextColor(C(120, 125, 150)); cv.drawString(d.rar == 3 ? "Très rare. Pas encore vu." : "Pas encore vu. Patience.", 84, y + 30); }
      else if (d.adopt) { cv.setTextColor(C(120, 235, 140)); snprintf(b, sizeof(b), "Peut rester : confiance %d / 3", min(3, (int)invS.ami[p][v])); cv.drawString(b, 84, y + 30); }
      else { cv.setTextColor(C(150, 160, 210)); cv.drawString("Passe en coup de vent (rare)", 84, y + 30); }
    }
    boutonBas(4, 100, "Retour", C(52, 56, 96));
  } else {
    snprintf(b, sizeof(b), "Décor de %s", FI[p].nom); cadrePage(b);
    for (int s = 0; s < 3; s++) {
      const int x = 8 + s * 104, i = invS.dec[p][s];
      cv.fillRoundRect(x, 30, 98, 120, 10, C(30, 34, 72)); cv.drawRoundRect(x, 30, 98, 120, 10, i < INV_N ? invCoulRar(INV_OBJ[p][i].rar) : C(70, 75, 120));
      cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextDatum(top_center);
      if (i < INV_N) { invIcone(INV_OBJ[p][i].cat, i, INV_OBJ[p][i].rar, x + 49, 66, 18); cv.setTextColor(invCoulRar(INV_OBJ[p][i].rar)); cv.drawString(INV_OBJ[p][i].nom, x + 49, 98); cv.setTextColor(C(150, 160, 210)); cv.drawString("Toucher : reprendre", x + 49, 124); }
      else { cv.setTextColor(C(120, 125, 150)); cv.drawString("Place libre", x + 49, 80); }
      cv.setTextDatum(top_left);
    }
    cv.setFont(&fonts::lgfxJapanGothic_12); cv.setTextColor(C(150, 160, 210)); cv.drawString("Les objets posés se voient sur le mur de la pièce.", 8, 160);
    if (invMsg[0]) { cv.setTextDatum(middle_center); cv.setTextColor(invMsgCoul); cv.drawString(invMsg, 160, 186); cv.setTextDatum(top_left); }
    boutonBas(4, 100, "Retour", C(52, 56, 96));
  }
  pousser();
}

// actions du détail d'un objet
static void invApresUtilisation(int p, int i) { if (invS.q[p][i] == 0) { if (invS.eq[p] == i) invS.eq[p] = 255; invEt = 0; } }
static void invManger(int p, int i) {
  const InvObj& o = INV_OBJ[p][i];
  if (phase() == OEUF) { invMsgDire("Il n'est pas encore né !", C(255, 160, 120)); bip(300, 60); return; }
  invS.q[p][i]--; invMarquer(); P.faim = max(0.0f, P.faim - invEffetFaim(o.rar)); P.joie = min(100.0f, P.joie + 3 + o.rar * 3);
  attitude(CONTENT, 3000); finRepas = millis() + 4500; jouer(S_MANGER);
  char b[72]; snprintf(b, sizeof(b), "%s : %s", FI[p].nom, INV_MANGE[p]); invMsgDire(b, invCoulPerso(p)); invApresUtilisation(p, i);
}
static void invDecorer(int p, int i) {
  int s = -1; for (int k = 0; k < 3; k++) if (invS.dec[p][k] >= INV_N) { s = k; break; }
  if (s < 0) s = invS.res[p] % 3;      // toutes les places sont prises : on remplace la plus ancienne, qui retourne dans le sac
  invS.res[p] = (uint8_t)((s + 1) % 3);
  invS.q[p][i]--; const int ancien = invS.dec[p][s]; invS.dec[p][s] = (uint8_t)i; if (ancien < INV_N) invAjouter(p, ancien);
  invMarquer(); invMsgDire(ancien < INV_N ? "Posé. L'ancien retourne dans le sac." : "Posé dans la pièce !", C(120, 235, 140)); bip(1000, 40);
  if (p == 0 && i == 20) dire("Un seau ? Enfin... Pff, merci.", 4000);
  invApresUtilisation(p, i);
}
static void invOffrirA(int p, int i, int b) {
  const InvObj& o = INV_OBJ[p][i];
  int g = 3 + o.rar * 4 + (o.cat == INV_CADEAU ? 3 : 0); if (INV_GOUT[b] == o.cat) g *= 2; g = min(g, 28);
  relAjouter(b, p, RL_AFF, g); relAjouter(p, b, RL_AFF, 1);
  if (REL[b][p][RL_PEUR] > 0) relAjouter(b, p, RL_PEUR, -(g / 2 + 1));
  if (REL[b][p][RL_RIV] > 0) relAjouter(b, p, RL_RIV, -(g / 3));
  if (REL[b][p][RL_AMOUR] > 0) relAjouter(b, p, RL_AMOUR, g / 3 + 1);
  PSL[b].joie = min(100.0f, PSL[b].joie + g / 2 + 2);
  invS.q[p][i]--; invMarquer();
  noterJournal(p, String(o.nom) + " offert à " + FI[b].nom);
  char t[72]; snprintf(t, sizeof(t), "%s : %s", FI[b].nom, INV_MERCI[b]); invMsgDire(t, invCoulPerso(b));
  bip(1100, 50); if (!veille) jouer(S_RIRE);
  invEt = (invS.q[p][i] > 0) ? 1 : 0; invApresUtilisation(p, i);
}
void invToucherPage(const m5::touch_detail_t& t) {
  if (!t.wasPressed()) return;
  const int x = t.x, y = t.y, p = R.perso; if (p < 0 || p >= NB_PERSOS) { page = 0; return; }
  if (y >= 206) {
    if (x < 104) { if (invEt == 0 || invEt >= 3) page = 0; else invEt = (invEt == 2) ? 1 : 0; invMsg[0] = 0; bip(700, 40); return; }
    if (invEt == 0 && x < 208) { invEt = 3; bip(800, 40); return; }
    if (invEt == 0 && x >= 212) { invEt = 4; invMsg[0] = 0; bip(800, 40); return; }
    if (invEt == 1 && x >= 108 && x < 208) {
      invS.q[p][invSel]--; invMarquer(); invMsgDire("Lâché : il retourne dans la nature.", C(255, 190, 140)); bip(500, 40); invApresUtilisation(p, invSel); return;
    }
    return;
  }
  if (invEt == 0) {
    if (y >= 48 && y < 76) { const int f = constrain((x - 8) / 61, 0, 4); if (f != invFiltre) { invFiltre = f; invDecal = 0; bip(800, 20); } return; }
    if (x >= 266) { if (y >= 80 && y < 140) invDecal = max(0, invDecal - 4); else if (y >= 144) { if (invDecal + 4 < invN) invDecal += 4; } bip(800, 20); return; }
    if (y >= 80 && y < 204) { const int k = invDecal + (y - 80) / 31; if (k < invN) { invSel = invListe[k]; invEt = 1; invMsg[0] = 0; bip(900, 30); } }
  } else if (invEt == 1) {
    const InvObj& o = INV_OBJ[p][invSel];
    if (y >= 80 && y < 124) {
      if (x < 160) { if (o.cat == INV_NOURR) invManger(p, invSel); else { invMsgDire("Ça ne se mange pas !", C(255, 160, 120)); bip(300, 60); } }
      else { if (o.cat == INV_DECOR || o.cat == INV_CADEAU) invDecorer(p, invSel); else { invMsgDire("Pas un objet de décor.", C(255, 160, 120)); bip(300, 60); } }
    } else if (y >= 128 && y < 172) {
      if (x < 160) { invEt = 2; bip(900, 30); }
      else if (o.cat == INV_JEU) {
        if (invS.eq[p] == invSel) { invS.eq[p] = 255; invMsgDire("Retiré de ton jeu.", C(255, 230, 120)); } else { invS.eq[p] = (uint8_t)invSel; invMsgDire("Prêt ! Il sera utilisé au prochain jeu.", C(80, 220, 255)); }
        invMarquer(); bip(1000, 40);
      } else { invMsgDire("Réservé aux objets de jeu.", C(255, 160, 120)); bip(300, 60); }
    }
  } else if (invEt == 2) {
    int r = 0; for (int j = 0; j < NB_PERSOS; j++) { if (j == p || !arrive(j)) continue; const int yy = 30 + r * 56; r++; if (y >= yy && y < yy + 50) { invOffrirA(p, invSel, j); return; } }
  } else if (invEt == 4) {
    if (y >= 30 && y < 150) {
      const int s = constrain((x - 8) / 104, 0, 2), i = invS.dec[p][s];
      if (i < INV_N) { if (invAjouter(p, i)) { invS.dec[p][s] = 255; invMarquer(); invMsgDire("Rangé dans le sac.", C(120, 235, 140)); bip(800, 30); } else { invMsgDire("Sac plein !", C(255, 110, 100)); bip(300, 60); } }
    }
  }
}

// ---------- test par réseau : /api/inv (lecture) ; ?visiteur=0..2, ?objet=1, ?donner=N&nb=K, ?perso=P ----------
String invApi() {
  int p = serveur.hasArg("perso") ? constrain(serveur.arg("perso").toInt(), 0, NB_PERSOS - 1) : R.perso;
  if (serveur.hasArg("donner")) { const int n = max(1, (int)serveur.arg("nb").toInt()); invAjouter(p, constrain(serveur.arg("donner").toInt(), 0, INV_N - 1), n); }
  if (serveur.hasArg("objet")) invApparaitre();
  if (serveur.hasArg("visiteur") && p == R.perso) { if (invV.v >= 0) invVisiteurFin(); invVisiteurLancer(constrain(serveur.arg("visiteur").toInt(), 0, 2)); }
  JsonDocument d; d["perso"] = p; d["nom"] = FI[p].nom; d["capacite"] = INV_CAP[p]; d["total"] = invTotal(p); d["compagnons"] = invS.comp[p]; d["vus"] = invS.vu[p];
  d["visiteur"] = (invV.v >= 0 && invV.perso == p) ? INV_VIS[p][invV.v].nom : ""; d["objetsAuSol"] = (int)invApp[0].on + (int)invApp[1].on; d["pluie"] = invPluie(); d["nuit"] = invNuit(); d["page"] = page;
  JsonArray q = d["stock"].to<JsonArray>(); for (int i = 0; i < INV_N; i++) q.add(invS.q[p][i]);
  JsonArray dc = d["decor"].to<JsonArray>(); for (int s = 0; s < 3; s++) dc.add(invS.dec[p][s]);
  JsonArray am = d["amitie"].to<JsonArray>(); for (int v = 0; v < 3; v++) am.add(invS.ami[p][v]);
  String out; serializeJson(d, out); return out;
}
