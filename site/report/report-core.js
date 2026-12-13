// CORE5 problem report (0.9.22): what the page keeps of a Tab5's serial log.
// Pure functions, no DOM: tested with Node (tests/report_core_test.mjs).
//
// Kept: the firmware version, why the Tab5 started, the warnings and errors
// (counted, one example each), a crash report, the problem lines of the
// logs written on the microSD (sent with SEND OVER USB). Never kept: the
// information lines (names, networks, positions), and in what is kept,
// network names, IP and MAC addresses, long hexadecimal keys and the values
// of key= / password= are masked. Nothing leaves the browser by itself.

export const ISSUE_URL = "https://github.com/Pierre747/Core5/issues/new";
const LINE = /^([EWID]) \((\d+)\) ([^:]+): (.*)$/;
const CRASH = ["Guru Meditation", "abort()", "Backtrace:", "panic'ed", "assert failed", "Stack canary", "LoadProhibited",
  "StoreProhibited", "IllegalInstruction", "Task watchdog", "Interrupt wdt", "Brownout"];
const SD_PROBLEM = /\b(fail|failed|error|refused|lost|unreadable|not written|not read|timeout|crash|underrun|missing|cannot|could not|denied)\b/i;
const ANSI = /\x1b\[[0-9;]*m/g;

// Masks what could tell who or where: quoted network names, addresses,
// long hexadecimal strings (keys), key= and password= values.
export function scrub(text) {
  return String(text)
    .replace(ANSI, "")
    .replace(/\b(ssid|SSID)=("[^"]*"|\S+)/g, "$1=…")
    .replace(/\b(key|apiKey|api_key|password|psk|pass)=\S+/gi, "$1=…")
    .replace(/\b\d{1,3}(\.\d{1,3}){3}\b/g, "x.x.x.x")
    .replace(/\b[0-9A-Fa-f]{2}(:[0-9A-Fa-f]{2}){5}\b/g, "xx:xx:xx:xx:xx:xx")
    .replace(/(?<![0-9A-Za-z_x])[0-9A-Fa-f]{12,}\b/g, "…")
    .replace(/"[^"]*"/g, "\"…\""); // names of nodes, networks, messages
}

// Splits the raw lines: the files sent from the microSD, and the console.
export function split(lines) {
  const files = [];
  const console = [];
  let current = null;
  let done = false;
  for (const raw of lines) {
    const l = String(raw).replace(ANSI, "").replace(/\r$/, "");
    if (l.startsWith("CORE5-FILE-BEGIN ")) {
      current = { name: l.split(" ")[1] || "log.txt", lines: [], binary: false };
    } else if (l.startsWith("CORE5-FILE|")) {
      if (current) current.lines.push(l.slice("CORE5-FILE|".length));
    } else if (l.startsWith("CORE5-FILE64|")) {
      if (current) current.binary = true; // a picture (qr_vue.bmp): never in the report
    } else if (l.startsWith("CORE5-FILE-END ")) {
      if (current) files.push(current);
      current = null;
    } else if (l.startsWith("CORE5-FILES-DONE")) {
      done = true;
    } else {
      console.push(l);
    }
  }
  return { files, console, done };
}

function firstMatch(lines, re) {
  for (const l of lines) {
    const m = l.match(re);
    if (m) return m;
  }
  return null;
}

// The facts and problems of the console lines.
export function analyse(consoleLines) {
  const version = firstMatch(consoleLines, /core5: CORE5 (\d+\.\d+\.\d+)/);
  const build = firstMatch(consoleLines, /App version:\s+(\S+)/);
  const start = firstMatch(consoleLines, /core5: start: (.*)$/);
  const screen = firstMatch(consoleLines, /tab5: screen: (\S+)/);
  const problems = new Map();
  for (const l of consoleLines) {
    const m = l.match(LINE);
    let key = null;
    if (m && (m[1] === "E" || m[1] === "W")) key = `${m[1]} ${m[3]}: ${m[4].replace(/[0-9]+/g, "#")}`;
    else if (l.startsWith("[Warn]") || l.startsWith("[Error]")) key = l.slice(0, 120);
    if (key === null) continue;
    const p = problems.get(key) || { count: 0, example: scrub(l) };
    p.count += 1;
    problems.set(key, p);
  }
  const sorted = [...problems.values()].sort((a, b) => b.count - a.count);
  let crash = [];
  const at = consoleLines.findIndex((l) => CRASH.some((c) => l.includes(c)) && !l.includes("core5: start:"));
  if (at >= 0) crash = consoleLines.slice(Math.max(0, at - 3), at + 40).map(scrub);
  return {
    version: version ? version[1] : null,
    build: build ? build[1] : null,
    start: start ? scrub(start[1]) : null,
    screen: screen ? screen[1] : null,
    problems: sorted,
    crash,
  };
}

// The problem lines of the logs from the microSD.
export function sdProblems(files) {
  const out = [];
  for (const f of files) {
    if (f.binary) continue;
    const kept = f.lines.filter((l) => SD_PROBLEM.test(l) && !l.startsWith("#")).map(scrub);
    if (kept.length) out.push({ name: f.name, lines: kept.slice(-60) });
  }
  return out;
}

// The report as plain text (what is downloaded and copied).
export function buildReport({ consoleLines, files, note, browser, when }) {
  const a = analyse(consoleLines);
  const sd = sdProblems(files || []);
  const r = [];
  r.push("CORE5 problem report");
  r.push(`Date: ${when || new Date().toISOString()}`);
  r.push(`Firmware: ${a.version ? "CORE5 " + a.version : "unknown (restart the Tab5 while recording)"}${a.build ? " (build " + a.build + ")" : ""}`);
  if (a.start) r.push(`Start: ${a.start}`);
  if (a.screen) r.push(`Screen: ${a.screen}`);
  if (browser) r.push(`Browser: ${browser}`);
  r.push("");
  if (note && note.trim()) {
    r.push("What happened:");
    r.push(scrub(note.trim()));
    r.push("");
  }
  if (a.problems.length) {
    r.push(`Warnings and errors (${a.problems.reduce((n, p) => n + p.count, 0)} lines, ${a.problems.length} kinds):`);
    for (const p of a.problems.slice(0, 40)) r.push(`${String(p.count).padStart(4)} x ${p.example}`);
  } else {
    r.push("Warnings and errors: none in the recording.");
  }
  if (a.crash.length) {
    r.push("");
    r.push("Crash report:");
    for (const l of a.crash) r.push("  " + l);
  }
  if (sd.length) {
    r.push("");
    r.push("Problems in the logs of the microSD:");
    for (const f of sd) {
      r.push(`  ${f.name}:`);
      for (const l of f.lines) r.push("    " + l);
    }
  }
  return r.join("\n") + "\n";
}

// A new GitHub issue with the report (cut to stay under the URL limits).
export function issueLink(report, title, max = 6000) {
  let body = report;
  if (body.length > max) body = body.slice(0, max) + "\n… (cut: the whole report is in the downloaded file, attach it)";
  const params = new URLSearchParams({ title: title || "Problem report", body: "```\n" + body + "```\n", labels: "bug" });
  return `${ISSUE_URL}?${params.toString()}`;
}
