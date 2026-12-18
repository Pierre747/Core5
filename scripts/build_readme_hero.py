#!/usr/bin/env python3
"""Animated pictures of the README (SVG, CSS and SMIL animations, no script).

    python3 scripts/build_readme_hero.py

Writes, in docs/readme/:
- hero-<lang>-<theme>.svg: the banner: a Tab5 with its Home (the nodes heard,
  a still cloud of dots since 0.9.42), its three radio links (USB, Bluetooth,
  Unit C6L: any MeshCore companion, 0.9.43), packets hopping across a mesh,
  the CORE5 title;
- button-docs-<lang>.svg, button-download-<lang>.svg, button-report-<lang>.svg:
  the big buttons (report: the problem report page; burner: CORE5 on M5Burner, 0.9.25).
The README picks the dark or light banner with <picture> and the reader's
GitHub theme. Same look as the MeshCore C6L README (same author).
"""
from __future__ import annotations

from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "readme"
FONT = "'Segoe UI','Helvetica Neue',Helvetica,Arial,sans-serif"

TEXT = {
    "en": {"sub": "MeshCore terminal for the M5Stack Tab5", "tag": "Off-grid LoRa messaging · any MeshCore companion",
           "chips": ["Channels", "DM", "Rooms", "Map", "Path", "Trace"],
           "radios": ["USB", "Bluetooth", "Unit C6L"], "docs": "Read the documentation",
           "download": "Download CORE5", "docs_sub": "English · Français · light & dark",
           "download_sub": "GitHub Releases · flash with esptool",
           "report": "Report a problem", "report_sub": "Browser + USB · errors only, sent by you",
           "burner": "Install with M5Burner", "burner_sub": "One click · Windows, macOS, Linux"},
    "fr": {"sub": "Terminal MeshCore pour la M5Stack Tab5", "tag": "Messagerie LoRa hors réseau · tous les compagnons MeshCore",
           "chips": ["Canaux", "DM", "Rooms", "Carte", "Chemin", "Trace"],
           "radios": ["USB", "Bluetooth", "Unit C6L"], "docs": "Lire la documentation",
           "download": "Télécharger CORE5", "docs_sub": "Français · English · clair et sombre",
           "download_sub": "Releases GitHub · flash avec esptool",
           "report": "Signaler un problème", "report_sub": "Navigateur + USB · erreurs seules, envoi par toi",
           "burner": "Installer avec M5Burner", "burner_sub": "Un clic · Windows, macOS, Linux"},
}
THEME = {
    "dark": {"bg0": "#0B0B10", "bg1": "#1B1033", "grid": "#ffffff", "grid_op": ".05", "text": "#EEE5FF",
             "text2": "#A79CBF", "body": "#26222F", "body_edge": "#3A3446", "screen": "#07060C",
             "chip_bg": "#ffffff0d", "node_core": "#0B0B10"},
    "light": {"bg0": "#F7F5FB", "bg1": "#E9DEFB", "grid": "#5B3E99", "grid_op": ".07", "text": "#1F1530",
              "text2": "#5E5470", "body": "#2E2A36", "body_edge": "#4A4458", "screen": "#07060C",
              "chip_bg": "#ffffff", "node_core": "#FFFFFF"},
}
NODES = [(732, 66), (812, 44), (872, 118), (790, 150), (858, 222), (742, 246), (708, 150), (806, 290)]
EDGES = [(0, 1), (1, 2), (0, 3), (1, 3), (3, 4), (2, 4), (3, 5), (5, 6), (0, 6), (4, 7), (5, 7)]


