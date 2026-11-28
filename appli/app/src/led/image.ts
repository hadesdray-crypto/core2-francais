// Fabrication des images 32×32 (texte, horloge, animations) et petits outils. Sans DOM : testable seul.
import { GLYPHES } from "./police";
import { L, type Rgb } from "./png";
export const nouvelleImage = (): Rgb => new Uint8ClampedArray(L * L * 3);
export type Couleur = [number, number, number];
export const hexVersRgb = (h: string): Couleur => { const m = /^#?([0-9a-f]{6})$/i.exec(h.trim()); const n = m ? parseInt(m[1], 16) : 0xffffff; return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; };
export const rgbVersHex = (c: Couleur) => "#" + c.map((x) => Math.round(x).toString(16).padStart(2, "0")).join("");
export function pixel(img: Rgb, x: number, y: number, c: Couleur) { if (x < 0 || y < 0 || x >= L || y >= L) return; const i = (y * L + x) * 3; img[i] = c[0]; img[i + 1] = c[1]; img[i + 2] = c[2]; }
export function lirePixel(img: Rgb, x: number, y: number): Couleur { const i = (y * L + x) * 3; return [img[i], img[i + 1], img[i + 2]]; }
export const identiques = (a: Rgb | null, b: Rgb | null) => { if (!a || !b || a.length !== b.length) return false; for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) return false; return true; };
/** L'écran n'allume pas les couleurs trop sombres : tout pixel allumé est ramené à au moins 20 % de luminosité. Le noir reste éteint. */
export function eclaircirSombres(img: Rgb): Rgb {
  const o = new Uint8ClampedArray(img);
  for (let i = 0; i < o.length; i += 3) {
    const m = Math.max(o[i], o[i + 1], o[i + 2]);
    if (m > 0 && m < 51) { const k = 51 / m; o[i] = o[i] * k; o[i + 1] = o[i + 1] * k; o[i + 2] = o[i + 2] * k; }
  }
  return o;
}
/** Hache pour comparer vite deux images. */
export function empreinte(img: Rgb): string { let a = 2166136261; for (let i = 0; i < img.length; i++) { a ^= img[i]; a = Math.imul(a, 16777619) >>> 0; } return a.toString(16) + ":" + img.length; }

// ------------------------------------------------------------------ texte
const PLIS: Record<string, string> = { À: "A", Â: "A", Ä: "A", Á: "A", Ã: "A", É: "E", È: "E", Ê: "E", Ë: "E", Î: "I", Ï: "I", Í: "I", Ô: "O", Ö: "O", Ó: "O", Ù: "U", Û: "U", Ü: "U", Ú: "U", Ç: "C", Ñ: "N", "’": "'", "«": '"', "»": '"', "…": "." };
export function glyphe(ch: string): string[] {
  let c = ch.toUpperCase(); if (PLIS[c]) c = PLIS[c];
  return GLYPHES[c] ?? GLYPHES["?"];
}
export function largeurTexte(t: string): number { return t.length ? [...t].reduce((s, c) => s + glyphe(c)[0].length, 0) + (t.length - 1) : 0; }
/** Dessine un texte avec la police 7 pixels, agrandie `e` fois. Retourne x après le texte. */
export function dessinerTexte(img: Rgb, t: string, x: number, y: number, c: Couleur, e = 1): number {
  for (const ch of [...t]) {
    const g = glyphe(ch);
    g.forEach((row, ry) => { for (let rx = 0; rx < row.length; rx++) if (row[rx] === "#") for (let dy = 0; dy < e; dy++) for (let dx = 0; dx < e; dx++) pixel(img, x + rx * e + dx, y + ry * e + dy, c); });
    x += (g[0].length + 1) * e;
  }
  return x;
}
/** Coupe en lignes qui tiennent dans la largeur (mots entiers, ou lettres si un mot est trop long). */
export function coupure(t: string, e: number, largeur = L): string[] {
  const w = (s: string) => largeurTexte(s) * e, res: string[] = [];
  let ligne = "";
  const pousser = () => { if (ligne) res.push(ligne); ligne = ""; };
  for (const mot of t.replace(/\s+/g, " ").trim().split(" ")) {
    if (!mot) continue;
    const essai = ligne ? ligne + " " + mot : mot;
    if (w(essai) <= largeur) { ligne = essai; continue; }
    pousser();
    if (w(mot) <= largeur) { ligne = mot; continue; }
    for (const ch of [...mot]) { if (w(ligne + ch) > largeur) pousser(); ligne += ch; }
  }
  pousser(); return res;
}
/** Texte fixe : centré, plusieurs lignes si besoin. `trop` = vrai si tout ne tient pas. */
export function texteFixe(t: string, c: Couleur, e: 1 | 2): { image: Rgb; trop: boolean } {
  const img = nouvelleImage(), lignes = coupure(t, e), h = 7 * e, esp = e + 1;
  const max = Math.max(1, Math.floor((L + esp) / (h + esp))), vues = lignes.slice(0, max);
  const total = vues.length * h + (vues.length - 1) * esp; let y = Math.floor((L - total) / 2);
  for (const l of vues) { dessinerTexte(img, l, Math.floor((L - largeurTexte(l) * e) / 2), y, c, e); y += h + esp; }
  return { image: img, trop: lignes.length > max };
}
/** Bandeau défilant : image de la fenêtre n°`etape`, `pas` pixels par image. Retourne aussi le nombre d'étapes d'un tour. */
export function texteDefilant(t: string, c: Couleur, e: 1 | 2, etape: number, pas: number): { image: Rgb; etapes: number } {
  const lt = largeurTexte(t) * e, total = lt + L, etapes = Math.max(1, Math.ceil(total / pas));
  const img = nouvelleImage(); dessinerTexte(img, t, L - (etape % etapes) * pas, Math.floor((L - 7 * e) / 2), c, e);
  return { image: img, etapes };
}
// ------------------------------------------------------------------ horloge
export function imageHorloge(d: Date, c: Couleur): Rgb {
  const img = nouvelleImage(), hh = String(d.getHours()).padStart(2, "0"), mm = String(d.getMinutes()).padStart(2, "0");
  dessinerTexte(img, hh, Math.floor((L - largeurTexte(hh) * 2) / 2), 1, c, 2);
  dessinerTexte(img, mm, Math.floor((L - largeurTexte(mm) * 2) / 2), 17, c, 2);
  for (let x = 12; x < 20; x++) pixel(img, x, 15, [c[0] >> 1, c[1] >> 1, c[2] >> 1]);
  return img;
}
// ------------------------------------------------------------------ dessin
export function remplir(img: Rgb, x: number, y: number, c: Couleur) {
  const cible = lirePixel(img, x, y); if (cible[0] === c[0] && cible[1] === c[1] && cible[2] === c[2]) return;
  const egal = (p: Couleur) => p[0] === cible[0] && p[1] === cible[1] && p[2] === cible[2];
  const pile = [[x, y]];
  while (pile.length) { const [px, py] = pile.pop()!; if (px < 0 || py < 0 || px >= L || py >= L || !egal(lirePixel(img, px, py))) continue; pixel(img, px, py, c); pile.push([px + 1, py], [px - 1, py], [px, py + 1], [px, py - 1]); }
}
export function versBase64(img: Rgb): string { let s = ""; for (let i = 0; i < img.length; i++) s += String.fromCharCode(img[i]); return btoa(s); }
export function depuisBase64(b: string): Rgb { const s = atob(b), r = nouvelleImage(); for (let i = 0; i < Math.min(s.length, r.length); i++) r[i] = s.charCodeAt(i); return r; }
