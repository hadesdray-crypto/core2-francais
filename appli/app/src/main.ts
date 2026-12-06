import { ADRESSE_SIGNALEMENT, VERSION_APK, VERSION_APP } from "./env";
import { h, ecrire, lire } from "./util";
import { confirmerDemarrage, demarrerMaj } from "./maj";
import { avisLocal, crochets, demarrerNavigation, ecranCourant, fenetre, ouvrir, page, remplacerRacine } from "./ui";
import { demarrerLien, surAvis } from "./led/lien";
import * as ble from "./led/ble";
import { ecranAccueil } from "./pages/accueil";
import { ecranConnexion } from "./pages/connexion";
import { surveillerMaj } from "./pages/majui";
import { ecranEnregistrements } from "./pages/enregistrements";

// ------------------------------------------------------------------ petit bouton « ? » : signaler une erreur sur la page où l'on est
let pilule: HTMLElement | undefined;
crochets.connexion = ecranConnexion;
crochets.bibliotheque = ecranEnregistrements;
crochets.surChangement = () => {
  if (pilule) return;
  pilule = h("button", { class: "pilule", type: "button", "aria-label": "Signaler une erreur sur cette page", onclick: () => signaler() }, "?");
  document.body.append(pilule);
};
function signaler() {
  const t = h("textarea", { rows: 4, placeholder: "Dis ce qui ne va pas, en quelques mots" }) as HTMLTextAreaElement;
  const infos = `Page : ${ecranCourant()} · Version : ${VERSION_APK || "essai"} (${VERSION_APP})`;
  const contenu = h("div", {}, h("p", { class: "petit" }, infos), h("label", { class: "champ" }, h("span", {}, "Ce qui ne va pas"), t),
    ADRESSE_SIGNALEMENT ? null : h("div", { class: "encadre" }, "Adresse de réception des signalements : à compléter. Le courriel s'ouvre sans destinataire."));
  fenetre("Signaler une erreur", contenu, [
    ["Annuler", () => {}],
    ["Écrire le courriel", () => { location.href = `mailto:${encodeURIComponent(ADRESSE_SIGNALEMENT)}?subject=${encodeURIComponent("Écran LED : signalement")}&body=${encodeURIComponent(infos + "\n\n" + t.value)}`; }],
  ]);
}

// ------------------------------------------------------------------ premier lancement : les accès sont demandés une seule fois
async function premierLancement(): Promise<void> {
  if (lire("vu", false)) return;
  await new Promise<void>((fin) => {
    const msg = h("p", { class: "note" });
    const el = page("Bienvenue", [
      h("div", { class: "carte" }, h("h2", {}, "Bienvenue"), h("p", {}, "Cette application pilote ton écran LED 32 par 32 : texte, dessin, photo, horloge, animations."), h("p", {}, "Elle parle à l'écran en Bluetooth, ou par le petit boîtier Core2 en Wi-Fi.")),
      h("div", { class: "carte" }, h("h2", {}, "Trois choses à savoir"), h("p", {}, "1. Allume l'écran, puis touche « Connexion à l'écran »."), h("p", {}, "2. Choisis une page sur l'accueil."), h("p", {}, "3. Le petit « ? » en bas à droite sert à signaler une erreur.")),
      h("div", { class: "carte" }, h("h2", {}, "Autorisations"), h("p", {}, "On va te demander une seule fois l'accès au Bluetooth (et à la position sur les vieux Android : c'est obligatoire pour trouver l'écran, elle n'est jamais enregistrée)."),
        h("button", { class: "btn btn--or btn--grand", type: "button", onclick: async (ev: Event) => {
          (ev.target as HTMLButtonElement).disabled = true; msg.textContent = "Demande en cours…";
          try { if (ble.bleDisponible()) await ble.initialiser(); } catch { msg.textContent = "Accès refusé : tu pourras le donner plus tard dans les réglages du téléphone."; }
          ecrire("vu", true); fin();
        } }, "Commencer"), msg),
    ], { accueil: true });
    remplacerRacine(el);
  });
}

// ------------------------------------------------------------------ démarrage
window.addEventListener("error", (e) => { console.error(e.error || e.message); });
window.addEventListener("unhandledrejection", (e) => { console.error(e.reason); });
(async () => {
  confirmerDemarrage();
  try {
    await premierLancement();
    demarrerNavigation(ecranAccueil());
    surAvis(avisLocal);
    surveillerMaj(); demarrerMaj();
    // la page Connexion s'ouvre toute seule si aucun écran n'est relié
    demarrerLien().then((ok) => { if (!ok && ecranCourant() === "Écran LED") ouvrir(ecranConnexion()); });
  } catch (e) {
    remplacerRacine({ nom: "Erreur", el: h("div", { class: "boot" }, h("p", { class: "boot__word" }, "ÉCRAN LED"), h("p", { class: "boot__aide" }, "L'application n'a pas pu s'ouvrir : " + (e instanceof Error ? e.message : String(e))), h("button", { class: "btn", onclick: () => location.reload() }, "Réessayer")) });
  }
})();
