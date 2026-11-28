// Protocole de l'écran B.K.Light ACT1026 : trames, CRC-32, découpage. Aucune dépendance (testable seul).
export const UUID_SERVICE = "0000fa00-0000-1000-8000-00805f9b34fb";
export const UUID_ECRITURE = "0000fa02-0000-1000-8000-00805f9b34fb";
export const UUID_NOTIF = "0000fa03-0000-1000-8000-00805f9b34fb";
export const POIGNEE_1 = Uint8Array.from([0x08, 0x00, 0x01, 0x80, 0x0e, 0x06, 0x32, 0x00]);
export const POIGNEE_2 = Uint8Array.from([0x04, 0x00, 0x05, 0x80]);
export const EMPLACEMENT_DIRECT = 0x65;

let TABLE: Uint32Array | null = null;
export function crc32(d: Uint8Array): number {
  if (!TABLE) {
    TABLE = new Uint32Array(256);
    for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; TABLE[n] = c >>> 0; }
  }
  let c = 0xffffffff;
  for (let i = 0; i < d.length; i++) c = TABLE[(c ^ d[i]) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}
/** Trame d'une image PNG : longueur+15 (2) | 02 | 00 00 | longueur (4) | CRC-32 (4) | 00 | 65 | PNG, tout en petit-boutiste. */
export function construireTrameGenerique(data: Uint8Array, genre: number, mode: number, emplacement: number): Uint8Array {
  const t = new Uint8Array(data.length + 15); // en-tête de 15 octets : 2+1+2+4+4+1+1
  const v = new DataView(t.buffer);
  v.setUint16(0, data.length + 15, true);
  t[2] = genre; t[3] = 0; t[4] = 0;
  v.setUint32(5, data.length, true);
  v.setUint32(9, crc32(data), true);
  t[13] = mode; t[14] = emplacement;
  t.set(data, 15);
  return t;
}
export const construireTrame = (png: Uint8Array) => construireTrameGenerique(png, 0x02, 0x00, EMPLACEMENT_DIRECT);
/** Animation GIF gardée dans l'écran : genre 03, mode 02, emplacement 1..n (l'écran la joue tout seul). */
export const construireTrameGif = (gif: Uint8Array, emplacement = 1) => construireTrameGenerique(gif, 0x03, 0x02, emplacement);
/** Liste de lecture : longueur (2) | 08 80 | nombre (2) | emplacements. */
export function commandeListe(emplacements: number[]): Uint8Array {
  const corps = [0x08, 0x80, emplacements.length & 255, emplacements.length >> 8, ...emplacements], t = new Uint8Array(corps.length + 2);
  t[0] = (corps.length + 2) & 255; t[1] = (corps.length + 2) >> 8; t.set(corps, 2); return t;
}
export function decouper(d: Uint8Array, taille: number): Uint8Array[] {
  const n = Math.max(20, Math.floor(taille)), r: Uint8Array[] = [];
  for (let i = 0; i < d.length; i += n) r.push(d.subarray(i, i + n));
  return r;
}
export const commandeLuminosite = (n: number) => Uint8Array.from([0x05, 0x00, 0x04, 0x80, Math.max(0, Math.min(100, Math.round(n)))]);
export const hex = (d: Uint8Array) => Array.from(d, (b) => b.toString(16).padStart(2, "0")).join("");
export function depuisHex(s: string): Uint8Array {
  const c = (s || "").replace(/[^0-9a-fA-F]/g, ""), r = new Uint8Array(c.length >> 1);
  for (let i = 0; i < r.length; i++) r[i] = parseInt(c.substr(i * 2, 2), 16);
  return r;
}
const dbt = (p: Uint8Array, a: number[]) => a.every((x, i) => p[i] === x);
export const estAccuse1 = (p: Uint8Array) => p.length >= 4 && (p[0] === 0x0b || p[0] === 0x0c) && p[1] === 0 && p[2] === 0x01 && p[3] === 0x80;
export const estAccuse2 = (p: Uint8Array) => p.length >= 4 && dbt(p, [0x08, 0x00, 0x05, 0x80]);
export const estAccuseImage = (p: Uint8Array) => p.length === 5 && dbt(p, [0x05, 0x00, 0x02, 0x00, 0x03]);
export const estAccuseLuminosite = (p: Uint8Array) => p.length === 5 && dbt(p, [0x05, 0x00, 0x04, 0x80, 0x01]);
export const estAccuseGif = (p: Uint8Array) => p.length === 5 && dbt(p, [0x05, 0x00, 0x03, 0x00, 0x03]);
export const estAccuseListe = (p: Uint8Array) => p.length === 5 && dbt(p, [0x05, 0x00, 0x08, 0x80, 0x01]);
