// Éléments d'interface du rangement « Mes enregistrements » : liste avec aperçu, enregistrer sous un nom, gérer, exporter, importer.
import { h } from "./util";
import * as B from "./led/bibliotheque";
import type { Elem, Tri, Type } from "./led/bibliotheque";
import { afficher } from "./led/lien";
import { depuisBase64 } from "./led/image";
import { L } from "./led/png";
import { avisLocal, fenetre } from "./ui";
import { copierTexte, lireFichier, partagerFichier } from "./partage";

const PLEINE = "La mémoire du téléphone est pleine : supprime des enregistrements pour continuer.";
export function vignette(apercuB64: string, classe = "vignette"): HTMLCanvasElement {
  const c = h("canvas", { class: classe, width: L, height: L }) as HTMLCanvasElement, g = c.getContext("2d")!;
  try { const im = depuisBase64(apercuB64 || ""), d = g.createImageData(L, L); for (let i = 0, j = 0; i < im.length; i += 3, j += 4) { d.data[j] = im[i]; d.data[j + 1] = im[i + 1]; d.data[j + 2] = im[i + 2]; d.data[j + 3] = 255; } g.putImageData(d, 0, 0); } catch { /* aperçu absent : case noire */ }
  return c;
}
const selectDossier = (valeur: string, avecNouveau: boolean) => {
  const s = h("select", { "aria-label": "Dossier" }, h("option", { value: "" }, "Hors dossier"), ...B.dossiers().map((d) => h("option", { value: d.id }, d.nom)), avecNouveau ? h("option", { value: "__nouveau" }, "Nouveau dossier…") : null) as HTMLSelectElement;
  s.value = valeur; return s;
};
const champTexte = (titre: string, valeur: string, max = B.MAX_NOM) => { const i = h("input", { type: "text", value: valeur, maxlength: max, "aria-label": titre }) as HTMLInputElement; return { i, el: h("label", { class: "champ" }, h("span", {}, titre), i) }; };
function dossierChoisi(sel: HTMLSelectElement, nouveau: HTMLInputElement): string | null {
  if (sel.value !== "__nouveau") return sel.value;
  const d = B.nouveauDossier(nouveau.value); if (!d) { avisLocal("Écris un nom pour le nouveau dossier."); return null; } return d.id;
}

