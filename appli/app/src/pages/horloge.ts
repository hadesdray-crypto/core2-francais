import { h } from "../util";
import { modifier, reglages } from "../reglages";
import { afficher } from "../led/lien";
import * as core2 from "../led/core2";
import { hexVersRgb } from "../led/image";
import { imageHorlogeP, type Effet } from "../led/lettrage";
import { parler } from "../voix";
import { apercu, avisLocal, champ, page, palette, type Ecran } from "../ui";
import { choixPolice, policeParId } from "../polices-ui";

export function ecranHorloge(): Ecran {
  const r = reglages();
  let couleur = r.couleur, policeId = r.policeHorloge, disposition = r.disposition, esp = r.esp, effet: Effet = r.effet, couleur2 = r.couleur2, minuteur: ReturnType<typeof setTimeout> | null = null;
  const ap = apercu(), etatTxt = h("p", { class: "note" }, "L'heure s'affiche sur l'écran, une image par minute, tant que l'application reste ouverte."), alerte = h("p", { class: "note" });
  const fabriquer = (d: Date) => imageHorlogeP(d, { police: policeParId(policeId), couleur: hexVersRgb(couleur), esp, effet, couleur2: hexVersRgb(couleur2), disposition });
  const vue = () => { const f = fabriquer(new Date()); ap.dessiner(f.image); alerte.textContent = f.trop ? "Cette police est trop grande pour cette disposition : l'heure est coupée. Choisis une police plus petite ou « Deux lignes »." : ""; polices.maj(); return f.image; };
  const tic = () => { afficher(vue()); const d = new Date(); minuteur = setTimeout(tic, (60 - d.getSeconds()) * 1000 - d.getMilliseconds() + 50); };
  const arreter = () => { if (minuteur) clearTimeout(minuteur); minuteur = null; btn.textContent = "Afficher l'heure"; etatTxt.textContent = "Horloge arrêtée. L'écran garde la dernière heure affichée."; };
  const btn: HTMLButtonElement = h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { if (minuteur) { arreter(); return; } tic(); btn.textContent = "Arrêter l'horloge"; etatTxt.textContent = "Horloge en marche : une image par minute."; parler("Horloge lancée"); } }, "Afficher l'heure");
  const rafraichir = () => { vue(); if (minuteur) afficher(vue()); };
  const bascule = (titre: string, options: [string, string][], val: () => string, f: (v: string) => void) => {
    const boite = h("div", { class: "bascule", role: "group", "aria-label": titre });
    const marquer = () => boite.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === val(); b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
    options.forEach(([v, t]) => boite.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { f(v); marquer(); } }, t)));
    marquer(); return h("div", { class: "champ" }, h("span", {}, titre), boite);
  };
  const polices = choixPolice(policeId, (id) => { policeId = id; modifier({ policeHorloge: id }); rafraichir(); }, () => { const d = new Date(); return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0"); }, () => couleur);
  const pal2 = champ("Couleur de l'ombre ou du contour", palette(couleur2, (c) => { couleur2 = c; modifier({ couleur2: c }); rafraichir(); }));
  const majEffet = () => { pal2.style.display = effet === "aucun" ? "none" : ""; };
  const dispoB = bascule("Disposition de l'heure", [["deux", "Deux lignes (heures puis minutes)"], ["une", "Une ligne (heures:minutes)"]], () => disposition, (v) => { disposition = v as "deux" | "une"; modifier({ disposition }); rafraichir(); });
  const espB = bascule("Espace entre les chiffres", [["0", "Serré"], ["1", "Normal"], ["2", "Large"]], () => String(Math.min(2, esp)), (v) => { esp = Number(v); modifier({ esp }); rafraichir(); });
  const effetB = bascule("Effet sur les chiffres", [["aucun", "Aucun"], ["ombre", "Ombre"], ["contour", "Contour"]], () => effet, (v) => { effet = v as Effet; modifier({ effet }); majEffet(); rafraichir(); });
  majEffet(); vue();
  const parCore2 = async () => { try { await core2.commande({ mode: "horloge" }); avisLocal("Le Core2 affiche l'horloge tout seul."); etatTxt.textContent = "Le Core2 gère l'horloge : tu peux fermer l'application."; } catch (e) { avisLocal("Le Core2 ne répond pas : " + (e instanceof Error ? e.message : String(e))); } };
  return page("Horloge", [
    h("div", { class: "carte" }, ap.el, etatTxt, alerte),
    h("div", { class: "carte" }, h("label", { class: "champ" }, h("span", {}, "Couleur de l'heure"), palette(couleur, (c) => { couleur = c; modifier({ couleur: c }); rafraichir(); })), dispoB),
    h("div", { class: "carte" }, h("h2", {}, "Police des chiffres"), h("p", { class: "note" }, "Chaque bouton montre l'heure dans la police."), polices.el, espB, effetB, pal2),
    h("div", { class: "actions" }, btn, h("button", { class: "btn btn--grand", type: "button", onclick: parCore2 }, "Demander l'horloge au Core2"),
      h("p", { class: "note" }, "Avec le Core2, l'horloge continue même quand l'application est fermée.")),
  ], { detruire: () => { if (minuteur) clearTimeout(minuteur); minuteur = null; } });
}
