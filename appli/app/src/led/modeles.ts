// Modèles de départ du Dessin : petits dessins 16×16 faits à la main (pixel art original), agrandis 2 fois en 32×32. Sans DOM.
import { L, type Rgb } from "./png";
import { nouvelleImage, pixel, type Couleur } from "./image";
const TEINTES: Record<string, Couleur> = { r: [255, 32, 32], w: [255, 255, 255], b: [0, 160, 255], o: [255, 128, 0], y: [255, 224, 0], g: [150, 150, 150], p: [255, 120, 160], k: [0, 0, 0], e: [60, 230, 60], l: [255, 200, 120], n: [255, 150, 30] };
export type Modele = { id: string; titre: string; lignes: string[] };
export const MODELES: Modele[] = [
  { id: "coeur", titre: "Cœur", lignes: [
    "................", "................", "..rrrr....rrrr..", ".rrrrrr..rrrrrr.", ".rrwwrr.rrrrrrr.", "rrrwrrrrrrrrrrrr", "rrrrrrrrrrrrrrrr", "rrrrrrrrrrrrrrrr",
    ".rrrrrrrrrrrrrr.", "..rrrrrrrrrrrr..", "...rrrrrrrrrr...", "....rrrrrrrr....", ".....rrrrrr.....", "......rrrr......", ".......rr.......", "................"] },
  { id: "smiley", titre: "Smiley", lignes: [
    ".....oooooo.....", "...oooyyyyooo...", "..ooyyyyyyyyoo..", ".oyyyyyyyyyyyyo.", ".oyyykyyyykyyyo.", "oyyyykyyyykyyyyo", "oyyyykyyyykyyyyo", "oyyyyyyyyyyyyyyo",
    "oyykyyyyyyyykyyo", "oyyykyyyyyykyyyo", ".oyyykkkkkkyyyo.", ".oyyyykkkkyyyyo.", "..ooyyyyyyyyoo..", "...oooyyyyooo...", ".....oooooo.....", "................"] },
  { id: "etoile", titre: "Étoile", lignes: [
    ".......yy.......", ".......yy.......", "......yyyy......", "......yyyy......", "yyyyyyyyyyyyyyyy", ".yyyyyyyyyyyyyy.", "..yyyyyyyyyyyy..", "...yyyyyyyyyy...",
    "....yyyyyyyy....", "....yyyyyyyy....", "...yyyyyyyyyy...", "...yyyy..yyyy...", "..yyyy....yyyy..", "..yyy......yyy..", ".yy..........yy.", "................"] },
  { id: "chat", titre: "Chat", lignes: [
    "................", ".gg..........gg.", ".gpg........gpg.", ".gppg......gppg.", ".gggggggggggggg.", "gggggggggggggggg", "ggeeggggggggeegg", "ggekgggggggggekg",
    "ggggggppppgggggg", "ggggggpkkpgggggg", "wgggggggggggggww", "gwwgggkggkgggwwg", "wgggggkkkkggggww", ".gggggggggggggg.", "..gggggggggggg..", "................"] },
  { id: "fusee", titre: "Fusée", lignes: [
    ".......rr.......", "......rrrr......", ".....wwwwww.....", ".....wwwwww.....", ".....wwbbww.....", ".....wwbbww.....", ".....wwwwww.....", "....rwwwwwwr....",
    "...rrwwwwwwrr...", "..rrrwwwwwwrrr..", "..rr.wwwwww.rr..", ".....rrrrrr.....", "......oooo......", "......oyyo......", ".......yy.......", ".......y........"] },
];
/** Dessine un modèle en 32×32 (chaque point du modèle devient un carré de 2×2). */
export function imageModele(m: Modele): Rgb {
  const img = nouvelleImage();
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) { const c = TEINTES[(m.lignes[y] ?? "")[x] ?? "."]; if (c) for (let j = 0; j < 2; j++) for (let i = 0; i < 2; i++) pixel(img, x * 2 + i, y * 2 + j, c); }
  void L; return img;
}