/** Fenêtre « Enregistrer sous un nom » : nom + dossier. Avec `existant`, on peut aussi remplacer l'enregistrement d'origine. */
export function fenetreEnregistrer(o: { type: Type; nomDefaut: string; donnees: () => unknown; apercu: () => string; existant?: Elem | null; apres?: (e: Elem) => void; titre?: string }) {
  const ex = o.existant && B.trouver(o.existant.id) ? B.trouver(o.existant.id)! : null;
  const nom = champTexte("Nom", ex ? ex.nom : o.nomDefaut), dos = selectDossier(ex?.dossier ?? "", true), nouveau = h("input", { type: "text", maxlength: B.MAX_NOM, placeholder: "Nom du nouveau dossier", "aria-label": "Nom du nouveau dossier" }) as HTMLInputElement;
  const zoneNouveau = h("div", {}), etiquetteNouveau = h("label", { class: "champ" }, h("span", {}, "Nom du nouveau dossier"), nouveau);
  dos.onchange = () => { if (dos.value === "__nouveau") zoneNouveau.replaceChildren(etiquetteNouveau); else zoneNouveau.replaceChildren(); };
  const garder = (remplacer: boolean) => {
    const d = dossierChoisi(dos, nouveau); if (d === null) return false;
    let e: Elem | null;
    if (remplacer && ex) { e = B.mettreAJour(ex.id, { donnees: o.donnees(), apercu: o.apercu(), nom: nom.i.value }) && B.deplacer(ex.id, d) ? B.trouver(ex.id) : null; }
    else e = B.ajouter(o.type, nom.i.value.trim() || o.nomDefaut, o.donnees(), o.apercu(), { dossier: d });
    if (!e) { avisLocal(PLEINE); return false; }
    avisLocal("Enregistré : « " + e.nom + " »."); o.apres?.(e); return true;
  };
  const actions: [string, () => void][] = [["Annuler", () => {}]];
  if (ex) actions.push(["Enregistrer une copie", () => { garder(false); }], ["Remplacer l'ancien", () => { garder(true); }]); else actions.push(["Enregistrer", () => { garder(false); }]);
  fenetre(o.titre ?? "Enregistrer", h("div", {}, h("p", { class: "note" }, ex ? `Tu travailles sur « ${ex.nom} ». Remplace-le, ou garde une copie sous un autre nom.` : "Donne un nom pour le retrouver, et choisis un dossier si tu veux le ranger."), nom.el, h("label", { class: "champ" }, h("span", {}, "Dossier"), dos), zoneNouveau), actions);
}
export async function exporterElems(ids?: string[], nom = "ecran-led-enregistrements") {
  const json = B.exporter(ids);
  const r = await partagerFichier(nom + ".json", json);
  avisLocal(r === "partage" ? "Fichier prêt à être gardé." : r === "telecharge" ? "Fichier enregistré dans les téléchargements du téléphone." : "Export impossible : tu peux copier le texte à la place.");
  return r;
}
/** Fenêtre « Gérer » : renommer, ranger dans un dossier, dupliquer, exporter, supprimer (avec confirmation). */
export function fenetreGerer(e: Elem, apres: () => void) {
  const nom = champTexte("Nom", e.nom), dos = selectDossier(e.dossier, true), nouveau = h("input", { type: "text", maxlength: B.MAX_NOM, "aria-label": "Nom du nouveau dossier" }) as HTMLInputElement;
  const zoneNouveau = h("div", {}), etiquetteNouveau = h("label", { class: "champ" }, h("span", {}, "Nom du nouveau dossier"), nouveau);
  dos.onchange = () => { if (dos.value === "__nouveau") zoneNouveau.replaceChildren(etiquetteNouveau); else zoneNouveau.replaceChildren(); };
  const date = new Date(e.cree).toLocaleDateString("fr-FR", { day: "numeric", month: "long", year: "numeric" });
  fenetre("Gérer « " + e.nom + " »", h("div", {}, h("p", { class: "note" }, `${B.nomType(e.type)} créé le ${date}.`), h("div", { class: "apercu-boite apercu-boite--petit" }, vignette(e.apercu, "apercu")), nom.el, h("label", { class: "champ" }, h("span", {}, "Dossier"), dos), zoneNouveau), [
    ["Fermer", () => {}],
    ["Dupliquer", () => { if (B.dupliquer(e.id)) avisLocal("Copie créée."); else avisLocal(PLEINE); apres(); }],
    ["Exporter", () => { exporterElems([e.id], "ecran-led-" + (e.nom.replace(/[^\p{L}\p{N}]+/gu, "-").toLowerCase() || "element")); }],
    ["Supprimer", () => fenetre("Supprimer cet enregistrement ?", h("p", {}, `« ${e.nom} » sera retiré de tes enregistrements. Tu ne pourras pas le récupérer (sauf si tu en as gardé une copie exportée).`), [["Garder", () => {}], ["Supprimer", () => { B.supprimer(e.id); avisLocal("Supprimé."); apres(); }]])],
    ["Enregistrer", () => { const d = dossierChoisi(dos, nouveau); if (d === null) return; if (B.renommer(e.id, nom.i.value) && B.deplacer(e.id, d)) avisLocal("Changements enregistrés."); else avisLocal(PLEINE); apres(); }],
  ]);
}
/** Fenêtre d'import : un fichier d'export, ou son texte collé. */
export function fenetreImporter(apres: () => void) {
  const bilan = (b: B.BilanImport) => { if (b.erreur) { avisLocal(b.erreur); return false; } avisLocal(`${b.ajoutes} enregistrement${b.ajoutes > 1 ? "s" : ""} importé${b.ajoutes > 1 ? "s" : ""}${b.ignores ? `, ${b.ignores} ignoré${b.ignores > 1 ? "s" : ""}` : ""}.`); apres(); return true; };
  let ferme: () => void = () => {};
  const fichier = h("input", { type: "file", accept: ".json,application/json,text/plain", hidden: true, id: "import-fichier" }) as HTMLInputElement;
  fichier.onchange = async () => { const f = fichier.files?.[0]; if (!f) return; try { if (bilan(B.importer(await lireFichier(f)))) ferme(); } catch { avisLocal("Ce fichier n'a pas pu être lu."); } };
  const zone = h("textarea", { rows: 4, placeholder: "Colle ici le contenu d'un export", "aria-label": "Contenu à importer" }) as HTMLTextAreaElement;
  ferme = fenetre("Importer", h("div", {}, h("p", { class: "note" }, "Choisis un fichier gardé avec « Exporter ». Rien n'est effacé : les enregistrements du fichier sont ajoutés aux tiens."),
    h("button", { class: "btn btn--grand", type: "button", onclick: () => { fichier.value = ""; fichier.click(); } }, "Choisir un fichier"), fichier,
    h("label", { class: "champ" }, h("span", {}, "Ou colle le texte"), zone)), [["Annuler", () => {}], ["Importer le texte collé", () => { if (!zone.value.trim()) { avisLocal("Colle d'abord le texte à importer."); return; } bilan(B.importer(zone.value)); }]]);
}
export async function copierExport(ids?: string[]) { avisLocal((await copierTexte(B.exporter(ids))) ? "Texte copié : colle-le où tu veux le garder." : "Copie impossible sur ce téléphone."); }

