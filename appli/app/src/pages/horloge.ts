import { h } from "../util";
import { modifier, reglages } from "../reglages";
import { afficher } from "../led/lien";
import * as core2 from "../led/core2";
import { hexVersRgb, imageHorloge } from "../led/image";
import { parler } from "../voix";
import { apercu, avisLocal, page, palette, type Ecran } from "../ui";

export function ecranHorloge(): Ecran {
  let couleur = reglages().couleur, minuteur: ReturnType<typeof setTimeout> | null = null;
  const ap = apercu(), etatTxt = h("p", { class: "note" }, "L'heure s'affiche sur l'écran, une image par minute, tant que l'application reste ouverte.");
  const vue = () => { const i = imageHorloge(new Date(), hexVersRgb(couleur)); ap.dessiner(i); return i; };
  const tic = () => { afficher(vue()); const d = new Date(); minuteur = setTimeout(tic, (60 - d.getSeconds()) * 1000 - d.getMilliseconds() + 50); };
  const arreter = () => { if (minuteur) clearTimeout(minuteur); minuteur = null; btn.textContent = "Afficher l'heure"; etatTxt.textContent = "Horloge arrêtée. L'écran garde la dernière heure affichée."; };
  const btn: HTMLButtonElement = h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { if (minuteur) { arreter(); return; } tic(); btn.textContent = "Arrêter l'horloge"; etatTxt.textContent = "Horloge en marche : une image par minute."; parler("Horloge lancée"); } }, "Afficher l'heure");
  vue();
  const parCore2 = async () => { try { await core2.commande({ mode: "horloge" }); avisLocal("Le Core2 affiche l'horloge tout seul."); etatTxt.textContent = "Le Core2 gère l'horloge : tu peux fermer l'application."; } catch (e) { avisLocal("Le Core2 ne répond pas : " + (e instanceof Error ? e.message : String(e))); } };
  return page("Horloge", [
    h("div", { class: "carte" }, ap.el, etatTxt),
    h("div", { class: "carte" }, h("label", { class: "champ" }, h("span", {}, "Couleur de l'heure"), palette(couleur, (c) => { couleur = c; modifier({ couleur: c }); vue(); if (minuteur) afficher(vue()); }))),
    h("div", { class: "actions" }, btn, h("button", { class: "btn btn--grand", type: "button", onclick: parCore2 }, "Demander l'horloge au Core2"),
      h("p", { class: "note" }, "Avec le Core2, l'horloge continue même quand l'application est fermée.")),
  ], { detruire: () => { if (minuteur) clearTimeout(minuteur); minuteur = null; } });
}
