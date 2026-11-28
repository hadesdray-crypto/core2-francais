import { h } from "../util";
import { afficher } from "../led/lien";
import { nouvelleImage } from "../led/image";
import { L, type Rgb } from "../led/png";
import { apercu, avisLocal, page, type Ecran } from "../ui";

const BASE = 256; // image de travail : 256 pixels, réduite en 32 par moyenne (8×8 pixels -> 1 point)
export function ecranImage(): Ecran {
  let source: HTMLImageElement | null = null, zoom = 1, ox = 0, oy = 0, courante: Rgb = nouvelleImage();
  const ap = apercu(), cv = h("canvas", { class: "recadrage", width: 288, height: 288, "aria-label": "Recadrage carré de la photo" });
  const g = cv.getContext("2d")!, tmp = document.createElement("canvas"); tmp.width = tmp.height = BASE; const gt = tmp.getContext("2d", { willReadFrequently: true })!;
  const info = h("p", { class: "note" }, "Choisis une photo : elle sera coupée en carré puis réduite à 32 par 32 points.");
  const region = () => {
    const w = source!.naturalWidth, hh = source!.naturalHeight, s = Math.min(w, hh) / zoom;
    const mx = (w - s) / 2, my = (hh - s) / 2; // décalage maximal autour du centre
    return { s, sx: Math.max(0, Math.min(w - s, (w - s) / 2 + Math.max(-mx, Math.min(mx, ox)))), sy: Math.max(0, Math.min(hh - s, (hh - s) / 2 + Math.max(-my, Math.min(my, oy)))) };
  };
  const rendre = () => {
    g.fillStyle = "#000"; g.fillRect(0, 0, 288, 288); if (!source) return;
    const { s, sx, sy } = region();
    g.drawImage(source, sx, sy, s, s, 0, 0, 288, 288);
    gt.fillStyle = "#000"; gt.fillRect(0, 0, BASE, BASE); gt.imageSmoothingQuality = "high"; gt.drawImage(source, sx, sy, s, s, 0, 0, BASE, BASE);
    const d = gt.getImageData(0, 0, BASE, BASE).data, k = BASE / L, img = nouvelleImage();
    for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) {
      let r = 0, gg = 0, b = 0;
      for (let j = 0; j < k; j++) for (let i = 0; i < k; i++) { const p = ((y * k + j) * BASE + x * k + i) * 4; r += d[p]; gg += d[p + 1]; b += d[p + 2]; }
      const n = k * k, o = (y * L + x) * 3; img[o] = r / n; img[o + 1] = gg / n; img[o + 2] = b / n;
    }
    courante = img; ap.dessiner(img);
  };
  const entree = h("input", { type: "file", accept: "image/*", hidden: true, id: "choix-photo" }) as HTMLInputElement;
  entree.onchange = () => {
    const f = entree.files?.[0]; if (!f) return;
    const url = URL.createObjectURL(f), im = new Image();
    im.onload = () => { source = im; zoom = 1; ox = oy = 0; zoomEl.value = "1"; info.textContent = "Fais glisser la photo avec le doigt pour la déplacer, et règle le zoom."; rendre(); };
    im.onerror = () => { avisLocal("Cette photo n'a pas pu s'ouvrir."); };
    im.src = url;
  };
  const zoomEl = h("input", { type: "range", min: 1, max: 4, step: 0.05, value: 1, "aria-label": "Zoom" }) as HTMLInputElement;
  zoomEl.oninput = () => { zoom = Number(zoomEl.value); if (source) rendre(); };
  let depart: { x: number; y: number; ox: number; oy: number } | null = null;
  cv.addEventListener("pointerdown", (e) => { if (!source) return; cv.setPointerCapture(e.pointerId); depart = { x: e.clientX, y: e.clientY, ox, oy }; });
  cv.addEventListener("pointermove", (e) => { if (!depart || !source) return; const r = cv.getBoundingClientRect(), { s } = region(); ox = depart.ox - ((e.clientX - depart.x) / r.width) * s; oy = depart.oy - ((e.clientY - depart.y) / r.height) * s; rendre(); });
  const fin = () => { depart = null; }; cv.addEventListener("pointerup", fin); cv.addEventListener("pointercancel", fin);
  const envoyer = () => { if (!source) { avisLocal("Choisis d'abord une photo."); return; } afficher(courante); };
  ap.dessiner(courante); rendre();
  return page("Image", [
    h("div", { class: "carte" }, h("label", { class: "btn btn--grand", for: "choix-photo", role: "button", tabindex: 0 }, "Choisir une photo"), entree, info),
    h("div", { class: "carte" }, h("div", { class: "grille-boite" }, cv), h("label", { class: "champ" }, h("span", {}, "Zoom"), zoomEl),
      h("button", { class: "btn btn--petit", type: "button", onclick: () => { zoom = 1; ox = oy = 0; zoomEl.value = "1"; if (source) rendre(); } }, "Recentrer")),
    h("div", { class: "carte" }, h("h2", {}, "Ce que l'écran affichera"), ap.el),
    h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: envoyer }, "Afficher sur l'écran")),
  ]);
}
