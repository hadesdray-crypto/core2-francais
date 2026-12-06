// Section « Comportement » : comment l'écran vit avec le Core2 (règles lues et écrites sur le Core2).
import { h } from "../util";
import * as core2 from "../led/core2";
import { page, type Ecran } from "../ui";

const AFFICHAGES: [string, string][] = [["infos", "Infos"], ["horloge", "Horloge"], ["photo", "Photos"], ["gif", "GIF"], ["personnage", "Personnage"], ["diaporama", "Diaporama"]];
const REACTIONS: [string, string][] = [["repas", "Repas"], ["jeu", "Jeu"], ["colere", "Colère"], ["branche", "Branchement"], ["message", "Message"]];
export function ecranComportement(): Ecran {
  const msg = h("p", { class: "gros-msg", role: "status" }), corps = h("div", {});
  let regles: core2.Regles = {};
  const chp = (titre: string, ctrl: HTMLElement) => h("label", { class: "champ" }, h("span", {}, titre), ctrl);
  const nombre = (k: string, titre: string, min: number, max: number, aide: string) => { const i = h("input", { type: "number", min, max, inputmode: "numeric", value: String(regles[k] ?? ""), "aria-label": titre }) as HTMLInputElement; i.onchange = () => { regles[k] = Number(i.value); }; return chp(titre + " (" + aide + ")", i); };
  const curseur = (k: string, titre: string) => { const v = h("span", { class: "note" }, `${Number(regles[k] ?? 0)} %`); const i = h("input", { type: "range", min: 0, max: 100, step: 1, value: String(Number(regles[k] ?? 0)), "aria-label": titre }) as HTMLInputElement; i.oninput = () => { regles[k] = Number(i.value); v.textContent = i.value + " %"; }; return chp(titre, h("div", {}, i, v)); };
  const heure = (k: string, titre: string) => {
    const x = regles[k]; const texte = typeof x === "string";
    const i = h("input", { type: texte ? "time" : "number", min: 0, max: 23, value: String(x ?? ""), "aria-label": titre }) as HTMLInputElement; i.onchange = () => { regles[k] = texte ? i.value : Number(i.value); }; return chp(titre + (texte ? "" : " (heure de 0 à 23)"), i);
  };
  const oui = (titre: string, lire: () => boolean, ecrire: (v: boolean) => void) => { const i = h("input", { type: "checkbox", checked: lire(), "aria-label": titre }) as HTMLInputElement; i.onchange = () => ecrire(i.checked); return h("label", { class: "champ champ--case" }, i, h("span", {}, titre)); };
  const montrer = () => {
    const sel = h("select", { "aria-label": "Ce que l'écran montre par défaut" }, ...AFFICHAGES.map(([v, t]) => h("option", { value: v }, t))) as HTMLSelectElement; sel.value = String(regles.affichage_defaut ?? "infos"); sel.onchange = () => { regles.affichage_defaut = sel.value; };
    const react = (regles.reactions ??= {} as Record<string, boolean>) as Record<string, boolean>;
    corps.replaceChildren(
      h("div", { class: "carte" }, h("h2", {}, "Ce que montre l'écran"), chp("Affichage par défaut", sel), nombre("rotation_s", "Changer d'affichage toutes les", 0, 3600, "secondes, 0 pour ne pas changer"), nombre("priorite_appli_s", "Ce que l'appli envoie reste affiché", 0, 3600, "secondes")),
      h("div", { class: "carte" }, h("h2", {}, "Réactions de l'écran"), ...REACTIONS.map(([k, t]) => oui(t, () => !!react[k], (v) => { react[k] = v; }))),
      h("div", { class: "carte" }, h("h2", {}, "Lumière"), curseur("lum", "Luminosité de jour"), curseur("lum_nuit", "Luminosité de nuit"), heure("nuit_debut", "La nuit commence à"), heure("nuit_fin", "La nuit finit à"), oui("Éteindre l'écran la nuit", () => !!regles.eteindre_nuit, (v) => { regles.eteindre_nuit = v; })),
      h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { enregistrer(); } }, "Enregistrer sur le Core2"), h("button", { class: "btn btn--grand", type: "button", onclick: () => { lire(); } }, "Relire depuis le Core2")));
  };
  const lire = async () => { msg.textContent = "Lecture des réglages sur le Core2…"; try { regles = await core2.lireRegles(); montrer(); msg.textContent = "Réglages lus sur le Core2."; } catch (e) { corps.replaceChildren(h("div", { class: "actions" }, h("button", { class: "btn btn--grand", type: "button", onclick: () => { lire(); } }, "Réessayer"))); msg.textContent = e instanceof core2.CoreAncien ? e.message : "Core2 injoignable : " + (e instanceof Error ? e.message : String(e)); } };
  const enregistrer = async () => { msg.textContent = "Enregistrement…"; try { await core2.ecrireRegles(regles); msg.textContent = "Réglages enregistrés sur le Core2."; } catch (e) { msg.textContent = e instanceof Error ? e.message : String(e); } };
  lire();
  return page("Comportement", [h("div", { class: "carte" }, h("p", { class: "note" }, "Ces réglages vivent dans le Core2 : ils restent même quand le téléphone est éteint."), msg), corps]);
}
