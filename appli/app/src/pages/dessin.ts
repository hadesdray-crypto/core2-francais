import { h, lire, ecrire } from "../util";
import { afficher } from "../led/lien";
import { depuisBase64, hexVersRgb, nouvelleImage, pixel, remplir, versBase64 } from "../led/image";
import { L, type Rgb } from "../led/png";
import { modifier, reglages } from "../reglages";
import { avisLocal, fenetre, page, palette, type Ecran } from "../ui";

type Dessin = { nom: string; data: string };
export function ecranDessin(): Ecran {
  let img: Rgb = nouvelleImage(), couleur = reglages().couleur, outil: "crayon" | "gomme" | "remplir" = "crayon", auto = true;
  const histo: Rgb[] = [];
  const cv = h("canvas", { class: "grille-dessin", width: L, height: L, "aria-label": "Zone de dessin 32 par 32" });
  const g = cv.getContext("2d")!;
  const rendre = () => { const d = g.createImageData(L, L); for (let i = 0, j = 0; i < img.length; i += 3, j += 4) { d.data[j] = img[i]; d.data[j + 1] = img[i + 1]; d.data[j + 2] = img[i + 2]; d.data[j + 3] = 255; } g.putImageData(d, 0, 0); };
  const envoyer = () => afficher(img);
  const sauverEtat = () => { histo.push(new Uint8ClampedArray(img)); if (histo.length > 30) histo.shift(); };
  const finGeste = () => { if (auto) envoyer(); };
  const noir: [number, number, number] = [0, 0, 0];
  const poser = (x: number, y: number) => pixel(img, x, y, outil === "gomme" ? noir : hexVersRgb(couleur));
  const cellule = (e: PointerEvent) => { const r = cv.getBoundingClientRect(); return [Math.max(0, Math.min(L - 1, Math.floor(((e.clientX - r.left) / r.width) * L))), Math.max(0, Math.min(L - 1, Math.floor(((e.clientY - r.top) / r.height) * L)))] as const; };
  let dernier: readonly [number, number] | null = null;
  const ligne = (a: readonly [number, number], b: readonly [number, number]) => { let [x0, y0] = a; const [x1, y1] = b, dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1; let err = dx + dy; for (;;) { poser(x0, y0); if (x0 === x1 && y0 === y1) break; const e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } } };
  cv.addEventListener("pointerdown", (e) => {
    e.preventDefault(); cv.setPointerCapture(e.pointerId); const c = cellule(e); sauverEtat();
    if (outil === "remplir") { remplir(img, c[0], c[1], hexVersRgb(couleur)); rendre(); finGeste(); return; }
    dernier = c; poser(c[0], c[1]); rendre();
  });
  cv.addEventListener("pointermove", (e) => { if (!dernier) return; const c = cellule(e); ligne(dernier, c); dernier = c; rendre(); });
  const fin = () => { if (!dernier) return; dernier = null; finGeste(); };
  cv.addEventListener("pointerup", fin); cv.addEventListener("pointercancel", fin);
  const bout = (t: string, f: () => void, cl = "") => h("button", { class: "btn btn--petit " + cl, type: "button", onclick: f }, t);
  const outils = h("div", { class: "bascule", role: "group", "aria-label": "Outils" });
  const marquer = () => outils.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === outil; b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
  ([["crayon", "Crayon"], ["gomme", "Gomme"], ["remplir", "Remplir"]] as const).forEach(([v, t]) => outils.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { outil = v; marquer(); } }, t)));
  marquer();
  const eff = () => { sauverEtat(); img = nouvelleImage(); rendre(); finGeste(); };
  const annuler = () => { const p = histo.pop(); if (!p) { avisLocal("Rien à annuler."); return; } img = p; rendre(); finGeste(); };
  const liste = (): Dessin[] => lire<Dessin[]>("dessins", []);
  const enregistrer = () => {
    const l = liste(), nom = h("input", { type: "text", value: "Dessin " + (l.length + 1), maxlength: 30, "aria-label": "Nom du dessin" }) as HTMLInputElement;
    fenetre("Enregistrer le dessin", h("label", { class: "champ" }, h("span", {}, "Nom du dessin"), nom), [["Annuler", () => {}], ["Enregistrer", () => { const n = nom.value.trim() || "Dessin " + (l.length + 1); ecrire("dessins", [...l, { nom: n, data: versBase64(img) }]); avisLocal("Dessin enregistré : " + n); }]]);
  };
  const mesDessins = () => {
    const corps = h("div", {}), remplirListe = () => {
      const l = liste(); corps.replaceChildren();
      if (!l.length) corps.append(h("p", {}, "Tu n'as encore enregistré aucun dessin."));
      l.forEach((d, i) => corps.append(h("div", { class: "rang" }, h("span", { class: "rang__nom" }, d.nom),
        h("button", { class: "btn btn--petit", type: "button", onclick: () => { sauverEtat(); img = depuisBase64(d.data); rendre(); finGeste(); fermer(); } }, "Ouvrir"),
        h("button", { class: "btn btn--petit", type: "button", onclick: () => { ecrire("dessins", liste().filter((_, k) => k !== i)); remplirListe(); } }, "Supprimer"))));
    };
    remplirListe(); const fermer = fenetre("Mes dessins", corps, [["Fermer", () => {}]]);
  };
  const casec = h("input", { type: "checkbox", id: "auto-dessin", checked: true }) as HTMLInputElement; casec.onchange = () => { auto = casec.checked; };
  rendre();
  const pal = palette(couleur, (c) => { couleur = c; modifier({ couleur: c }); if (outil === "gomme") { outil = "crayon"; marquer(); } });
  return page("Dessin", [
    h("div", { class: "carte" }, h("div", { class: "grille-boite" }, cv), h("p", { class: "note" }, "Dessine avec le doigt sur la grille : chaque carré est un point de l'écran.")),
    h("div", { class: "carte" }, outils, pal, h("div", { class: "rangee" }, bout("Annuler", annuler), bout("Tout effacer", eff))),
    h("div", { class: "carte" }, h("label", { class: "case", for: "auto-dessin" }, casec, " Envoyer à l'écran pendant que je dessine")),
    h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: envoyer }, "Envoyer à l'écran"),
      h("div", { class: "rangee" }, bout("Enregistrer", enregistrer), bout("Mes dessins", mesDessins))),
  ]);
}
