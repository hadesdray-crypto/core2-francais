// Liaison Wi-Fi avec le M5Stack Core2 (serveur web du Core2, port 80) : core2-francais.local, puis l'adresse retenue ou saisie, puis un balayage du réseau local.
import { modifier, reglages } from "../reglages";
export const NOM_CORE2 = "core2-francais.local";
let hoteBon: string | null = null;
export const nettoyer = (a: string) => a.trim().replace(/^https?:\/\//i, "").replace(/\/.*$/, "");
const hotes = () => { const l = [hoteBon, reglages().core2Ip, NOM_CORE2, nettoyer(reglages().adresseCore2)].filter((x): x is string => !!x); return l.filter((x, i) => l.indexOf(x) === i); };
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
export const hoteActuel = () => hoteBon;
export const oublierHote = () => { hoteBon = null; };

// ------------------------------------------------------------------ recherche du Core2
export type InfoCore2 = { hote: string; version: string; secondes: number; ip: string };
/** Un Core2 répond à GET /api/test avec un JSON qui contient « version » et « secondesDepuisDemarrage ». */
export async function sonder(hote: string, ms = 1500): Promise<InfoCore2 | null> {
  try {
    const r = await appel(hote, "/api/test", undefined, ms); if (!r.ok) return null;
    const j = (await r.json()) as { version?: unknown; secondesDepuisDemarrage?: unknown; ip?: unknown };
    if (j.version === undefined || j.secondesDepuisDemarrage === undefined) return null;
    return { hote, version: String(j.version), secondes: Number(j.secondesDepuisDemarrage) || 0, ip: typeof j.ip === "string" ? j.ip : "" };
  } catch { return null; }
}
/** Début de l'adresse du réseau du téléphone (ex. « 192.168.1 »), lu par WebRTC quand le téléphone le permet. */
async function prefixeLocal(): Promise<string | null> {
  try {
    const RTC = (window as unknown as { RTCPeerConnection?: typeof RTCPeerConnection }).RTCPeerConnection; if (!RTC) return null;
    const pc = new RTC({ iceServers: [] }); pc.createDataChannel("x");
    const trouve = new Promise<string | null>((ok) => {
      const t = setTimeout(() => ok(null), 1500);
      pc.onicecandidate = (e) => { const m = e.candidate && /(\d+\.\d+\.\d+)\.\d+/.exec(e.candidate.candidate); if (m && !/^0\./.test(m[1])) { clearTimeout(t); ok(m[1]); } };
    });
    await pc.setLocalDescription(await pc.createOffer()); const p = await trouve; pc.close(); return p;
  } catch { return null; }
}
const PREFIXES_COURANTS = ["192.168.1", "192.168.0", "192.168.43", "192.168.2", "10.0.0", "172.20.10"];
/** Balaye les adresses d'un réseau (…1 à …254) par petits paquets, s'arrête dès qu'un Core2 répond. */
export async function balayer(prefixe: string, surAvancement?: (fait: number) => void, annule?: () => boolean): Promise<InfoCore2 | null> {
  const adresses = Array.from({ length: 254 }, (_, i) => `${prefixe}.${i + 1}`); let suivant = 0, trouve: InfoCore2 | null = null, fait = 0;
  const ouvrier = async () => { while (!trouve && !annule?.()) { const i = suivant++; if (i >= adresses.length) return; const r = await sonder(adresses[i], 1200); fait++; surAvancement?.(fait); if (r) trouve = r; } };
  await Promise.all(Array.from({ length: 40 }, ouvrier)); return trouve;
}
/** Cherche le Core2 : adresses connues et core2-francais.local d'abord, puis balayage du réseau local. Retient l'adresse trouvée. */
export async function trouver(surMessage?: (t: string) => void, annule?: () => boolean): Promise<InfoCore2 | null> {
  const dire = (t: string) => surMessage?.(t);
  const gardee = (i: InfoCore2) => { hoteBon = i.hote; const ip = i.ip && i.ip !== "0.0.0.0" ? i.ip : /^\d+\.\d+\.\d+\.\d+$/.test(i.hote) ? i.hote : ""; if (ip && ip !== reglages().core2Ip) modifier({ core2Ip: ip }); return i; };
  dire("Recherche du Core2 (core2-francais.local)…");
  for (const hote of hotes()) { const i = await sonder(hote, hote === NOM_CORE2 ? 3500 : 2000); if (i) return gardee(i); if (annule?.()) return null; }
  const pre = await prefixeLocal(); const liste = [...(pre ? [pre] : []), ...PREFIXES_COURANTS.filter((p) => p !== pre)].slice(0, pre ? 4 : 5);
  for (const p of liste) {
    if (annule?.()) return null;
    dire(`Recherche du Core2 sur le réseau ${p}.x…`);
    const i = await balayer(p, undefined, annule); if (i) return gardee(i);
  }
  return null;
}

// ------------------------------------------------------------------ état et commandes
export type PrisPar = "core2" | "telephone" | "aucun";
export type EtatCore2 = { connecte?: boolean; nom?: string; adresse?: string; etat?: string; detail?: string; erreur?: string; pris_par?: PrisPar; taille?: string; mode?: string; lum?: number; images?: number; erreurs?: number; version?: string };
/** Qui tient l'écran : le champ « pris_par » (Core2 3.1.76), sinon déduit de « connecte » pour les anciennes versions. */
export const prisPar = (s: EtatCore2): PrisPar => (s.pris_par === "core2" || s.pris_par === "telephone" || s.pris_par === "aucun" ? s.pris_par : s.connecte ? "core2" : "aucun");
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
/** Le Core2 lâche l'écran pour que le téléphone s'y connecte en direct (Core2 3.1.76 et après). */
export async function liberer(): Promise<void> {
  const r = await requete("/api/led/liberer"); if (r.status === 404) throw new Error("ce Core2 est trop ancien : il faut sa version 3.1.76");
  const j = (await r.json().catch(() => ({}))) as { ok?: boolean; erreur?: string };
  if (!r.ok || j.ok === false) throw new Error(j.erreur || "le Core2 n'a pas lâché l'écran");
}
/** Le Core2 reprend l'écran en main. */
export async function reprendre(): Promise<void> {
  const r = await requete("/api/led/reprendre"); if (r.status === 404) throw new Error("ce Core2 est trop ancien : il faut sa version 3.1.76");
  const j = (await r.json().catch(() => ({}))) as { ok?: boolean; erreur?: string };
  if (!r.ok || j.ok === false) throw new Error(j.erreur || "le Core2 n'a pas repris l'écran");
}

// ------------------------------------------------------------------ images en direct (rgb brut, sinon PNG)
let rgbRefuse = false;
/** Envoie une image 32×32 : 3072 octets bruts sur /api/led/rgb ; si ce Core2 ne le sait pas, le PNG sur /api/led/png. */
export async function envoyerImage(rgb: Uint8ClampedArray, png: () => Promise<Uint8Array>): Promise<void> {
  if (!rgbRefuse) {
    try {
      const r = await requete("/api/led/rgb", { method: "POST", headers: { "Content-Type": "application/octet-stream" }, body: new Uint8Array(rgb) as BodyInit }, 10000);
      const j = (await r.json().catch(() => ({}))) as { ok?: boolean };
      if (r.ok && j.ok !== false) return;
      rgbRefuse = true;
    } catch (e) { if (hoteBon === null) throw e; rgbRefuse = true; }
  }
  await envoyerPng(await png());
}

// ------------------------------------------------------------------ photos, GIF et comportement rangés sur le Core2
export type TypeFichier = "photo" | "gif";
export type Fichier = { nom: string; taille: number };
export class CoreAncien extends Error { constructor() { super("Ce Core2 ne connaît pas encore cette fonction : mets à jour le Core2."); } }
async function jsonCore(chemin: string, init?: RequestInit, ms = 8000): Promise<Record<string, unknown>> {
  const r = await requete(chemin, init, ms);
  if (r.status === 404 || r.status === 405) throw new CoreAncien();
  const j = (await r.json().catch(() => ({}))) as Record<string, unknown>;
  if (!r.ok || j.ok === false) throw new Error(typeof j.erreur === "string" && j.erreur ? j.erreur : "Le Core2 a refusé (" + r.status + ")");
  return j;
}
export const nomSur = (t: string) => t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().replace(/[^a-z0-9_-]+/g, "-").replace(/^-+|-+$/g, "").slice(0, 24) || "sans-nom";
const q = (t: TypeFichier, nom?: string) => "?type=" + t + (nom !== undefined ? "&nom=" + encodeURIComponent(nom) : "");
export async function listerFichiers(t: TypeFichier): Promise<Fichier[]> {
  const j = await jsonCore("/api/led/fichiers" + q(t)); const l = Array.isArray(j.fichiers) ? j.fichiers : [];
  return l.map((f) => ({ nom: String((f as Fichier).nom), taille: Number((f as Fichier).taille) || 0 }));
}
export async function envoyerFichier(t: TypeFichier, nom: string, octets: Uint8Array, mime: string): Promise<void> {
  const f = new FormData(); f.append("fichier", new Blob([octets as BlobPart], { type: mime }), nom + (t === "gif" ? ".gif" : ".png"));
  await jsonCore("/api/led/fichier" + q(t, nom), { method: "POST", body: f }, 20000);
}
export const afficherFichier = async (t: TypeFichier, nom: string) => { await jsonCore("/api/led/afficher" + q(t, nom)); };
export const supprimerFichier = async (t: TypeFichier, nom: string) => { await jsonCore("/api/led/supprimer" + q(t, nom)); };
export type Regles = Record<string, unknown> & { reactions?: Record<string, boolean> };
export async function lireRegles(): Promise<Regles> { const j = await jsonCore("/api/led/regles"); const { ok: _ok, ...r } = j; void _ok; return r as Regles; }
export async function ecrireRegles(r: Regles): Promise<void> { await jsonCore("/api/led/regles", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(r) }); }
