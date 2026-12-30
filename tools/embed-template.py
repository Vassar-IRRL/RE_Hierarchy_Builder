#!/usr/bin/env python3
"""Copy the sketch template into index.html.

arduino/ethology_template/ethology_template.ino is the authority: it is the file
that opens in the Arduino IDE and runs on the robot. index.html carries a copy
inside a <script type="text/plain"> block so the page works when opened straight
off the disk, with no web server, which is how it gets used in a lab.

Run this after any edit to the template. tools/check.sh fails if the two differ,
so a forgotten run is caught here rather than by a student downloading an old
sketch.

    python3 tools/embed-template.py
"""
import io, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INDEX = os.path.join(ROOT, "index.html")
CLOSE = '</script>'
PARTS = [
    ("sketch-template", os.path.join(ROOT, "arduino", "ethology_template",
                                     "ethology_template.ino")),
    ("ble-harness",     os.path.join(ROOT, "arduino", "ethology_template",
                                     "ble_harness.inc")),
]

html = io.open(INDEX, encoding="utf-8").read()
before = html

for block_id, path in PARTS:
    text = io.open(path, encoding="utf-8").read()
    if "</script" in text.lower():
        sys.exit(f"{os.path.basename(path)} contains </script and cannot be embedded")
    opener = f'<script type="text/plain" id="{block_id}">'
    if opener not in html:
        sys.exit(f"index.html has no {block_id} block to fill")
    a = html.index(opener) + len(opener)
    b = html.index(CLOSE, a)
    html = html[:a] + "\n" + text + CLOSE + html[b + len(CLOSE):]
    print(f"  {block_id}: {len(text)} chars")

if html == before:
    print("already current")
else:
    io.open(INDEX, "w", encoding="utf-8").write(html)
    print("embedded into index.html")
