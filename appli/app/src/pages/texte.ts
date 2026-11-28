import { h } from "../util";
import { modifier, reglages } from "../reglages";
import { afficher, etat } from "../led/lien";
import * as core2 from "../led/core2";
import { hexVersRgb, texteDefilant, texteFixe } from "../led/image";
import { apercu, avisLocal, champ, page, palette, type Ecran } from "../ui";

export function ecranTexte(): Ecran {
  const r = reglages();
  let texte = "Bonjour", defile = false, couleur = r.couleur, taille: 1 | 2 = r.taille, vitesse: 2 | 4 | 6 = r.vitesseTexte, etape = 0, minuteur: ReturnType<typeof setTimeout> | null = null;
  const ap = apercu(), note = h("p", { class: "note" }), zone = h("textarea", { rows: 2, maxlength: 80, "aria-label": "Ton texte" }) as HTMLTextAreaElement;
  zone.value = texte;
  const bascule = (titre: string, options: [string, string][], val: () => string, f: (v: string) => void) => {
    const boite = h("div", { class: "bascule", role: "group", "aria-label": titre });
    const marquer = () => boite.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === val(); b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
    options.forEach(([v, t]) => boite.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { f(v); marquer(); } }, t)));
    marquer(); return h("div", { class: "champ" }, h("span", {}, titre), boite);
  };
  const arreter = () => { if (minuteur) clearTimeout(minuteur); minuteur = null; btnAnim.textContent = "Faire défiler sur l'écran"; };
  const vue = () => {
    const c = hexVersRgb(couleur);
    if (defile) { const d = texteDefilant(texte || " ", c, taille, etape, vitesse); ap.dessiner(d.image); note.textContent = "Le texte défile : une image toutes les demi-secondes."; return; }
    const f = texteFixe(texte || " ", c, taille); ap.dessiner(f.image); note.textContent = f.trop ? "Le texte est trop long pour tenir : choisis « Petit » ou « Défilant »." : "Voilà ce que l'écran affichera.";
  };
  const envoyerFixe = () => { arreter(); afficher(texteFixe(texte || " ", hexVersRgb(couleur), taille).image); };
  const pas = () => {
    const d = texteDefilant(texte || " ", hexVersRgb(couleur), taille, etape, vitesse); ap.dessiner(d.image); afficher(d.image); etape = (etape + 1) % d.etapes;
    minuteur = setTimeout(pas, 500);
  };
  const lancerDefile = async () => {
    if (minuteur) { arreter(); return; }
    if (etat().mode === "core2") { try { await core2.commande({ mode: "texte", texte, couleur }); avisLocal("Le Core2 fait défiler le texte."); } catch (e) { avisLocal("Le Core2 n'a pas pu : " + (e instanceof Error ? e.message : String(e))); } return; }
    etape = 0; btnAnim.textContent = "Arrêter le défilement"; pas();
  };
  const btnFixe = h("button", { class: "btn btn--or btn--grand", type: "button", onclick: envoyerFixe }, "Afficher sur l'écran");
  const btnAnim: HTMLButtonElement = h("button", { class: "btn btn--or btn--grand", type: "button", onclick: lancerDefile }, "Faire défiler sur l'écran");
  const actions = h("div", { class: "actions" }), maj = () => { actions.replaceChildren(defile ? btnAnim : btnFixe); vue(); };
  zone.oninput = () => { texte = zone.value; if (!defile) vue(); else { etape = 0; vue(); } };
  const modeB = bascule("Façon d'afficher", [["fixe", "Fixe"], ["defile", "Défilant"]], () => (defile ? "defile" : "fixe"), (v) => { arreter(); defile = v === "defile"; maj(); });
  const tailleB = bascule("Taille des lettres", [["1", "Petit"], ["2", "Grand"]], () => String(taille), (v) => { taille = Number(v) as 1 | 2; modifier({ taille }); etape = 0; vue(); });
  const vitB = bascule("Vitesse (texte défilant)", [["2", "Lent"], ["4", "Normal"], ["6", "Rapide"]], () => String(vitesse), (v) => { vitesse = Number(v) as 2; modifier({ vitesseTexte: vitesse }); });
  const pal = champ("Couleur", palette(couleur, (c) => { couleur = c; modifier({ couleur: c }); vue(); }));
  maj();
  return page("Texte", [h("div", { class: "carte" }, ap.el, note), h("div", { class: "carte" }, champ("Ton texte", zone), modeB, tailleB, vitB, pal), actions], { detruire: arreter });
}
