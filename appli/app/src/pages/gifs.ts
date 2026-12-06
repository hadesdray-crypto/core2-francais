// Section « GIF » : choisir un GIF (galerie ou fichiers), aperçu animé 32×32, envoyer et ranger sur le Core2.
import { h } from "../util";
import * as core2 from "../led/core2";
import { encoderGifAuto } from "../led/gif";
import { L, type Rgb } from "../led/png";
import { apercu, page, type Ecran } from "../ui";
import { carteFichiers } from "./fichiers-core2";

const MAX_IMAGES = 60;
type Decodeur = { tracks: { ready: Promise<unknown>; selectedTrack?: { frameCount: number } }; decode(o: { frameIndex: number }): Promise<{ image: VideoFrame & { duration: number | null } }> };
export function ecranGifs(): Ecran {
  const ap = apercu(), msg = h("p", { class: "gros-msg", role: "status" }), nom = h("input", { type: "text", value: "gif", maxlength: 24, "aria-label": "Nom du GIF", autocapitalize: "off", autocomplete: "off" }) as HTMLInputElement;
  let images: Rgb[] = [], delaiCs = 8, bruts: Uint8Array | null = null, anim: ReturnType<typeof setInterval> | null = null;
  const jouer = () => { if (anim) clearInterval(anim); let i = 0; if (images.length) ap.dessiner(images[0]); if (images.length > 1) anim = setInterval(() => { i = (i + 1) % images.length; ap.dessiner(images[i]); }, Math.max(40, delaiCs * 10)); };
  const cv = document.createElement("canvas"); cv.width = cv.height = L; const g = cv.getContext("2d", { willReadFrequently: true })!;
  const versRgb = (src: CanvasImageSource, w: number, hh: number): Rgb => {
    const s = Math.min(w, hh); g.fillStyle = "#000"; g.fillRect(0, 0, L, L); g.imageSmoothingQuality = "high"; g.drawImage(src, (w - s) / 2, (hh - s) / 2, s, s, 0, 0, L, L);
    const d = g.getImageData(0, 0, L, L).data, o = new Uint8ClampedArray(L * L * 3); for (let i = 0, j = 0; i < d.length; i += 4, j += 3) { o[j] = d[i]; o[j + 1] = d[i + 1]; o[j + 2] = d[i + 2]; } return o;
  };
  const fichier = h("input", { type: "file", accept: "image/gif,.gif", hidden: true, id: "choix-gif-core2" }) as HTMLInputElement;
  fichier.onchange = async () => {
    const f = fichier.files?.[0]; if (!f) return; msg.textContent = "Lecture du GIF…"; images = []; bruts = null;
    try {
      const ID = (window as unknown as { ImageDecoder?: new (o: { data: ArrayBuffer; type: string }) => Decodeur }).ImageDecoder;
      if (!ID) throw new Error("Ce téléphone ne sait pas lire les images d'un GIF. Mets à jour « Android System WebView » dans le Play Store.");
      const dec = new ID({ data: await f.arrayBuffer(), type: "image/gif" }); await dec.tracks.ready;
      const n = dec.tracks.selectedTrack?.frameCount ?? 0; if (!n) throw new Error("Ce fichier ne contient aucune image.");
      const pas = Math.max(1, Math.ceil(n / MAX_IMAGES)); let total = 0;
      for (let i = 0; i < n; i += pas) { const { image } = await dec.decode({ frameIndex: i }); images.push(versRgb(image as unknown as CanvasImageSource, image.displayWidth, image.displayHeight)); total += ((image.duration ?? 80000) / 10000) * pas; image.close(); }
      delaiCs = Math.max(2, Math.min(100, Math.round(total / images.length)));
      bruts = encoderGifAuto(images, delaiCs, 30000).gif; nom.value = core2.nomSur(f.name.replace(/\.[^.]+$/, "")); jouer();
      msg.textContent = `GIF prêt : ${images.length} image${images.length > 1 ? "s" : ""} en 32 par 32. Touche « Envoyer et ranger sur le Core2 ».`;
    } catch (e) { msg.textContent = e instanceof Error ? e.message : String(e); }
  };
  const lot = carteFichiers("gif", "GIF rangés sur le Core2");
  const envoyer = async () => {
    if (!bruts) { msg.textContent = "Choisis d'abord un GIF."; return; }
    const n = core2.nomSur(nom.value); msg.textContent = "Envoi au Core2…";
    try { await core2.envoyerFichier("gif", n, bruts, "image/gif"); msg.textContent = `« ${n} » est rangé sur le Core2.`; await lot.recharger(); }
    catch (e) { msg.textContent = e instanceof Error ? e.message : String(e); }
  };
  lot.recharger();
  return page("GIF", [
    h("div", { class: "carte" }, h("h2", {}, "Nouveau GIF"), h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { fichier.value = ""; fichier.click(); } }, "Choisir un GIF (galerie ou fichiers)"), fichier, msg, ap.el,
      h("label", { class: "champ" }, h("span", {}, "Nom sur le Core2"), nom), h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { envoyer(); } }, "Envoyer et ranger sur le Core2"))),
    lot.el,
  ], { detruire: () => { if (anim) clearInterval(anim); lot.arreter(); } });
}
