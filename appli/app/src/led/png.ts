// PNG 32×32 RGB 8 bits (sans transparence), fait à la main à partir des pixels lus dans un canvas : taille exacte garantie.
import { crc32 } from "./trame";
export const L = 32;
export type Rgb = Uint8ClampedArray; // 32*32*3 octets, ligne par ligne

function adler32(d: Uint8Array) { let a = 1, b = 0; for (let i = 0; i < d.length; i++) { a = (a + d[i]) % 65521; b = (b + a) % 65521; } return ((b << 16) | a) >>> 0; }
function bloc(type: string, data: Uint8Array): Uint8Array {
  const o = new Uint8Array(12 + data.length), v = new DataView(o.buffer);
  v.setUint32(0, data.length);
  for (let i = 0; i < 4; i++) o[4 + i] = type.charCodeAt(i);
  o.set(data, 8);
  v.setUint32(8 + data.length, crc32(o.subarray(4, 8 + data.length)));
  return o;
}
/** Données brutes : une ligne = octet de filtre 0 + 96 octets RGB. */
function lignes(rgb: Rgb): Uint8Array {
  const r = new Uint8Array(L * (1 + L * 3));
  for (let y = 0; y < L; y++) { r[y * (1 + L * 3)] = 0; r.set(rgb.subarray(y * L * 3, (y + 1) * L * 3), y * (1 + L * 3) + 1); }
  return r;
}
/** zlib « sans compression » (valide partout) ; utilisé si le téléphone ne sait pas compresser. */
export function zlibBrut(d: Uint8Array): Uint8Array {
  const n = Math.ceil(d.length / 65535) || 1, o: number[] = [0x78, 0x01];
  const parts: Uint8Array[] = [Uint8Array.from(o)];
  for (let i = 0; i < n; i++) {
    const p = d.subarray(i * 65535, (i + 1) * 65535), l = p.length;
    parts.push(Uint8Array.from([i === n - 1 ? 1 : 0, l & 255, l >> 8, ~l & 255, (~l >> 8) & 255]), p);
  }
  const a = adler32(d); parts.push(Uint8Array.from([a >>> 24, (a >>> 16) & 255, (a >>> 8) & 255, a & 255]));
  return concat(parts);
}
async function zlibCompresse(d: Uint8Array): Promise<Uint8Array> {
  const CS = (globalThis as unknown as { CompressionStream?: new (f: string) => { writable: WritableStream; readable: ReadableStream } }).CompressionStream;
  if (!CS) return zlibBrut(d);
  try {
    const cs = new CS("deflate"), w = cs.writable.getWriter(); w.write(d); w.close();
    const buf = new Uint8Array(await new Response(cs.readable).arrayBuffer());
    return buf.length > 6 ? buf : zlibBrut(d);
  } catch { return zlibBrut(d); }
}
export function concat(p: Uint8Array[]): Uint8Array {
  const o = new Uint8Array(p.reduce((s, x) => s + x.length, 0)); let i = 0; for (const x of p) { o.set(x, i); i += x.length; } return o;
}
export async function encoderPng(rgb: Rgb, compresser = true): Promise<Uint8Array> {
  if (rgb.length !== L * L * 3) throw new Error("L'image doit faire 32 par 32");
  const ihdr = new Uint8Array(13), v = new DataView(ihdr.buffer);
  v.setUint32(0, L); v.setUint32(4, L); ihdr[8] = 8; ihdr[9] = 2; // 8 bits, couleur RGB
  const brut = lignes(rgb), z = compresser ? await zlibCompresse(brut) : zlibBrut(brut);
  return concat([Uint8Array.from([137, 80, 78, 71, 13, 10, 26, 10]), bloc("IHDR", ihdr), bloc("IDAT", z), bloc("IEND", new Uint8Array(0))]);
}
