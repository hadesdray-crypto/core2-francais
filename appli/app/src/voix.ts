// Voix de l'application : annonces courtes des actions importantes. Repli propre : sans voix française, on reste silencieux.
import { reglages } from "./reglages";
export function voixFrancaises(): SpeechSynthesisVoice[] {
  try { return speechSynthesis.getVoices().filter((v) => /^fr/i.test(v.lang)); } catch { return []; }
}
/** Dit un texte. `force` : même si les annonces sont coupées (écoute d'une voix dans les réglages). */
export function parler(texte: string, force = false, nom?: string) {
  try {
    if (!("speechSynthesis" in window)) return;
    const r = reglages();
    if (!force && !r.annonces) return;
    speechSynthesis.cancel();
    const u = new SpeechSynthesisUtterance(texte);
    u.lang = "fr-FR"; u.pitch = r.voix.hauteur; u.rate = r.voix.vitesse;
    const choisie = nom ?? r.voix.nom, v = voixFrancaises().find((x) => x.name === choisie) ?? voixFrancaises()[0];
    if (v) u.voice = v;
    speechSynthesis.speak(u);
  } catch { /* pas de voix : on continue sans */ }
}
