import { h, lire, ecrire } from "../util";
import { afficher, etat } from "../led/lien";
import { ANIMATIONS, type Animation } from "../led/animations";
import { jouerFluide } from "../led/fluide";
import { curseurVitesse, delaiGif, intervalleDirect } from "../led/vitesse";
import { avisLocal, apercu, page, type Ecran } from "../ui";
import type { Rgb } from "../led/png";

type Mode = "fluide" | "direct";
export function ecranAnimations(): Ecran {
  const modes = lire<Record<string, Mode>>("animModes", {});
  let actif: Animation | null = null, n = 0, etatAnim: Record<string, any> = {}, minuteur: ReturnType<typeof setTimeout> | null = null, apercuFluide: ReturnType<typeof setInterval> | null = null, jeton = 0, enFluide = false, images: Rgb[] = [], derniereImage: Rgb | null = null;
  const ap = apercu(), msg = h("p", { class: "note" }, "Choisis une animation. « Fluide » : l'écran la joue tout seul, sans saccades. « Direct » : l'appli envoie les images, deux par seconde au plus.");
  const boutons = h("div", { class: "grille-gros" }), cellules = new Map<string, HTMLElement>(), choixBtn = new Map<string, HTMLButtonElement[]>();
  const modeDe = (a: Animation): Mode => (modes[a.id] === "direct" ? "direct" : "fluide");
  const vit = curseurVitesse("anim", () => {}, undefined);
  let minVit: ReturnType<typeof setTimeout> | null = null;
  let vitCourante = (): number => vit.valeur();
  const arretMinuteurs = () => { if (minVit) clearTimeout(minVit); minVit = null; if (minuteur) clearTimeout(minuteur); minuteur = null; if (apercuFluide) clearInterval(apercuFluide); apercuFluide = null; };
  const arreter = () => { jeton++; arretMinuteurs(); actif = null; enFluide = false; boutons.querySelectorAll(".btn--grand").forEach((b) => b.classList.remove("is-on")); stopBtn.disabled = true; };
  const direct = (a: Animation) => {
    arretMinuteurs(); enFluide = false; const mon = jeton;
    const pas = () => { if (!actif || mon !== jeton) return; const i = a.image(n++, etatAnim); derniereImage = i; ap.dessiner(i); afficher(i); minuteur = setTimeout(pas, intervalleDirect(vitCourante())); };
    pas();
  };
  const envoyerFluide = async (a: Animation, mon: number, premier: boolean) => {
    const delai = delaiGif(a.fluide.delai, vitCourante());
    if (apercuFluide) clearInterval(apercuFluide); let k = 0; apercuFluide = setInterval(() => { const i = images[k++ % images.length]; derniereImage = i; ap.dessiner(i); }, delai * 10);
    msg.textContent = premier ? a.titre + " : envoi de l'animation à l'écran…" : a.titre + " : nouvelle vitesse envoyée à l'écran…";
    const r = await jouerFluide(images, delai); if (mon !== jeton) return;
    if (r.ok) { enFluide = true; msg.textContent = `${a.titre} : jouée par l'écran, en fluide (${r.images} images, ${Math.max(1, Math.round(r.octets / 1024))} Ko).`; return; }
    const m = `Animation fluide impossible (${r.raison}). Passage en mode Direct.`; msg.textContent = a.titre + " : " + m; avisLocal(m); n = 0; direct(a);
  };
  const lancer = (a: Animation, b: HTMLElement) => {
    arreter(); const mon = jeton; actif = a; n = 0; etatAnim = {}; b.classList.add("is-on"); stopBtn.disabled = false; msg.textContent = a.titre + " : " + a.resume;
    if (modeDe(a) === "direct") { direct(a); return; }
    if (etat().mode === "core2") { const m = "Par le Core2, seul le mode Direct existe : animation lancée en Direct."; msg.textContent = a.titre + " : " + m; avisLocal(m); direct(a); return; }
    const f = a.fluide, e: Record<string, any> = {}; for (let k = 0; k < (f.prechauffe ?? 0); k++) f.image(0, e);
    images = Array.from({ length: f.images }, (_, k) => f.image(k, e)); envoyerFluide(a, mon, true);
  };
  ANIMATIONS.forEach((a) => {
    const b = h("button", { class: "btn btn--grand", type: "button", onclick: () => lancer(a, b) }, a.titre), duo: HTMLButtonElement[] = [];
    const choisir = (m: Mode) => { modes[a.id] = m; ecrire("animModes", modes); duo.forEach((x) => { const on = x.dataset.m === m; x.classList.toggle("is-on", on); x.setAttribute("aria-pressed", String(on)); }); };
    const mk = (m: Mode, t: string) => { const x = h("button", { class: "btn btn--petit btn--choix", type: "button", "data-m": m, "aria-label": a.titre + " : " + t, onclick: () => choisir(m) }, t) as HTMLButtonElement; duo.push(x); return x; };
    mk("fluide", "Fluide (jouée par l'écran)"); mk("direct", "Direct"); choisir(modeDe(a)); choixBtn.set(a.id, duo);
    const cell = h("div", { class: "anim-cell" }, b, ...duo); cellules.set(a.id, cell); boutons.append(cell);
  });
  // vitesse : appliquée tout de suite (le GIF est renvoyé avec les nouveaux délais ; en direct, le prochain pas change)
  vit.el.querySelector("input")!.addEventListener("input", () => { if (actif && enFluide) { const a = actif, mon = ++jeton; if (minVit) clearTimeout(minVit); minVit = setTimeout(() => { if (mon === jeton) envoyerFluide(a, mon, false); }, 400); } });
  const stopBtn = h("button", { class: "btn btn--grand", type: "button", disabled: true, onclick: () => { const fl = enFluide, d = derniereImage; arreter(); if (fl && d) afficher(d); msg.textContent = "Animation arrêtée. L'écran garde la dernière image."; } }, "Arrêter l'animation");
  return page("Animations", [h("div", { class: "carte" }, ap.el, msg, vit.el), boutons, h("div", { class: "actions" }, stopBtn)], { detruire: arreter });
}
