import { h } from "../util";
import { EST_APK, VERSION_APK, VERSION_APP, DEPOT } from "../env";
import { DEFAUT, modifier, reglages } from "../reglages";
import { parler, voixFrancaises } from "../voix";
import * as core2 from "../led/core2";
import { oublierEcran } from "../led/lien";
import { avisLocal, champ, choix, page, type Ecran } from "../ui";
import { carteMises } from "./majui";

export function ecranReglages(): Ecran {
  const r = reglages();
  // --- voix : on les écoute en faisant défiler, puis on valide
  const noms = () => voixFrancaises().map((v) => v.name);
  let idx = Math.max(0, noms().indexOf(r.voix.nom));
  const nomVoix = h("p", { class: "gros-msg", "aria-live": "polite" }), validee = h("p", { class: "note" });
  const montrerVoix = () => {
    const n = noms();
    nomVoix.textContent = n.length ? `Voix ${idx + 1} sur ${n.length} : ${n[idx]}` : "Aucune voix française sur ce téléphone : l'application reste silencieuse.";
    validee.textContent = reglages().voix.nom ? "Voix choisie : " + reglages().voix.nom : "Voix choisie : celle du téléphone par défaut.";
  };
  const defiler = (d: number) => { const n = noms(); if (!n.length) return; idx = (idx + d + n.length) % n.length; montrerVoix(); parler("Bonjour, je suis la voix de ton écran.", true, n[idx]); };
  try { speechSynthesis.addEventListener("voiceschanged", () => { idx = Math.max(0, noms().indexOf(reglages().voix.nom)); montrerVoix(); }); } catch { /* pas de voix */ }
  montrerVoix();
  const b = (t: string, f: () => void, cl = "") => h("button", { class: "btn " + cl, type: "button", onclick: f }, t);
  const curseur = (min: number, max: number, val: number, f: (v: number) => void, nom: string) => { const i = h("input", { type: "range", min, max, step: 0.05, value: val, "aria-label": nom }) as HTMLInputElement; i.oninput = () => f(Number(i.value)); return i; };
  const adresse = h("input", { type: "text", inputmode: "url", placeholder: "ex. 192.168.1.50", value: r.adresseCore2, autocapitalize: "off", autocomplete: "off", "aria-label": "Adresse du Core2" }) as HTMLInputElement;
  adresse.onchange = () => { modifier({ adresseCore2: core2.nettoyer(adresse.value) }); core2.oublierHote(); };
  const test = h("p", { class: "note" });
  const tester = async () => { modifier({ adresseCore2: core2.nettoyer(adresse.value) }); core2.oublierHote(); test.textContent = "Test en cours…"; try { const s = await core2.etat(); test.textContent = "Le Core2 répond" + (s.connecte ? " et il est relié à l'écran." : " mais il n'est pas relié à l'écran."); } catch (e) { test.textContent = "Pas de réponse : " + (e instanceof Error ? e.message : String(e)); } };
  return page("Réglages", [
    h("div", { class: "carte" }, h("h2", {}, "Voix"), h("p", { class: "note" }, "Touche « Voix suivante » pour les écouter l'une après l'autre. Quand tu aimes une voix, touche « Valider cette voix »."), nomVoix,
      h("div", { class: "rangee" }, b("Voix précédente", () => defiler(-1)), b("Voix suivante", () => defiler(1))), b("Valider cette voix", () => { const n = noms(); if (n.length) { modifier({ voix: { ...reglages().voix, nom: n[idx] } }); montrerVoix(); parler("Voix validée", true); } }, "btn--or btn--grand"), validee,
      champ("Aigus et graves", curseur(0.5, 1.6, r.voix.hauteur, (v) => modifier({ voix: { ...reglages().voix, hauteur: v } }), "Aigus et graves")),
      champ("Vitesse", curseur(0.6, 1.5, r.voix.vitesse, (v) => modifier({ voix: { ...reglages().voix, vitesse: v } }), "Vitesse")),
      b("Écouter", () => parler("Voici ma voix.", true)),
      champ("L'application annonce les actions importantes", choix(r.annonces ? "oui" : "non", [["oui", "Oui, à voix haute"], ["non", "Non, en silence"]], (v) => modifier({ annonces: v === "oui" })))),
    h("div", { class: "carte" }, h("h2", {}, "Liaison avec l'écran"),
      h("p", { class: "note" }, "L'application parle toujours à l'écran par le Core2 (Wi-Fi) : le Core2 garde l'écran en permanence."),
      champ("Secours : Bluetooth direct si le Core2 est introuvable", choix(r.secoursDirect ? "oui" : "non", [["non", "Non (conseillé)"], ["oui", "Oui, en secours seulement"]], (v) => modifier({ secoursDirect: v === "oui" }))),
      champ("Se reconnecter tout seul", choix(r.reconnexion ? "oui" : "non", [["oui", "Oui"], ["non", "Non"]], (v) => modifier({ reconnexion: v === "oui" }))),
      champ("Adresse du Core2 (si core2-francais.local ne marche pas)", adresse), b("Tester le Core2", tester), test,
      b("Oublier l'écran mémorisé", () => { oublierEcran(); avisLocal("Écran oublié."); })),
    carteMises(),
    h("div", { class: "carte" }, b("Remettre les réglages d'origine", () => { modifier({ ...DEFAUT }); history.back(); })),
    h("div", { class: "carte" }, h("h2", {}, "À propos"), h("p", {}, "Écran LED : une appli pour piloter un écran LED 32 par 32 B.K.Light, en Bluetooth ou par le Core2."),
      h("p", { class: "petit" }, `Version ${VERSION_APK ? "1." + VERSION_APK : "d'essai"} (${VERSION_APP})${EST_APK ? "" : " · version navigateur"}`), h("p", { class: "petit" }, "Code : " + DEPOT),
      h("p", { class: "note" }, "L'écran n'allume pas les couleurs trop sombres : l'application les éclaircit un peu. Rien n'est envoyé sur Internet, sauf la recherche de mises à jour.")),
  ]);
}
