// Éléments communs de l'interface : navigation (flèche retour d'Android comprise), fenêtres, barre du haut, aperçu 32×32, palette.
import { appeler, moduleDisponible } from "./natif";
import { h } from "./util";
import { libelle, surEtat, surImage } from "./led/lien";
import { L, type Rgb } from "./led/png";
import { hexVersRgb } from "./led/image";

export type Ecran = { nom: string; el: HTMLElement; detruire?: () => void };
const racine = () => document.getElementById("root")!;
const pile: Ecran[] = [];
export const ecranCourant = () => pile[pile.length - 1]?.nom ?? "Accueil";
export const crochets: { connexion?: () => Ecran; surChangement?: (nom: string) => void; bibliotheque?: (types?: ("texte" | "photo" | "dessin" | "animation" | "police")[]) => Ecran } = {};

function monter(e: Ecran) { racine().replaceChildren(e.el); crochets.surChangement?.(e.nom); }
export function ouvrir(e: Ecran) { pile.push(e); history.pushState({ n: pile.length }, ""); monter(e); }
export function demarrerNavigation(accueil: Ecran) {
  pile.length = 0; pile.push(accueil);
  // une entrée d'historique « sous » l'accueil : la flèche retour d'Android sur l'accueil ouvre « Quitter ? » au lieu de fermer d'un coup
  history.replaceState({ n: 0 }, ""); history.pushState({ n: 1 }, ""); monter(accueil);
  window.addEventListener("popstate", () => { if (history.state?.n === undefined || history.state.n < pile.length) retour(); });
}
export function remplacerRacine(e: Ecran) { racine().replaceChildren(e.el); }
function retour() {
  if (pile.length <= 1) { demanderQuitter(); return; }
  const e = pile.pop()!; try { e.detruire?.(); } catch { /* déjà détruit */ }
  monter(pile[pile.length - 1]);
}
function demanderQuitter() {
  fenetre("Quitter ?", h("p", {}, "Tu veux fermer l'application ?"), [
    ["Rester", () => {}], ["Quitter", () => { if (moduleDisponible("App")) appeler("App", "exitApp").catch(() => history.back()); else history.back(); }],
  ]);
  history.pushState({ n: pile.length }, "");
}
/** Fenêtre qui défile, avec les boutons toujours visibles en bas. Le dernier bouton est le principal. */
export function fenetre(titre: string, contenu: Node, actions: [string, () => void][] = [["Fermer", () => {}]]) {
  const v = h("div", { class: "voile", role: "dialog", "aria-modal": "true", "aria-label": titre });
  const fermer = () => v.remove();
  v.append(h("div", { class: "fenetre" }, h("div", { class: "fenetre__corps" }, h("h2", {}, titre), contenu),
    h("div", { class: "fenetre__pied" }, ...actions.map(([t, fn], i) => h("button", { class: "btn" + (i === actions.length - 1 && actions.length > 1 ? " btn--or" : ""), type: "button", onclick: () => { fermer(); fn(); } }, t)))));
  document.body.append(v); return fermer;
}
function haut(titre: string, accueil: boolean): { el: HTMLElement; bandeau: HTMLElement; arret: () => void } {
  const retourBtn = accueil ? null : h("button", { class: "btn btn--petit", type: "button", onclick: () => history.back(), "aria-label": "Retour" }, "Retour");
  const el = h("header", { class: "haut" }, retourBtn, h("h1", {}, titre));
  // bandeau simple sous le titre : « Relié par le Core2 » / « Relié en direct » / « Pas relié » ; il ouvre la page Connexion
  const bandeau = h("button", { class: "puce bandeau", type: "button", "aria-label": "État de l'écran : toucher pour ouvrir la page Connexion", onclick: () => { const c = crochets.connexion; if (c && ecranCourant() !== "Connexion") ouvrir(c()); } });
  const arret = surEtat((e) => { bandeau.textContent = e.occupe ? "Connexion en cours…" : libelle(e.mode); bandeau.className = "puce bandeau puce--" + (e.occupe ? "attente" : e.mode); });
  return { el, bandeau, arret };
}
/** Page standard : barre du haut + bandeau d'état + contenu qui défile. */
export function page(titre: string, contenu: Node[], opts: { accueil?: boolean; detruire?: () => void } = {}): Ecran {
  const hd = haut(titre, !!opts.accueil);
  const el = h("div", { class: "page" }, hd.el, hd.bandeau, h("main", { class: "corps" }, ...contenu));
  return { nom: titre, el, detruire: () => { hd.arret(); opts.detruire?.(); } };
}
/** Aperçu 32×32 agrandi. `suivre` : se met à jour avec la dernière image envoyée. */
export function apercu(suivre = false): { el: HTMLElement; dessiner: (img: Rgb) => void; arreter: () => void } {
  const cv = h("canvas", { class: "apercu", width: L, height: L, "aria-label": "Aperçu de l'écran 32 par 32" });
  const g = cv.getContext("2d")!;
  const dessiner = (img: Rgb) => { const d = g.createImageData(L, L); for (let i = 0, j = 0; i < img.length; i += 3, j += 4) { d.data[j] = img[i]; d.data[j + 1] = img[i + 1]; d.data[j + 2] = img[i + 2]; d.data[j + 3] = 255; } g.putImageData(d, 0, 0); };
  const arreter = suivre ? surImage(dessiner) : () => {};
  return { el: h("div", { class: "apercu-boite" }, cv), dessiner, arreter };
}
export const PALETTE = ["#ff2020", "#ff8000", "#ffe000", "#40e020", "#00d0b0", "#2090ff", "#4040ff", "#b030ff", "#ff40b0", "#ffffff", "#a0a0a0", "#8b5a2b"];
/** Palette de couleurs en boutons texte (nom de la couleur) ; `choisir` reçoit le code #rrggbb. */
export function palette(courante: string, choisir: (c: string) => void): HTMLElement {
  const NOMS = ["Rouge", "Orange", "Jaune", "Vert", "Turquoise", "Bleu clair", "Bleu", "Violet", "Rose", "Blanc", "Gris", "Marron"];
  const boite = h("div", { class: "palette", role: "group", "aria-label": "Couleurs" });
  const marquer = (c: string) => boite.querySelectorAll("button").forEach((b) => b.classList.toggle("is-on", (b as HTMLElement).dataset.c === c));
  PALETTE.forEach((c, i) => { const b = h("button", { type: "button", class: "teinte", "data-c": c, style: { background: c }, "aria-label": NOMS[i] + " " + c, title: NOMS[i], onclick: () => { marquer(c); choisir(c); } }); boite.append(b); });
  const libre = h("input", { type: "color", class: "teinte-libre", value: /^#[0-9a-f]{6}$/i.test(courante) ? courante : "#ff0000", "aria-label": "Autre couleur" }) as HTMLInputElement;
  libre.oninput = () => { marquer(""); choisir(libre.value); };
  boite.append(libre); marquer(courante); return boite;
}
export const couleurRgb = hexVersRgb;
let zoneAvis: HTMLElement | null = null, minuteurAvis: ReturnType<typeof setTimeout> | null = null;
/** Petit message qui s'efface tout seul, en bas de l'écran. */
export function avisLocal(texte: string) {
  if (!zoneAvis) { zoneAvis = h("div", { class: "avis", role: "status", "aria-live": "polite" }); document.body.append(zoneAvis); }
  zoneAvis.textContent = texte; zoneAvis.classList.add("is-on");
  if (minuteurAvis) clearTimeout(minuteurAvis); minuteurAvis = setTimeout(() => zoneAvis?.classList.remove("is-on"), 4500);
}
export const champ = (titre: string, ctrl: HTMLElement) => h("label", { class: "champ" }, h("span", {}, titre), ctrl);
export function choix(valeur: string, options: [string, string][], f: (v: string) => void): HTMLSelectElement {
  const s = h("select", {}, ...options.map(([v, t]) => h("option", { value: v }, t))) as HTMLSelectElement; s.value = valeur; s.onchange = () => f(s.value); return s;
}
