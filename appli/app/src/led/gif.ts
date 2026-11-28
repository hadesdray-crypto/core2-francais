// Encodeur GIF89a pour l'écran 32×32 : palette globale (jusqu'à 256 couleurs), LZW, délai par image, boucle infinie. Sans DOM.
import { L, type Rgb } from "./png";

/** Quantification simple (coupe médiane) : `pix` = triplets RVB. L'indice 0 est toujours le noir pur (écran éteint). */
export function quantifier(pix: ArrayLike<number>, nMax: number): { palette: Uint8Array; index: Uint8Array } {
  const n = Math.floor(pix.length / 3), cnt = new Uint32Array(32768), sr = new Float64Array(32768), sg = new Float64Array(32768), sb = new Float64Array(32768);
  const cle = new Int32Array(n);
  for (let i = 0; i < n; i++) {
    const r = pix[i * 3], g = pix[i * 3 + 1], b = pix[i * 3 + 2];
    if (r === 0 && g === 0 && b === 0) { cle[i] = -1; continue; }
    const k = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3); cle[i] = k; cnt[k]++; sr[k] += r; sg[k] += g; sb[k] += b;
  }
  const entrees: number[] = []; for (let k = 0; k < 32768; k++) if (cnt[k]) entrees.push(k);
  const dans = (k: number, c: number) => (c === 0 ? sr[k] : c === 1 ? sg[k] : sb[k]) / cnt[k];
  let boites: number[][] = entrees.length ? [entrees] : [];
  const etendue = (b: number[]) => { let best = 0, ch = 0; for (let c = 0; c < 3; c++) { let mn = 255, mx = 0; for (const k of b) { const v = dans(k, c); if (v < mn) mn = v; if (v > mx) mx = v; } if (mx - mn > best) { best = mx - mn; ch = c; } } return { best, ch }; };
  while (boites.length < Math.max(1, nMax - 1)) {
    let pi = -1, pb = 0, pc = 0;
    boites.forEach((b, i) => { if (b.length < 2) return; const e = etendue(b); if (e.best > pb) { pb = e.best; pi = i; pc = e.ch; } });
    if (pi < 0) break;
    const b = boites[pi].slice().sort((x, y) => dans(x, pc) - dans(y, pc)), total = b.reduce((s, k) => s + cnt[k], 0); let acc = 0, cut = 1;
    for (let i = 0; i < b.length - 1; i++) { acc += cnt[b[i]]; cut = i + 1; if (acc >= total / 2) break; }
    boites.splice(pi, 1, b.slice(0, cut), b.slice(cut));
  }
  const palette = new Uint8Array((boites.length + 1) * 3), boiteDe = new Int32Array(32768).fill(0);
  boites.forEach((b, i) => {
    let c = 0, r = 0, g = 0, bl = 0; for (const k of b) { c += cnt[k]; r += sr[k]; g += sg[k]; bl += sb[k]; boiteDe[k] = i + 1; }
    palette[(i + 1) * 3] = Math.round(r / c); palette[(i + 1) * 3 + 1] = Math.round(g / c); palette[(i + 1) * 3 + 2] = Math.round(bl / c);
  });
  // l'écran n'allume pas les couleurs trop sombres : toute couleur allumée garde au moins 20 % de luminosité
  for (let i = 1; i < palette.length / 3; i++) { const m = Math.max(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]); if (m > 0 && m < 51) for (let c = 0; c < 3; c++) palette[i * 3 + c] = Math.min(255, Math.round(palette[i * 3 + c] * 51 / m)); }
  const index = new Uint8Array(n); for (let i = 0; i < n; i++) index[i] = cle[i] < 0 ? 0 : boiteDe[cle[i]];
  return { palette, index };
}

