// Menu « Mises à jour » et fenêtre de mise à jour sur place.
import { h } from "../util";
import { VERSION_APK } from "../env";
import { derniereVerif, fermerMaj, infosVersion, lancerMaj, redemarrer, surMaj, verifierMaintenant } from "../maj";
import { page, type Ecran } from "../ui";

export function carteMises(): HTMLElement {
  const etatTxt = h("p", {}), btn = h("button", { class: "btn btn--grand", type: "button" }, "Vérifier maintenant") as HTMLButtonElement;
  const montrer = () => {
    const d = derniereVerif, quand = d.quand ? new Date(d.quand).toLocaleTimeString("fr-FR", { hour: "2-digit", minute: "2-digit" }) : "";
    etatTxt.textContent = d.resultat === "a-jour" ? `Tu as la dernière version (1.${VERSION_APK}). Vérifié à ${quand}.`
      : d.resultat === "nouvelle" ? `La version 1.${d.derniere} est disponible.`
      : d.resultat === "erreur" ? `Vérification impossible${d.detail ? " : " + d.detail : ""}. Vérifie la connexion Internet.`
      : "Pas encore vérifié.";
  };
  btn.onclick = async () => { btn.disabled = true; btn.textContent = "Vérification…"; const d = await verifierMaintenant(); btn.disabled = false; btn.textContent = "Vérifier maintenant"; montrer(); if (d.resultat === "nouvelle") ecranMajModal(); };
  montrer();
  const vers = h("p", { class: "petit" }, `Version : 1.${VERSION_APK || 0}`);
  infosVersion().then((t) => { vers.textContent = t; }).catch(() => {});
  return h("div", { class: "carte" }, h("h2", {}, "Mises à jour"), vers, etatTxt, btn,
    h("p", { class: "note" }, "L'application vérifie aussi toute seule à chaque ouverture. Quand une version est prête, elle te montre la liste des changements : tu valides, elle se charge puis tu touches « Redémarrer »."));
}
export function ecranMises(): Ecran { return page("Mises à jour", [carteMises()]); }
export function ecranMajModal() {
  const corps = h("div", { class: "fenetre__corps" }), pied = h("div", { class: "fenetre__pied" });
  const v = h("div", { class: "voile maj-modal", role: "dialog", "aria-modal": "true", "aria-label": "Mise à jour" }, h("div", { class: "fenetre" }, corps, pied));
  document.body.append(v);
  const B = (t: string, f: () => void, or = false) => h("button", { class: "btn" + (or ? " btn--or" : ""), type: "button", onclick: f }, t);
  const arret = surMaj((e) => {
    if (e.phase === "rien") { v.remove(); arret(); return; }
    corps.replaceChildren(); pied.replaceChildren();
    if (e.phase === "propose") {
      corps.append(h("h2", {}, "Nouvelle mise à jour !"), h("p", {}, h("b", {}, e.nouvelle && !/^Version/.test(e.titre) ? `Version 1.${e.nouvelle} : ` + e.titre : e.titre)), h("ul", {}, ...e.points.map((p) => h("li", {}, p))), h("p", { class: "note" }, "Tes réglages et tes dessins sont gardés."), e.taille ? h("p", {}, `Téléchargement : environ ${e.taille} Mo. Mieux avec le Wi-Fi.`) : "");
      pied.append(B("Plus tard", () => fermerMaj()), B("Mettre à jour", () => lancerMaj(), true));
    } else if (e.phase === "telechargement") corps.append(h("h2", {}, "Chargement…"), h("p", {}, "Laisse l'application ouverte."), h("div", { class: "barre" }, h("span", { style: { width: Math.max(4, e.pourcent) + "%" } })), h("p", {}, e.pourcent + " %"));
    else if (e.phase === "pret") { corps.append(h("h2", {}, "C'est prêt !"), h("div", { class: "barre" }, h("span", { style: { width: "100%" } })), h("p", {}, "Touche le bouton : l'application va se relancer toute seule.")); pied.append(B("Redémarrer", () => redemarrer(), true)); }
    else if (e.phase === "erreur") { corps.append(h("h2", {}, "Oups !"), h("p", {}, "Le chargement s'est arrêté. Ton application n'a pas changé : tout marche comme avant."), e.detail ? h("p", { class: "note" }, "Raison : " + e.detail) : ""); pied.append(B("Plus tard", () => fermerMaj()), B("Réessayer", () => lancerMaj(), true)); }
    else if (e.phase === "termine") { corps.append(h("h2", {}, "Mise à jour terminée !")); pied.append(B("Super !", () => fermerMaj(), true)); }
  });
}
let dejaPropose = 0;
export function surveillerMaj() {
  surMaj((e) => {
    if (e.phase === "termine" && !document.querySelector(".maj-modal")) ecranMajModal();
    if (e.phase === "propose" && e.nouvelle && e.nouvelle !== dejaPropose && !document.querySelector(".maj-modal")) { dejaPropose = e.nouvelle; ecranMajModal(); }
  });
}
