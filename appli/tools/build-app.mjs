// Construit la page de l'application : dist/apk (dans l'appli Android) et dist/site (copie pour navigateur).
const esbuild = await import("esbuild").catch(() => import("/opt/npm-tools/node_modules/esbuild/lib/main.js"));
const { build, transform } = esbuild.default ?? esbuild;
import { cpSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const APP = join(ROOT, "app");
const DIST = join(ROOT, "dist");
const VERSION = new Date().toISOString().slice(0, 16).replace("T", " ");
const APK_VERSION = Number(process.env.APK_VERSION || 0);

async function bundle(kind) {
  const js = await build({
    entryPoints: [join(APP, "src/main.ts")],
    bundle: true, write: false, format: "iife", target: ["es2020", "chrome90"],
    minify: true, legalComments: "none", logLevel: "warning", loader: { ".md": "text" },
    define: { __APK__: kind === "apk" ? "true" : "false", __APK_VERSION__: JSON.stringify(APK_VERSION), __VERSION_APP__: JSON.stringify(VERSION) },
  });
  return js.outputFiles[0].text.replace(/<\/script/gi, "<\\/script");
}
const STYLES = join(APP, "src/styles.css");
const css = (await transform(readFileSync(STYLES, "utf8"), { loader: "css", minify: true, target: ["chrome90"] })).code;

const BOOT = `<div id="root"><div class="boot"><p class="boot__word">ÉCRAN LED</p><p class="boot__sub">Ouverture…</p></div></div>
<script>(function(){setTimeout(function(){var r=document.getElementById("root");if(!r||!r.querySelector(".boot"))return;var s=r.querySelector(".boot__sub");if(s)s.textContent="L'application met du temps à s'ouvrir";var m=document.createElement("p");m.className="boot__aide";m.textContent="Si rien ne change : mets à jour « Android System WebView » dans le Play Store, puis réessaie.";var b=document.createElement("button");b.className="btn";b.textContent="Réessayer";b.onclick=function(){location.reload()};r.querySelector(".boot").appendChild(m);r.querySelector(".boot").appendChild(b)},25000)})();</script>`;

const page = (code) => `<!doctype html>
<html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover,user-scalable=no">
<title>Écran LED</title><meta name="theme-color" content="#07070f">
<link rel="manifest" href="manifest.webmanifest"><link rel="icon" href="favicon.svg">
<style>${css}</style></head><body>${BOOT}<script>${code}</script></body></html>`;

for (const target of ["site", "apk"]) {
  const out = join(DIST, target);
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  cpSync(join(APP, "public"), out, { recursive: true });
  writeFileSync(join(out, "index.html"), page(await bundle(target)));
  writeFileSync(join(out, "nouveautes.json"), readFileSync(join(APP, "src/nouveautes.json"), "utf8"));
}
console.log("construit : dist/site et dist/apk");
