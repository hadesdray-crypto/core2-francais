// Convertisseur LED : transforme une photo en image lisible sur 32×32 points (l'écran n'allume pas les pixels très sombres). Sans DOM.
import { quantifier } from "./gif";
import { L, type Rgb } from "./png";
export type StyleId = "auto" | "pixel" | "contours" | "silhouette" | "vives" | "retro" | "nb" | "popquatre" | "popplein" | "negatif" | "mosaique" | "thermique" | "ombre";
export const STYLES: { id: StyleId; titre: string; resume: string }[] = [
  { id: "auto", titre: "Automatique", resume: "Le plus lisible : sujet cadré, contraste, couleurs et contours renforcés." },
  { id: "pixel", titre: "Pixel art", resume: "16 couleurs, aplats nets et contour sombre." },
  { id: "contours", titre: "Contours", resume: "Traits lumineux sur fond noir, façon néon." },
  { id: "silhouette", titre: "Silhouette", resume: "Le sujet en une couleur vive sur fond noir." },
  { id: "vives", titre: "Couleurs vives", resume: "Des couleurs très saturées." },
  { id: "retro", titre: "Rétro", resume: "8 couleurs, comme une vieille console." },
  { id: "nb", titre: "Noir et blanc tramé", resume: "Noir et blanc avec des points de trame." },
  { id: "popquatre", titre: "Pop art 4 cases", resume: "Quatre cases, quatre combinaisons de couleurs vives." },
  { id: "popplein", titre: "Pop art plein", resume: "Une grande image à 4 tons. « Autres couleurs » change les couleurs." },
  { id: "negatif", titre: "Négatif néon", resume: "Les clairs deviennent noirs, les sombres brillent." },
  { id: "mosaique", titre: "Mosaïque", resume: "Gros blocs de 2 points aux couleurs franches." },
  { id: "thermique", titre: "Thermique", resume: "Comme une caméra thermique : bleu, rouge, jaune, blanc." },
  { id: "ombre", titre: "Ombre portée", resume: "Le sujet avec une ombre colorée décalée." },
];
export type Reglage = { lum: number; con: number; sat: number }; // -100 à 100
export const REGLAGE_DEFAUT: Reglage = { lum: 0, con: 0, sat: 0 };
export const SEUIL = 51; // en dessous (20 %), l'écran n'allume pas
type Couleur = [number, number, number];
type F = Float32Array; // triplets 0..255
const cl = (v: number, a = 0, b = 255) => (v < a ? a : v > b ? b : v);
const lum = (r: number, g: number, b: number) => 0.299 * r + 0.587 * g + 0.114 * b;
export function rgbVersHsv(r: number, g: number, b: number): [number, number, number] {
  r /= 255; g /= 255; b /= 255; const mx = Math.max(r, g, b), mn = Math.min(r, g, b), d = mx - mn; let h = 0;
  if (d > 0) { if (mx === r) h = ((g - b) / d + 6) % 6; else if (mx === g) h = (b - r) / d + 2; else h = (r - g) / d + 4; h /= 6; }
  return [h, mx === 0 ? 0 : d / mx, mx];
}
export function hsvVersRgb(h: number, s: number, v: number): Couleur {
  h = ((h % 1) + 1) % 1; const i = Math.floor(h * 6), f = h * 6 - i, p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
  const [r, g, b] = [[v, t, p], [q, v, p], [p, v, t], [p, q, v], [t, p, v], [v, p, q]][i % 6]; return [r * 255, g * 255, b * 255];
}
/** Moyenne par zones : image RGBA w×h -> n×n points RVB. */
export function reduire(rgba: ArrayLike<number>, w: number, h: number, n: number): F {
  const o = new Float32Array(n * n * 3);
  for (let oy = 0; oy < n; oy++) for (let ox = 0; ox < n; ox++) {
    const x0 = Math.floor((ox * w) / n), x1 = Math.max(x0 + 1, Math.floor(((ox + 1) * w) / n)), y0 = Math.floor((oy * h) / n), y1 = Math.max(y0 + 1, Math.floor(((oy + 1) * h) / n));
    let r = 0, g = 0, b = 0, c = 0;
    for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) { const p = (y * w + x) * 4; r += rgba[p]; g += rgba[p + 1]; b += rgba[p + 2]; c++; }
    const k = (oy * n + ox) * 3; o[k] = r / c; o[k + 1] = g / c; o[k + 2] = b / c;
  }
  return o;
}
/** Luminosité, contraste et saturation (curseurs -100..100), avec un renfort de base propre au style. */
function ajuster(f: F, reg: Reglage, cBase = 1, sBase = 1) {
  const b = (reg.lum / 100) * 100, c = (1 + reg.con / 100) * cBase, s = (1 + reg.sat / 100) * sBase;
  for (let i = 0; i < f.length; i += 3) {
    const r = cl((f[i] - 128) * c + 128 + b), g = cl((f[i + 1] - 128) * c + 128 + b), bl = cl((f[i + 2] - 128) * c + 128 + b), y = lum(r, g, bl);
    f[i] = cl(y + (r - y) * s); f[i + 1] = cl(y + (g - y) * s); f[i + 2] = cl(y + (bl - y) * s);
  }
}
function nettete(f: F, n: number, quantite: number) {
  const o = new Float32Array(f);
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) for (let c = 0; c < 3; c++) {
    let s = 0, k = 0; for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) { const xx = x + i, yy = y + j; if (xx < 0 || yy < 0 || xx >= n || yy >= n) continue; s += o[(yy * n + xx) * 3 + c]; k++; }
    f[(y * n + x) * 3 + c] = cl(o[(y * n + x) * 3 + c] + quantite * (o[(y * n + x) * 3 + c] - s / k));
  }
}
/** Remonte les couleurs sombres au-dessus du seuil de l'écran ; le noir (presque) pur reste noir. */
function remonter(f: F) {
  for (let i = 0; i < f.length; i += 3) {
    const m = Math.max(f[i], f[i + 1], f[i + 2]);
    if (m < 10) { f[i] = f[i + 1] = f[i + 2] = 0; continue; }
    const k = (SEUIL + ((m - 10) * (255 - SEUIL)) / 245) / m; f[i] *= k; f[i + 1] *= k; f[i + 2] *= k;
  }
}
/** Dernière étape de tous les styles : plus aucun pixel allumé sous le seuil (sauf le noir pur). */
export function finaliser(f: F): Rgb {
  const o = new Uint8ClampedArray(f.length);
  for (let i = 0; i < f.length; i += 3) {
    const m = Math.max(f[i], f[i + 1], f[i + 2]);
    if (m < 8) continue;
    const k = m < SEUIL ? SEUIL / m : 1; o[i] = Math.round(f[i] * k); o[i + 1] = Math.round(f[i + 1] * k); o[i + 2] = Math.round(f[i + 2] * k);
    if (Math.max(o[i], o[i + 1], o[i + 2]) < SEUIL) o[i] = o[i + 1] = o[i + 2] = SEUIL;
  }
  return o;
}
/** Réduction de palette : coupe médiane à `nb` couleurs. Retourne les couleurs remplacées et les numéros. */
function palettiser(f: F, nb: number): { f: F; index: Uint8Array; palette: Uint8Array } {
  const u = new Uint8ClampedArray(f.length); for (let i = 0; i < f.length; i++) u[i] = f[i];
  const q = quantifier(u, nb), o = new Float32Array(f.length);
  for (let i = 0; i < q.index.length; i++) for (let c = 0; c < 3; c++) o[i * 3 + c] = q.palette[q.index[i] * 3 + c];
  return { f: o, index: q.index, palette: q.palette };
}
function otsu(v: number[], max: number): number {
  const N = 64, hist = new Array(N).fill(0); for (const x of v) hist[Math.min(N - 1, Math.floor((x / max) * N))]++;
  let tot = v.length, somme = 0; for (let i = 0; i < N; i++) somme += i * hist[i];
  let wb = 0, sb = 0, best = -1, seuil = 0;
  for (let i = 0; i < N; i++) { wb += hist[i]; if (!wb) continue; const wf = tot - wb; if (!wf) break; sb += i * hist[i]; const mb = sb / wb, mf = (somme - sb) / wf, vb = wb * wf * (mb - mf) * (mb - mf); if (vb > best) { best = vb; seuil = i; } }
  return ((seuil + 1) / N) * max;
}
const mediane = (a: number[]) => { const s = a.slice().sort((x, y) => x - y); return s[Math.floor(s.length / 2)]; };
/** Sépare le sujet du fond : 1 = sujet. Fond = couleur du pourtour ; si ça échoue, séparation par la luminosité (le plus petit côté est le sujet). */
export function masque(f: F, n: number): Uint8Array {
  const bord: number[][] = [[], [], []]; const prendre = (x: number, y: number) => { for (let c = 0; c < 3; c++) bord[c].push(f[(y * n + x) * 3 + c]); };
  for (let i = 0; i < n; i++) { prendre(i, 0); prendre(i, n - 1); prendre(0, i); prendre(n - 1, i); }
  const fond = [mediane(bord[0]), mediane(bord[1]), mediane(bord[2])], dist: number[] = [];
  for (let i = 0; i < n * n; i++) dist.push(Math.hypot(f[i * 3] - fond[0], f[i * 3 + 1] - fond[1], f[i * 3 + 2] - fond[2]));
  let m = new Uint8Array(n * n), t = otsu(dist, 442); t = Math.max(t, 28);
  for (let i = 0; i < n * n; i++) m[i] = dist[i] > t ? 1 : 0;
  let nb = m.reduce((s, x) => s + x, 0);
  if (nb < n * n * 0.04 || nb > n * n * 0.85) {
    const ys: number[] = []; for (let i = 0; i < n * n; i++) ys.push(lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]));
    const t2 = otsu(ys, 255); for (let i = 0; i < n * n; i++) m[i] = ys[i] > t2 ? 1 : 0; nb = m.reduce((s, x) => s + x, 0);
    if (nb > n * n * 0.5) for (let i = 0; i < n * n; i++) m[i] = 1 - m[i];
  }
  const o = new Uint8Array(m);
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    const v = (xx: number, yy: number) => (xx < 0 || yy < 0 || xx >= n || yy >= n ? 0 : m[yy * n + xx]), vois = v(x - 1, y) + v(x + 1, y) + v(x, y - 1) + v(x, y + 1);
    if (m[y * n + x] && vois === 0) o[y * n + x] = 0; else if (!m[y * n + x] && vois === 4) o[y * n + x] = 1;
  }
  return o;
}
const hueMoyenne = (f: F, m: Uint8Array): { h: number; s: number } => {
  let cx = 0, cy = 0, ss = 0, k = 0;
  for (let i = 0; i < m.length; i++) if (m[i]) { const [h, s] = rgbVersHsv(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]); cx += Math.cos(h * 2 * Math.PI) * s; cy += Math.sin(h * 2 * Math.PI) * s; ss += s; k++; }
  return { h: k ? ((Math.atan2(cy, cx) / (2 * Math.PI) + 1) % 1) : 0.5, s: k ? ss / k : 0 };
};
const VIVES: Couleur[] = [[255, 0, 60], [255, 120, 0], [255, 220, 0], [60, 230, 60], [0, 220, 200], [0, 140, 255], [40, 60, 255], [170, 0, 255], [255, 0, 170], [255, 255, 255], [255, 80, 120], [120, 255, 0]];
const COMBOS: Couleur[][] = [
  [[255, 220, 0], [200, 0, 70], [255, 80, 0], [255, 255, 255]], [[0, 200, 255], [255, 0, 120], [160, 0, 255], [255, 255, 0]],
  [[255, 0, 110], [0, 0, 0], [0, 170, 255], [255, 230, 0]], [[40, 220, 80], [0, 0, 200], [255, 0, 160], [255, 255, 255]],
  [[160, 0, 255], [255, 230, 0], [0, 230, 200], [255, 255, 255]], [[255, 120, 0], [0, 0, 0], [0, 90, 255], [255, 255, 0]],
  [[0, 230, 200], [220, 0, 60], [255, 160, 0], [255, 255, 255]], [[255, 255, 255], [0, 40, 255], [255, 0, 100], [255, 220, 0]],
];
const hasard = (g: number) => { let s = (g * 2654435761) >>> 0 || 1; return () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return s / 4294967296; }; };
const FOND8: Couleur[] = [[0, 0, 0], [255, 255, 255], [255, 0, 0], [0, 255, 0], [30, 60, 255], [255, 255, 0], [255, 0, 255], [0, 255, 255]];
const plusProche = (r: number, g: number, b: number, pal: Couleur[]) => { let bi = 0, bd = 1e12; pal.forEach((p, i) => { const d = (p[0] - r) ** 2 + (p[1] - g) ** 2 + (p[2] - b) ** 2; if (d < bd) { bd = d; bi = i; } }); return bi; };
const quantiles = (v: number[], k: number) => { const s = v.slice().sort((a, b) => a - b); return Array.from({ length: k - 1 }, (_, i) => s[Math.min(s.length - 1, Math.floor(((i + 1) / k) * s.length))]); };
const rang = (x: number, seuils: number[]) => seuils.filter((t) => x >= t).length;

