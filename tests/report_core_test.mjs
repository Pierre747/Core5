// Tests of site/report/report-core.js (0.9.22), with Node: node tests/report_core_test.mjs
import assert from "node:assert/strict";
import { scrub, split, analyse, sdProblems, buildReport, issueLink } from "../site/report/report-core.js";

// Masking.
assert.equal(scrub('I (6773) eh_wifi: set_config iface=STA ssid="Pierrot 2Ghz" (12 bytes)'), 'I (6773) eh_wifi: set_config iface=STA ssid=… (12 bytes)');
assert.equal(scrub("sta ip: 192.168.31.243, gw: 192.168.31.1"), "sta ip: x.x.x.x, gw: x.x.x.x");
assert.equal(scrub("MAC: 80:f1:b2:d1:44:6a"), "MAC: xx:xx:xx:xx:xx:xx");
assert.equal(scrub("url?apiKey=abcd1234&x password=hunter2"), "url?apiKey=… password=…");
assert.equal(scrub("contact 6dc7fb95a3b246cfa0f3 removed, code 0x10A kept, F59460"), "contact … removed, code 0x10A kept, F59460");
assert.equal(scrub('profile: "Tab 5 💻", 869.618 MHz'), 'profile: "…", 869.618 MHz');
assert.equal(scrub("\x1b[0;31mE (1) x: boom\x1b[0m"), "E (1) x: boom");

// The microSD files apart from the console.
const raw = [
  "I (2036) core5: CORE5 0.9.21, bêta",
  "I (1920) app_init: App version:      63d0231",
  "I (2043) core5: start: USB",
  "I (2548) tab5: screen: ST7121",
  "W (3731) ldo: The voltage value 0 is out of the recommended range [500, 2700]",
  "E (6081) eh_init_evt: major version mismatch — OTA coprocessor from host",
  "W (9731) ldo: The voltage value 0 is out of the recommended range [500, 2700]",
  "CORE5-FILE-BEGIN core5-log-001.txt 120",
  "CORE5-FILE|# CORE5 log 0.9.21 (no keys, no passwords)",
  "CORE5-FILE|[12 s] map: tile download failed (HTTP 429) key=secret",
  "I (9999) core5: perf: 4.3 frames/s",
  "CORE5-FILE|[13 s] options: backup written to the microSD",
  "CORE5-FILE-END core5-log-001.txt",
  "CORE5-FILE-BEGIN qr_vue.bmp 6",
  "CORE5-FILE64|Qk1lcnJvcg==",
  "CORE5-FILE-END qr_vue.bmp",
  "CORE5-FILES-DONE 2",
];
const s = split(raw);
assert.equal(s.files.length, 2);
assert.equal(s.files[1].binary, true);
assert.ok(!s.console.some((l) => l.startsWith("CORE5-FILE64|")));
assert.equal(s.done, true);
assert.equal(s.files[0].lines.length, 3);
assert.ok(s.console.includes("I (9999) core5: perf: 4.3 frames/s"));
const a = analyse(s.console);
assert.equal(a.version, "0.9.21");
assert.equal(a.build, "63d0231");
assert.equal(a.start, "USB");
assert.equal(a.problems.length, 2);
assert.equal(a.problems[0].count, 2); // the two LDO lines, one kind
assert.deepEqual(sdProblems(s.files), [{ name: "core5-log-001.txt", lines: ["[12 s] map: tile download failed (HTTP 429) key=…"] }]);

// The report: no information line, no secret.
const rep = buildReport({ consoleLines: s.console, files: s.files, note: "Le Wi-Fi coupe, mot de passe password=abc", browser: "Chrome", when: "2026-12-13" });
assert.ok(rep.includes("Firmware: CORE5 0.9.21 (build 63d0231)"));
assert.ok(rep.includes("   2 x W (3731) ldo"));
assert.ok(rep.includes("Problems in the logs of the microSD:"));
assert.ok(!rep.includes("perf:") && !rep.includes("secret") && !rep.includes("password=abc") && !rep.includes("backup written"));
// A crash report is kept.
const crash = analyse(["I (1) core5: CORE5 0.9.21", "Guru Meditation Error: Core 0 panic'ed (LoadProhibited)", "PC: 0x4001"]);
assert.equal(crash.crash.length, 3);

// The issue link, cut when long.
const link = issueLink("x".repeat(9000), "Wi-Fi drops");
assert.ok(link.startsWith("https://github.com/Pierre747/Core5/issues/new?"));
assert.ok(decodeURIComponent(link.replace(/\+/g, " ")).includes("cut: the whole report is in the downloaded file"));
assert.ok(link.length < 20000);
console.log("report-core: masking, split, analysis, report and issue link passed");
