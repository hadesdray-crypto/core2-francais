// Envoi d'une petite animation « fluide » : GIF gardé dans l'écran. Repli en Direct géré par la page appelante.
import { encoderGifAuto } from "./gif";
import { eclaircirSombres } from "./image";
import { jouerGif } from "./lien";
import type { Rgb } from "./png";
export type EnvoiFluide = { ok: boolean; raison?: string; octets: number; images: number };
export async function jouerFluide(images: Rgb[], delaiCs = 8): Promise<EnvoiFluide> {
  const g = encoderGifAuto(images.map(eclaircirSombres), delaiCs, 30000);
  const r = await jouerGif(g.gif); return { ok: r.ok, raison: r.raison, octets: g.gif.length, images: g.images };
}