export type OptionsConversion = { graine?: number; phase?: number };
export function convertir(rgba: ArrayLike<number>, w: number, h: number, style: StyleId, reg: Reglage = REGLAGE_DEFAUT, opt: OptionsConversion = {}): Rgb {
  const N = L * L;
  if (style === "contours") return contours(rgba, w, h, reg);
  if (style === "popquatre") return popQuatre(rgba, w, h, reg, opt.phase ?? 0);
  const f = reduire(rgba, w, h, L);
  if (style === "auto") { ajuster(f, reg, 1.2, 1.3); nettete(f, L, 0.9); remonter(f); return finaliser(palettiser(f, 48).f); }
  if (style === "pixel") {
    ajuster(f, reg, 1.1, 1.4); const p = palettiser(f, 16), o = new Float32Array(p.f), ys = (i: number) => lum(p.f[i * 3], p.f[i * 3 + 1], p.f[i * 3 + 2]);
    for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) {
      const i = y * L + x; for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= L || yy >= L) continue; const j = yy * L + xx; if (p.index[j] !== p.index[i] && ys(j) > ys(i) + 40) { o[i * 3] = o[i * 3 + 1] = o[i * 3 + 2] = 0; break; } }
    }
    return finaliser(o);
  }
  if (style === "silhouette" || style === "ombre") {
    ajuster(f, reg, 1, style === "ombre" ? 1.5 : 1); const m = masque(f, L), { h: th, s } = hueMoyenne(f, m), o = new Float32Array(N * 3);
    if (style === "silhouette") { const c = s > 0.2 ? hsvVersRgb(th, 1, 1) : ([0, 230, 255] as Couleur); for (let i = 0; i < N; i++) if (m[i]) { o[i * 3] = c[0]; o[i * 3 + 1] = c[1]; o[i * 3 + 2] = c[2]; } return finaliser(o); }
    remonter(f); const ombre = hsvVersRgb(th + 0.5, 1, 0.85);
    for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) if (m[y * L + x]) { const xx = x + 2, yy = y + 2; if (xx < L && yy < L && !m[yy * L + xx]) { const j = yy * L + xx; o[j * 3] = ombre[0]; o[j * 3 + 1] = ombre[1]; o[j * 3 + 2] = ombre[2]; } }
    for (let i = 0; i < N; i++) if (m[i]) { o[i * 3] = f[i * 3]; o[i * 3 + 1] = f[i * 3 + 1]; o[i * 3 + 2] = f[i * 3 + 2]; }
    return finaliser(o);
  }
  if (style === "vives") {
    ajuster(f, reg, 1.25, 1.9);
    for (let i = 0; i < N; i++) { const [hh, s, v] = rgbVersHsv(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]); if (v < 0.05) { f[i * 3] = f[i * 3 + 1] = f[i * 3 + 2] = 0; continue; } const c = hsvVersRgb(hh, s < 0.12 ? s : Math.min(1, s * 1.15 + 0.1), 0.35 + 0.65 * v); f[i * 3] = c[0]; f[i * 3 + 1] = c[1]; f[i * 3 + 2] = c[2]; }
    return finaliser(f);
  }
  if (style === "retro") { ajuster(f, reg, 1.2, 1.2); for (let i = 0; i < N; i++) { const c = FOND8[plusProche(f[i * 3], f[i * 3 + 1], f[i * 3 + 2], FOND8)]; f[i * 3] = c[0]; f[i * 3 + 1] = c[1]; f[i * 3 + 2] = c[2]; } return finaliser(f); }
  if (style === "nb") {
    ajuster(f, reg, 1.1, 1); const B = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5], o = new Float32Array(N * 3);
    for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) { const i = y * L + x; if (lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]) > ((B[(y % 4) * 4 + (x % 4)] + 0.5) / 16) * 255) o[i * 3] = o[i * 3 + 1] = o[i * 3 + 2] = 255; }
    return finaliser(o);
  }
  if (style === "popplein") {
    ajuster(f, reg, 1.15, 1); const al = hasard(opt.graine ?? 1), pris: Couleur[] = [], pool = VIVES.slice();
    while (pris.length < 4) pris.push(pool.splice(Math.floor(al() * pool.length), 1)[0]);
    pris.sort((a, b) => lum(...a) - lum(...b)); const ys: number[] = []; for (let i = 0; i < N; i++) ys.push(lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]));
    const q = quantiles(ys, 4); for (let i = 0; i < N; i++) { const c = pris[rang(ys[i], q)]; f[i * 3] = c[0]; f[i * 3 + 1] = c[1]; f[i * 3 + 2] = c[2]; }
    return finaliser(f);
  }
  if (style === "negatif") {
    ajuster(f, reg, 1.2, 1.2);
    for (let i = 0; i < N; i++) { const [hh, s, v] = rgbVersHsv(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]), y = lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]) / 255, nv = Math.pow(1 - y, 0.8); if (nv < 0.12 || v < 0.02) { f[i * 3] = f[i * 3 + 1] = f[i * 3 + 2] = 0; continue; } const c = hsvVersRgb(hh + 0.5, Math.min(1, 0.6 + s * 0.4), Math.min(1, 0.3 + nv)); f[i * 3] = c[0]; f[i * 3 + 1] = c[1]; f[i * 3 + 2] = c[2]; }
    return finaliser(f);
  }
  if (style === "thermique") {
    ajuster(f, reg, 1, 1); const ys: number[] = []; for (let i = 0; i < N; i++) ys.push(lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]));
    const [bas, haut] = [quantiles(ys, 50)[0], quantiles(ys, 50)[48]], ARR: [number, Couleur][] = [[0, [0, 0, 0]], [0.15, [40, 0, 160]], [0.35, [200, 0, 140]], [0.55, [255, 40, 0]], [0.75, [255, 170, 0]], [0.9, [255, 255, 0]], [1, [255, 255, 255]]];
    for (let i = 0; i < N; i++) {
      const t = cl((ys[i] - bas) / Math.max(1, haut - bas), 0, 1); let k = 1; while (k < ARR.length - 1 && t > ARR[k][0]) k++;
      const [t0, c0] = ARR[k - 1], [t1, c1] = ARR[k], u = (t - t0) / (t1 - t0); for (let c = 0; c < 3; c++) f[i * 3 + c] = c0[c] + (c1[c] - c0[c]) * u;
    }
    return finaliser(f);
  }
  // mosaïque : blocs de 2×2 points aux couleurs franches
  ajuster(f, reg, 1.2, 1.7); const g = reduire(rgba, w, h, 16); ajuster(g, reg, 1.2, 1.7); const PAL: Couleur[] = [...VIVES.slice(0, 9), [0, 0, 0], [255, 255, 255], [120, 255, 0]], o = new Float32Array(N * 3);
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) { const c = PAL[plusProche(g[(y * 16 + x) * 3], g[(y * 16 + x) * 3 + 1], g[(y * 16 + x) * 3 + 2], PAL)]; for (let j = 0; j < 2; j++) for (let i = 0; i < 2; i++) { const k = ((y * 2 + j) * L + x * 2 + i) * 3; o[k] = c[0]; o[k + 1] = c[1]; o[k + 2] = c[2]; } }
  return finaliser(o);
}
function contours(rgba: ArrayLike<number>, w: number, h: number, reg: Reglage): Rgb {
  const n = 128, f = reduire(rgba, w, h, n); ajuster(f, reg, 1.15, 1.2);
  const y = new Float32Array(n * n); for (let i = 0; i < n * n; i++) y[i] = lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]);
  const mag = new Float32Array(n * n), V = (x: number, yy: number) => y[Math.max(0, Math.min(n - 1, yy)) * n + Math.max(0, Math.min(n - 1, x))];
  for (let yy = 0; yy < n; yy++) for (let x = 0; x < n; x++) { const gx = V(x + 1, yy - 1) + 2 * V(x + 1, yy) + V(x + 1, yy + 1) - V(x - 1, yy - 1) - 2 * V(x - 1, yy) - V(x - 1, yy + 1), gy = V(x - 1, yy + 1) + 2 * V(x, yy + 1) + V(x + 1, yy + 1) - V(x - 1, yy - 1) - 2 * V(x, yy - 1) - V(x + 1, yy - 1); mag[yy * n + x] = Math.hypot(gx, gy) / 4; }
  const k = n / L, M = new Float32Array(L * L), idx = new Int32Array(L * L);
  for (let cy = 0; cy < L; cy++) for (let cx = 0; cx < L; cx++) { let b = -1, bi = 0; for (let j = 0; j < k; j++) for (let i = 0; i < k; i++) { const p = (cy * k + j) * n + cx * k + i; if (mag[p] > b) { b = mag[p]; bi = p; } } M[cy * L + cx] = b; idx[cy * L + cx] = bi; }
  const mx = Math.max(...M), thr = Math.max(24, quantiles(Array.from(M), 4)[2]), o = new Float32Array(L * L * 3);
  for (let i = 0; i < L * L; i++) if (M[i] > thr) {
    const q = cl((M[i] - thr) / Math.max(1, mx - thr), 0, 1), p = idx[i], [hh, s] = rgbVersHsv(f[p * 3], f[p * 3 + 1], f[p * 3 + 2]), c = hsvVersRgb(s > 0.15 ? hh : 0.5, 1, 0.6 + 0.4 * q);
    o[i * 3] = c[0]; o[i * 3 + 1] = c[1]; o[i * 3 + 2] = c[2];
  }
  return finaliser(o);
}
/** Pop art 4 cases : le sujet posterisé (3 tons) dans 4 carrés de 16×16, chacun avec sa combinaison de couleurs. `phase` (0..1) fait tourner les combinaisons. */
function popQuatre(rgba: ArrayLike<number>, w: number, h: number, reg: Reglage, phase: number): Rgb {
  const f = reduire(rgba, w, h, 16); ajuster(f, reg, 1.2, 1); const m = masque(f, 16), ys: number[] = [];
  for (let i = 0; i < 256; i++) if (m[i]) ys.push(lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]));
  const q = ys.length ? quantiles(ys, 3) : [85, 170], o = new Float32Array(L * L * 3), pas = Math.floor((((phase % 1) + 1) % 1) * COMBOS.length);
  for (let quad = 0; quad < 4; quad++) {
    const combo = COMBOS[(quad * 2 + pas) % COMBOS.length], ox = (quad % 2) * 16, oy = Math.floor(quad / 2) * 16;
    for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) { const i = y * 16 + x, c = m[i] ? combo[1 + rang(lum(f[i * 3], f[i * 3 + 1], f[i * 3 + 2]), q)] : combo[0], k = ((oy + y) * L + ox + x) * 3; o[k] = c[0]; o[k + 1] = c[1]; o[k + 2] = c[2]; }
  }
  return finaliser(o);
}
/** Cherche où est le sujet : fenêtre carrée la plus riche en contrastes et en couleurs. Retourne le centre (fractions 0..1) et la taille (fraction du petit côté, 0,35 à 1). */
export function trouverSujet(rgba: ArrayLike<number>, w: number, h: number): { x: number; y: number; t: number } {
  const sc = new Float64Array(w * h), Y = (x: number, y: number) => { const p = (Math.max(0, Math.min(h - 1, y)) * w + Math.max(0, Math.min(w - 1, x))) * 4; return lum(rgba[p], rgba[p + 1], rgba[p + 2]); };
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const p = (y * w + x) * 4, sat = (Math.max(rgba[p], rgba[p + 1], rgba[p + 2]) - Math.min(rgba[p], rgba[p + 1], rgba[p + 2])) / 255; sc[y * w + x] = Math.hypot(Y(x + 1, y) - Y(x - 1, y), Y(x, y + 1) - Y(x, y - 1)) / 255 + 0.6 * sat; }
  const I = new Float64Array((w + 1) * (h + 1)); for (let y = 0; y < h; y++) { let r = 0; for (let x = 0; x < w; x++) { r += sc[y * w + x]; I[(y + 1) * (w + 1) + x + 1] = I[y * (w + 1) + x + 1] + r; } }
  const somme = (x0: number, y0: number, s: number) => I[(y0 + s) * (w + 1) + x0 + s] - I[y0 * (w + 1) + x0 + s] - I[(y0 + s) * (w + 1) + x0] + I[y0 * (w + 1) + x0], moy = I[h * (w + 1) + w] / (w * h), m = Math.min(w, h);
  let best = 0, res = { x: 0.5, y: 0.5, t: 1 };
  for (const t of [0.8, 0.65, 0.5, 0.4]) { const s = Math.max(2, Math.round(m * t)), pas = Math.max(1, Math.round(m * 0.03));
    for (let y0 = 0; y0 + s <= h; y0 += pas) for (let x0 = 0; x0 + s <= w; x0 += pas) {
      let v = somme(x0, y0, s) - 1.1 * moy * s * s; const d = Math.hypot((x0 + s / 2) / w - 0.5, (y0 + s / 2) / h - 0.5); if (v > 0) v *= 1 - 0.15 * d;
      if (v > best) { best = v; res = { x: (x0 + s / 2) / w, y: (y0 + s / 2) / h, t }; }
    } }
  return res;
}
