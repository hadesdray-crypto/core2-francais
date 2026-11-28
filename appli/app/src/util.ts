// Petits outils communs : création d'éléments, stockage sûr.
type Enfant = Node | string | null | undefined | false;
export function h<K extends keyof HTMLElementTagNameMap>(tag: K, attrs: Record<string, unknown> = {}, ...enfants: Enfant[]): HTMLElementTagNameMap[K] {
  const el = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v === undefined || v === null || v === false) continue;
    if (k === "class") el.className = String(v);
    else if (k.startsWith("on") && typeof v === "function") el.addEventListener(k.slice(2), v as EventListener);
    else if (k === "style" && typeof v === "object") Object.assign(el.style, v);
    else el.setAttribute(k, v === true ? "" : String(v));
  }
  for (const e of enfants) if (e !== null && e !== undefined && e !== false) el.append(e as Node | string);
  return el;
}
export function lire<T>(cle: string, defaut: T): T {
  try { const v = localStorage.getItem("led." + cle); return v === null ? defaut : (JSON.parse(v) as T); } catch { return defaut; }
}
export function ecrire(cle: string, v: unknown) {
  try { localStorage.setItem("led." + cle, JSON.stringify(v)); } catch { /* stockage plein ou refusé : on continue sans */ }
}
export const attendre = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));
export const avecDelai = <T,>(p: Promise<T>, ms: number, msg: string): Promise<T> =>
  new Promise<T>((ok, ko) => { const t = setTimeout(() => ko(new Error(msg)), ms); p.then((v) => { clearTimeout(t); ok(v); }, (e) => { clearTimeout(t); ko(e); }); });
/** Comme `ecrire`, mais dit si ça a marché (faux = mémoire pleine ou refusée). */
export function ecrireSur(cle: string, v: unknown): boolean {
  try { localStorage.setItem("led." + cle, JSON.stringify(v)); return true; } catch { return false; }
}
