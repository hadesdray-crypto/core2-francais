// Liste des fichiers rangés sur le Core2 (photos ou GIF) : Afficher, Supprimer, et diaporama pour les photos.
import { h } from "../util";
import * as core2 from "../led/core2";
import { avisLocal, fenetre } from "../ui";

export function carteFichiers(type: core2.TypeFichier, titre: string): { el: HTMLElement; recharger: () => Promise<void>; arreter: () => void } {
  const msg = h("p", { class: "note", role: "status" }), liste = h("div", {});
  let noms: string[] = [], minuteur: ReturnType<typeof setInterval> | null = null, rang = 0;
  const dire = (e: unknown) => { msg.textContent = e instanceof Error ? e.message : String(e); };
  const arreter = () => { if (minuteur) { clearInterval(minuteur); minuteur = null; } };
  const recharger = async () => {
    msg.textContent = "Lecture de la liste sur le Core2…";
    try {
      const l = await core2.listerFichiers(type); noms = l.map((f) => f.nom);
      msg.textContent = l.length ? `${l.length} ${type === "gif" ? "GIF" : "photo" + (l.length > 1 ? "s" : "")} sur le Core2.` : (type === "gif" ? "Aucun GIF sur le Core2 pour l'instant." : "Aucune photo sur le Core2 pour l'instant.");
      liste.replaceChildren(...l.map((f) => h("div", { class: "rang" }, h("span", { class: "rang__nom" }, f.nom + (f.taille ? " (" + Math.max(1, Math.round(f.taille / 1024)) + " Ko)" : "")),
        h("button", { class: "btn btn--petit", type: "button", "aria-label": "Afficher " + f.nom, onclick: () => { arreter(); core2.afficherFichier(type, f.nom).then(() => { msg.textContent = f.nom + " est affiché."; }, dire); } }, "Afficher"),
        h("button", { class: "btn btn--petit", type: "button", "aria-label": "Supprimer " + f.nom, onclick: () => fenetre("Supprimer ?", h("p", {}, `« ${f.nom} » sera retiré du Core2.`), [["Garder", () => {}], ["Supprimer", () => { core2.supprimerFichier(type, f.nom).then(() => { avisLocal("Supprimé."); return recharger(); }, dire); }]]) }, "Supprimer"))));
    } catch (e) { liste.replaceChildren(); dire(e instanceof Error && !(e instanceof core2.CoreAncien) ? "Core2 injoignable : " + e.message : e); }
  };
  const tour = () => { if (!noms.length) return; const n = noms[rang++ % noms.length]; core2.afficherFichier(type, n).then(() => { msg.textContent = "Diaporama : " + n; }, dire); };
  const duree = h("select", { "aria-label": "Temps entre deux photos" }, ...[3, 5, 10, 30].map((s) => h("option", { value: String(s) }, s + " secondes"))) as HTMLSelectElement; duree.value = "10";
  const dia = type === "photo" ? [h("label", { class: "champ" }, h("span", {}, "Temps entre deux photos"), duree),
    h("div", { class: "rangee" }, h("button", { class: "btn btn--grand", type: "button", onclick: () => { arreter(); if (!noms.length) { msg.textContent = "Range d'abord des photos sur le Core2."; return; } rang = 0; tour(); minuteur = setInterval(tour, Number(duree.value) * 1000); } }, "Lancer le diaporama"),
      h("button", { class: "btn btn--grand", type: "button", onclick: () => { arreter(); msg.textContent = "Diaporama arrêté."; } }, "Arrêter le diaporama"))] : [];
  const el = h("div", { class: "carte" }, h("h2", {}, titre), msg, liste, ...dia, h("button", { class: "btn btn--grand", type: "button", onclick: () => { recharger(); } }, "Relire la liste"));
  return { el, recharger, arreter };
}
