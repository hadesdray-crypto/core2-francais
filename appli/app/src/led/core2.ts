// Liaison Wi-Fi avec le M5Stack Core2 (serveur web du Core2, port 80) : core2-francais.local puis l'adresse saisie.
import { reglages } from "../reglages";
export const NOM_CORE2 = "core2-francais.local";
let hoteBon: string | null = null;
export const nettoyer = (a: string) => a.trim().replace(/^https?:\/\//i, "").replace(/\/.*$/, "");
const hotes = () => { const l = [hoteBon, NOM_CORE2, nettoyer(reglages().adresseCore2)].filter((x): x is string => !!x); return l.filter((x, i) => l.indexOf(x) === i); };
async function appel(hote: string, chemin: string, init: RequestInit | undefined, ms: number): Promise<Response> {
  const c = new AbortController(), t = setTimeout(() => c.abort(), ms);
  try { return await fetch(`http://${hote}${chemin}`, { ...init, signal: c.signal, cache: "no-store" }); } finally { clearTimeout(t); }
}
/** Essaie les adresses dans l'ordre et retient celle qui répond. */
export async function requete(chemin: string, init?: RequestInit, ms = 6000): Promise<Response> {
  let derniere: unknown = new Error("Core2 introuvable");
  for (const hote of hotes()) {
    try { const r = await appel(hote, chemin, init, hote === hoteBon ? ms : Math.min(ms, 4000)); hoteBon = hote; return r; } catch (e) { derniere = e; if (hote === hoteBon) hoteBon = null; }
  }
  throw derniere instanceof Error ? derniere : new Error("Core2 introuvable");
}
export type EtatCore2 = { connecte?: boolean; nom?: string; adresse?: string; taille?: string; mode?: string; lum?: number; images?: number; erreurs?: number; version?: string };
export async function etat(): Promise<EtatCore2> {
  const r = await requete("/api/led/etat"); if (!r.ok) throw new Error("Le Core2 répond avec une erreur (" + r.status + ")");
  return (await r.json()) as EtatCore2;
}
export async function envoyerPng(png: Uint8Array): Promise<void> {
  const r = await requete("/api/led/png", { method: "POST", headers: { "Content-Type": "image/png" }, body: png as BodyInit }, 10000);
  const j = (await r.json().catch(() => ({}))) as { ok?: boolean; erreur?: string };
  if (!r.ok || j.ok === false) throw new Error(j.erreur || "Le Core2 a refusé l'image");
}
export type Commande = { mode?: string; texte?: string; couleur?: string; lum?: number; chercher?: boolean };
export async function commande(c: Commande): Promise<void> {
  const q = new URLSearchParams();
  if (c.mode) q.set("mode", c.mode); if (c.texte !== undefined) q.set("texte", c.texte); if (c.couleur) q.set("couleur", c.couleur.replace("#", ""));
  if (c.lum !== undefined) q.set("lum", String(Math.max(0, Math.min(100, Math.round(c.lum))))); if (c.chercher) q.set("chercher", "1");
  const r = await requete("/api/led/cmd?" + q.toString());
  const j = (await r.json().catch(() => ({}))) as { ok?: boolean; erreur?: string };
  if (!r.ok || j.ok === false) throw new Error(j.erreur || "Le Core2 a refusé la commande");
}
export const oublierHote = () => { hoteBon = null; };
