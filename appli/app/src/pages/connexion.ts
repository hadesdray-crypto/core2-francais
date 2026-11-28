import { h } from "../util";
import { reglages } from "../reglages";
import { activerPosition, chercherEcrans, connecter, deconnecter, oublierEcran, surEtat } from "../led/lien";
import { libelle } from "../led/lien";
import { page, type Ecran } from "../ui";

export function ecranConnexion(): Ecran {
  const msg = h("p", { class: "gros-msg", role: "status" }), liste = h("div", {}), actuel = h("p", { class: "petit" });
  const bout = (t: string, f: () => void, cl = "") => h("button", { class: "btn btn--grand " + cl, type: "button", onclick: f }, t) as HTMLButtonElement;
  const principal = bout("Connecter mon écran", () => { connecter(); }, "btn--or"), chercher = bout("Chercher les écrans", () => { chercherEcrans(); }), couper = bout("Déconnecter", () => { deconnecter(); }), oublier = bout("Oublier cet écran", () => { oublierEcran(); }), position = bout("Activer la position", () => { activerPosition(); });
  const arret = surEtat((e) => {
    msg.textContent = e.message; actuel.textContent = "État : " + (e.occupe ? "connexion en cours…" : libelle(e.mode) + (e.nom ? " (" + e.nom + ")" : ""));
    [principal, chercher].forEach((b) => { b.disabled = e.occupe; }); couper.hidden = e.mode === "aucun"; oublier.hidden = !reglages().ecran; position.hidden = !/Position du téléphone est coupée/.test(e.message);
    liste.replaceChildren(...e.trouves.map((t) => h("div", { class: "rang" }, h("span", { class: "rang__nom" }, (t.probable ? "" : "Autre appareil : ") + t.nom + (t.rssi !== undefined ? " (signal " + t.rssi + ")" : "")),
      h("button", { class: "btn btn--petit", type: "button", disabled: e.occupe, onclick: () => { connecter({ ecran: t, liaison: "bluetooth" }); } }, "Se connecter"))));
  });
  return page("Connexion", [
    h("div", { class: "carte" }, h("h2", {}, "Ton écran LED"), actuel, msg, h("p", { class: "note" }, "L'application essaie d'abord le Bluetooth direct. Si ça ne marche pas, elle passe par le Core2 en Wi-Fi.")),
    h("div", { class: "actions" }, principal, chercher, position, couper, oublier),
    h("div", { class: "carte" }, h("h2", {}, "Écrans trouvés"), liste, h("p", { class: "note" }, "Les écrans s'appellent en général LED_BLE_ suivi de chiffres et de lettres. L'écran doit être branché, proche, et l'application d'origine de l'écran fermée.")),
  ], { detruire: arret });
}