def hero(lang: str, theme: str) -> str:
    t = {k: escape(v) if isinstance(v, str) else [escape(x) for x in v] for k, v in TEXT[lang].items()}
    c = THEME[theme]
    edges = "".join(
        f'<path class="edge" style="animation-delay:{i * 0.15:.2f}s" d="M{NODES[a][0]} {NODES[a][1]}L{NODES[b][0]} {NODES[b][1]}" pathLength="1"/>'
        for i, (a, b) in enumerate(EDGES))
    packets = []
    for i, (a, b) in enumerate(EDGES):
        colour = "#A855F7" if i % 2 == 0 else "#E0457B"
        begin = 1.8 + i * 0.55
        again = (2.2, 2.9, 3.6)[i % 3]
        path = f"M{NODES[a][0]} {NODES[a][1]}L{NODES[b][0]} {NODES[b][1]}"
        points = "0;1" if i % 2 == 0 else "1;0"
        packets.append(
            f'<circle r="3.5" fill="{colour}" filter="url(#glow)" opacity="0">'
            f'<animateMotion dur="1.6s" begin="{begin:.2f}s;p{i}.end+{again}s" id="p{i}" path="{path}" keyPoints="{points}" keyTimes="0;1"/>'
            f'<animate attributeName="opacity" values="0;1;1;0" dur="1.6s" begin="{begin:.2f}s;p{i}.end+{again}s"/></circle>')
    nodes = "".join(
        f'<g class="node" style="animation-delay:{0.2 + i * 0.12:.2f}s"><circle cx="{x}" cy="{y}" r="16" fill="#A855F7" opacity=".14"/>'
        f'<circle cx="{x}" cy="{y}" r="6" fill="{c["node_core"]}" stroke="#A855F7" stroke-width="2.5"/></g>'
        for i, (x, y) in enumerate(NODES))
    chips, x = [], 262
    for i, name in enumerate(t["chips"]):
        w = 18 + 9 * len(name)
        chips.append(f'<g class="chip" style="animation-delay:{i * 0.4:.1f}s"><rect x="{x}" y="232" width="{w}" height="28" rx="14" '
                     f'fill="{c["chip_bg"]}" stroke="url(#neon)" stroke-width="1.5"/><text x="{x + w / 2:.1f}" y="251" '
                     f'text-anchor="middle" font-family="{FONT}" font-size="14" font-weight="700" fill="{c["text"]}">{name}</text></g>')
        x += w + 10
    # The radio links, above the Tab5: any MeshCore companion (0.9.43).
    radios, x = [], 36
    for i, name in enumerate(t["radios"]):
        w = round(16 + 6.6 * len(name))
        radios.append(f'<g class="radio" style="animation-delay:{i * 0.7:.1f}s"><rect x="{x}" y="70" width="{w}" height="24" rx="12" '
                      f'fill="{c["chip_bg"]}" stroke="#A855F7" stroke-width="1.4"/><text x="{x + w / 2:.1f}" y="86.5" '
                      f'text-anchor="middle" font-family="{FONT}" font-size="11" font-weight="700" fill="{c["text"]}">{name}</text>'
                      f'<path d="M{x + w / 2:.1f} 94V118" stroke="#A855F7" stroke-opacity=".5" stroke-width="1.4" stroke-dasharray="3 3"/></g>')
        x += w + 6
    # Home's scope: a still cloud of faint dots and the nodes heard.
    seed, dots = 5, []
    for _ in range(70):
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        a_ = (seed % 3600) / 3600 * 6.2832
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        r_ = 44 * ((seed % 1000) / 1000) ** 0.6
        import math
        dots.append(f'<circle cx="{70 + r_ * math.cos(a_):.1f}" cy="{60 + r_ * math.sin(a_) * 0.92:.1f}" r="0.9" fill="#A855F7" fill-opacity=".45"/>')
    heard = [(96, 40), (46, 80), (88, 86), (58, 50), (104, 70)]
    blips = "".join(f'<circle class="blip" cx="{bx}" cy="{by}" r="2.6" fill="{"#E0457B" if i == 1 else "#C49BFF"}" '
                    f'style="animation-delay:{i * 0.6:.1f}s"/>' for i, (bx, by) in enumerate(heard))
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="900" height="320" viewBox="0 0 900 320" role="img" aria-label="CORE5 — {t["sub"]}">
  <defs>
    <linearGradient id="bg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{c["bg0"]}"/><stop offset="1" stop-color="{c["bg1"]}"/></linearGradient>
    <linearGradient id="neon" x1="0" x2="1"><stop offset="0" stop-color="#A855F7"/><stop offset=".55" stop-color="#C49BFF"/><stop offset="1" stop-color="#E0457B"/></linearGradient>
    <pattern id="grid" width="28" height="28" patternUnits="userSpaceOnUse"><path d="M28 0H0V28" fill="none" stroke="{c["grid"]}" stroke-opacity="{c["grid_op"]}"/></pattern>
    <filter id="glow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="4" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>
  </defs>
  <style>
    .edge{{fill:none;stroke:url(#neon);stroke-width:1.6;stroke-opacity:.55;stroke-dasharray:1;stroke-dashoffset:1;animation:draw 1.2s ease-out forwards}}
    @keyframes draw{{to{{stroke-dashoffset:0}}}}
    .node{{opacity:0;transform-box:fill-box;transform-origin:center;animation:pop .5s cubic-bezier(.3,1.6,.6,1) forwards, breathe 3s 1.5s ease-in-out infinite}}
    @keyframes pop{{from{{opacity:0;transform:scale(.2)}}to{{opacity:1;transform:scale(1)}}}}
    @keyframes breathe{{50%{{opacity:.65}}}}
    .ring{{fill:none;stroke:#A855F7;stroke-width:2;transform-box:fill-box;transform-origin:center;animation:ring 2.4s ease-out infinite;opacity:0}}
    @keyframes ring{{0%{{transform:scale(.3);opacity:.9}}100%{{transform:scale(3.2);opacity:0}}}}
    .blip{{animation:blip 3.6s ease-in-out infinite;opacity:.35}}
    @keyframes blip{{0%,100%{{opacity:.35}}40%{{opacity:1}}}}
    .radio{{animation:radio 2.1s ease-in-out infinite}}
    @keyframes radio{{0%,100%{{opacity:.7}}50%{{opacity:1}}}}
    .core{{transform-box:fill-box;transform-origin:center;animation:core 2.4s ease-in-out infinite}}
    @keyframes core{{50%{{transform:scale(.75);opacity:.6}}}}
    .chip{{animation:chip 2s ease-in-out infinite}}
    @keyframes chip{{0%,100%{{opacity:.75}}50%{{opacity:1}}}}
    .title{{animation:glow 4s ease-in-out infinite}}
    @keyframes glow{{50%{{filter:drop-shadow(0 0 10px #A855F7)}}}}
    @media (prefers-reduced-motion: reduce){{*{{animation:none!important}}.edge{{stroke-dashoffset:0}}.node{{opacity:1}}}}
  </style>
  <rect width="900" height="320" rx="20" fill="url(#bg)"/>
  <rect width="900" height="320" rx="20" fill="url(#grid)"/>
  <g transform="translate(46 100)">
    <!-- the Tab5 -->
    <rect x="-10" y="20" width="210" height="140" rx="16" fill="{c["body"]}" stroke="{c["body_edge"]}" stroke-width="1.5"/>
    <rect x="2" y="32" width="186" height="116" rx="6" fill="{c["screen"]}"/>
    <g transform="translate(26 30)">
      <circle cx="70" cy="60" r="44" fill="none" stroke="#A855F7" stroke-opacity=".25"/>
      <circle cx="70" cy="60" r="28" fill="none" stroke="#A855F7" stroke-opacity=".2"/>
      <circle cx="70" cy="60" r="12" fill="none" stroke="#A855F7" stroke-opacity=".2"/>
      {"".join(dots)}
      <path d="M70 14V106M24 60H116" stroke="#A855F7" stroke-opacity=".18"/>
      {blips}
      <path d="M70 52 78 60 70 68 62 60Z" fill="none" stroke="#AE72FD" stroke-width="2"/>
      <circle class="core" cx="70" cy="60" r="2.6" fill="#C49BFF"/>
    </g>
    <rect x="8" y="38" width="6" height="104" rx="3" fill="#ffffff" fill-opacity=".06"/>
  </g>
  {"".join(radios)}
  <g font-family="{FONT}">
    <text class="title" x="258" y="136" font-size="72" font-weight="900" fill="url(#neon)" letter-spacing="6">CORE5</text>
    <text x="262" y="178" font-size="21" font-weight="600" fill="{c["text"]}">{t["sub"]}</text>
    <text x="262" y="206" font-size="15" fill="{c["text2"]}">{t["tag"]}</text>
  </g>
  {"".join(chips)}
  {edges}
  {"".join(packets)}
  {nodes}
</svg>
'''


def button(label: str, sub: str, icon: str, primary: bool) -> str:
    label, sub = escape(label), escape(sub)
    fill = "url(#bgb)" if primary else "#16131F"
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="440" height="72" viewBox="0 0 440 72" role="img" aria-label="{label}">
  <defs>
    <linearGradient id="bgb" x1="0" x2="1"><stop offset="0" stop-color="#7E22CE"/><stop offset="1" stop-color="#A855F7"/></linearGradient>
    <linearGradient id="edge" x1="0" x2="1"><stop offset="0" stop-color="#A855F7"/><stop offset=".55" stop-color="#C49BFF"/><stop offset="1" stop-color="#E0457B"/></linearGradient>
    <linearGradient id="shine" x1="0" x2="1"><stop offset="0" stop-color="#fff" stop-opacity="0"/><stop offset=".5" stop-color="#fff" stop-opacity=".22"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient>
    <clipPath id="clip"><rect x="2" y="2" width="436" height="68" rx="14"/></clipPath>
  </defs>
  <style>
    .shine{{animation:shine 3.2s ease-in-out infinite}}
    @keyframes shine{{0%{{transform:translateX(-160px)}}60%,100%{{transform:translateX(460px)}}}}
    .ic{{animation:nudge 3.2s ease-in-out infinite}}
    @keyframes nudge{{0%,70%,100%{{transform:translateY(0)}}80%{{transform:translateY(-3px)}}90%{{transform:translateY(1px)}}}}
    @media (prefers-reduced-motion: reduce){{*{{animation:none!important}}}}
  </style>
  <rect x="2" y="2" width="436" height="68" rx="14" fill="{fill}" stroke="url(#edge)" stroke-width="2"/>
  <g clip-path="url(#clip)"><rect class="shine" x="0" y="0" width="120" height="72" fill="url(#shine)"/></g>
  <g transform="translate(28 24)"><g class="ic" fill="none" stroke="#fff" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round">{icon}</g></g>
  <text x="74" y="33" font-family="{FONT}" font-size="20" font-weight="700" fill="#fff">{label}</text>
  <text x="74" y="54" font-family="{FONT}" font-size="13" fill="#E9DEFB">{sub}</text>
</svg>
'''


BOOK = '<path d="M2 3h6a4 4 0 0 1 4 4v14a3 3 0 0 0-3-3H2zM22 3h-6a4 4 0 0 0-4 4v14a3 3 0 0 1 3-3h7z"/>'
DOWNLOAD = '<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4M7 10l5 5 5-5M12 15V3"/>'
ZAP = '<path d="M4 14a1 1 0 0 1-.78-1.63l9.9-10.2a.5.5 0 0 1 .86.46l-1.92 6.02A1 1 0 0 0 13 10h7a1 1 0 0 1 .78 1.63l-9.9 10.2a.5.5 0 0 1-.86-.46l1.92-6.02A1 1 0 0 0 11 14z"/>'
BUG = ('<path d="m8 2 1.88 1.88M14.12 3.88 16 2M9 7.13v-1a3 3 0 1 1 6 0v1"/>'
       '<path d="M12 20c-3.3 0-6-2.7-6-6v-3a4 4 0 0 1 4-4h4a4 4 0 0 1 4 4v3c0 3.3-2.7 6-6 6M12 20v-9"/>'
       '<path d="M6.53 9C4.6 8.8 3 7.1 3 5M6 13H2M3 21c0-2.1 1.7-3.9 3.8-4M20.97 5c0 2.1-1.6 3.8-3.5 4M22 13h-4M17.2 17c2.1.1 3.8 1.9 3.8 4"/>')


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    for lang, t in TEXT.items():
        for theme in THEME:
            (OUT / f"hero-{lang}-{theme}.svg").write_text(hero(lang, theme), encoding="utf-8")
        (OUT / f"button-docs-{lang}.svg").write_text(button(t["docs"], t["docs_sub"], BOOK, True), encoding="utf-8")
        (OUT / f"button-download-{lang}.svg").write_text(button(t["download"], t["download_sub"], DOWNLOAD, False), encoding="utf-8")
        (OUT / f"button-burner-{lang}.svg").write_text(button(t["burner"], t["burner_sub"], ZAP, True), encoding="utf-8")
        (OUT / f"button-report-{lang}.svg").write_text(button(t["report"], t["report_sub"], BUG, False), encoding="utf-8")
    print("Wrote", ", ".join(sorted(p.name for p in OUT.glob("*.svg"))))


if __name__ == "__main__":
    main()
