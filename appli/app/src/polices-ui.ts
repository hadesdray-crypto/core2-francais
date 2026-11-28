// Polices disponibles partout (fournies + lettrages créés) et choix de police par gros boutons avec aperçu immédiat.
import { h } from "./util";
import { elements } from "./led/bibliotheque";
import { POLICE_DEFAUT, POLICES, apercuPolice, donneesValides, policeDepuisDonnees, type DonneesPolice, type Police } from "./led/lettrage";
import { hexVersRgb } from "./led/image";
import { L, type Rgb } from "./led/png";

const cache = new Map<string, { modif: number; p: Police }>();
/** Toutes les polices : celles de l'application, puis les lettrages créés par l'utilisateur. */
export function toutesPolices(): Police[] {
  const crees: Police[] = [];
  for (const e of elements({ types: ["police"], tri: "ancien" })) {
    if (!donneesValides(e.donnees)) continue;
    let c = cache.get(e.id); if (!c || c.modif !== e.modif) { c = { modif: e.modif, p: policeDepuisDonnees(e.id, { ...(e.donnees as DonneesPolice), nom: e.nom }) }; cache.set(e.id, c); }
    crees.push(c.p);
  }
  return [...POLICES, ...crees];
}
export const policeParId = (id: string): Police => toutesPolices().find((p) => p.id === id) ?? POLICES.find((p) => p.id === POLICE_DEFAUT)!;
export function dessinerSur(cv: HTMLCanvasElement, img: Rgb) { const g = cv.getContext("2d")!, d = g.createImageData(L, L); for (let i = 0, j = 0; i < img.length; i += 3, j += 4) { d.data[j] = img[i]; d.data[j + 1] = img[i + 1]; d.data[j + 2] = img[i + 2]; d.data[j + 3] = 255; } g.putImageData(d, 0, 0); }

/** Grille de gros boutons : un par police, avec l'aperçu 32×32 du texte dans cette police. */
export function choixPolice(courante: string, surChoix: (id: string) => void, texteApercu: () => string, couleur: () => string): { el: HTMLElement; maj: () => void; fixer: (id: string) => void } {
  const boite = h("div", { class: "grille-polices", role: "group", "aria-label": "Choix de la police" });
  let id = courante;
  const construire = () => {
    boite.replaceChildren();
    for (const p of toutesPolices()) {
      const cv = h("canvas", { class: "mini mini--police", width: L, height: L, "aria-hidden": "true" }) as HTMLCanvasElement;
      const b = h("button", { class: "btn btn--police" + (p.id === id ? " is-on" : ""), type: "button", "data-p": p.id, "aria-pressed": String(p.id === id), "aria-label": "Police " + p.nom,
        onclick: () => { id = p.id; maj(); surChoix(p.id); } }, cv, h("span", {}, p.nom), p.cree ? h("small", {}, "Mon lettrage") : null);
      boite.append(b);
    }
  };
  function maj() {
    if (boite.querySelectorAll("button").length !== toutesPolices().length) construire();
    const t = texteApercu() || " ", c = hexVersRgb(couleur());
    for (const p of toutesPolices()) {
      const b = boite.querySelector(`button[data-p="${CSS.escape(p.id)}"]`) as HTMLElement | null; if (!b) continue;
      b.classList.toggle("is-on", p.id === id); b.setAttribute("aria-pressed", String(p.id === id));
      dessinerSur(b.querySelector("canvas") as HTMLCanvasElement, apercuPolice(p, t, c));
    }
  }
  construire(); maj();
  return { el: boite, maj, fixer: (x) => { id = x; maj(); } };
}
