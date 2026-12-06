import { h } from "../util";
import { reglages } from "../reglages";
import { activerPosition, annulerRechercheCore2, chercherCore2, chercherEcrans, connecter, deconnecter, etat as etatLien, libelle, oublierEcran, prendreEcran, rendreAuCore2, surEtat, surveillerCore2 } from "../led/lien";
import { page, type Ecran } from "../ui";

/** Force du signal Bluetooth, dite avec des mots (le chiffre est la valeur brute en dBm). */
export function forceSignal(rssi: number | undefined): [string, string] {
  if (rssi === undefined) return ["inconnu", "signal"];
  return rssi >= -60 ? ["fort", "signal--fort"] : rssi >= -75 ? ["moyen", "signal--moyen"] : ["faible", "signal--faible"];
}
const PRIS: Record<string, string> = { core2: "le Core2", telephone: "ton téléphone", aucun: "personne", inconnu: "on ne sait pas encore" };

export function ecranConnexion(): Ecran {
  const bandeauGros = h("p", { class: "gros", role: "status", "aria-live": "polite" }), msg = h("p", { class: "gros-msg", role: "status" });
  const ligneEcran = h("p", { class: "etat-ligne" }), ligneCore2 = h("p", { class: "etat-ligne" }), lignePris = h("p", { class: "etat-ligne" });
  const liste = h("div", {});
  const bout = (t: string, f: () => void, cl = "") => h("button", { class: "btn btn--grand " + cl, type: "button", onclick: f }, t) as HTMLButtonElement;
  const principal = bout("Connecter mon écran", () => { connecter(); }, "btn--or"), chercher = bout("Chercher les écrans", () => { chercherEcrans(); });
  const couper = bout("Déconnecter", () => { deconnecter(); }), oublier = bout("Oublier cet écran", () => { oublierEcran(); }), position = bout("Activer la position", () => { activerPosition(); });
  const trouverC2 = bout("Chercher le Core2", () => { chercherCore2(); }), arreter = bout("Arrêter la recherche du Core2", () => { annulerRechercheCore2(); });
  const prendre = bout("Prendre l'écran", () => { prendreEcran(); }), rendre = bout("Rendre au Core2", () => { rendreAuCore2(); });
  const arretEtat = surEtat((e) => {
    bandeauGros.textContent = e.occupe ? "Connexion en cours…" : libelle(e.mode);
    msg.textContent = e.message;
    ligneEcran.textContent = "Écran : " + (e.mode === "aucun" ? "pas relié" : e.nom ? e.nom : libelle(e.mode));
    ligneCore2.textContent = "Core2 : " + (e.core2.cherche ? "recherche en cours…" : e.core2.trouve ? "trouvé" + (e.core2.hote ? " (" + e.core2.hote + ")" : "") : "pas trouvé");
    lignePris.textContent = "Écran tenu par : " + (e.mode === "bluetooth" ? "ton téléphone" : e.mode === "core2" ? "le Core2" : PRIS[e.core2.trouve ? e.core2.pris : "inconnu"]);
    const bloque = e.occupe;
    [principal, chercher, trouverC2, prendre, rendre, couper, oublier].forEach((b) => { b.disabled = bloque; });
    trouverC2.hidden = e.core2.cherche; arreter.hidden = !e.core2.cherche; trouverC2.disabled = bloque;
    couper.hidden = e.mode === "aucun"; oublier.hidden = !reglages().ecran && !reglages().core2Ip;
    prendre.hidden = !(e.core2.trouve && (e.mode === "core2" || e.core2.pris === "core2"));
    rendre.hidden = !(e.core2.trouve && (e.mode === "bluetooth" || e.core2.pris === "telephone"));
    position.hidden = !/Position du téléphone est coupée/.test(e.message);
    liste.replaceChildren(...e.trouves.map((t) => { const [mot, cl] = forceSignal(t.rssi); return h("div", { class: "rang" },
      h("span", { class: "rang__nom" }, (t.probable ? "" : "Autre appareil : ") + t.nom + " ", h("span", { class: "signal " + cl }, "signal " + mot + (t.rssi !== undefined ? " (" + t.rssi + ")" : ""))),
      h("button", { class: "btn btn--petit", type: "button", disabled: e.occupe, onclick: () => { connecter({ ecran: t, liaison: "bluetooth" }); } }, "Se connecter")); }));
    if (!e.trouves.length) liste.replaceChildren(h("p", { class: "note" }, "Aucun écran dans la liste pour l'instant. Touche « Chercher les écrans »."));
  });
  const arretCore2 = surveillerCore2();
  // à l'ouverture : si rien n'est relié et que le Core2 n'est pas encore connu, on le cherche tout seul
  { const e = etatLien(); if (e.mode === "aucun" && !e.occupe && !e.core2.trouve && reglages().liaison !== "bluetooth") chercherCore2(); }
  return page("Connexion", [
    h("div", { class: "carte" }, h("h2", {}, "Ton écran LED"), bandeauGros, ligneEcran, ligneCore2, lignePris, msg,
      h("p", { class: "note" }, "L'application passe d'abord par le Core2 (Wi-Fi) quand elle le trouve. Sinon, elle se connecte à l'écran en direct (Bluetooth). L'écran ne parle qu'à un seul appareil à la fois.")),
    h("div", { class: "actions" }, principal, couper, position),
    h("div", { class: "carte" }, h("h2", {}, "Par le Core2"), h("p", { class: "note" }, "Le Core2 garde la liaison avec l'écran et relaie ce que l'application envoie. Pour te connecter toi-même en direct, touche « Prendre l'écran » ; quand tu as fini, touche « Rendre au Core2 »."),
      h("div", { class: "actions" }, trouverC2, arreter, prendre, rendre)),
    h("div", { class: "carte" }, h("h2", {}, "En direct (Bluetooth)"), h("div", { class: "actions" }, chercher), liste,
      h("p", { class: "note" }, "Les écrans s'appellent en général LED_BLE_ suivi de chiffres et de lettres. L'écran doit être branché, proche, et l'application d'origine de l'écran fermée.")),
    h("div", { class: "actions" }, oublier),
  ], { detruire: () => { arretEtat(); arretCore2(); annulerRechercheCore2(); } });
}
