#pragma once
// habitat.h : la palette de chaque pièce (3.1.48, avec Nano le 4e personnage).
// Chaque personnage a sa pièce : 0 Ville néon (Bulle), 1 Laboratoire (Savant fou), 2 Atelier forge (Enclume), 3 Chambre de confinement (Nano).
// Le choix manuel de l'habitat dans « Perso » reste possible (réglage « Auto » = la pièce du personnage).
#include <M5Unified.h>

uint16_t C(uint8_t r, uint8_t g, uint8_t b);      // défini dans le programme principal

#define NB_HABITATS 4
static const char* NOMS_HABITAT[NB_HABITATS] = {"Ville néon", "Laboratoire", "Atelier forge", "Confinement"};
static const uint8_t HAB_PERSO[4] = {0, 2, 1, 3};      // pièce de chaque personnage : Bulle, Enclume, Savant, Nano

// mélange de deux couleurs 565 : k = 0 donne a, k = 256 donne b
static inline uint16_t mel565(uint16_t a, uint16_t b, int k) {
  if (k < 0) k = 0;
  if (k > 256) k = 256;
  const int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31, br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar * (256 - k) + br * k) >> 8) << 11) | (((ag * (256 - k) + bg * k) >> 8) << 5) | ((ab * (256 - k) + bb * k) >> 8));
}

struct HabPal {
  uint16_t mur, murCote, sol, grille, arete, fond;          // plafond/fond, murs de côté, sol, lignes du sol, arêtes, mur du fond
  uint16_t litF, litB, gamF, gamB;                           // lit : remplissage, bordure ; gamelle : remplissage, bordure
  uint16_t balle, caisseF, caisseT, caisseB, caisseX;        // la balle, et la caisse (face, dessus, bordure, croix)
};

// jour : true = la lumière du jour entre ; false = la nuit (les pièces autres que la ville néon s'assombrissent)
static inline HabPal habPal(int hab, bool jour) {
  HabPal p;
  switch (hab) {
    case 1:      // laboratoire : carrelage clair, verre, vert fluo
      p.mur = C(30, 40, 46); p.murCote = C(38, 50, 56); p.sol = C(40, 46, 52); p.grille = C(80, 100, 110); p.arete = C(255, 40, 170); p.fond = C(200, 215, 210);
      p.litF = C(70, 150, 135); p.litB = C(220, 235, 230); p.gamF = C(40, 90, 70); p.gamB = C(120, 255, 170);
      p.balle = C(80, 255, 140); p.caisseF = C(190, 198, 205); p.caisseT = C(232, 238, 244); p.caisseB = C(60, 160, 120); p.caisseX = C(60, 160, 120); break;
    case 2:      // atelier forge : briques, pierre, braise
      p.mur = C(36, 20, 16); p.murCote = C(48, 26, 20); p.sol = C(40, 30, 26); p.grille = C(90, 60, 40); p.arete = C(255, 140, 40); p.fond = C(110, 50, 36);
      p.litF = C(150, 112, 52); p.litB = C(225, 175, 80); p.gamF = C(34, 26, 24); p.gamB = C(255, 140, 40);
      p.balle = C(150, 152, 165); p.caisseF = C(110, 70, 36); p.caisseT = C(150, 100, 55); p.caisseB = C(255, 140, 40); p.caisseX = C(70, 40, 20); break;
    case 3:      // chambre de confinement : acier sombre, joints lumineux cyan
      p.mur = C(14, 26, 34); p.murCote = C(20, 36, 46); p.sol = C(18, 32, 40); p.grille = C(0, 110, 130); p.arete = C(0, 230, 255); p.fond = C(18, 34, 42);
      p.litF = C(14, 40, 52); p.litB = C(0, 230, 255); p.gamF = C(20, 50, 62); p.gamB = C(120, 255, 230);
      p.balle = C(120, 255, 230); p.caisseF = C(30, 60, 72); p.caisseT = C(60, 100, 116); p.caisseB = C(0, 230, 255); p.caisseX = C(0, 150, 180); break;
    default:     // ville néon (comme avant)
      p.mur = C(14, 12, 34); p.murCote = C(18, 14, 44); p.sol = C(22, 16, 46); p.grille = C(70, 30, 120); p.arete = C(255, 40, 170); p.fond = C(14, 12, 34);
      p.litF = C(36, 28, 76); p.litB = C(255, 40, 170); p.gamF = C(30, 28, 60); p.gamB = C(0, 230, 255);
      p.balle = C(0, 200, 255); p.caisseF = C(70, 40, 120); p.caisseT = C(120, 80, 170); p.caisseB = C(255, 40, 170); p.caisseX = C(255, 40, 170); break;
  }
  if (!jour && hab != 0) {      // la nuit : la pièce s'assombrit (la ville néon est déjà sombre)
    p.mur = mel565(p.mur, 0, 70); p.murCote = mel565(p.murCote, 0, 70); p.sol = mel565(p.sol, 0, 70); p.grille = mel565(p.grille, 0, 40); p.fond = mel565(p.fond, 0, 90);
  }
  return p;
}
