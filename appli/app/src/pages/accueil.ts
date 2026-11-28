import { h } from "../util";
import { VERSION_APK } from "../env";
import { surMaj } from "../maj";
import { afficher, connecter, estConnecte, surEtat } from "../led/lien";
import { nouvelleImage } from "../led/image";
import { apercu, ouvrir, page, type Ecran } from "../ui";
import { ecranAnimations } from "./animations";
import { ecranCompagnon } from "./compagnon";
import { ecranConnexion } from "./connexion";
import { ecranDessin } from "./dessin";
import { ecranHorloge } from "./horloge";
import { ecranEnregistrements } from "./enregistrements";
import { ecranLettrages } from "./lettrage";
import { ecranImage } from "./image";
import { ecranLuminosite } from "./luminosite";
import { ecranMajModal, ecranMises } from "./majui";
import { ecranReglages } from "./reglages";
import { ecranTexte } from "./texte";

export function ecranAccueil(): Ecran {
  const ap = apercu(true), msg = h("p", { class: "gros-msg", role: "status" });
  const gros = (t: string, resume: string, f: () => void) => h("button", { class: "mode", type: "button", onclick: f }, h("b", {}, t), h("span", {}, resume));
  const nouv = h("div", {});
  const arretMaj = surMaj((e) => { if (e.phase === "propose") nouv.replaceChildren(h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => ecranMajModal() }, "Nouvelle mise à jour ! Toucher pour voir")); else nouv.replaceChildren(); });
  const co = h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { if (estConnecte()) ouvrir(ecranConnexion()); else connecter().then((ok) => { if (!ok) ouvrir(ecranConnexion()); }); } }, "Connecter l'écran");
  const arretEtat = surEtat((e) => { msg.textContent = e.message; co.textContent = e.occupe ? "Connexion…" : e.mode === "aucun" ? "Connecter l'écran" : "Écran connecté : voir la connexion"; (co as HTMLButtonElement).disabled = e.occupe; });
  return page("Écran LED", [
    nouv,
    h("div", { class: "carte" }, ap.el, msg, co),
    h("div", { class: "grille" },
      gros("Texte", "Écrire un mot, fixe ou qui défile", () => ouvrir(ecranTexte())),
      gros("Lettrages", "Créer ta propre écriture", () => ouvrir(ecranLettrages())),
      gros("Dessin", "Dessiner avec le doigt", () => ouvrir(ecranDessin())),
      gros("Image", "Une photo de la galerie", () => ouvrir(ecranImage())),
      gros("Horloge", "L'heure, une image par minute", () => ouvrir(ecranHorloge())),
      gros("Animations", "Feu, cœur, pluie, vague…", () => ouvrir(ecranAnimations())),
      gros("Compagnon", "Le Core2 fait vivre l'écran", () => ouvrir(ecranCompagnon())),
      gros("Luminosité", "Plus ou moins de lumière", () => ouvrir(ecranLuminosite())),
      gros("Mes enregistrements", "Textes, photos, dessins, lettrages", () => ouvrir(ecranEnregistrements())),
      gros("Réglages", "Voix, liaison, Core2", () => ouvrir(ecranReglages())),
      gros("Mises à jour", "Chercher une nouvelle version", () => ouvrir(ecranMises()))),
    h("div", { class: "actions" }, h("button", { class: "btn btn--grand", type: "button", onclick: () => afficher(nouvelleImage()) }, "Écran noir")),
    h("p", { class: "note centre" }, `Version ${VERSION_APK || "d'essai"}`),
  ], { accueil: true, detruire: () => { ap.arreter(); arretMaj(); arretEtat(); } });
}
