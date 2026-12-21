"""Erzeugt tests/data/studio_masks.json aus dem FL-Skript (studio_mask).
Der C++-Test (Nano::Studio::mask) und der Python-Test pruefen beide gegen diese Datei."""
import json, os, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "stubs"))
sys.path.insert(0, os.path.join(HERE, "..", "..", "Resources"))
os.environ["HOME"] = tempfile.mkdtemp(); os.environ["USERPROFILE"] = os.environ["HOME"]
import device_OstlerTekkers_NanoKonfig as m

def cases():
    sels = ["1" * 30,
            "11111111" + "0" * 16 + "111111",
            "".join("1" if i % 3 == 0 else "0" for i in range(30)),
            "0" * 8 + "11110000" + "0" * 14]
    frames = ["1" * 8 + "0" * 22, "0" * 8 + "1" * 8 + "0" * 14, "0" * 16 + "1" * 8 + "010101"]
    for fx in m.STUDIO_EFFECTS:
        for d in m.STUDIO_DIRS:
            for si, sel in enumerate(sels):
                for rate in (0.25, 0.5):
                    yield {"fx": fx, "dir": d, "leds": sel, "rate": rate, "frames": frames if fx == "CUSTOM" else []}

out = []
for c in cases():
    masks = []
    for k in range(48):
        pos = k * 0.0625 + 0.01
        lit = m.studio_mask(c["fx"], c["leds"], c["rate"], c["dir"], c["frames"], pos)
        masks.append(sum(1 << i for i in range(30) if lit[i]))      # Bit i = LED i
    c["masks"] = masks
    out.append(c)
path = os.path.join(HERE, "..", "data", "studio_masks.json")
with open(path, "w") as f:
    json.dump(out, f, separators=(",", ":"))
print(len(out), "Faelle ->", path)

# ---------------------------------------------------------------- Sequencer
import random
rnd = random.Random(666)
seq = []
for rate in (0.125, 0.25, 0.5, 1.0):
    for length in (1, 5, 12, 16):
        for loop in (True, False):
            steps = ["".join("1" if rnd.random() < 0.2 else "0" for _ in range(30)) for _ in range(16)]
            masks = []
            for k in range(80):
                pos = k * 0.0625 + 0.01
                lit = m.seq_mask(steps, rate, length, loop, pos)
                masks.append(sum(1 << i for i in range(30) if lit[i]))
            seq.append({"steps": steps, "rate": rate, "length": length, "loop": loop, "masks": masks})
path = os.path.join(HERE, "..", "data", "seq_masks.json")
with open(path, "w") as f:
    json.dump(seq, f, separators=(",", ":"))
print(len(seq), "Sequencer-Faelle ->", path)
