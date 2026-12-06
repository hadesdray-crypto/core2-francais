// Section « Photos » : choisir dans la galerie, recadrer en carré, aperçu 32×32 (mêmes styles que la page Image), envoyer et ranger sur le Core2.
import { h, lire, ecrire } from "../util";
import { afficher } from "../led/lien";
import * as core2 from "../led/core2";
import { convertir, REGLAGE_DEFAUT, STYLES, type StyleId } from "../led/convertir";
import { encoderPng, type Rgb } from "../led/png";
import { nouvelleImage } from "../led/image";
import { apercu, champ, page, type Ecran } from "../ui";
import { carteFichiers } from "./fichiers-core2";

const BASE = 256;
export function ecranPhotos(): Ecran {
  const STYLES_OK = new Set<string>(STYLES.map((s) => s.id));
  let style = lire<StyleId>("styleImage", "auto"); if (!STYLES_OK.has(style)) style = "auto";
  let source: HTMLImageElement | null = null, courante: Rgb = nouvelleImage();
  const ap = apercu(), msg = h("p", { class: "gros-msg", role: "status" });
  const cvTmp = document.createElement("canvas"); cvTmp.width = cvTmp.height = BASE; const gt = cvTmp.getContext("2d", { willReadFrequently: true })!;
  const rang = (min: number, max: number, val: number, nom: string, f: (v: number) => void) => { const i = h("input", { type: "range", min, max, step: 0.01, value: val, "aria-label": nom }) as HTMLInputElement; i.oninput = () => { f(Number(i.value)); refaire(); }; return i; };
  let zoom = 1, ox = 0, oy = 0;
  const zoomI = rang(1, 4, 1, "Zoom", (v) => { zoom = v; }), xI = rang(-1, 1, 0, "Déplacer à gauche ou à droite", (v) => { ox = v; }), yI = rang(-1, 1, 0, "Déplacer en haut ou en bas", (v) => { oy = v; });
  const refaire = () => {
    if (!source) return;
    const w = source.naturalWidth, hh = source.naturalHeight, s = Math.min(w, hh) / zoom, mx = (w - s) / 2, my = (hh - s) / 2;
    const sx = (w - s) / 2 + ox * mx, sy = (hh - s) / 2 + oy * my;
    gt.fillStyle = "#000"; gt.fillRect(0, 0, BASE, BASE); gt.imageSmoothingQuality = "high"; gt.drawImage(source, Math.max(0, Math.min(w - s, sx)), Math.max(0, Math.min(hh - s, sy)), s, s, 0, 0, BASE, BASE);
    courante = convertir(gt.getImageData(0, 0, BASE, BASE).data, BASE, BASE, style, REGLAGE_DEFAUT, { graine: 1 }); ap.dessiner(courante);
  };
  const fichier = h("input", { type: "file", accept: "image/*", hidden: true, id: "choix-photo-core2" }) as HTMLInputElement;
  fichier.onchange = () => {
    const f = fichier.files?.[0]; if (!f) return; const url = URL.createObjectURL(f), im = new Image();
    im.onload = () => { source = im; zoom = 1; ox = oy = 0; zoomI.value = "1"; xI.value = yI.value = "0"; nom.value = core2.nomSur(f.name.replace(/\.[^.]+$/, "")); refaire(); msg.textContent = "Photo prête. Règle le cadre, choisis un style, puis envoie-la."; };
    im.onerror = () => { msg.textContent = "Cette photo ne s'ouvre pas. Essaie une autre photo."; }; im.src = url;
  };
  const nom = h("input", { type: "text", value: "photo", maxlength: 24, "aria-label": "Nom de la photo", autocapitalize: "off", autocomplete: "off" }) as HTMLInputElement;
  const grille = h("div", { class: "grille-styles" });
  const marquer = () => grille.querySelectorAll("button").forEach((b) => b.classList.toggle("is-on", (b as HTMLElement).dataset.s === style));
  STYLES.forEach((s) => grille.append(h("button", { class: "btn btn--choix", type: "button", "data-s": s.id, onclick: () => { style = s.id; ecrire("styleImage", style); marquer(); refaire(); } }, s.titre)));
  marquer();
  const lot = carteFichiers("photo", "Photos rangées sur le Core2");
  const envoyer = async () => {
    if (!source) { msg.textContent = "Choisis d'abord une photo."; return; }
    const n = core2.nomSur(nom.value); msg.textContent = "Envoi au Core2…";
    try { await core2.envoyerFichier("photo", n, await encoderPng(courante), "image/png"); msg.textContent = `« ${n} » est rangée sur le Core2.`; await lot.recharger(); }
    catch (e) { msg.textContent = e instanceof Error ? e.message : String(e); }
  };
  lot.recharger();
  return page("Photos", [
    h("div", { class: "carte" }, h("h2", {}, "Nouvelle photo"), h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { fichier.value = ""; fichier.click(); } }, "Choisir une photo de la galerie"), fichier, msg,
      ap.el, champ("Zoom", zoomI), champ("Gauche ou droite", xI), champ("Haut ou bas", yI), h("h2", {}, "Style"), grille, champ("Nom sur le Core2", nom),
      h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { envoyer(); } }, "Envoyer et ranger sur le Core2"), h("button", { class: "btn btn--grand", type: "button", onclick: () => { if (source) afficher(courante); else msg.textContent = "Choisis d'abord une photo."; } }, "Afficher cet aperçu sur l'écran"))),
    lot.el,
  ], { detruire: () => lot.arreter() });
}
