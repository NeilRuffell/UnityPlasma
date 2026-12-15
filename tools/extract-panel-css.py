#!/usr/bin/env python3
"""Extract exact relevant historical CSS, excluding incompatible unrelated rules."""
import pathlib, re, sys
theme = pathlib.Path(sys.argv[1])
main = (theme/"gtk-main.css").read_text()
unity = (theme/"apps/unity.css").read_text()
colors = re.findall(r"^@define-color dark_(?:bg|fg)_color[^;]+;", main, re.M)
if len(colors) != 2:
    raise SystemExit("Unexpected historical colors")
rules = []
for pattern in (r"UnityPanelWidget,\s*\.unity-panel\s*\{[^}]+\}", r"UnityPanelWidget:backdrop,\s*\.unity-panel:backdrop\s*\{[^}]+\}"):
    matches = re.findall(pattern, unity)
    if len(matches) != 1:
        raise SystemExit("Unexpected historical panel CSS")
    rules.extend(matches)
pathlib.Path(sys.argv[2]).write_text("\n".join(colors+rules)+"\n")
