import { h } from "../util";
import * as core2 from "../led/core2";
import { deconnecter, etat } from "../led/lien";
import { modifier } from "../reglages";
import { avisLocal, ouvrir, page, type Ecran } from "../ui";
import { ecranReglages } from "./reglages";

export function ecranCompagnon(): Ecran {
  const info = h("p", { class: "note" }, "Le Core2 est le petit boîtier relié à l'écran. En mode compagnon, il fait vivre l'écran tout seul (heure, messages…)."), detail = h("pre", { class: "etat" });
  const dire = (t: string) => { info.textContent = t; avisLocal(t); };
  const cmd = async (c: core2.Commande, ok: string) => { try { await core2.commande(c); dire(ok); lire(); } catch (e) { dire("Le Core2 ne répond pas : " + (e instanceof Error ? e.message : String(e))); } };
  const lire = async () => {
    try {
      const s = await core2.etat();
      detail.textContent = [`Core2 trouvé : oui`, `Relié à l'écran : ${s.connecte ? "oui" : "non"}`, s.nom ? `Nom de l'écran : ${s.nom}` : "", `Mode : ${s.mode ?? "?"}`, s.lum !== undefined ? `Luminosité : ${s.lum} %` : "", `Images envoyées : ${s.images ?? 0}`, `Erreurs : ${s.erreurs ?? 0}`].filter(Boolean).join("\n");
    } catch { detail.textContent = "Core2 introuvable par Wi-Fi. Vérifie qu'il est allumé et sur le même Wi-Fi, ou saisis son adresse dans les Réglages."; }
  };
  const b = (t: string, f: () => void, cl = "") => h("button", { class: "btn btn--grand " + cl, type: "button", onclick: f }, t);
  const passer = async () => { modifier({ liaison: "core2" }); if (etat().mode === "bluetooth") await deconnecter(); avisLocal("Liaison : par le Core2. L'écran ne peut parler qu'à un seul appareil à la fois."); };
  lire();
  return page("Compagnon", [
    h("div", { class: "carte" }, h("h2", {}, "Mode compagnon"), info,
      h("p", { class: "note" }, "Important : l'écran ne parle qu'à un seul appareil. Si le téléphone est connecté en direct, touche « Passer par le Core2 »."),
      b("Passer par le Core2", passer)),
    h("div", { class: "actions" }, b("Mode compagnon", () => cmd({ mode: "compagnon" }, "Mode compagnon demandé au Core2."), "btn--or"),
      b("Horloge", () => cmd({ mode: "horloge" }, "Horloge demandée au Core2.")), b("Météo", () => cmd({ mode: "meteo" }, "Météo demandée au Core2.")),
      b("Éteindre l'écran", () => cmd({ mode: "eteint" }, "Écran éteint par le Core2.")), b("Chercher l'écran", () => cmd({ chercher: true }, "Le Core2 cherche l'écran.")),
      b("Lire l'état du Core2", () => { lire(); })),
    h("div", { class: "carte" }, h("h2", {}, "État du Core2"), detail),
    h("div", { class: "actions" }, b("Adresse du Core2 (Réglages)", () => ouvrir(ecranReglages()))),
  ]);
}