/** Compression LZW d'un GIF (codes de 12 bits au plus, remise à zéro de la table quand elle est pleine). */
export function lzw(idx: Uint8Array, minCode: number): Uint8Array {
  const clear = 1 << minCode, eoi = clear + 1, sortie: number[] = []; let dict = new Map<number, number>(), suivant = eoi + 1, taille = minCode + 1, tampon = 0, bits = 0;
  const emettre = (c: number) => { tampon |= c << bits; bits += taille; while (bits >= 8) { sortie.push(tampon & 255); tampon >>>= 8; bits -= 8; } };
  emettre(clear); let cur = idx[0];
  for (let i = 1; i < idx.length; i++) {
    const k = idx[i], cl = (cur << 8) | k, v = dict.get(cl);
    if (v !== undefined) { cur = v; continue; }
    emettre(cur);
    if (suivant === 4096) { emettre(clear); dict = new Map(); suivant = eoi + 1; taille = minCode + 1; }
    else { if (suivant >= (1 << taille)) taille++; dict.set(cl, suivant++); }
    cur = k;
  }
  emettre(cur);
  if (suivant < 4096 && suivant >= (1 << taille) && suivant !== eoi + 1) taille++; // le décodeur a ajouté une entrée de plus
  emettre(eoi); if (bits > 0) sortie.push(tampon & 255);
  return Uint8Array.from(sortie);
}

/** Fabrique un GIF : images 32×32 (RVB), délai en centièmes de seconde, boucle infinie. `couleurs` : taille maximale de la palette. */
export function encoderGif(images: Rgb[], delaiCs = 8, opt: { couleurs?: number } = {}): Uint8Array {
  const nb = images.length; if (!nb) throw new Error("GIF sans image");
  const tout = new Uint8Array(nb * L * L * 3); images.forEach((im, i) => tout.set(im, i * L * L * 3));
  const { palette, index } = quantifier(tout, Math.max(2, Math.min(256, opt.couleurs ?? 256)));
  const nc = palette.length / 3; let bits = 1; while ((1 << bits) < nc) bits++;
  const o: number[] = []; const mot = (v: number) => o.push(v & 255, (v >> 8) & 255);
  for (const c of "GIF89a") o.push(c.charCodeAt(0));
  mot(L); mot(L); o.push(0x80 | 0x70 | (bits - 1), 0, 0);
  for (let i = 0; i < (1 << bits) * 3; i++) o.push(i < palette.length ? palette[i] : 0);
  o.push(0x21, 0xff, 0x0b); for (const c of "NETSCAPE2.0") o.push(c.charCodeAt(0)); o.push(3, 1, 0, 0, 0); // boucle infinie
  const minCode = Math.max(2, bits), d = Math.max(2, Math.round(delaiCs));
  for (let f = 0; f < nb; f++) {
    o.push(0x21, 0xf9, 4, 0x04); mot(d); o.push(0, 0);
    o.push(0x2c); mot(0); mot(0); mot(L); mot(L); o.push(0);
    const data = lzw(index.subarray(f * L * L, (f + 1) * L * L), minCode); o.push(minCode);
    for (let i = 0; i < data.length; i += 255) { const part = data.subarray(i, i + 255); o.push(part.length); for (const x of part) o.push(x); }
    o.push(0);
  }
  o.push(0x3b); return Uint8Array.from(o);
}
export type GifAuto = { gif: Uint8Array; images: number; delaiCs: number; couleurs: number };
/** Cherche un GIF raisonnable (< maxOctets) : d'abord palette réduite, puis moins d'images (délai rallongé d'autant). */
export function encoderGifAuto(images: Rgb[], delaiCs = 8, maxOctets = 30000): GifAuto {
  let dernier: GifAuto | null = null;
  for (const pas of [1, 2, 3]) {
    const sous = images.filter((_, i) => i % pas === 0);
    for (const couleurs of [256, 64, 32]) { const gif = encoderGif(sous, delaiCs * pas, { couleurs }); dernier = { gif, images: sous.length, delaiCs: delaiCs * pas, couleurs }; if (gif.length <= maxOctets) return dernier; }
  }
  return dernier!;
}
