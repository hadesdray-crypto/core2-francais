import { ecrire, lire } from "./util";
export type Reglages = {
  voix: { nom: string; hauteur: number; vitesse: number };
  annonces: boolean; // l'appli dit à voix haute les actions importantes
  liaison: "auto" | "bluetooth" | "core2";
  adresseCore2: string; // adresse du Core2 (IP), à saisir ; vide = on essaie seulement core2-francais.local
  core2Ip: string; // dernière adresse où le Core2 a été trouvé (retenue toute seule)
  ecran: { id: string; nom: string } | null; // écran mémorisé
  luminosite: number; couleur: string; taille: 1 | 2; vitesseTexte: 2 | 4 | 6;
  reconnexion: boolean;
  secoursDirect: boolean; // secours caché : Bluetooth direct seulement si le Core2 est introuvable (jamais par défaut)
  // lettrages (Texte et Horloge)
  police: string; policeHorloge: string; esp: number; effet: "aucun" | "ombre" | "contour"; couleur2: string; disposition: "deux" | "une";
};
export const DEFAUT: Reglages = { voix: { nom: "", hauteur: 1, vitesse: 1 }, annonces: true, liaison: "auto", adresseCore2: "", core2Ip: "", ecran: null, luminosite: 60, couleur: "#ff3030", taille: 1, vitesseTexte: 4, reconnexion: true, secoursDirect: false, police: "classique", policeHorloge: "gros", esp: 1, effet: "aucun", couleur2: "#2090ff", disposition: "deux" };
let courant: Reglages = { ...DEFAUT, ...lire<Partial<Reglages>>("reglages", {}) };
courant.voix = { ...DEFAUT.voix, ...courant.voix };
export const reglages = () => courant;
export function modifier(p: Partial<Reglages>) { courant = { ...courant, ...p }; ecrire("reglages", courant); }
