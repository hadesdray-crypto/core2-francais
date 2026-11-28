/* eslint-disable @typescript-eslint/no-explicit-any */
// Animations pixel incluses : chacune fabrique l'image n°`n` (2 images par seconde au plus). Sans DOM.
import { L, type Rgb } from "./png";
import { nouvelleImage, pixel, type Couleur } from "./image";
export type Animation = { id: string; titre: string; resume: string; image: (n: number, etat: Record<string, any>) => Rgb };
const hsv = (h: number, s: number, v: number): Couleur => {
  const i = Math.floor(h * 6) % 6, f = h * 6 - Math.floor(h * 6), p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
  const [r, g, b] = [[v, t, p], [q, v, p], [p, v, t], [p, q, v], [t, p, v], [v, p, q]][i]; return [r * 255, g * 255, b * 255];
};
/** Petit hasard à graine : même suite à chaque lancement, pas de dépendance au temps. */
function hasard(graine: number) { let s = graine >>> 0 || 1; return () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return s / 4294967296; }; }
const alea = hasard(12345);

const FEU: Animation = { id: "feu", titre: "Feu", resume: "Des flammes qui montent.", image(n, e) {
  const img = nouvelleImage(), chaleur = (e.chaleur ??= new Array(L * L).fill(0));
  for (let x = 0; x < L; x++) chaleur[(L - 1) * L + x] = 150 + alea() * 105;
  for (let y = 0; y < L - 1; y++) for (let x = 0; x < L; x++) {
    const a = chaleur[((y + 1) % L) * L + ((x - 1 + L) % L)] + chaleur[((y + 1) % L) * L + x] + chaleur[((y + 1) % L) * L + ((x + 1) % L)] + chaleur[((y + 2) % L) * L + x];
    chaleur[y * L + x] = Math.max(0, a / 4.08 - (alea() * 6));
  }
  for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) {
    const v = Math.min(1, chaleur[y * L + x] / 200);
    if (v > 0.08) pixel(img, x, y, [255 * Math.min(1, v * 1.4), 200 * Math.max(0, v - 0.3) * 1.4, 40 * Math.max(0, v - 0.75) * 4]);
  }
  void n; return img;
} };

const CŒUR: Animation = { id: "coeur", titre: "Coeur qui bat", resume: "Un coeur rouge qui bat.", image(n) {
  const img = nouvelleImage(), t = n % 6, u = [8, 9.2, 10.4, 9.2, 8, 7.6][t];
  for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) {
    const dx = (x - 15.5) / u, dy = -(y - 17) / u, f = Math.pow(dx * dx + dy * dy - 1, 3) - dx * dx * dy * dy * dy;
    if (f <= 0) pixel(img, x, y, [255, 40 + (t === 2 ? 70 : 0), 70]);
  }
  return img;
} };

const PLUIE: Animation = { id: "pluie", titre: "Pluie", resume: "Des gouttes qui tombent.", image(n, e) {
  const img = nouvelleImage(), g = (e.gouttes ??= Array.from({ length: 14 }, () => [Math.floor(alea() * L), Math.floor(alea() * L), 2 + Math.floor(alea() * 3)]));
  for (const d of g) { d[1] = (d[1] + d[2]) % L; if (d[1] < 2) d[0] = Math.floor(alea() * L); pixel(img, d[0], d[1], [120, 180, 255]); pixel(img, d[0], d[1] - 1, [50, 90, 200]); pixel(img, d[0], d[1] - 2, [30, 60, 150]); }
  for (let x = 0; x < L; x++) pixel(img, x, L - 1, [20 + ((x + n) % 4 === 0 ? 40 : 0), 70, 150]);
  return img;
} };

const VAGUE: Animation = { id: "vague", titre: "Vague", resume: "Des vagues bleues.", image(n) {
  const img = nouvelleImage();
  for (let x = 0; x < L; x++) { const h = 16 + Math.sin((x + n * 3) / 3.2) * 4 + Math.sin((x - n * 2) / 5.5) * 2.5; for (let y = Math.floor(h); y < L; y++) { const p = (y - h) / 12; pixel(img, x, y, y - Math.floor(h) < 1 ? [220, 240, 255] : [20 + 30 * (1 - Math.min(1, p)), 90 + 70 * (1 - Math.min(1, p)), 230 - 80 * Math.min(1, p)]); } }
  return img;
} };

const ETOILES: Animation = { id: "etoiles", titre: "Étoiles", resume: "Un ciel qui scintille.", image(n, e) {
  const img = nouvelleImage(), s = (e.etoiles ??= Array.from({ length: 22 }, () => [Math.floor(alea() * L), Math.floor(alea() * L), Math.floor(alea() * 8)]));
  for (const t of s) { const v = ((n + t[2]) % 8) / 7, k = v < 0.5 ? v * 2 : 2 - v * 2; pixel(img, t[0], t[1], [90 + 165 * k, 90 + 165 * k, 120 + 135 * k]); }
  return img;
} };

const ARC: Animation = { id: "arc", titre: "Arc-en-ciel", resume: "Des couleurs qui défilent.", image(n) {
  const img = nouvelleImage(); for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) pixel(img, x, y, hsv(((x + y) / 64 + n / 16) % 1, 1, 1)); return img;
} };

export const ANIMATIONS: Animation[] = [FEU, CŒUR, PLUIE, VAGUE, ETOILES, ARC];
