import { ecrire, lire } from "./util";
export type Reglages = {
  voix: { nom: string; hauteur: number; vitesse: number };
  annonces: boolean; // l'appli dit à voix haute les actions importantes
  liaison: "auto" | "bluetooth" | "core2";
  adresseCore2: string; // adresse du Core2 (IP), à saisir ; vide = on essaie seulement core2-francais.local
  ecran: { id: string; nom: string } | null; // écran mémorisé
  luminosite: number; couleur: string; taille: 1 | 2; vitesseTexte: 2 | 4 | 6;
  reconnexion: boolean;
};
export const DEFAUT: Reglages = { voix: { nom: "", hauteur: 1, vitesse: 1 }, annonces: true, liaison: "auto", adresseCore2: "", ecran: null, luminosite: 60, couleur: "#ff3030", taille: 1, vitesseTexte: 4, reconnexion: true };
let courant: Reglages = { ...DEFAUT, ...lire<Partial<Reglages>>("reglages", {}) };
courant.voix = { ...DEFAUT.voix, ...courant.voix };
export const reglages = () => courant;
export function modifier(p: Partial<Reglages>) { courant = { ...courant, ...p }; ecrire("reglages", courant); }
