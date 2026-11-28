// Export et import de fichiers : partage Android (Share + Filesystem si présents), sinon partage du navigateur, sinon téléchargement.
import { appeler, moduleDisponible } from "./natif";

export type ResultatPartage = "partage" | "telecharge" | "echec";
export async function partagerFichier(nom: string, texte: string): Promise<ResultatPartage> {
  try {
    if (moduleDisponible("Filesystem") && moduleDisponible("Share")) {
      const r = await appeler<{ uri: string }>("Filesystem", "writeFile", { path: nom, data: texte, directory: "CACHE", encoding: "utf8" });
      await appeler("Share", "share", { title: "Écran LED", text: "Mes enregistrements Écran LED", files: [r.uri], dialogTitle: "Garder une copie" });
      return "partage";
    }
  } catch (e) { if (/cancel|annul/i.test(e instanceof Error ? e.message : String(e))) return "partage"; /* sinon : on essaie autrement */ }
  try {
    const f = new File([texte], nom, { type: "application/json" }), n = navigator as Navigator & { canShare?: (d: unknown) => boolean };
    if (n.canShare?.({ files: [f] }) && n.share) { await n.share({ files: [f], title: "Écran LED" }); return "partage"; }
  } catch (e) { if (e instanceof Error && e.name === "AbortError") return "partage"; }
  try {
    const url = URL.createObjectURL(new Blob([texte], { type: "application/json" })), a = document.createElement("a");
    a.href = url; a.download = nom; document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(url), 4000);
    return "telecharge";
  } catch { return "echec"; }
}
export async function copierTexte(texte: string): Promise<boolean> {
  try { await navigator.clipboard.writeText(texte); return true; } catch { /* repli ci-dessous */ }
  try { const t = document.createElement("textarea"); t.value = texte; t.style.position = "fixed"; t.style.opacity = "0"; document.body.append(t); t.select(); const ok = document.execCommand("copy"); t.remove(); return ok; } catch { return false; }
}
export const lireFichier = (f: File): Promise<string> => new Promise((ok, ko) => { const r = new FileReader(); r.onload = () => ok(String(r.result ?? "")); r.onerror = () => ko(new Error("illisible")); r.readAsText(f); });
