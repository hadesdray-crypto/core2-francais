// Réglage de vitesse commun (7 crans, du très lent au très rapide), mémorisé par animation. Les fonctions de calcul n'ont pas besoin de DOM.
import { ecrire, h, lire } from "../util";
export const NOMS_VITESSE = ["Très lent", "Lent", "Un peu lent", "Normal", "Un peu rapide", "Rapide", "Très rapide"];
const FACTEUR = [2.5, 1.8, 1.3, 1, 0.75, 0.55, 0.4];
export const CRAN_NORMAL = 3;
const borne = (c: number) => Math.max(0, Math.min(6, Math.round(Number.isFinite(c) ? c : CRAN_NORMAL)));
/** Délai d'une image de GIF, en centièmes de seconde, selon le cran (jamais moins de 4 : 25 images par seconde au plus). */
export const delaiGif = (base: number, cran: number) => Math.max(4, Math.round(base * FACTEUR[borne(cran)]));
/** Pause entre deux images envoyées en direct, en ms : jamais moins de 500 (2 images par seconde au plus). */
export const intervalleDirect = (cran: number) => [2000, 1500, 1000, 800, 650, 550, 500][borne(cran)];
/** Pixels de défilement par image pour le texte (le texte part toujours à 2 images par seconde au plus). */
export const pasTexte = (cran: number) => [1, 2, 3, 4, 6, 8, 10][borne(cran)];
/** Secondes par photo pour le diaporama. */
export const secondesDiaporama = (cran: number) => [30, 20, 10, 5, 3, 2, 1][borne(cran)];
export const vitesseMemorisee = (cle: string) => borne(lire<number>("vit." + cle, CRAN_NORMAL));
/** Curseur « Vitesse » (7 crans). `surChangement` est appelé tout de suite à chaque changement ; la valeur est gardée pour cette `cle`. */
export function curseurVitesse(cle: string, surChangement: (cran: number) => void, aide?: (cran: number) => string): { el: HTMLElement; valeur: () => number; fixer: (c: number) => void } {
  let cran = vitesseMemorisee(cle);
  const r = h("input", { type: "range", min: 0, max: 6, step: 1, value: cran, "aria-label": "Vitesse" }) as HTMLInputElement, t = h("span", { class: "vit-nom" });
  const maj = () => { t.textContent = NOMS_VITESSE[cran] + (aide ? " : " + aide(cran) : ""); r.setAttribute("aria-valuetext", NOMS_VITESSE[cran]); };
  r.oninput = () => { cran = borne(Number(r.value)); ecrire("vit." + cle, cran); maj(); surChangement(cran); };
  maj();
  return { el: h("label", { class: "champ" }, h("span", {}, "Vitesse"), r, t), valeur: () => cran, fixer: (c) => { cran = borne(c); r.value = String(cran); ecrire("vit." + cle, cran); maj(); } };
}
