#!/usr/bin/env python3
"""Matches the loudness of the factory bank. Needs ffmpeg and a built fragments_render.
   python3 Tools/match_loudness.py build/fragments_render
Target: -20 LUFS with peaks below -1.5 dBFS. Edits Core/FactoryPresets.cpp and Core/FactoryRecipes.cpp; rebuild and repeat until few sounds move."""
import os, re, subprocess, sys, tempfile
tool, root = sys.argv[1], os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
wav = os.path.join(tempfile.mkdtemp(), "a.wav")

def move_for(name):
    if subprocess.run([tool, "sound", name, "10", wav]).returncode: return None
    log = subprocess.run(["ffmpeg", "-hide_banner", "-i", wav, "-af", "ebur128=peak=true", "-f", "null", "-"], capture_output=True, text=True).stderr
    num = lambda key: float(re.findall(key + r":\s+(-?[\d.]+|-inf)", log)[-1].replace("-inf", "-70"))
    loud, peak = num("I"), num("Peak"); return max(-12, min(-20 - loud, -1.5 - peak, 14)), loud, peak

for file in ("FactoryPresets.cpp", "FactoryRecipes.cpp"):
    path = os.path.join(root, "Core", file); lines = open(path, encoding="utf-8").read().split("\n")
    for i, line in enumerate(lines):
        m = re.match(r'(\s+\{ "([^"]+)", "[^"]+", ")([^"]*)(".*)', line)
        if not m or "glo_tempo" in line: continue
        res = move_for(m[2])
        if res is None: continue
        move, loud, peak = res
        if loud < -60: print(f"SILENT  {m[2]}"); continue
        if abs(move) < 0.7: continue
        text = m[3]
        if file == "FactoryRecipes.cpp":
            old = re.search(r"trim (-?[\d.]+)", text); text = f"trim {max(-24, min(18, (float(old[1]) if old else 0) + move)):.1f}"
        else:
            for e in ("imp", "res", "grn", "gli", "syn", "tex"):
                if f"{e}_on 1" not in text: continue
                v = re.search(rf"\b{e}_volume (-?[\d.]+)", text); new = f"{e}_volume {max(-40, min(12, (float(v[1]) if v else -6) + move)):.1f}"
                text = text.replace(v[0], new) if v else text.replace(f"{e}_on 1", f"{e}_on 1 {new}")
        lines[i] = m[1] + text + m[4]; print(f"{move:+5.1f} dB  {m[2]}")
    open(path, "w", encoding="utf-8").write("\n".join(lines))
