import { h } from "../util";
import { reglages } from "../reglages";
import { luminosite } from "../led/lien";
import { avisLocal, page, type Ecran } from "../ui";

export function ecranLuminosite(): Ecran {
  let val = reglages().luminosite, minuteur: ReturnType<typeof setTimeout> | null = null;
  const aff = h("p", { class: "gros" }, val + " %"), cur = h("input", { type: "range", min: 0, max: 100, step: 5, value: val, "aria-label": "Luminosité de l'écran" }) as HTMLInputElement;
  const envoyer = async () => { const ok = await luminosite(val); if (ok) avisLocal("Luminosité réglée à " + val + " %"); };
  const regler = (v: number) => { val = Math.max(0, Math.min(100, v)); cur.value = String(val); aff.textContent = val + " %"; if (minuteur) clearTimeout(minuteur); minuteur = setTimeout(envoyer, 450); };
  cur.oninput = () => regler(Number(cur.value));
  const b = (t: string, f: () => void) => h("button", { class: "btn btn--grand", type: "button", onclick: f }, t);
  return page("Luminosité", [h("div", { class: "carte" }, h("p", {}, "Règle la force de la lumière de l'écran."), aff, cur,
    h("div", { class: "rangee" }, b("Moins", () => regler(val - 10)), b("Plus", () => regler(val + 10))),
    h("div", { class: "rangee" }, b("Minimum", () => regler(10)), b("Moyen", () => regler(50)), b("Maximum", () => regler(100))))], { detruire: () => { if (minuteur) clearTimeout(minuteur); } });
}
