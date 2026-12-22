#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
# Copyright (C) 2026 psjostrom
"""Make the DIMMA site for GitHub Pages (https://psjostrom.github.io/dimma/):

  index.html                  what DIMMA is, and the ways in: try, install, manual, download, source
  img/                        screenshots (docs/img)
  emu/                        DIMMA in the browser (app/build/emu, from ./build.sh --web)
  words/                      the screen reader's words files (app/web/words, from app/words.tsv)
  install/index.html          fm1-base's web installer (base/web/installer.html, with fm1ports.js, fm1pkg.js, fm1ota.js and
                              the package's metadata inlined; Chrome or Edge, Web MIDI)
  manual/index.html, img/     the manual (fm1-base's tools/manual_html.py, from docs/MANUAL.md)
  firmware/dimma-VERSION.fwsc the package the installer writes; also the download

  tools/make_pages.py app/build/dimma-1.0.fwsc 1.0 OUT_DIR

The package must be a release build (./build.sh --release X.Y): its identity, FM-1_274XXYYZZ, is what
the installer checks the download against and what the FM-1 reports after the install."""
import hashlib
import html
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
BASE = SRC / "base"
sys.path.insert(0, str(BASE / "tools"))
from make_site import MBOOT_VERSION, product_of, read_conf, strip_module  # noqa: E402  (fm1-base's: the package format)

REPO = "https://github.com/psjostrom/dimma"

