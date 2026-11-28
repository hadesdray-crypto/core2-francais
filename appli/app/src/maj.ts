// Mises à jour sur place (même principe que les autres applis) : elle regarde sur GitHub, propose la liste des changements,
// télécharge avec une barre, puis « Redémarrer ». Aucune réinstallation d'APK. Rien ne se fait sans validation.
import { appeler, ecouter, moduleDisponible } from "./natif";
import { EST_APK, LIEN_APK, VERSION_APK } from "./env";
/** Fichiers bruts du dépôt public des mises à jour : derniere.json, web-<n>.zip, nouveautes.json. */
import { RAW_MAJ } from "./env";
const RAW = RAW_MAJ;
const CLE = "led.maj.apk";
type Bundle = { id: string };
const UPD = "CapacitorUpdater";
export type Etat = { nouvelle: number | null; phase: "rien" | "propose" | "telechargement" | "pret" | "erreur" | "termine"; pourcent: number; taille: number; detail: string; points: string[]; titre: string };
let etat: Etat = { nouvelle: null, phase: "rien", pourcent: 0, taille: 0, detail: "", points: [], titre: "" };
let empreinte = ""; let bundle: Bundle | null = null;
const abonnes = new Set<(e: Etat) => void>();
const publier = (e: Partial<Etat>) => { etat = { ...etat, ...e }; abonnes.forEach((f) => f(etat)); };
export const surMaj = (f: (e: Etat) => void) => { abonnes.add(f); f(etat); return () => abonnes.delete(f); };

/** Dernière vérification, affichée dans le menu « Mises à jour ». */
export const derniereVerif: { quand: number; resultat: "jamais" | "a-jour" | "nouvelle" | "erreur"; detail: string; derniere: number } = { quand: 0, resultat: "jamais", detail: "", derniere: 0 };
async function verifier(): Promise<void> {
  if (!EST_APK || etat.phase === "telechargement" || etat.phase === "pret") return;
  try {
    const c = new AbortController(), x = setTimeout(() => c.abort(), 15000);
    const r = await fetch(`${RAW}/derniere.json?t=${Date.now()}`, { cache: "no-store", signal: c.signal }); clearTimeout(x);
    if (!r.ok) throw new Error(String(r.status));
    const der = await r.json() as { version: number; sha256: string; taille: number };
    const n = Number(der.version); empreinte = String(der.sha256 || "");
    derniereVerif.quand = Date.now(); derniereVerif.derniere = n; derniereVerif.resultat = n > VERSION_APK ? "nouvelle" : "a-jour"; derniereVerif.detail = "";
    if (n > VERSION_APK) {
      let points: string[] = [], titre = "";
      try { const j = await (await fetch(`${RAW}/nouveautes.json?t=${Date.now()}`, { cache: "no-store" })).json(); const d = j[0]; titre = d.titre; points = d.points; } catch { /* liste indisponible */ }
      if (!points.length) titre = `Version 1.${n}`;
      publier({ nouvelle: n, taille: Math.max(1, Math.round((der.taille || 0) / 1048576)), phase: etat.phase === "termine" ? "termine" : "propose", points, titre });
    }
  } catch (e) { derniereVerif.quand = Date.now(); derniereVerif.resultat = "erreur"; derniereVerif.detail = e instanceof Error ? e.message : String(e); }
}
export async function lancerMaj() {
  const n = etat.nouvelle; if (!n) return;
  if (!moduleDisponible(UPD)) { window.location.href = LIEN_APK; return; }
  if (!empreinte) await verifier();
  publier({ phase: "telechargement", pourcent: 0, detail: "" });
  const arret = await ecouter(UPD, "download", ((e: { percent: number }) => publier({ pourcent: Math.max(0, Math.min(100, Math.round(e.percent))) })) as (d: never) => void);
  try { bundle = await appeler<Bundle>(UPD, "download", { url: `${RAW}/web-${n}.zip`, version: String(n), checksum: empreinte.toLowerCase() }); publier({ phase: "pret", pourcent: 100 }); }
  catch (e) { publier({ phase: "erreur", detail: e instanceof Error ? e.message : String(e) }); } finally { arret(); }
}
export async function redemarrer() {
  if (!bundle) return;
  try { localStorage.setItem(CLE, String(etat.nouvelle)); } catch { /* rien */ }
  await appeler(UPD, "set", { id: bundle.id });
}
/** Bouton « Vérifier maintenant » du menu : cherche tout de suite une nouvelle version. */
export async function verifierMaintenant(): Promise<typeof derniereVerif> {
  if (!EST_APK) { derniereVerif.resultat = "erreur"; derniereVerif.detail = "Les mises à jour se font dans l'application installée sur le téléphone."; return derniereVerif; }
  if (etat.phase === "propose" || etat.phase === "rien" || etat.phase === "erreur") publier({ phase: "rien" });
  await verifier(); return derniereVerif;
}
export const fermerMaj = () => publier({ phase: "rien" });
export const plusTard = () => publier({ phase: "rien" });
/** À appeler tout de suite au démarrage : confirme que la nouvelle version s'est bien ouverte, sinon le téléphone revient à l'ancienne. */
export function confirmerDemarrage() { if (EST_APK && moduleDisponible(UPD)) appeler(UPD, "notifyAppReady").catch(() => {}); }
/** Versions réelles : application installée (APK) et contenu chargé (mise à jour sur place). */
export async function infosVersion(): Promise<string> {
  let apk = "?", cont = `1.${VERSION_APK}`;
  try { if (moduleDisponible("App")) apk = (await appeler<{ version: string }>("App", "getInfo")).version; } catch { /* rien */ }
  try { if (moduleDisponible(UPD)) { const c = await appeler<{ bundle: { version: string } }>(UPD, "current"); const v = c.bundle?.version; if (v && v !== "builtin") cont = `1.${v}`; } } catch { /* rien */ }
  return `Application installée : ${apk} · contenu chargé : ${cont}`;
}
export function demarrerMaj() {
  if (!EST_APK) return;
  confirmerDemarrage();
  try { const t = Number(localStorage.getItem(CLE)); if (t && t === VERSION_APK) { localStorage.removeItem(CLE); publier({ phase: "termine", points: [], titre: "Mise à jour terminée" }); } } catch { /* rien */ }
  verifier(); window.addEventListener("online", verifier);
  document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible") verifier(); });
  window.setInterval(verifier, 30 * 60 * 1000);
}
