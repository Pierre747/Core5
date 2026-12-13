// CORE5 problem report page (0.9.22): Web Serial, then report-core.js.
import { initTheme } from "../js/theme.js";
import { split, analyse, buildReport, issueLink } from "./report-core.js";

const FR = {
  brand: "· signaler un problème", docs: "Documentation", title: "Signaler un problème",
  lead: "Ton navigateur enregistre le journal de la Tab5 par USB et ne garde que ses avertissements et ses erreurs. Tu relis le rapport, puis tu le télécharges ou tu ouvres un ticket GitHub avec. Rien n'est envoyé tout seul.",
  unsupported: "Ce navigateur ne sait pas parler à un port série USB. Utilise Chrome, Edge ou Opera sur un ordinateur.",
  s1: "1 · Enregistrer",
  s1a: "Branche la Tab5 à l'ordinateur avec un câble USB-C de données. Ferme tout autre programme qui utilise son port (core5_log.py, picocom).",
  s1b: "Touche CONNECTER et choisis la Tab5 (USB JTAG/serial debug unit).",
  s1c: "Refais sur la Tab5 ce qui ne va pas, puis touche ARRÊTER.",
  connect: "CONNECTER", stop: "ARRÊTER", restart: "Redémarrer la Tab5 d'abord (son démarrage est dans le rapport)",
  idle: "Non connectée", recording: "Enregistrement…", stopped: "Arrêté", lines: "Lignes", problems: "Avertissements et erreurs",
  files: "Journaux de la microSD",
  s2: "2 · Ajouter les journaux de la microSD (facultatif)",
  s2a: "Pendant l'enregistrement, sur la Tab5 : Options › Diagnostic › GÉNÉRER LES JOURNAUX, puis ENVOYER PAR USB (CORE5 0.9.22 ou plus). Leurs lignes de problème rejoignent le rapport.",
  s3: "3 · Relire et envoyer", what: "Ce qui s'est passé (facultatif, avec tes mots) :",
  download: "TÉLÉCHARGER LE RAPPORT", copy: "COPIER", copied: "COPIÉ ✓", issue: "OUVRIR UN TICKET GITHUB",
  privacy: "Gardé : la version, la raison du démarrage, les avertissements et erreurs, un rapport de plantage. Laissé de côté : toutes les lignes d'information (noms, réseaux, positions). Masqué dans ce qui est gardé : noms de réseaux et de nœuds, adresses IP et MAC, clés et mots de passe. De toute façon, CORE5 n'écrit jamais de clé ni de mot de passe dans ses journaux.",
  empty: "Le rapport apparaît ici pendant l'enregistrement.", failed: "Connexion impossible : ",
};
const EN = {};
document.querySelectorAll("[data-t]").forEach((el) => { EN[el.dataset.t] = el.textContent; });
Object.assign(EN, { recording: "Recording…", stopped: "Stopped", copied: "COPIED ✓", empty: "The report shows here while recording.", failed: "Could not connect: " });

let lang = "en";
const t = (k) => (lang === "fr" ? FR : EN)[k] ?? EN[k] ?? k;
function setLang(l) {
  lang = l === "fr" ? "fr" : "en";
  try { localStorage.setItem("core5-lang", lang); } catch (e) { /* private mode */ }
  document.documentElement.lang = lang;
  document.querySelectorAll("[data-t]").forEach((el) => { el.textContent = t(el.dataset.t); });
  document.querySelectorAll("[data-lang]").forEach((b) => b.setAttribute("aria-pressed", String(b.dataset.lang === lang)));
  document.getElementById("doc-link").href = lang === "fr" ? "../documentation/fr/" : "../documentation/";
  refresh();
}

const $ = (id) => document.getElementById(id);
let port = null, reader = null, running = false, lines = [], partial = "", report = "";

function refresh() {
  const s = split(lines);
  const a = analyse(s.console);
  $("n-lines").textContent = lines.length;
  $("n-problems").textContent = a.problems.reduce((n, p) => n + p.count, 0);
  $("n-files").textContent = s.files.length;
  report = lines.length ? buildReport({ consoleLines: s.console, files: s.files, note: $("what").value, browser: navigator.userAgent.split(") ").pop() }) : "";
  $("report").textContent = report || t("empty");
  for (const id of ["download", "copy", "issue"]) $(id).disabled = !report;
}

function setState(key, on) {
  $("state").dataset.t = key;
  $("state").textContent = t(key);
  $("dot").classList.toggle("on", !!on);
  $("connect").disabled = !!on;
  $("stop").disabled = !on;
}

async function connect() {
  try {
    port = await navigator.serial.requestPort();
    await port.open({ baudRate: 115200 });
    if ($("restart").checked) { // as esptool: RTS pulse, DTR low (never the boot strap)
      await port.setSignals({ dataTerminalReady: false, requestToSend: true });
      await new Promise((r) => setTimeout(r, 100));
      await port.setSignals({ dataTerminalReady: false, requestToSend: false });
    }
    lines = []; partial = ""; running = true;
    setState("recording", true);
    refresh();
    const decoder = new TextDecoder();
    reader = port.readable.getReader();
    let last = 0;
    while (running) {
      const { value, done } = await reader.read();
      if (done) break;
      partial += decoder.decode(value, { stream: true });
      const parts = partial.split("\n");
      partial = parts.pop();
      for (const p of parts) lines.push(p.replace(/\r$/, ""));
      if (lines.length > 200000) lines.splice(0, lines.length - 200000); // hours of log at most
      if (Date.now() - last > 500) { last = Date.now(); refresh(); }
    }
  } catch (e) {
    if (running || !port) $("state").textContent = t("failed") + (e && e.message ? e.message : e);
  } finally {
    await stop();
  }
}

async function stop() {
  running = false;
  try { if (reader) { await reader.cancel(); reader.releaseLock(); } } catch (e) { /* already gone */ }
  reader = null;
  try { if (port) await port.close(); } catch (e) { /* already closed */ }
  port = null;
  if (partial) { lines.push(partial); partial = ""; }
  setState("stopped", false);
  refresh();
}

function download() {
  const a = document.createElement("a");
  const v = analyse(split(lines).console).version || "unknown";
  a.href = URL.createObjectURL(new Blob([report], { type: "text/plain" }));
  a.download = `core5-report-${v}-${new Date().toISOString().slice(0, 19).replace(/[:T]/g, "-")}.txt`;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

async function copy() {
  try {
    await navigator.clipboard.writeText(report);
    $("copy").textContent = t("copied");
    setTimeout(() => { $("copy").textContent = t("copy"); }, 1500);
  } catch (e) { /* clipboard refused */ }
}

function issue() {
  const v = analyse(split(lines).console).version;
  const title = `Problem report${v ? " — CORE5 " + v : ""}`;
  window.open(issueLink(report, title), "_blank", "noopener");
}

initTheme($("theme-toggle"));
document.querySelectorAll("[data-lang]").forEach((b) => b.addEventListener("click", () => setLang(b.dataset.lang)));
$("connect").addEventListener("click", connect);
$("stop").addEventListener("click", stop);
$("download").addEventListener("click", download);
$("copy").addEventListener("click", copy);
$("issue").addEventListener("click", issue);
$("what").addEventListener("input", refresh);
if (!("serial" in navigator)) { $("unsupported").hidden = false; $("connect").disabled = true; }
let saved = null;
try { saved = localStorage.getItem("core5-lang"); } catch (e) { /* private mode */ }
setLang(saved || ((navigator.language || "en").toLowerCase().startsWith("fr") ? "fr" : "en"));