LANDING = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>DIMMA · Dark ambient that climbs and falls, for the FM-1</title>
<meta name="description" content="DIMMA turns the M-VAVE FM-1 into dark ambient that plays by itself: a loop of chords in your key that plays a little differently on every pass, and a sound that climbs from a bare drone to a wide peak and falls away. No drums.">
<meta name="theme-color" content="#060a10">
<link rel="canonical" href="https://psjostrom.github.io/dimma/">
<meta property="og:type" content="website">
<meta property="og:url" content="https://psjostrom.github.io/dimma/">
<meta property="og:title" content="DIMMA: dark ambient that plays by itself, for the M-VAVE FM-1">
<meta property="og:description" content="Listen in your browser, no synth needed. A loop of chords in your key that climbs from a bare drone to a wide peak and falls away.">
<meta property="og:image" content="https://psjostrom.github.io/dimma/img/social.jpg">
<meta property="og:image:alt" content="DIMMA: a climb drawn as a band of light in fog">
<meta name="twitter:card" content="summary_large_image">
<style>
/* the device's screen: mist at night, pale text, a cold accent and a warm one */
:root { --bg: #060a10; --panel: #16202c; --line: #22303c; --dim: #8ea4b4; --text: #e2ecf2; --acc: #7cc4de;
        --warm: #e8c48c; color-scheme: dark; }
body { background: var(--bg); color: var(--text); margin: 0; padding-inline: 16px; padding-block: 40px 64px;
       font: 400 17px/1.6 -apple-system, "Segoe UI", Helvetica, Arial, sans-serif; }
main { max-width: 42rem; margin: 0 auto; }
h1 { font-size: 3.2rem; font-weight: 700; line-height: 1; letter-spacing: .08em; margin: 0 0 .3rem; }
.sub { text-transform: uppercase; letter-spacing: .08em; font-size: .9rem; color: var(--acc); margin: 0 0 1.2rem;
       padding-bottom: .8rem; border-bottom: 1px solid var(--line); }
h2 { font-size: 1.05rem; font-weight: 600; text-transform: uppercase; letter-spacing: .06em; color: var(--acc);
     margin: 2.4rem 0 .6rem; padding-top: .6rem; border-top: 1px solid var(--line); }
.lede { font-size: 1.15rem; margin: 0 0 1.6rem; }
.shots { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 12px; margin: 0 0 1.8rem; }
.shots img { width: 100%; height: auto; image-rendering: pixelated; border: 1px solid var(--line); border-radius: 6px; }
.ways { display: grid; gap: 10px; margin: 0 0 1rem; }
.ways a { display: block; text-decoration: none; color: var(--text); background: var(--panel); border: 1px solid var(--line);
          border-radius: 6px; padding: 12px 16px; }
.ways a:first-child { border-color: var(--acc); }
.ways a:hover, .ways a:focus-visible { border-color: var(--warm); }
a:focus-visible { outline: 2px solid var(--warm); outline-offset: 2px; }
.ways strong { font-weight: 600; font-size: 1.1rem; text-transform: uppercase; letter-spacing: .05em; display: block; }
.ways span { color: var(--dim); font-size: .95rem; }
.ways em.v { font-style: normal; text-transform: none; letter-spacing: 0; }
ul.layers { padding-left: 1.2rem; margin: 0 0 1rem; }
ul.layers li { margin: 0 0 .4rem; }
ul.layers li::marker { color: var(--acc); }
p.small { color: var(--dim); font-size: .9rem; }
a { color: var(--text); text-decoration-color: var(--acc); text-decoration-thickness: 2px; text-underline-offset: 3px; }
code { font-size: .9em; }
</style>
</head>
<body>
<main>
<h1>DIMMA</h1>
<p class="sub">Dark ambient that climbs and falls, for the M-VAVE FM-1</p>
<p class="lede">DIMMA plays a loop of chords in your key, in time, and plays the loop a little differently on
every pass. The sound can climb from a bare drone to a wide peak and fall away again. There are no drums. Listen to
it as it is, or play along on the keys or any other instrument.</p>
<div class="shots">
  <img src="img/screen-play.png" width="240" height="240" alt="DIMMA's screen: the Play page, four knobs with large names and values, the chord at the top right">
  <img src="img/screen-chords.png" width="240" height="240" alt="DIMMA's screen: the Chords page, the key, the scale and the loop Em A Bm">
  <img src="img/screen-climb.png" width="240" height="240" alt="DIMMA's screen: during a climb, the build bar filling in orange">
</div>
<nav class="ways" aria-label="Get DIMMA">
  <a href="emu/"><strong>Try it in the browser</strong><span>Listen right here, and play it with a mouse, a touch screen or the keyboard. It runs the same code as the FM-1, so you don't need one.</span></a>
  <a href="install/"><strong>Install <em class="v">v__VERSION__</em></strong><span>Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span></a>
  <a href="manual/"><strong>Manual</strong><span>Get started in a minute, then read about everything else.</span></a>
  <a href="firmware/__PKG__"><strong>Download <em class="v">__PKG__</em></strong><span>For the command-line installer: <code>python3 base/tools/fm1_install.py __PKG__</code></span></a>
  <a href="__REPO__"><strong>Source</strong><span>On GitHub under MPL-2.0. A fork of AMB-1 by Charles Vestal, built on fm1-base and felucca-bsp.</span></a>
</nav>

<h2>What it does</h2>
<ul class="layers">
  <li>The <b>chords</b> are a loop you choose: one of thirteen, or one to four chords you enter on the keys. The screen shows the chord playing and how far through it the loop is.</li>
  <li>The <b>band</b> is a bass, a pad, a top and a lead. Each has three to five instruments of the same dark family: a sub, a pulsing bass, detuned saws, a plucked bass; a saw pad, a hollow one, strings, an organ, a choir; a shimmer, an arpeggio or bells; a saw, a bowed, a whistled or a brass lead. A mood picks a band, and you can swap any of them.</li>
  <li>The <b>tempo</b> is in the bass and the top: a bass that pulses in time and an arpeggio of the chord, so a delay pedal can lock to it.</li>
  <li>The <b>climb</b> takes the sound from calm to a peak and back, on the loop's boundaries. It gets brighter, higher and denser. REC starts one. Arc makes them come by themselves.</li>
  <li>The <b>lead</b> is yours, on the white keys, in your scale. Press SEL and DIMMA plays alone: the lead plays phrases of its own and answers yours.</li>
</ul>
<p>Set the key with HOME and a key, the scale with ALGORITHM, and the mood with PRESETS. Each of the eight moods
has its own band, scale and chords and remembers how you left it. None of them changes your key.</p>
<p class="small">To go back to the official firmware, use "Back to the stock firmware" in the installer, or
M-VAVE's own updater, M-UPGRADE, from <a href="https://www.m-vave.com/download">m-vave.com/download</a>.
M-VAVE and FM-1 are trademarks of their owners. DIMMA is not affiliated with M-VAVE.</p>
</main>
</body>
</html>
"""


def main(pkg, version, out):
    pkg, out = Path(pkg), Path(out)
    raw = pkg.read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_274\d{6}", product):
        raise SystemExit(f"{pkg}: identity {product!r}: make a release build (./build.sh --release X.Y)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"dimma-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    if out.exists():
        shutil.rmtree(out)
    for d in ("install", "manual", "firmware"):
        (out / d).mkdir(parents=True)
    shutil.copy(pkg, out / "firmware" / name)
    # the installer: fm1-base's page, filled in from app/fm1.toml
    conf = read_conf(SRC / "app" / "fm1.toml")
    page = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))   # (fm1ota.js asks fm1ports.js's)
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    # m-bootloader (MIT), which the installer offers to install after DIMMA, with its licence (as fm1-base's make_site)
    boot = BASE / "web" / "m-bootloader" / f"fm1-uboot-{MBOOT_VERSION}.fwsc"
    boot_name = f"m-bootloader-{MBOOT_VERSION}.fwsc"
    shutil.copy(boot, out / "firmware" / boot_name)
    shutil.copy(BASE / "web" / "m-bootloader" / "LICENSE", out / "firmware" / "m-bootloader-LICENSE.txt")
    meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name,
                       "backup": bool(conf.get("backup")),
                       "boot": {"pkg": "../firmware/" + boot_name, "version": MBOOT_VERSION,
                                "sha256": hashlib.sha256(boot.read_bytes()).hexdigest()}})
    for mark in ("/*LIB*/", "/*META*/", "/*APP*/"):
        if page.count(mark) != 1:
            raise SystemExit(f"base/web/installer.html must contain {mark} once")
    for key, val in (("NAME", "DIMMA"), ("REPO", REPO), ("REPO_SHORT", re.sub(r"^https?://", "", REPO)),
                     ("LICENSE", conf.get("licence", "MPL-2.0")), ("CREDITS", " " + conf.get("credits", ""))):
        page = page.replace("{{" + key + "}}", val)
    # the firmware's own steps around an install (fm1.toml install_app; base/web/installer.html APP): DIMMA has none
    app_js = (SRC / "app" / conf["install_app"]).read_text(encoding="utf-8") if conf.get("install_app") else "null"
    (out / "install" / "index.html").write_text(page.replace("/*LIB*/", lib).replace("/*META*/", meta)
                                                .replace("/*APP*/", app_js), encoding="utf-8")
    # the manual (a complete page; its images beside it)
    subprocess.run([sys.executable, str(BASE / "tools" / "manual_html.py"), str(SRC / "docs" / "MANUAL.md"),
                    str(out / "manual" / "index.html"), "--name", "DIMMA", "--repo", REPO,
                    "--tagline", conf.get("tagline", "")], check=True, capture_output=True)
    shutil.copytree(SRC / "docs" / "img", out / "manual" / "img")
    # the landing page and its screenshots
    shutil.copytree(SRC / "docs" / "img", out / "img")
    (out / "index.html").write_text(LANDING.replace("__VERSION__", html.escape(version)).replace("__PKG__", name)
                                    .replace("__REPO__", REPO), encoding="utf-8")
    emu = SRC / "app" / "build" / "emu"
    if not (emu / "app.wasm").exists():
        raise SystemExit("no app/build/emu/app.wasm: run ./build.sh --web (needs Emscripten)")
    shutil.copytree(emu, out / "emu")
    # the screen reader's words files (fm1-reader): every one ever made, for the devices that point at them
    shutil.copytree(SRC / "app" / "web" / "words", out / "words")
    shutil.copytree(BASE / "web" / "fonts", out / "fonts")   # the emulator's fonts (../fonts/fonts.css, fm1-base 61ab59e)
    (out / ".nojekyll").write_text("")
    print(f"site: {out}: index.html, install/ ({product}), manual/, emu/, words/, firmware/{name} ({len(raw)} B)")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:4])
