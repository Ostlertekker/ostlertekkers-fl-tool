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

# ---------------------------------------------------------------- Audio-reaktiv
# Kuenstlicher "Song": Stille, Kicks, Bass, Break, Drop, Rauschen - feste Zufallsfolge
rnd_a = random.Random(2026)
signal = []
for k in range(900):
    t = k * 16.0
    beat = (t % 470.0) < 60.0                       # ~128 BPM Kicks
    if t < 1500: lv = 0.02
    elif t < 5000: lv = 0.9 if beat else 0.25 + 0.05 * rnd_a.random()
    elif t < 7200: lv = 0.05 * rnd_a.random()           # Break
    elif t < 11000: lv = 1.0 if beat else 0.4 + 0.1 * rnd_a.random()   # Drop
    else: lv = rnd_a.random() * 0.6
    bands = [min(1.0, lv * (1.2 - 0.12 * b) * (0.6 + 0.4 * rnd_a.random())) for b in range(8)]
    dt = 16.0 + (k % 3)                            # leicht schwankende Taktung wie in FL
    signal.append({"level": round(lv, 6), "bands": [round(x, 6) for x in bands], "dt": dt})
audio = []
for mode in m.AUDIO_MODES:
    for gain in (0.5, 1.0, 2.0):
        st = m.AudioState()
        masks = []
        for s in signal:
            lit = m.audio_update(st, mode, gain, s["level"], s["bands"], s["dt"])
            masks.append(sum(1 << i for i in range(30) if lit[i]))
        audio.append({"mode": mode, "gain": gain, "masks": masks})
with open(os.path.join(HERE, "..", "data", "audio_masks.json"), "w") as f:
    json.dump({"signal": signal, "cases": audio}, f, separators=(",", ":"))
print(len(audio), "Audio-Faelle")

# ---------------------------------------------------------------- Grosse Lichtshow
fx = []
for name in m.FX_NAMES:
    for w, off in (((13, 0), (27, 0), (27, 14), (41, 28)) if name in m.WIDE_FX else ((13, 0),)):
        masks = []
        for k in range(160):
            t = 0.0137519 + k * 0.1371237 + (k // 80) * 500
            lit = m.fx_mask(name, t, w, off)
            # nie genau auf der Kante zwischen zwei Bildern messen: dort entscheidet die letzte Nachkommastelle des Rechners
            assert lit == m.fx_mask(name, t - 1e-9, w, off) == m.fx_mask(name, t + 1e-9, w, off), (name, k)
            masks.append(sum(1 << i for i in range(30) if lit[i]))
        fx.append({"fx": name, "w": w, "off": off, "masks": masks})
mixes = {kind: [m.fx_mix(kind, slot) for slot in range(120)] for kind in m.FX_MIXES}
with open(os.path.join(HERE, "..", "data", "fx_masks.json"), "w") as f:
    json.dump({"names": m.FX_NAMES, "wide": list(m.WIDE_FX), "mixes": mixes, "cases": fx}, f, separators=(",", ":"))
print(len(fx), "Lichtshow-Faelle")
