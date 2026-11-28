import { h } from "../util";
import { modifier, reglages } from "../reglages";
import { afficher, etat } from "../led/lien";
import * as core2 from "../led/core2";
import { hexVersRgb, versBase64 } from "../led/image";
import { texteDefilantP, texteFixeP, type Effet, type OptionsTexte } from "../led/lettrage";
import { curseurVitesse, pasTexte } from "../led/vitesse";
import type { Elem } from "../led/bibliotheque";
import { apercu, avisLocal, champ, page, palette, type Ecran } from "../ui";
import { choixPolice, policeParId } from "../polices-ui";
import { fenetreEnregistrer, listeEnregistrements } from "../biblio-ui";

type DonneesTexte = { texte: string; police: string; couleur: string; defile: boolean; taille: 1 | 2; esp: number; effet: Effet; couleur2: string; vitesse: number };
const valideTexte = (d: unknown): d is DonneesTexte => { const q = d as DonneesTexte; return !!q && typeof q.texte === "string"; };

export function ecranTexte(opt: { elem?: Elem } = {}): Ecran {
  const r = reglages();
  let texte = "Bonjour", defile = false, couleur = r.couleur, taille: 1 | 2 = r.taille, policeId = r.police, esp = r.esp, effet: Effet = r.effet, couleur2 = r.couleur2, etape = 0, minuteur: ReturnType<typeof setTimeout> | null = null;
  let elemId: string | null = null;
  const ap = apercu(), note = h("p", { class: "note" }), zone = h("textarea", { rows: 2, maxlength: 80, "aria-label": "Ton texte" }) as HTMLTextAreaElement;
  const bascule = (titre: string, options: [string, string][], val: () => string, f: (v: string) => void) => {
    const boite = h("div", { class: "bascule", role: "group", "aria-label": titre });
    const marquer = () => boite.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === val(); b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
    options.forEach(([v, t]) => boite.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { f(v); marquer(); } }, t)));
    marquer(); return { el: h("div", { class: "champ" }, h("span", {}, titre), boite), marquer };
  };
  const opts = (): OptionsTexte => ({ police: policeParId(policeId), couleur: hexVersRgb(couleur), echelle: taille, esp, effet, couleur2: hexVersRgb(couleur2) });
  const arreter = () => { if (minuteur) clearTimeout(minuteur); minuteur = null; btnAnim.textContent = "Faire défiler sur l'écran"; };
  const vue = () => {
    if (defile) { const d = texteDefilantP(texte || " ", opts(), etape, pasTexte(vitC.valeur())); ap.dessiner(d.image); note.textContent = "Le texte défile : une image toutes les demi-secondes."; }
    else { const f = texteFixeP(texte || " ", opts()); ap.dessiner(f.image); note.textContent = f.trop ? "Le texte est trop long pour tenir : choisis « Petit », une police plus petite ou « Défilant »." : "Voilà ce que l'écran affichera."; }
    polices.maj();
  };
  const envoyerFixe = () => { arreter(); afficher(texteFixeP(texte || " ", opts()).image); };
  const pas = () => {
    const d = texteDefilantP(texte || " ", opts(), etape, pasTexte(vitC.valeur())); ap.dessiner(d.image); afficher(d.image); etape = (etape + 1) % d.etapes;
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
  zone.oninput = () => { texte = zone.value; etape = 0; vue(); };
  const modeB = bascule("Façon d'afficher", [["fixe", "Fixe"], ["defile", "Défilant"]], () => (defile ? "defile" : "fixe"), (v) => { arreter(); defile = v === "defile"; maj(); });
  const tailleB = bascule("Taille des lettres", [["1", "Petit"], ["2", "Grand"]], () => String(taille), (v) => { taille = Number(v) as 1 | 2; modifier({ taille }); etape = 0; vue(); });
  const espB = bascule("Espace entre les lettres", [["0", "Serré"], ["1", "Normal"], ["2", "Large"], ["3", "Très large"]], () => String(esp), (v) => { esp = Number(v); modifier({ esp }); etape = 0; vue(); });
  const effetB = bascule("Effet sur les lettres", [["aucun", "Aucun"], ["ombre", "Ombre"], ["contour", "Contour"]], () => effet, (v) => { effet = v as Effet; modifier({ effet }); majEffet(); etape = 0; vue(); });
  const vitC = curseurVitesse("texte", () => {}, (c) => pasTexte(c) + (pasTexte(c) > 1 ? " points" : " point") + " par image");
  let pal = champ("Couleur", palette(couleur, (c) => { couleur = c; modifier({ couleur: c }); vue(); }));
  let pal2 = champ("Couleur de l'ombre ou du contour", palette(couleur2, (c) => { couleur2 = c; modifier({ couleur2: c }); vue(); }));
  const majEffet = () => { pal2.style.display = effet === "aucun" ? "none" : ""; };
  const polices = choixPolice(policeId, (id) => { policeId = id; modifier({ police: id }); etape = 0; vue(); }, () => texte.slice(0, 14) || "Abc", () => couleur);
  // ---- enregistrer / reprendre
  const donnees = (): DonneesTexte => ({ texte, police: policeId, couleur, defile, taille, esp, effet, couleur2, vitesse: vitC.valeur() });
  const apercuB64 = () => versBase64(texteFixeP(texte || " ", opts()).image);
  const charger = (e: Elem) => {
    if (!valideTexte(e.donnees)) { avisLocal("Ce texte enregistré est abîmé."); return; }
    const d = e.donnees; arreter(); texte = d.texte; zone.value = texte; policeId = d.police ?? policeId; couleur = d.couleur ?? couleur; defile = !!d.defile; taille = d.taille === 2 ? 2 : 1; esp = Number.isFinite(d.esp) ? d.esp : 1; effet = d.effet ?? "aucun"; couleur2 = d.couleur2 ?? couleur2;
    if (Number.isFinite(d.vitesse)) vitC.fixer(d.vitesse);
    modifier({ police: policeId, couleur, taille, esp, effet, couleur2 }); elemId = e.id; etape = 0;
    polices.fixer(policeId); modeB.marquer(); tailleB.marquer(); espB.marquer(); effetB.marquer(); majEffet();
    pal.replaceWith(pal = champ("Couleur", palette(couleur, (c) => { couleur = c; modifier({ couleur: c }); vue(); })));
    pal2.replaceWith(pal2 = champ("Couleur de l'ombre ou du contour", palette(couleur2, (c) => { couleur2 = c; modifier({ couleur2: c }); vue(); }))); majEffet();
    maj(); avisLocal("Texte « " + e.nom + " » repris : tu peux le modifier.");
  };
  const liste = listeEnregistrements({ types: ["texte"], vide: "Tu n'as encore enregistré aucun texte.", ouvrir: charger, libelleOuvrir: "Utiliser" });
  const enregistrer = () => fenetreEnregistrer({ type: "texte", nomDefaut: (texte.trim().slice(0, 24) || "Mon texte"), donnees, apercu: apercuB64, existant: elemId ? { id: elemId } as Elem : null, apres: (e) => { elemId = e.id; liste.rafraichir(); }, titre: "Enregistrer ce texte" });
  zone.value = texte; majEffet();
  if (opt.elem) charger(opt.elem); else maj();
  return page("Texte", [h("div", { class: "carte" }, ap.el, note), h("div", { class: "carte" }, champ("Ton texte", zone), modeB.el, tailleB.el, vitC.el, pal),
    h("div", { class: "carte" }, h("h2", {}, "Police des lettres"), h("p", { class: "note" }, "Touche une police : l'aperçu de chaque police montre ton texte."), polices.el, espB.el, effetB.el, pal2),
    actions, h("div", { class: "actions" }, h("button", { class: "btn btn--grand", type: "button", onclick: enregistrer }, "Enregistrer ce texte")),
    h("div", { class: "carte" }, h("h2", {}, "Mes textes"), liste.el)], { detruire: arreter });
}
