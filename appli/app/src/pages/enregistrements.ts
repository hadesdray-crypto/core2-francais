import { h } from "../util";
import * as B from "../led/bibliotheque";
import type { Elem, Type } from "../led/bibliotheque";
import { copierExport, exporterElems, fenetreImporter, listeEnregistrements } from "../biblio-ui";
import { avisLocal, ouvrir, page, type Ecran } from "../ui";
import { ecranTexte } from "./texte";
import { ecranDessin } from "./dessin";
import { ecranImage } from "./image";
import { ecranCreateur } from "./lettrage";

export function ouvrirElement(e: Elem) {
  if (e.type === "texte") ouvrir(ecranTexte({ elem: e }));
  else if (e.type === "dessin" || e.type === "animation") ouvrir(ecranDessin({ elem: e }));
  else if (e.type === "photo") ouvrir(ecranImage({ photo: e.id }));
  else if (e.type === "police") ouvrir(ecranCreateur(e.id));
  else avisLocal("Type inconnu.");
}
/** Page « Mes enregistrements » : tout ce qui a été gardé, rangé, trié, avec export et import. */
export function ecranEnregistrements(types?: Type[]): Ecran {
  B.recharger();
  const tous = B.TYPES.map((t) => t.id), memo = h("p", { class: "note" });
  const majMemoire = () => { const n = B.memoireUtilisee(), pct = Math.round((n / 5_000_000) * 100); memo.textContent = `${B.compter()} enregistrement${B.compter() > 1 ? "s" : ""} · mémoire utilisée : environ ${pct} %` + (pct >= 80 ? ". Elle se remplit : exporte puis supprime des photos." : "."); };
  const liste = listeEnregistrements({ types: tous, vide: "Rien n'est encore enregistré. Crée un texte, un dessin, une photo ou un lettrage, puis touche « Enregistrer ».", ouvrir: ouvrirElement, complet: true, typeInitial: types && types.length === 1 ? types[0] : "tous", surChangement: majMemoire });
  majMemoire();
  const el = page("Mes enregistrements", [
    h("div", { class: "carte" }, h("p", { class: "note" }, "Ici se trouve tout ce que tu as gardé : textes, photos transformées, dessins, animations et lettrages. Touche une vignette pour l'afficher sur l'écran."), memo),
    h("div", { class: "carte" }, h("h2", {}, "Garder une copie"), h("p", { class: "note" }, "L'export crée un fichier avec tous tes enregistrements. Tu peux le partager (messagerie, Drive…) puis le remettre plus tard avec « Importer »."),
      h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { exporterElems(); } }, "Exporter tout"), h("button", { class: "btn btn--grand", type: "button", onclick: () => copierExport() }, "Copier le texte de l'export"), h("button", { class: "btn btn--grand", type: "button", onclick: () => fenetreImporter(() => { liste.rafraichir(); majMemoire(); }) }, "Importer un fichier"))),
    h("div", { class: "carte" }, h("h2", {}, "Mes enregistrements"), liste.el),
  ]);
  return el;
}