export type OptionsListe = {
  types: Type[]; vide: string; ouvrir: (e: Elem) => void; libelleOuvrir?: string;
  afficher?: (e: Elem) => void; complet?: boolean; surChangement?: () => void; typeInitial?: Type | "tous";
};
/** Liste des enregistrements : recherche, tri, dossier ; en mode `complet`, aussi les types, la gestion des dossiers, l'export et l'import. */
export function listeEnregistrements(o: OptionsListe): { el: HTMLElement; rafraichir: () => void } {
  let tri: Tri = "recent", dossier = "*", recherche = "", type: Type | "tous" = o.typeInitial ?? "tous";
  const grille = h("div", { class: "grille-album" }), compte = h("p", { class: "note", role: "status" });
  const rech = h("input", { type: "text", placeholder: "Chercher par nom", "aria-label": "Chercher" }) as HTMLInputElement;
  const selTri = h("select", { "aria-label": "Trier par" }, ...B.TRIS.map(([v, t]) => h("option", { value: v }, t))) as HTMLSelectElement;
  const selDos = h("select", { "aria-label": "Dossier affiché" }) as HTMLSelectElement;
  const zoneTypes = h("div", { class: "bascule", role: "group", "aria-label": "Type" }), zoneDos = h("div", { class: "rangee" }), labDos = h("label", { class: "champ" }, h("span", {}, "Dossier"), selDos);
  const types = () => (type === "tous" ? o.types : [type]);
  const afficherElem = o.afficher ?? ((e: Elem) => { afficher(depuisBase64(e.apercu)); avisLocal("« " + e.nom + " » est affiché sur l'écran."); });
  function majDossiers() {
    const cible = dossier; selDos.replaceChildren(h("option", { value: "*" }, "Tous les dossiers"), h("option", { value: "" }, "Hors dossier"), ...B.dossiers().map((d) => h("option", { value: d.id }, d.nom)));
    if (cible !== "*" && cible !== "" && !B.dossiers().some((d) => d.id === cible)) dossier = "*"; selDos.value = dossier;
    labDos.style.display = B.dossiers().length || dossier !== "*" ? "" : "none";
    const reel = dossier !== "*" && dossier !== "";
    zoneDos.querySelectorAll<HTMLButtonElement>("button[data-d]").forEach((b) => { if (b.dataset.d === "gerer") b.style.display = reel ? "" : "none"; });
  }
  function rafraichir() {
    majDossiers();
    zoneTypes.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === type; b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
    const l = B.elements({ types: types(), dossier, recherche, tri }); grille.replaceChildren();
    compte.textContent = l.length ? `${l.length} enregistrement${l.length > 1 ? "s" : ""}` : "";
    if (!l.length) { grille.append(h("p", { class: "note" }, recherche || dossier !== "*" || type !== "tous" ? "Rien ne correspond à ta recherche." : o.vide)); return; }
    for (const e of l) {
      grille.append(h("div", { class: "album-cell", "data-id": e.id },
        h("button", { class: "vignette-btn", type: "button", "aria-label": "Afficher « " + e.nom + " » sur l'écran", onclick: () => afficherElem(e) }, vignette(e.apercu)),
        h("p", { class: "note centre nom-elem" }, e.nom),
        h("p", { class: "petit centre" }, B.nomType(e.type) + (e.dossier ? " · " + B.nomDossier(e.dossier) : "")),
        h("button", { class: "btn btn--petit", type: "button", "aria-label": (o.libelleOuvrir ?? "Ouvrir") + " « " + e.nom + " »", onclick: () => o.ouvrir(e) }, o.libelleOuvrir ?? "Ouvrir"),
        h("button", { class: "btn btn--petit", type: "button", "aria-label": "Gérer « " + e.nom + " »", onclick: () => fenetreGerer(e, () => { rafraichir(); o.surChangement?.(); }) }, "Gérer")));
    }
  }
  rech.oninput = () => { recherche = rech.value; rafraichir(); };
  selTri.onchange = () => { tri = selTri.value as Tri; rafraichir(); };
  selDos.onchange = () => { dossier = selDos.value; rafraichir(); };
  const nouveau = () => { const n = h("input", { type: "text", maxlength: B.MAX_NOM, "aria-label": "Nom du dossier" }) as HTMLInputElement; fenetre("Nouveau dossier", h("label", { class: "champ" }, h("span", {}, "Nom du dossier"), n), [["Annuler", () => {}], ["Créer", () => { const d = B.nouveauDossier(n.value); if (!d) { avisLocal("Écris un nom pour le dossier."); return; } dossier = d.id; avisLocal("Dossier créé : " + d.nom); rafraichir(); }]]); };
  const gererDossier = () => {
    const d = B.dossiers().find((x) => x.id === dossier); if (!d) return; const n = h("input", { type: "text", value: d.nom, maxlength: B.MAX_NOM, "aria-label": "Nom du dossier" }) as HTMLInputElement;
    fenetre("Dossier « " + d.nom + " »", h("div", {}, h("p", { class: "note" }, "Supprimer un dossier ne supprime pas son contenu : les enregistrements retournent « hors dossier »."), h("label", { class: "champ" }, h("span", {}, "Nom du dossier"), n)), [
      ["Fermer", () => {}],
      ["Supprimer le dossier", () => fenetre("Supprimer ce dossier ?", h("p", {}, `Le dossier « ${d.nom} » sera supprimé. Ses enregistrements sont gardés, hors dossier.`), [["Garder", () => {}], ["Supprimer", () => { B.supprimerDossier(d.id); dossier = "*"; avisLocal("Dossier supprimé."); rafraichir(); }]])],
      ["Renommer", () => { if (B.renommerDossier(d.id, n.value)) avisLocal("Dossier renommé."); else avisLocal("Écris un nom pour le dossier."); rafraichir(); }],
    ]);
  };
  if (o.complet) {
    const tous: [Type | "tous", string][] = [["tous", "Tout"], ...B.TYPES.filter((t) => o.types.includes(t.id)).map((t) => [t.id, t.pluriel] as [Type, string])];
    tous.forEach(([v, t]) => zoneTypes.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { type = v; rafraichir(); } }, t)));
    zoneDos.append(h("button", { type: "button", class: "btn btn--petit", "data-d": "nouveau", onclick: nouveau }, "Nouveau dossier"), h("button", { type: "button", class: "btn btn--petit", "data-d": "gerer", style: { display: "none" }, onclick: gererDossier }, "Renommer ou supprimer ce dossier"));
  }
  const barre = h("div", {}, o.complet ? h("div", { class: "champ" }, h("span", {}, "Type"), zoneTypes) : null, h("label", { class: "champ" }, h("span", {}, "Chercher"), rech), h("label", { class: "champ" }, h("span", {}, "Trier"), selTri), labDos, o.complet ? zoneDos : null);
  rafraichir();
  return { el: h("div", { class: "liste-enreg" }, barre, compte, grille), rafraichir };
}
