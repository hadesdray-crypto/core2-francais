import { h } from "../util";
import { afficher } from "../led/lien";
import { ANIMATIONS, type Animation } from "../led/animations";
import { apercu, page, type Ecran } from "../ui";

export function ecranAnimations(): Ecran {
  let actif: Animation | null = null, n = 0, etat: Record<string, any> = {}, minuteur: ReturnType<typeof setTimeout> | null = null;
  const ap = apercu(), msg = h("p", { class: "note" }, "Choisis une animation. L'écran change deux fois par seconde au plus.");
  const boutons = h("div", { class: "grille-gros" });
  const arreter = () => { if (minuteur) clearTimeout(minuteur); minuteur = null; actif = null; boutons.querySelectorAll("button").forEach((b) => b.classList.remove("is-on")); stopBtn.disabled = true; };
  const pas = () => {
    if (!actif) return; const i = actif.image(n++, etat); ap.dessiner(i); afficher(i);
    minuteur = setTimeout(pas, 500);
  };
  const lancer = (a: Animation, b: HTMLElement) => { arreter(); actif = a; n = 0; etat = {}; b.classList.add("is-on"); stopBtn.disabled = false; msg.textContent = a.titre + " : " + a.resume; pas(); };
  ANIMATIONS.forEach((a) => { const b = h("button", { class: "btn btn--grand", type: "button", onclick: () => lancer(a, b) }, a.titre); boutons.append(b); });
  const stopBtn = h("button", { class: "btn btn--grand", type: "button", disabled: true, onclick: () => { arreter(); msg.textContent = "Animation arrêtée. L'écran garde la dernière image."; } }, "Arrêter l'animation");
  return page("Animations", [h("div", { class: "carte" }, ap.el, msg), boutons, h("div", { class: "actions" }, stopBtn)], { detruire: arreter });
}
