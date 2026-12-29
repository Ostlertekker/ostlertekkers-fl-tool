# name=OstlerTekkers NanoKonfig
# supportedDevices=nanoKONTROL2,nanoKONTROL2 SLIDER/KNOB,nanoKONTROL2 CTRL,nanoKONTROL2 1 SLIDER/KNOB,nanoKONTROL2 1 CTRL,nanoKONTROL2 2 SLIDER/KNOB,nanoKONTROL2 2 CTRL,nanoKONTROL2 3 SLIDER/KNOB,nanoKONTROL2 3 CTRL,2- nanoKONTROL2,3- nanoKONTROL2
# supportedHardwareIds=42 13 01
#
# OstlerTekkers NanoKonfig - (c) 2026 OstlerTekker. Alle Rechte vorbehalten.
# Weitergabe nur unveraendert und kostenlos, siehe LIZENZ.txt.
#
# Laesst die LEDs des KORG nanoKONTROL2 im Takt von FL Studio blinken.
# Windows und macOS. Der KORG KONTROL Editor wird nicht gebraucht: Das Skript stellt
# Tasten, Regler und LED Mode (External) beim Start von FL selbst am Geraet ein.
# Faders, Knobs und alle Tasten laufen normal an FL Studio weiter.
#
# Version 2: Einstellungen kommen aus "OstlerTekkers_NanoKonfig.cfg" im selben Ordner.
# Diese Datei schreibt nur "OstlerTekkers FL Tool". Fehlt sie oder wurde sie von Hand
# veraendert, gelten die Standardwerte unten.

import _thread
import math
import time

import channels
import device
import general
import midi
import mixer
import patterns
import transport

# =====================================================================
#  STANDARDWERTE (anpassen nur ueber OstlerTekkers FL Tool)
# =====================================================================
#  Modus pro Taste:
#    "S"  Sample       blinkt genau auf den Steps des verknuepften Samples.
#                      Ohne Verknuepfung, bei Loops (weniger als 1 Step pro Takt),
#                      bei Piano-Roll-Noten und im Song-Modus: blinkt im Beat
#    "A"  Toggle       druecken = an, nochmal druecken = aus
#    "B"  Beat Blink   druecken = blinkt im Beat, nochmal druecken = aus
#    "C"  Dauerlicht   LED immer an
#    "D"  Beat-Pulse   wie B, aber nur ein kurzer Blitz auf dem Schlag
#    "E"  Aus          LED immer aus
#
#    "F"  Fade         wird langsam heller und wieder dunkler (Flimmer-Trick, die
#                      LED selbst kann nur an/aus). Laenge: FADE_BEATS
#    "W"  Welle        Blinken, dessen Leuchtdauer langsam waechst und schrumpft
#    "L"  Schleife     F und W immer abwechselnd
#    "T"  Transport    nur PLAY und RECORD: leuchtet, waehrend FL spielt / aufnimmt
#
#  Teilung hinter dem Doppelpunkt (S, B und D), z.B. "B:1/8":
#    1/1  1/2  1/4  1/8  1/16   Notenwerte (ohne Angabe: 1/4)
#    2x1/4                      nur jede zweite Viertelnote
#    eine Zahl                  eigene Laenge in Schlaegen, z.B. "B:0.75"
#  Das Raster beginnt mit jedem Takt neu.

#        Gruppe:  1    2    3    4    5    6    7    8
SOLO = ["S", "S", "S", "S", "S", "S", "S", "S"]
MUTE = ["S", "S", "S", "S", "S", "S", "S", "S"]
REC  = ["S", "S", "S", "S", "S", "S", "S", "L"]

CYCLE = "S"
REW   = "S"
FF    = "S"
STOP  = "S"
PLAY  = "T"
RECORD = "T"

# Aktive Beat-Blink-Tasten bei gestoppter Wiedergabe:
# True = leuchten dauerhaft (man sieht, was aktiv ist), False = dunkel
STOPPED_LIT = True

# LEDs frueher schalten (Millisekunden). Hinken sie dem Ton nach: erhoehen.
LED_EARLY_MS = 15

# Modus F, W und L: Schlaege fuer einmal auf und ab (16 = vier Takte)
FADE_BEATS = 16

# Lichtshow beim Start und beim Beenden von FL (ein Tastendruck bricht das Intro ab)
INTRO = True
OUTRO = True
# Art der Lichtshow:
#   "MITTE"    Start: Licht waechst aus der Mitte nach aussen.  Ende: alle Lichter gehen ganz
#              langsam von aussen nach innen aus und treffen sich in der Mitte
#   "DIMMEN"   alle zusammen ganz langsam heller / dunkler
#   "FUNKELN"  die LEDs gehen einzeln funkelnd an / aus
#   "TEXT"     (nur Start) auffuellen, Laufschrift mit INTRO_TEXT, zweimal blitzen
#   "TV"       (nur Ende) wie ein alter Roehrenfernseher
INTRO_MODE = "TEXT"
OUTRO_MODE = "MITTE"
INTRO_SECONDS = 4           # Dauer der Lichtshow beim Start (MITTE, DIMMEN, FUNKELN)
OUTRO_SECONDS = 6           # Dauer beim Beenden (FL wartet so lange mit dem Schliessen)

# Taste ohne Verknuepfung im Modus S: folgt automatisch dem Kanal mit derselben Nummer
# im Channel Rack (Spalte 1 = Kanal 1 ...), damit Kick, Snare usw. einzeln blinken
AUTO_CHANNELS = True

# Lauflicht, solange keine Taste aktiv ist. S, M und R sind dabei 3 Bildzeilen,
# bei GAMING machen links auch CYCLE, REW, FF, STOP, PLAY und RECORD mit.
#   "GAMING"  Regen, Sternschnuppen, Wellenringe, Snake und ein Auge, zufaellig
#   "TEXT"    Laufschrift mit TEXT (frueher "BWK", das geht weiterhin)
#   "LICHT"   einfache Lichtsaeule hin und zurueck
#   "MIX"     alle grossen Effekte im Wechsel, "MIXWIDE" nur die, die ueber den Rand hinausgehen
#   oder ein einzelner davon, z. B. "COMET" (Liste: FX_NAMES)
#   ""        aus
CHASE = "GAMING"
TEXT = "BWK"                # Laufschrift im Lauflicht: A-Z, 0-9, Leerzeichen . - ! ?
INTRO_TEXT = "BWK"          # Laufschrift im Intro beim Start von FL
GAMING_BEATS = 16           # so lange laeuft ein Effekt (16 = vier Takte)
EYE_SECONDS = 10            # so lange schaut das Auge
CHASE_WHEN_STOPPED = True   # bei Pause / Stop
CHASE_WHEN_PLAYING = False  # False = aus, solange FL spielt (nicht verwirrend beim Live-Spielen)
FX_SPEED = 1.0              # Tempo der grossen Effekte (0.25 bis 4)
KICK_NAME = ""              # Abriss: Name des Kanals mit der Kick, leer = alle Kicks an den Tasten
FX_SWAP = False             # mehrere nanos: True, wenn sie andersherum nebeneinander stehen
CHASE_BEATS = 0.5           # BWK / LICHT: Schlaege pro Spalte (0.5 = Achtel)

# Lichtstudio (CHASE = "STUDIO"): eigener Effekt aus dem FL Tool
STUDIO_FX = "RUN"           # RUN REVERSE RANDOM ALL ALT CHASE HEART STROBE WAVE CUSTOM
STUDIO_LEDS = "1" * 30      # welche LEDs mitmachen: 0-7 S, 8-15 M, 16-23 R, 24-29 CYCLE REW FF STOP PLAY REC
STUDIO_RATE = 0.25          # Schlaege pro Schritt
STUDIO_DIR = "LR"           # LR RL PING OUT
STUDIO_FRAMES = []          # CUSTOM: Bilder, je 30 Zeichen 0/1

# LED-Sequencer (CHASE = "SEQ"): 16 Schritte aus dem FL Tool, laeuft an der Song-Position
SEQ_STEPS = ["0" * 30] * 16
SEQ_RATE = 0.25             # Schlaege pro Schritt
SEQ_LEN = 16                # 1..16
SEQ_LOOP = True

# Audio-reaktiv (CHASE = "AUDIO"): LEDs folgen dem Pegel im Mixer
AUDIO_MODE = "KICK"         # KICK BASS DROP RAVE SPECTRUM BEAT
AUDIO_TRACK = 0             # 0 = Master, sonst Insert-Nummer (SPECTRUM nutzt Inserts 1-8)
AUDIO_GAIN = 1.0            # 0.25..4

# Gleichmaessige Bewegung: Das Geraet wird staendig kurz angefragt und dient so als
# schneller Taktgeber. False = nur die etwa 20 Aufrufe pro Sekunde von FL.
# (Helligkeitsstufen gehen nicht, schnelles Schalten flackert auf der Hardware.)
SMOOTH = True

# Geraet beim Start von FL passend einstellen. Gilt nur, bis es abgesteckt wird,
# die im Geraet gespeicherten Einstellungen bleiben erhalten.
AUTO_SETUP = True

# Funktion jeder Taste (im FL Tool einstellbar). "LINK" = wie bisher ueber "Link to controller" in FL.
# Moeglich: LINK, NONE, PLAY, STOP, REC, LOOPMODE, METRO, PAT+, PAT-, TOSTART, UNDO,
#           CHMUTE:n / CHSOLO:n (Kanal n im Channel Rack), MXMUTE:n / MXSOLO:n (Mixer-Spur n, 0 = Master)
FN_SOLO = ["LINK"] * 8
FN_MUTE = ["LINK"] * 8
FN_REC = ["LINK"] * 8
FN_FADER = ["LINK"] * 8     # Fader: LINK, MXVOL:n, MXPAN:n, CHVOL:n, CHPAN:n
FN_KNOB = ["LINK"] * 8      # Drehregler: wie Fader
FN_CYCLE = FN_REW = FN_FF = FN_STOP = FN_PLAY = FN_RECORD = "LINK"
FN_TRACK_L = FN_TRACK_R = FN_SET = FN_MARKER_L = FN_MARKER_R = "LINK"
PORTS = []                  # vom FL Tool: Ports aller nanos. Jede hat ihre eigenen Tasten, die Lichtshow laeuft auf allen
TWINS = {}                  # vom FL Tool: dieselbe nano hat in einer anderen FL-Version einen anderen Port {1: [145]}
SAMPLE_SHOW = True          # Lichtshow laeuft immer (Play, Pause, Stop), klingende Samples leuchten darueber
MAPS = {}                   # vom FL Tool: eigene Zuweisungen je nano {Port: {"S1": [(Kanalname, Kanalnummer)]}}
SHOWS = {}                  # vom FL Tool: eigene Lichtshow je nano {Port: "TEXT"}, sonst gilt CHASE
PATTERN_MODE = False        # True: TRACK <  > springen zum vorherigen / naechsten Pattern

# =====================================================================
#  Einstellungen aus dem FL Tool laden
# =====================================================================
CONFIG_NAME = "OstlerTekkers_NanoKonfig.cfg"
CONFIG_SALT = "OSTLERTEKKER-666-BWK"
MODES = ("S", "A", "B", "C", "D", "E", "F", "W", "L", "T")
MODE_KEYS = ("CYCLE", "REW", "FF", "STOP", "PLAY", "RECORD")
LIST_KEYS = ("SOLO", "MUTE", "REC")
BOOL_KEYS = ("SAMPLE_SHOW", "STOPPED_LIT", "INTRO", "OUTRO", "CHASE_WHEN_STOPPED", "CHASE_WHEN_PLAYING",
             "SMOOTH", "AUTO_SETUP", "PATTERN_MODE", "AUTO_CHANNELS", "SEQ_LOOP", "FX_SWAP")
NUMBER_KEYS = {"LED_EARLY_MS": (0, 200), "FADE_BEATS": (1, 64), "GAMING_BEATS": (1, 64),
               "EYE_SECONDS": (2, 60), "CHASE_BEATS": (0.1, 4), "INTRO_SECONDS": (1, 30),
               "OUTRO_SECONDS": (1, 30), "STUDIO_RATE": (0.0625, 8), "SEQ_RATE": (0.0625, 8), "SEQ_LEN": (1, 16),
               "AUDIO_TRACK": (0, 125), "AUDIO_GAIN": (0.25, 4), "FX_SPEED": (0.25, 4)}
INTRO_MODES = ("MITTE", "DIMMEN", "FUNKELN", "TEXT")
OUTRO_MODES = ("MITTE", "DIMMEN", "FUNKELN", "TV")
TEXT_KEYS = ("TEXT", "INTRO_TEXT")
PREVIEW = ""                # vom FL Tool: "INTRO:<n>" / "OUTRO:<n>" = Lichtshow jetzt einmal zeigen
FN_LIST_KEYS = ("FN_SOLO", "FN_MUTE", "FN_REC")
CC_LIST_KEYS = ("FN_FADER", "FN_KNOB")
AUDIO_MODES = ("KICK", "BASS", "DROP", "RAVE", "SPECTRUM", "BEAT")
STUDIO_EFFECTS = ("RUN", "REVERSE", "RANDOM", "ALL", "ALT", "CHASE", "HEART", "STROBE", "WAVE", "CUSTOM")
STUDIO_DIRS = ("LR", "RL", "PING", "OUT")
FN_KEYS = ("FN_CYCLE", "FN_REW", "FN_FF", "FN_STOP", "FN_PLAY", "FN_RECORD",
           "FN_TRACK_L", "FN_TRACK_R", "FN_SET", "FN_MARKER_L", "FN_MARKER_R")
FN_SIMPLE = ("LINK", "NONE", "PLAY", "STOP", "REC", "LOOPMODE", "METRO", "PAT+", "PAT-", "TOSTART", "UNDO")


def signature(lines):
    """Pruefsumme (FNV-1a, 32 Bit). Dieselbe Rechnung steckt im FL Tool."""
    value = 0x811C9DC5
    for byte in (CONFIG_SALT + "\n" + "\n".join(lines)).encode("utf-8"):
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return "%08x" % value


def config_paths():
    paths = []
    try:
        here = __file__.replace("\\", "/").rsplit("/", 1)[0]
        paths.append(here + "/" + CONFIG_NAME)
    except Exception:
        pass
    try:
        import os
        home = os.path.expanduser("~")
        for docs in ("Documents", "OneDrive/Documents", "OneDrive/Dokumente", "Dokumente"):
            paths.append("/".join([home, docs, "Image-Line", "FL Studio", "Settings",
                                   "Hardware", "OstlerTekkers NanoKonfig", CONFIG_NAME]))
    except Exception:
        pass
    return paths


def valid_mode(value):
    mode, _, division = value.replace(" ", "").partition(":")
    return mode.upper() in MODES and len(value) <= 12


def valid_cc_fn(value):
    kind, _, number = value.upper().partition(":")
    if not number:
        return kind == "LINK"
    if kind in ("CHVOL", "CHPAN"):
        return number.isdigit() and 1 <= int(number) <= 999
    if kind in ("MXVOL", "MXPAN"):
        return number.isdigit() and 0 <= int(number) <= 125
    return False


def valid_fn(value):
    kind, _, number = value.upper().partition(":")
    if not number:
        return kind in FN_SIMPLE
    if kind in ("CHMUTE", "CHSOLO"):
        return number.isdigit() and 1 <= int(number) <= 999
    if kind in ("MXMUTE", "MXSOLO"):
        return number.isdigit() and 0 <= int(number) <= 125
    return False


CONTROL_IDS = tuple("%s%d" % (row, i) for row in "SMR" for i in range(1, 9)) + MODE_KEYS     # Reihenfolge = 30 LEDs
FX_MIXES = ("MIX", "MIXWIDE")
FX_CODES = FX_MIXES + (
            "ABRISS", "OSTLER", "OSTLER2",
            "COMET", "COMETS", "SHOCK", "WARP", "MONSTER", "SCAN", "UFO", "ROCKET", "TRAIN", "CRAWLER", "SAW",
            "HELIX", "TSUNAMI", "BALL", "WHEEL", "SEARCH", "LASER", "BULLETS", "CRASH", "HOLE", "METEORS", "BELT",
            "STORM", "TRAFFIC", "TORNADO", "MEANDER", "LIGHTNING", "FIRE", "MATRIX", "SPARKS", "BARS", "EKG",
            "DISCO", "CHECKER", "ORBIT", "STACK", "BOUNCE", "SIREN", "PUMP", "CURTAIN", "SPIRAL", "PLASMA", "DOMINO",
            "TWINS", "BUILDUP", "TEKK", "MILL", "ZIP", "BREATHE", "HEARTS")
CHASES = ("GAMING", "TEXT", "BWK", "LICHT", "STUDIO", "SEQ", "AUDIO") + FX_CODES


def parse_map(value):
    """"S1:<Name als Hex>@<Kanal>,...;M3:..." - ungueltige Teile werden uebergangen"""
    result = {}
    for part in value.split(";"):
        control, _, items = part.partition(":")
        if control not in CONTROL_IDS:
            continue
        entries = []
        for item in items.split(","):
            name, _, index = item.partition("@")
            try:
                entries.append((bytes.fromhex(name).decode("utf-8"), int(index)))
            except ValueError:
                continue
        if entries:
            result[control] = entries[:16]
    return result


def parse_twins(value):
    """1:145;145:1 -> {1: [145], 145: [1]}, Unbrauchbares wird uebergangen"""
    result = {}
    for part in value.split(";"):
        own, _, others = part.partition(":")
        ports = [own] + others.split(",")
        if len(ports) <= 8 and all(p.isdigit() and int(p) <= 255 for p in ports):
            found = [int(p) for p in ports[1:] if int(p) != int(own)]
            if found:
                result[int(own)] = found
    return result


def apply_config(text, target):
    """Liest die Datei, prueft die Signatur und setzt nur bekannte, gueltige Werte"""
    lines, sig = [], None
    for raw in text.replace("\r", "").split("\n"):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("SIGNATUR="):
            sig = line[9:].strip().lower()
        else:
            lines.append(line)
    if sig != signature(lines):
        return "Datei wurde nicht vom FL Tool geschrieben oder veraendert"
    target["MAPS"], target["SHOWS"], target["TWINS"] = {}, {}, {}
    for line in lines:
        key, _, value = line.partition("=")
        key, value = key.strip().upper(), value.strip()
        if key in LIST_KEYS:
            parts = [p.strip() for p in value.split(",")]
            if len(parts) == 8 and all(valid_mode(p) for p in parts):
                target[key] = parts
        elif key in CC_LIST_KEYS:
            parts = [p.strip().upper() for p in value.split(",")]
            if len(parts) == 8 and all(valid_cc_fn(p) for p in parts):
                target[key] = parts
        elif key in FN_LIST_KEYS:
            parts = [p.strip().upper() for p in value.split(",")]
            if len(parts) == 8 and all(valid_fn(p) for p in parts):
                target[key] = parts
        elif key in FN_KEYS and valid_fn(value):
            target[key] = value.strip().upper()
        elif key in MODE_KEYS and valid_mode(value):
            target[key] = value
        elif key in BOOL_KEYS and value.lower() in ("true", "false", "1", "0", "an", "aus"):
            target[key] = value.lower() in ("true", "1", "an")
        elif key in NUMBER_KEYS:
            try:
                number = float(value.replace(",", "."))
            except ValueError:
                continue
            low, high = NUMBER_KEYS[key]
            number = min(max(number, low), high)
            target[key] = int(number) if key in ("LED_EARLY_MS", "FADE_BEATS",
                                                 "GAMING_BEATS", "EYE_SECONDS", "SEQ_LEN", "AUDIO_TRACK") else number
        elif key == "PORTS":
            parts = [p.strip() for p in value.split(",") if p.strip()]
            if len(parts) <= 16 and all(p.isdigit() and int(p) <= 255 for p in parts):
                target[key] = [int(p) for p in parts]
        elif key == "TWINS":
            target[key] = parse_twins(value)
        elif key[:3] == "MAP" and key[3:].isdigit():
            target["MAPS"][int(key[3:])] = parse_map(value)
        elif key[:4] == "SHOW" and key[4:].isdigit() and value.upper() in CHASES + ("OFF",):
            target["SHOWS"][int(key[4:])] = value.upper()
        elif key == "AUDIO_MODE" and value.upper() in AUDIO_MODES:
            target[key] = value.upper()
        elif key == "STUDIO_FX" and value.upper() in STUDIO_EFFECTS:
            target[key] = value.upper()
        elif key == "STUDIO_DIR" and value.upper() in STUDIO_DIRS:
            target[key] = value.upper()
        elif key == "STUDIO_LEDS" and len(value) == 30 and set(value) <= set("01"):
            target[key] = value
        elif key == "SEQ_STEPS":
            steps = value.split("/")
            if len(steps) == 16 and all(len(f) == 30 and set(f) <= set("01") for f in steps):
                target[key] = steps
        elif key == "STUDIO_FRAMES":
            frames = [f for f in value.split("/") if f]
            if len(frames) <= 64 and all(len(f) == 30 and set(f) <= set("01") for f in frames):
                target[key] = frames
        elif key == "PREVIEW" and value.split(":")[0].upper() in ("INTRO", "OUTRO", "STUDIO", "SEQ", "OWN", "STILL", "END") and len(value) <= 24:
            target[key] = value.upper()
        elif key == "KICK_NAME":
            try:
                target[key] = bytes.fromhex(value).decode("utf-8")
            except ValueError:
                pass
        elif key == "INTRO_MODE" and value.upper() in INTRO_MODES:
            target[key] = value.upper()
        elif key == "OUTRO_MODE" and value.upper() in OUTRO_MODES:
            target[key] = value.upper()
        elif key == "CHASE" and value.upper() in CHASES + ("",):
            target[key] = value.upper()
        elif key in TEXT_KEYS:
            target[key] = value[:40]
    return None


config_dir = None       # Ordner der gefundenen Einstellungsdatei


def read_config():
    """Inhalt der ersten vorhandenen Einstellungsdatei (oder None)"""
    global config_dir
    # Steht der Ordner einmal fest, bleibt es dabei: Schreibt das FL Tool gerade, ist die Datei unter Windows kurz
    # gesperrt - dann nicht auf eine alte Datei in einem anderen Dokumente-Ordner ausweichen
    for path in config_paths() if config_dir is None else [config_dir + "/" + CONFIG_NAME]:
        try:
            with open(path, "rb") as handle:
                text = handle.read().decode("utf-8", "replace")
            config_dir = path.rsplit("/", 1)[0]
            return text
        except Exception:
            continue
    return None


config_text = None      # zuletzt gelesener Inhalt (fuer das Live-Nachladen)


def load_config(target):
    global config_text
    text = read_config()
    config_text = text
    if text is not None:
        problem = apply_config(text, target)
        if problem:
            print("OstlerTekkers NanoKonfig: " + problem + ", nehme Standardwerte")
        else:
            print("OstlerTekkers NanoKonfig: Einstellungen aus dem FL Tool geladen")
        return
    print("OstlerTekkers NanoKonfig: keine Einstellungen vom FL Tool, nehme Standardwerte")


def reload_if_changed():
    """Aenderungen aus dem FL Tool sofort uebernehmen, ohne FL neu zu starten"""
    global buttons, chase, functions, look_up_at, CHASE, TEXT, intro
    text = read_config()
    if text is None or text == config_text:
        return False
    values = {}
    problem = apply_config(text, values)
    globals()["config_text"] = text
    if problem:
        print("OstlerTekkers NanoKonfig: " + problem + ", behalte die bisherigen Einstellungen")
        return False
    old_preview = PREVIEW
    globals().update(values)
    if CHASE == "BWK":
        CHASE, TEXT = "TEXT", TEXT or "BWK"
    if PREVIEW and PREVIEW != old_preview:              # "Ansehen" im FL Tool: Lichtshow jetzt am Geraet zeigen
        intro = preview_show(PREVIEW)
    old = buttons
    buttons = build()
    for key, button in buttons.items():                 # laufende Zustaende mitnehmen
        if key in old:
            button.active = old[key].active
    chase = make_chase()
    functions = build_functions()
    engine.scene, engine.forced, engine.faders = None, (), ()
    look_up_at = 0.0                                    # Verknuepfungen und Steps neu ansehen
    print("OstlerTekkers NanoKonfig: neue Einstellungen aus dem FL Tool uebernommen")
    return True


load_config(globals())
if CHASE == "BWK":                  # alte Schreibweise
    CHASE, TEXT = "TEXT", TEXT or "BWK"

# =====================================================================
#  MIDI-Zuordnung, wird so ans Geraet geschickt (Kanal 1-16)
# =====================================================================
GROUP_CH = 2
TRANSPORT_CH = 16
SOLO_CC = [32, 33, 34, 35, 36, 37, 38, 39]
MUTE_CC = [48, 49, 50, 51, 52, 53, 54, 55]
REC_CC = [102, 103, 104, 105, 106, 107, 108, 109]
CYCLE_CC, REW_CC, FF_CC, STOP_CC, PLAY_CC, RECORD_CC = 46, 43, 44, 42, 41, 45
FADER_CC = [72, 73, 2, 3, 4, 5, 6, 74]
KNOB_CC = [16, 17, 18, 19, 20, 21, 22, 7]
TRACK_CC = [58, 59]             # Track zurueck, vor
MARKER_CC = [60, 61, 62]        # Marker setzen, zurueck, vor

# =====================================================================
#  Ab hier nichts aendern
# =====================================================================
# Name: (Periode in Schlaegen, davon an)
DIVISIONS = {
    "1/1": (4.0, 2.0),
    "1/2": (2.0, 1.0),
    "1/4": (1.0, 0.5),
    "1/8": (0.5, 0.25),
    "1/16": (0.25, 0.125),
    "2x1/4": (2.0, 0.5),
}
PULSE_BEATS = 0.2

# Schrift, 3 Zeilen hoch (S, M, R). Unbekannte Zeichen werden zu Leerzeichen.
LETTERS = {
    "A": (".#.", "###", "#.#"),   "B": ("##.", "###", "###"),   "C": ("###", "#..", "###"),
    "D": ("##.", "#.#", "##."),   "E": ("###", "##.", "###"),   "F": ("###", "##.", "#.."),
    "G": ("####", "#...", "#.##"), "H": ("#.#", "###", "#.#"),  "I": ("###", ".#.", "###"),
    "J": ("..#", "..#", "##."),   "K": ("#.#", "##.", "#.#"),   "L": ("#..", "#..", "###"),
    "M": ("##.##", "#.#.#", "#...#"), "N": ("##.", "#.#", "#.#"), "O": ("###", "#.#", "###"),
    "P": ("###", "###", "#.."),   "Q": ("###.", "#.#.", "####"), "R": ("##.", "##.", "#.#"),
    "S": (".##", ".#.", "##."),   "T": ("###", ".#.", ".#."),   "U": ("#.#", "#.#", "###"),
    "V": ("#.#", "#.#", ".#."),   "W": ("#...#", "#.#.#", ".#.#."), "X": ("#.#", ".#.", "#.#"),
    "Y": ("#.#", ".#.", ".#."),   "Z": ("##.", ".#.", ".##"),
    "0": ("###", "#.#", "###"),   "1": ("##.", ".#.", "###"),   "2": ("##.", ".#.", "###"),
    "3": ("###", ".##", "###"),   "4": ("#.#", "###", "..#"),   "5": (".##", ".#.", "##."),
    "6": ("#..", "###", "###"),   "7": ("###", "..#", "..#"),   "8": ("###", "###", "###"),
    "9": ("###", "###", "..#"),
    " ": ("..", "..", ".."),      ".": (".", ".", "#"),         "-": ("...", "###", "..."),
    "!": ("#", "#", "."),         "?": ("##", ".#", "#."),
}
REPLACE = {"Ä": "A", "Ö": "O", "Ü": "U", "ß": "SS"}


def text_rows(text):
    """Text in 3 Bildzeilen, ein freier Punkt zwischen den Zeichen"""
    text = "".join(REPLACE.get(c, c) for c in str(text).upper()) or " "
    glyphs = [LETTERS.get(c, LETTERS[" "]) for c in text]
    return [".".join(g[y] for g in glyphs) for y in range(3)]


# Fruehere CC-Nummern der R-Tasten: alte Belegung und KORG-Werkseinstellung
OLD_CCS = {}
for _new, _old, _factory in zip(REC_CC, [99, 98, 97, 96, 68, 69, 70, 71], range(64, 72)):
    OLD_CCS[(GROUP_CH - 1, _new)] = [_old, _factory]

# Belegung, mit der der Nutzer die nano VOR der NanoKonfig in FL verknuepft hat:
# {(Kanal, CC) von uns: (Kanal, CC) von frueher}. KORG-Werkseinstellung = alles auf MIDI-Kanal 1;
# hat er das Geraet im KORG-Editor anders eingestellt, wird das beim Einrichten ausgelesen (Setup).
FACTORY_CCS = {}
for _new, _old in zip(SOLO_CC + MUTE_CC + REC_CC + FADER_CC + KNOB_CC,
                      list(range(32, 40)) + list(range(48, 56)) + list(range(64, 72)) + list(range(0, 8)) + list(range(16, 24))):
    FACTORY_CCS[(GROUP_CH - 1, _new)] = (0, _old)
for _new in TRACK_CC + MARKER_CC + [CYCLE_CC, REW_CC, FF_CC, STOP_CC, PLAY_CC, RECORD_CC]:
    FACTORY_CCS[(TRANSPORT_CH - 1, _new)] = (0, _new)
own_old_ccs = {}        # aus dem Geraet gelesen (oder aus der Datei vom letzten Mal)

# Feld der Effekte: 3 Zeilen, 13 Spalten. Spalte 0-4 ist der Transport-Teil,
# dort gibt es nur unten (Zeile 2) und bei CYCLE eine LED. Spalte 5-12 = S, M, R.
WIDTH = 13
LEFT = 5
TRANSPORT_CELLS = {CYCLE_CC: (1, 0), REW_CC: (2, 0), FF_CC: (2, 1),
                   STOP_CC: (2, 2), PLAY_CC: (2, 3), RECORD_CC: (2, 4)}
CELLS = sorted(list(TRANSPORT_CELLS.values())
               + [(_row, _col) for _row in range(3) for _col in range(LEFT, WIDTH)])


class Dice:
    """Kleiner Zufallsgenerator, kommt ohne Zusatzmodule aus"""
    value = int(time.perf_counter() * 1000) & 0x7FFFFFFF

    @classmethod
    def roll(cls, count):
        cls.value = (cls.value * 1103515245 + 12345) & 0x7FFFFFFF
        return (cls.value >> 12) % count


class ShowDice:
    """Waehlt die Effekte der Lichtshow. Fester Startwert: Mit zwei (oder mehr) angeschlossenen
    nanoKONTROL2 laeuft auf jedem Geraet dieselbe Effekt-Reihenfolge im selben Takt."""
    value = 20261224

    @classmethod
    def reset(cls):
        cls.value = 20261224

    @classmethod
    def roll(cls, count):
        cls.value = (cls.value * 1103515245 + 12345) & 0x7FFFFFFF
        return (cls.value >> 12) % count


def clamp(x):
    return 0.0 if x < 0.0 else 1.0 if x > 1.0 else x


class Rain:
    """Tropfen fallen von S ueber M nach R"""
    cut = 0.35      # ab dieser Staerke ist die LED an, kleiner = laenger an
    def __init__(self):
        self.drops = []
        self.wait = 0.0

    def levels(self, beats):
        self.wait -= beats
        if self.wait <= 0:
            self.wait = 0.12 + Dice.roll(100) / 300.0
            col = Dice.roll(WIDTH)
            if all(d[1] != col or d[0] > 2.5 for d in self.drops):
                self.drops.append([-1.0, col, 2.4 + Dice.roll(100) / 80.0])
        light = {}
        for drop in self.drops:
            drop[0] += beats * drop[2]
            for row in range(3):
                gap = drop[0] - row         # wie weit ist der Tropfen schon vorbei
                value = 1 + gap if gap < 0 else 1 - gap / 1.8
                if value > light.get((row, drop[1]), 0):
                    light[(row, drop[1])] = value
        self.drops = [d for d in self.drops if d[0] < 5]
        return light


class ShootingStar:
    """Lichtpunkt mit Schweif faellt schraeg nach rechts, oder nach links und
    dann unten ueber die Transport-Tasten weiter"""
    cut = 0.4
    to_right = [(i * 3 // 8, LEFT + i) for i in range(8)]
    to_left = [(i * 3 // 8, WIDTH - 1 - i) for i in range(8)] + [(2, c) for c in (4, 3, 2, 1, 0)]

    def __init__(self):
        self.start()

    def start(self):
        self.at = -1.0 - Dice.roll(100) / 40.0
        self.path = self.to_left if Dice.roll(5) < 3 else self.to_right
        self.speed = 3.6 + Dice.roll(100) / 60.0

    def levels(self, beats):
        self.at += beats * self.speed
        if self.at > len(self.path) + 4:
            self.start()
        light = {}
        for i, cell in enumerate(self.path):
            gap = self.at - i
            light[cell] = 1 + gap if gap < 0 else 1 - gap / 4.5
        return light


class Ripple:
    """Ring breitet sich von einer zufaelligen Taste aus"""
    cut = 0.45
    def __init__(self):
        self.start()

    def start(self):
        self.row, self.col = CELLS[Dice.roll(len(CELLS))]
        self.radius = -0.8
        self.reach = max(self.col, WIDTH - 1 - self.col) + 1.5

    def levels(self, beats):
        self.radius += beats * 2.0
        if self.radius > self.reach:
            self.start()
        return {(row, col): 1 - abs(math.hypot(row - self.row, col - self.col)
                                    - self.radius) / 1.2
                for row, col in CELLS}


class Snake:
    """Schlange aus 5 Tasten kriecht zufaellig herum"""
    cut = 0.3

    def __init__(self):
        self.body = self.before = [CELLS[Dice.roll(len(CELLS))]]
        self.way = (0, 1)
        self.part = 0.0

    def move(self):
        self.before = self.body
        row, col = self.body[0]
        ways = [w for w in ((0, 1), (0, -1), (1, 0), (-1, 0))
                if (row + w[0], col + w[1]) in CELLS
                and (row + w[0], col + w[1]) not in self.body[:4]]
        if not ways:
            self.body = self.body[:1]       # eingeklemmt: neu wachsen
            return
        if self.way not in ways or Dice.roll(3) == 0:
            self.way = ways[Dice.roll(len(ways))]
        self.body = [(row + self.way[0], col + self.way[1])] + self.body[:4]

    def levels(self, beats):
        self.part += beats / 0.5
        if self.part >= 1:
            self.part = self.part % 1.0
            self.move()
        light = {}
        for body, weight in ((self.before, 1 - self.part), (self.body, self.part)):
            for cell in body:
                light[cell] = light.get(cell, 0) + weight
        return light


class Eye:
    """Auge auf den S-, M- und R-Tasten: schaut umher, blinzelt und folgt Reglern"""
    cut = 0.5
    seconds = EYE_SECONDS
    lid = ("..####..", "#......#", "..####..")
    half = ("........", "########", "..####..")
    shut = ("........", "########", "........")

    def __init__(self):
        self.time = 0.0
        self.x = self.goal = 3.5            # Mitte der Pupille (1.5 bis 5.5)
        self.look_at = 1.0                  # naechster Blickwechsel
        self.blink_at = 1.8 + Dice.roll(100) / 50.0

    def watch(self, column):
        """Zu Spalte 0-7 schauen, z.B. zum bewegten Fader"""
        self.goal = min(max(column, 1), 6) + (0.5 if column < 4 else -0.5)
        self.look_at = self.time + 1.2
        if self.blink_at < self.time + 0.6:
            self.blink_at = self.time + 0.6

    def levels(self, beats, seconds):
        self.time += seconds
        t = self.time
        if t >= self.look_at:
            places = [x for x in (1.5, 2.5, 3.5, 4.5, 5.5) if abs(x - self.goal) > 0.1]
            self.goal = places[Dice.roll(len(places))]
            self.look_at = t + 0.7 + Dice.roll(100) / 80.0
        way = self.goal - self.x
        speed = 5.0 + 6.0 * min(abs(way), 1.0)      # Spalten pro Sekunde, bremst am Ziel
        self.x += min(max(way, -speed * seconds), speed * seconds)

        lids = self.lid
        since = t - self.blink_at
        if since >= 0.26:                   # manchmal doppelt blinzeln
            self.blink_at = t + (0.15 if Dice.roll(4) == 0 else 2.0 + Dice.roll(100) / 50.0)
        elif since >= 0:
            lids = self.shut if 0.07 <= since < 0.19 else self.half
        edge = min(t, self.seconds - t)     # am Anfang auf, am Ende zu
        if edge < 0.5:
            lids = self.shut if edge < 0.35 else self.half

        light = {(row, LEFT + col): 1.0 for row in range(3) for col in range(8)
                 if lids[row][col] == "#"}
        if lids is self.lid:
            for col in range(8):
                if abs(col - self.x) < 1.05:
                    light[(1, LEFT + col)] = 1.0
        return light


class Gaming:
    cut = 0.5
    effects = (Rain, ShootingStar, Ripple, Snake, Eye)

    def __init__(self):
        self.effect = None

    def next_effect(self):
        others = [e for e in self.effects if not isinstance(self.effect, e)]
        self.effect = others[ShowDice.roll(len(others))]()
        self.age = 0.0
        self.length = EYE_SECONDS if isinstance(self.effect, Eye) else GAMING_BEATS

    def levels(self, seconds, beats):
        if self.effect is None or self.age >= self.length:
            self.next_effect()
        self.cut = self.effect.cut
        if isinstance(self.effect, Eye):
            self.age += seconds
            return self.effect.levels(beats, seconds)
        self.age += beats
        if self.length - self.age < 0.3:
            return {}                       # kurz dunkel vor dem naechsten Effekt
        return self.effect.levels(beats)


def text_levels(rows, shift):
    """Laufschrift, shift = wie viele Spalten (auch Bruchteile) sie schon gewandert ist"""
    whole = math.floor(shift)
    part = shift - whole

    def dot(row, at):
        return 1.0 if 0 <= at < len(rows[0]) and rows[row][at] == "#" else 0.0

    return {(row, LEFT + col): dot(row, col - 8 + whole) * (1 - part)
            + dot(row, col - 7 + whole) * part for row in range(3) for col in range(8)}


class Banner:
    """CHASE = "TEXT": Laufschrift in Endlosschleife"""
    cut = 0.5

    def __init__(self):
        self.rows = text_rows(TEXT)
        self.shift = 0.0

    def levels(self, seconds, beats):
        self.shift = (self.shift + beats / CHASE_BEATS) % (len(self.rows[0]) + 11)
        return text_levels(self.rows, self.shift)


class Column:
    """CHASE = "LICHT": Lichtsaeule hin und zurueck"""
    cut = 0.4
    at = 0.0

    def levels(self, seconds, beats):
        self.at = (self.at + beats / CHASE_BEATS) % (2 * (WIDTH - 1))
        x = min(self.at, 2 * (WIDTH - 1) - self.at)
        return {(row, col): 1 - abs(col - x) / 1.5 for row, col in CELLS}


# ---------------------------------------------------------------- Lichtstudio
# Dieselbe Rechnung wie Nano::Studio::mask im FL Tool (tests/data/studio_masks.json prueft beide).
LED_ROW_T = (1, 2, 2, 2, 2, 2)
LED_COL_T = (0, 0, 1, 2, 3, 4)


def led_row(i):
    return i // 8 if i < 24 else LED_ROW_T[i - 24]


def led_col(i):
    return 5 + i % 8 if i < 24 else LED_COL_T[i - 24]


def seq_index(step, m, direction):
    if m <= 1:
        return 0
    if direction == "RL":
        return m - 1 - step % m
    if direction == "PING":
        p = step % (2 * m - 2)
        return p if p < m else 2 * m - 2 - p
    return step % m


def studio_mask(fx, leds, rate, direction, frames, pos):
    """Welche der 30 LEDs bei pos (Schlaege) an sind - als Liste von 30 bool"""
    rate = min(max(rate, 0.0625), 8.0)
    step = int(math.floor(pos / rate + 1e-9))
    out = [False] * 30
    if fx == "CUSTOM":
        if not frames:
            return out
        frame = frames[seq_index(step, len(frames), "LR" if direction == "OUT" else direction)]
        return [c == "1" for c in frame]
    sel = [i for i in range(30) if leds[i] == "1"]
    if not sel:
        return out
    cols = sorted(set(led_col(i) for i in sel))
    n = len(cols)
    span = cols[0] + cols[-1]

    def dist2(c):
        return abs(2 * c - span)
    rings = sorted(set(dist2(c) for c in cols))
    if fx in ("RUN", "REVERSE"):
        rev = fx == "REVERSE"
        if direction == "OUT":
            r = step % len(rings)
            ring = rings[len(rings) - 1 - r if rev else r]
            for i in sel:
                out[i] = dist2(led_col(i)) == ring
        else:
            d, st = direction, step
            if rev:
                if d == "LR":
                    d = "RL"
                elif d == "RL":
                    d = "LR"
                else:
                    st = step + (n - 1)
            c = cols[seq_index(st, n, d)]
            for i in sel:
                out[i] = led_col(i) == c
    elif fx == "RANDOM":
        for i in sel:
            out[i] = (((step * 73856093) ^ (i * 19349663)) & 0x7FFFFFFF) % 100 < 35
    elif fx == "ALL":
        for i in sel:
            out[i] = step % 2 == 0
    elif fx == "STROBE":
        sub = int(math.floor(pos / (rate / 4.0) + 1e-9))
        for i in sel:
            out[i] = sub % 2 == 0
    elif fx == "ALT":
        for i in sel:
            out[i] = (cols.index(led_col(i)) + step) % 2 == 0
    elif fx == "CHASE":
        def key(i):
            r = cols.index(led_col(i))
            return (r, led_row(i) if r % 2 == 0 else -led_row(i))
        path = sorted(sel, key=key)
        m = len(path)
        d = "LR" if direction == "OUT" else direction
        for k in range(min(3, m)):
            out[path[seq_index(step - k, m, d)]] = True
    elif fx == "HEART":
        f = pos / (rate * 4.0)
        f -= math.floor(f)
        on = f < 0.12 or 0.25 <= f < 0.37
        for i in sel:
            out[i] = on
    elif fx == "WAVE":
        heights = (0, 1, 2, 3, 2, 1)
        for i in sel:
            c = led_col(i)
            if direction == "RL":
                k = step + cols.index(c)
            elif direction == "OUT":
                k = step - rings.index(dist2(c))
            else:
                k = step - cols.index(c)
            h = heights[k % 6]
            row = led_row(i)
            out[i] = (row == 2 and h >= 1) or (row == 1 and h >= 2) or (row == 0 and h >= 3)
    return out


class Studio:
    """CHASE = "STUDIO": eigener Effekt aus dem Lichtstudio des FL Tools"""
    cut = 0.5

    def __init__(self, seconds=None):
        self.pos = 0.0
        self.time = 0.0
        self.limit = seconds        # nur fuer die Vorschau: nach so vielen Sekunden fertig
        self.done = False

    def levels(self, seconds, beats):
        self.pos += beats
        self.time += seconds
        if self.limit is not None:
            self.done = self.time >= self.limit
        lit = studio_mask(STUDIO_FX, STUDIO_LEDS, STUDIO_RATE, STUDIO_DIR, STUDIO_FRAMES, self.pos)
        return {(led_row(i), led_col(i)): 1.0 if lit[i] else 0.0 for i in range(30)}


class Still:
    """Ein stehendes Bild aus dem Editor des FL Tools (30 Lichter als Hex-Zahl)"""
    cut = 0.5

    def __init__(self, text):
        self.time, self.done = 0.0, False
        try:
            self.mask = int(text, 16)
        except ValueError:
            self.mask, self.done = 0, True

    def levels(self, seconds, beats):
        self.time += seconds
        self.done = self.done or self.time >= 600.0
        return {(led_row(i), led_col(i)): float(self.mask >> i & 1) for i in range(30)}


# ---------------------------------------------------------------- LED-Sequencer
# Dieselbe Rechnung wie Nano::Seq im FL Tool (tests/data/seq_masks.json prueft beide).
def seq_step(rate, length, loop, pos):
    """Laufender Schritt bei pos (Schlaege), -1 = keiner"""
    rate = min(max(rate, 0.0625), 8.0)
    length = min(max(int(length), 1), 16)
    s = int(math.floor(pos / rate + 1e-9))
    if not loop and (s < 0 or s >= length):
        return -1
    return s % length


def seq_mask(steps, rate, length, loop, pos):
    s = seq_step(rate, length, loop, pos)
    return [False] * 30 if s < 0 else [c == "1" for c in steps[s]]


class Sequencer:
    """CHASE = "SEQ": beim Spielen an der echten Song-Position (taktgenau), bei Stop mit eigener Uhr"""
    cut = 0.5

    def __init__(self, seconds=None):
        self.pos = 0.0
        self.time = 0.0
        self.limit = seconds
        self.done = False

    def levels(self, seconds, beats):
        self.pos += beats
        self.time += seconds
        if self.limit is not None:
            self.done = self.time >= self.limit
        song = current_position() if self.limit is None else None
        lit = seq_mask(SEQ_STEPS, SEQ_RATE, SEQ_LEN, SEQ_LOOP, self.pos if song is None else song)
        return {(led_row(i), led_col(i)): 1.0 if lit[i] else 0.0 for i in range(30)}


# ---------------------------------------------------------------- Audio-reaktiv
# Dieselbe Rechnung wie Nano::Audio::update im FL Tool (tests/data/audio_masks.json prueft beide).
class AudioState:
    def __init__(self):
        self.t = 0.0
        self.avg = 0.0
        self.last = -1e9
        self.quiet = 0.0
        self.drop_until = -1e9
        self.step = 0


def audio_update(st, mode, gain, level, bands, dt):
    """Ein Schritt: level 0..1, bands 8 Werte 0..1, dt in ms -> 30 LEDs (Liste bool)"""
    lv = min(1.0, max(0.0, level * gain))
    st.t += dt
    alpha = min(1.0, dt / 200.0)
    onset = lv > 0.08 and lv > st.avg * 1.35 + 0.03 and st.t - st.last >= 110.0
    st.avg += (lv - st.avg) * alpha
    if onset:
        st.last = st.t
        st.step += 1
    if lv < 0.15:
        st.quiet += dt
    else:
        if st.quiet >= 1500.0 and onset:
            st.drop_until = st.t + 2000.0
        st.quiet = 0.0
    since = st.t - st.last
    out = [False] * 30

    def vu(only_r):
        n = int(math.floor(lv * 8.0 + 0.5))
        for c in range(min(8, n)):
            out[16 + c] = True
            if not only_r and lv > 0.4:
                out[8 + c] = True
            if not only_r and lv > 0.7:
                out[c] = True

    if mode == "KICK":
        if since < 90.0:
            out[0:16] = [True] * 16
        elif since < 160.0:
            out[0:8] = [True] * 8
    elif mode == "BASS":
        vu(False)
    elif mode == "DROP":
        if st.t < st.drop_until:
            if int(math.floor((st.drop_until - st.t) / 80.0)) % 2 == 0:
                out = [True] * 30
        else:
            vu(True)
    elif mode == "RAVE":
        if since < 150.0 and int(math.floor(since / 50.0)) % 2 == 0:
            out = [True] * 30
    elif mode == "SPECTRUM":
        for c in range(8):
            h = min(1.0, max(0.0, bands[c] * gain))
            if h > 0.1:
                out[16 + c] = True
            if h > 0.35:
                out[8 + c] = True
            if h > 0.6:
                out[c] = True
    else:
        if st.step > 0:
            c = (st.step - 1) % 8
            out[c] = out[8 + c] = out[16 + c] = True
        if since < 100.0:
            out[28] = True
    return out


def track_peak(track):
    peak = fl_try(lambda: mixer.getTrackPeaks(track, midi.PEAK_LR),
                  lambda: mixer.getTrackPeaks(track, 2),
                  lambda: mixer.getTrackPeaks(track, 0))
    return 0.0 if peak is None else max(0.0, min(1.0, float(peak)))


class AudioChase:
    """CHASE = "AUDIO": LEDs reagieren auf den Pegel im Mixer (Master/Insert, Spektrum = Inserts 1-8)"""
    cut = 0.5

    def __init__(self, seconds=None):
        self.state = AudioState()
        self.time = 0.0
        self.limit = seconds
        self.done = False

    def levels(self, seconds, beats):
        self.time += seconds
        if self.limit is not None:
            self.done = self.time >= self.limit
        bands = [track_peak(i + 1) for i in range(8)] if AUDIO_MODE == "SPECTRUM" else [0.0] * 8
        lit = audio_update(self.state, AUDIO_MODE, AUDIO_GAIN, track_peak(AUDIO_TRACK), bands, seconds * 1000.0)
        return {(led_row(i), led_col(i)): 1.0 if lit[i] else 0.0 for i in range(30)}


# ---------------------------------------------------------------- Grosse Lichtshow
# Jeder Effekt ist eine reine Rechnung aus der Zeit t (Schlaege) und der Breite w des Bildes. Dieselbe Rechnung
# steckt im FL Tool (Source/NanoFx.h), tests/data/fx_masks.json prueft beide gegeneinander.
# WIDE-Effekte sind groesser als das Geraet: Dinge kommen von draussen, fliegen durch und verschwinden wieder. Die nano
# ist nur ein Fenster in dieses Bild. Mehrere nanos zeigen nebeneinander EIN Bild, Dinge wandern von einer zur anderen.
FX_GAP = 1          # Spalten zwischen zwei nanos
TAU = 2 * math.pi


def fx_rnd(*numbers):
    """Fester Zufall 0..1 aus ganzen Zahlen: auf allen nanos und im FL Tool gleich"""
    v = 2166136261
    for n in numbers:
        v = ((v ^ (int(n) & 0xFFFFFFFF)) * 16777619) & 0xFFFFFFFF
        v ^= v >> 15
        v = (v * 2246822519) & 0xFFFFFFFF
        v ^= v >> 13
    return v / 4294967296.0


def fx_turn(t, beats):
    """Wievielter Durchlauf und wie weit darin (0..1)"""
    k = math.floor(t / beats)
    return k, t / beats - k


def fx_sprite(rows, left, x, y):
    c = math.floor(x - left)
    return 0 <= y < 3 and 0 <= c < len(rows[0]) and rows[y][c] == "#"


KICK, HIT, SPARK = 0, 1, 2      # Wucht eines Einschlags: ueber alles / nah / kurzer Funke
SMASH_DYING = 8.0               # Schlaege, bis nach dem Muten der Kick das letzte Licht aus ist


def fx_smash(waves, dead, drop, w):
    """Abriss: Bild aus Einschlaegen (Alter in Schlaegen, Zeile, Spalte, Wucht). dead = Schlaege seit die Kick weg ist,
    drop = Schlaege seit sie wieder da ist (sonst None)"""
    c = (w - 1) / 2.0
    spot = int(c) - (3 if int(c) % (WIDTH + FX_GAP) == WIDTH else 0)       # Herzschlag nie in der Luecke zwischen zwei nanos

    def covered(y, x):
        count = 0
        for age, wy, wx, kind in waves:
            d = math.hypot(x - wx, (y - wy) * (0.6 if kind == KICK else 1.0))
            if kind == KICK:
                count += -1.6 < d - age * 14 < 1.2
            elif kind == HIT:
                count += abs(d - age * 10) < 0.75 and d < 6
            else:
                count += age < 0.2 and d < 1.1
        return count

    def lit(y, x):
        if drop is not None and drop < 2.5:
            if drop < 0.35:
                return True
            r = (drop - 0.5) * 12
            d = math.hypot(x - c, (y - 1) * 1.4)
            return drop >= 0.5 and any(abs(d - r + back) < 1.0 for back in (0, 3.5, 7))
        if covered(y, x):
            return True
        if any(covered(y + a, x + b) > 1 for a, b in ((0, 1), (0, -1), (1, 0), (-1, 0))):
            return True                         # zwei Wellen treffen sich: kleine Explosion
        if dead is None:
            return False
        if dead < SMASH_DYING:
            return fx_rnd(x, y, 31) > dead / SMASH_DYING
        p = fx_turn(dead, 2)[1]
        return y == 1 and x == spot and (p < 0.14 or 0.24 < p < 0.42)
    return lit


def fx_abriss(t, w):
    """Vorfuehrung ohne laufenden Track (Pause, Vorschau): 16 Schlaege Vollgas, Kick weg, Herzschlag, Drop"""
    u = fx_turn(t, 32)[1] * 32
    c, last, waves = (w - 1) / 2.0, math.floor(u * 4), []
    for j in range(12):                         # Einschlaege der letzten drei Schlaege
        s = last - j
        if s < 0:
            break
        age = u - s / 4.0
        kick = s < 64 or s >= 112
        if kick and s % 4 == 0:
            waves.append((age, 1, c, KICK))
        if s % 4 == 2:
            waves.append((age, 2, math.floor(fx_rnd(s, 1) * w), SPARK))
        if kick and s % 8 == 4:
            waves.append((age, 0, w - 4, HIT))
        if s % 4 == 3 and fx_rnd(s, 2) < (0.6 if kick else 0.25):
            waves.append((age, int(fx_rnd(s, 3) * 3), math.floor(fx_rnd(s, 4) * w), HIT))
    return fx_smash(waves, u - 16 if 16 <= u < 28 else None, u - 28 if u >= 28 else None, w)


def fx_ostler(t, w):
    """Vollgas in vier Teilen zu je vier Schlaegen: Kick-Waende, Peitsche, Bombe, Dauerfeuer bis alles brennt"""
    u = fx_turn(t, 16)[1] * 16
    part, p = int(u // 4), u - math.floor(u)
    c, q = (w - 1) / 2.0, math.floor(t * 8)
    if part == 0:
        if p < 0.3:
            return lambda y, x: True
        if p < 0.5:
            return lambda y, x: abs(x - c) > (c + 1) * (p - 0.3) * 5
        return lambda y, x: (x + y + q) % 2 == 0
    if part == 1:
        f = u * 1.5 - math.floor(u * 1.5)
        at = (w + 3) * (1 - abs(2 * f - 1)) - 2
        return lambda y, x: abs(x - at) < 2.6 or (y == q % 3 and x < at) or (y == (q + 1) % 3 and x > at)
    if part == 2:
        r = (c + 5) * (p * 2 if p < 0.5 else 2 - p * 2)
        if p < 0.5:
            return lambda y, x: math.hypot(x - c, (y - 1) * 1.4) < r
        return lambda y, x: abs(math.hypot(x - c, (y - 1) * 1.4) - r) < 1.9
    if u < 15:
        full = 0.3 + (u - 12) / 3.0 * 0.7
        return lambda y, x: fx_rnd(x, y, q) < full
    if p < 0.25:
        return lambda y, x: False
    return lambda y, x: (p * 4) % 1 < 0.6


OSTLER = ("###..##.###.#...###.##.",
          "#.#..#...#..#...##..##.",
          "###.##...#..###.###.#.#")


def fx_ostler2(t, w):
    """OSTLER donnert durch, die Seiten schlagen zu, dann dasselbe umgekehrt: alles brennt, die Schrift ist schwarz"""
    u = fx_turn(t, 16)[1] * 16
    size = len(OSTLER[0])
    half = u % 8
    if half < 7:
        left = w - half / 7.0 * (w + size)
        dark = u >= 8
        return lambda y, x: fx_sprite(OSTLER, left, x, y) != dark
    p = half - 7
    if u < 8:
        f = p * 2 - math.floor(p * 2)
        c = (w - 1) / 2.0
        return lambda y, x: abs(x - c) >= (c + 1) * (1 - f * 1.3)
    return lambda y, x: (p * 4) % 1 < 0.6


def fx_comet(t, w):
    k, p = fx_turn(t, (w + 14) / 7.0)
    head, row, back = -2 + p * (w + 14), int(fx_rnd(k, 1) * 3), fx_rnd(k, 2) < 0.5

    def lit(y, x):
        d = head - (w - 1 - x if back else x)
        return 0 <= d < 7 and (y == row or (d < 1.6 and abs(y - row) == 1))
    return lit


def fx_comets(t, w):
    heads = []
    for i in range(5):
        speed = 4 + 4 * fx_rnd(i, 9)
        k, p = fx_turn(t + i * 1.7, (w + 10) / speed)
        heads.append((-2 + p * (w + 10), int(fx_rnd(i, k, 1) * 3), fx_rnd(i, k, 2) < 0.5))
    return lambda y, x: any(y == r and 0 <= h - (w - 1 - x if b else x) < 3.2 for h, r, b in heads)


def fx_shock(t, w):
    k, p = fx_turn(t, 6)
    ox, r = -6 if fx_rnd(k, 3) < 0.5 else w + 5, p * (w + 13)

    def lit(y, x):
        d = math.hypot(x - ox, (y - 1) * 1.6)
        return abs(d - r) < 0.8 or abs(d - r + 3) < 0.6
    return lit


def fx_warp(t, w):
    c, stars = (w - 1) / 2.0, []
    for i in range(14):
        k, p = fx_turn(t + i * 3 / 14.0, 3)
        stars.append((0.4 * math.exp(p * math.log((c + 6) / 0.4)), 1 if fx_rnd(i, k, 4) < 0.5 else -1, int(fx_rnd(i, k, 5) * 3)))
    return lambda y, x: any(y == r and 0 <= d - (x - c) * s < 0.6 + d * 0.3 for d, s, r in stars)


def fx_monster(t, w):
    return lambda y, x: y >= 1 + 2.8 * math.sin(TAU * (x / 17.0 - t / 4.0))


def fx_scan(t, w):
    c = (w - 1) / 2.0
    at = c + (c + 6) * math.sin(TAU * t / 8.0)
    return lambda y, x: abs(x - at) < 1.7


def fx_flyby(rows, t, w, speed, back, tail=0, on=0.6):
    """Bild fliegt durch. tail = so viele Spalten Feuer dahinter"""
    size = len(rows[0])
    k, p = fx_turn(t, (w + size + tail + 6) / float(speed))
    run = p * (w + size + tail + 6)
    left = w + 2 - run if back else run - size - 2
    q = math.floor(t * 6)

    def lit(y, x):
        if fx_sprite(rows, left, x, y):
            return True
        d = x - (left + size) if back else left - x
        return 0 < d < tail and (y == 1 or d < tail * 0.5) and fx_rnd(x, y, q) < on
    return lit


UFO = ("....###....", "..#######..", "#.#.#.#.#.#")
ROCKET = ("###..####...", "##########..", "###..####...")
TRAIN = ("#.###..#####.#####.#####", "######.#.#.#.#.#.#.#.#.#", "########################")


def fx_ufo(t, w):
    return fx_flyby(UFO, t, w, 6, fx_turn(t, (w + 17) / 6.0)[0] % 2 == 1)


def fx_rocket(t, w):
    return fx_flyby(ROCKET, t, w, 9, False, 7)


def fx_train(t, w):
    return fx_flyby(TRAIN, t, w, 6, True)


def fx_crawler(t, w):
    p = fx_turn(t, (w + 24) / 5.0)[1]
    head = -1 + p * (w + 24)
    return lambda y, x: 0 <= head - x < 20 and abs(y - (1 + 1.2 * math.sin(0.9 * x - 3 * t))) < 0.62


def fx_saw(t, w):
    def lit(y, x):
        u = (x + t * 4) / 5.0
        return abs(y - abs((u - math.floor(u)) * 5 - 2.5) * 0.9) < 0.6
    return lit


def fx_helix(t, w):
    def lit(y, x):
        s = 1.25 * math.sin(x * 0.75 - t * 1.6)
        return abs(y - 1 - s) < 0.6 or abs(y - 1 + s) < 0.6
    return lit


def fx_tsunami(t, w):
    p = fx_turn(t, 8)[1]
    front = -5 + p * 2 * (w + 10)
    drain = w + 4 - (p * 2 - 1) * (w + 8)
    return lambda y, x: x < front - y * 1.4 if p < 0.5 else y > (1.0 if p < 0.6 else 0.5) and x < drain or x < drain - 4


def fx_ball(t, w):
    c, a = (w - 1) / 2.0, math.sin(TAU * t / 8.0)
    xc, yc = c + (c + 5) * a, 1 - 2 * a * a
    return lambda y, x: math.hypot(x - xc, y - yc) < 2.2


def fx_wheel(t, w):
    p = fx_turn(t, (w + 18) / 4.0)[1]
    run = p * (w + 18)
    xc, turn = -9 + run, run / 6.0

    def lit(y, x):
        d = math.hypot(x - xc, y + 3.5)
        return abs(d - 5.6) < 0.7 or (d < 5.6 and abs(math.sin(2.5 * (math.atan2(y + 3.5, x - xc) - turn))) * d < 1.1)
    return lit


def fx_search(t, w):
    c = (w - 1) / 2.0
    beams = [(c - s * c * 0.6, math.tan(0.95 * math.sin(TAU * t / 8.0 + s))) for s in (1, -1)]
    return lambda y, x: any(abs(x - ox - (6 - y) * slope) < 1.0 for ox, slope in beams)


def fx_laser(t, w):
    c, rays = (w - 1) / 2.0, []
    for ox, oy, phase in ((-4.0, -5.0, 0.0), (w + 3.0, 7.0, 2.0)):
        aim = c + (c + 5) * math.sin(TAU * t / 6.0 + phase)
        a = math.atan2(1 - oy, aim - ox)
        rays.append((ox, oy, math.sin(a), math.cos(a)))
    return lambda y, x: any(abs((x - ox) * sn - (y - oy) * cs) < 0.62 for ox, oy, sn, cs in rays)


def fx_bullets(t, w):
    shots, last = [], math.floor(t * 2)
    for j in range(8):
        n = last - j
        shots.append((-2 + (t - n / 2.0) * 13, int(fx_rnd(n, 6) * 3), n % 2 == 1))
    return lambda y, x: any(y == r and 0 <= h - (w - 1 - x if b else x) < 2.3 for h, r, b in shots)


def fx_crash(t, w):
    c, p = (w - 1) / 2.0, fx_turn(t, 4)[1]
    if p < 0.5:
        d = (c + 6) * (1 - p * 2)
        return lambda y, x: abs(abs(x - c) - d) < (1.8 if y == 1 else 0.8)
    if p < 0.56:
        return lambda y, x: abs(x - c) < 6
    r = (p - 0.5) * 2 * (c + 9)
    return lambda y, x: abs(math.hypot(x - c, (y - 1) * 1.5) - r) < 1.1


def fx_hole(t, w):
    c = (w - 1) / 2.0
    rings = [(c + 6) * (1 - fx_turn(t / 4.0 + j / 3.0, 1)[1]) ** 1.5 for j in range(3)]
    core = fx_turn(t, 1)[1] < 0.5

    def lit(y, x):
        d = math.hypot(x - c, (y - 1) * 1.4)
        return (core and d < 1.1) or any(abs(d - r) < 0.6 for r in rings)
    return lit


def fx_meteors(t, w):
    rocks = []
    for i in range(8 + w // 5):
        k, p = fx_turn(t * (0.3 + 0.25 * fx_rnd(i, 1)) + fx_rnd(i, 3) * 5, 1)
        rocks.append((fx_rnd(i, k) * (w + 9) - 8 + p * 9, -4 + p * 11))

    def lit(y, x):
        return any(0 <= ry - y < 2.6 and abs(x - rx + (ry - y) * 0.82) < 0.6 for rx, ry in rocks)
    return lit


def fx_belt(t, w):
    def lit(y, x):
        u = (x - t * 3 + y * 1.2) / 6.0
        return u - math.floor(u) < 0.6
    return lit


def fx_storm(t, w):
    return lambda y, x: fx_rnd(math.floor((x + t * (5 + 3 * (y % 3))) / 3.0), y) < 0.36


def fx_traffic(t, w):
    def lit(y, x):
        s = 1 if y % 2 == 0 else -1
        u = (x - s * t * (3 + y % 3)) / 7.0
        return u - math.floor(u) < 0.45
    return lit


def fx_tornado(t, w):
    c = (w - 1) / 2.0
    xc = c + (c + 3) * math.sin(TAU * t / 12.0)

    def lit(y, x):
        wide = max(0.4, 3.2 - y * 1.2)
        return abs(x - xc - wide * math.sin(t * 5 + y * 1.7)) < 0.9 or abs(x - xc + wide * math.sin(t * 5 + y * 1.7)) < 0.6
    return lit


def fx_meander(t, w):
    def lit(y, x):
        u = math.floor(x + t * 4) % 4
        return u % 2 == 0 or y == (0 if u == 1 else 2)
    return lit


def fx_lightning(t, w):
    k, p = fx_turn(t, 2)
    on = p < 0.1 or 0.15 < p < 0.26 or 0.34 < p < 0.38
    front = (p / 0.1) * (w + 2) if p < 0.1 else w + 2
    back = fx_rnd(k, 8) < 0.5

    def lit(y, x):
        u = w - 1 - x if back else x
        return on and u < front and (y == int(fx_rnd(k, u) * 3) or fx_rnd(k, u, y) < 0.12)
    return lit


def fx_fire(t, w):
    q = math.floor(t * 4)
    return lambda y, x: 2 - y < 3.4 * (0.25 + 0.75 * fx_rnd(x, q)) - 0.6


def fx_matrix(t, w):
    def lit(y, x):
        k, p = fx_turn(t * (1.5 + 1.5 * fx_rnd(x)) / 5.0 + fx_rnd(x, 7), 1)
        return fx_rnd(x, k) < 0.8 and 0 <= -1 + p * 6.5 - y < 1.9
    return lit


def fx_sparks(t, w):
    q = math.floor(t * 4)
    return lambda y, x: fx_rnd(x, y, q) < 0.2


def fx_bars(t, w):
    k, p = fx_turn(t, 1)
    return lambda y, x: 2 - y < 3.6 * fx_rnd(x, k) * (1 - 0.75 * p) - 0.3


def fx_ekg(t, w):
    k, p = fx_turn(t, 4)
    at = p * (w + 9)

    def lit(y, x):
        u = (x + k * 2) % 6
        return 0 <= at - x < 9 and y == (0 if u == 3 else 2 if u == 4 else 1)
    return lit


def fx_disco(t, w):
    q = math.floor(t * 2)
    return lambda y, x: fx_rnd(x // 2, y, q) < 0.38


def fx_checker(t, w):
    q = math.floor(t * 2)
    return lambda y, x: (x + y + q) % 2 == 0


FX_RING = [(0, x) for x in range(5, 13)] + [(1, 12)] + [(2, x) for x in range(12, -1, -1)] + [(1, 0)]


def fx_orbit(t, w):
    n, at = len(FX_RING), math.floor(t * 6)
    cells = set(FX_RING[(at + a - b) % n] for a in (0, n // 2) for b in range(4))
    return lambda y, x: (y, x) in cells


def fx_stack(t, w):
    k, p = fx_turn(t, 1)
    n = k % 15
    if n >= 13:
        return lambda y, x: p < 0.5
    return lambda y, x: x > 12 - n or abs(x - p * (12 - n)) < 0.7


def fx_bounce(t, w):
    u = fx_turn(t, 8)[1] * 2
    bx, by = 12 * (u if u < 1 else 2 - u), 2.2 - 2.4 * abs(math.sin(math.pi * t))
    return lambda y, x: abs(x - bx) < 1.1 and abs(y - by) < 0.75


def fx_siren(t, w):
    k, p = fx_turn(t, 1)
    on = p % 0.5 < 0.25
    return lambda y, x: on and (x < 6.5) == (k % 2 == 0)


def fx_pump(t, w):
    r = 7.5 * (1 - fx_turn(t, 1)[1]) ** 2
    return lambda y, x: abs(x - 6) < r


def fx_curtain(t, w):
    g = 7.2 * (0.5 - 0.5 * math.cos(TAU * t / 8.0))
    return lambda y, x: abs(x - 6) >= g


def fx_spiral(t, w):
    def lit(y, x):
        u = math.atan2((y - 1) * 1.5, x - 6) / TAU + math.hypot(x - 6, y - 1) / 5.0 - t / 3.0
        return u - math.floor(u) < 0.38
    return lit


def fx_plasma(t, w):
    return lambda y, x: math.sin(x * 0.7 + t) + math.sin(y * 1.3 - t * 0.8) + math.sin((x + y) * 0.5 + t * 1.3) > 0.55


def fx_domino(t, w):
    p = fx_turn(t, 8)[1] * 2
    return lambda y, x: x < p * 14 - (2 - y) * 0.7 if p < 1 else x >= (p - 1) * 14 - (2 - y) * 0.7


def fx_twins(t, w):
    a = 6.4 * math.sin(TAU * t / 4.0)
    return lambda y, x: abs(x - 6 - a) < 0.9 or abs(x - 6 + a) < 0.9


def fx_buildup(t, w):
    u = fx_turn(t, 8)[1] * 8
    if u < 6:
        v = u * (1 + u * 0.12)
        return lambda y, x: v - math.floor(v) < 0.5 and abs(x - 6) <= 1 + u
    if u < 7:
        return lambda y, x: False
    return lambda y, x: (u * 2) % 1 < 0.6


def fx_tekk(t, w):
    p = fx_turn(t, 1)[1]
    q = math.floor(t * 4)
    if p < 0.5:
        return lambda y, x: abs(x - 6) >= 7 * p * 2
    return lambda y, x: y == 0 and (x + q) % 2 == 0


def fx_mill(t, w):
    s, c = math.sin(t * 1.2), math.cos(t * 1.2)
    return lambda y, x: abs((x - 6) * s - (y - 1) * 2.2 * c) < 0.95


def fx_zip(t, w):
    p = fx_turn(t, 8)[1] * 2
    at = 14 * (p if p < 1 else 2 - p)
    return lambda y, x: (y == 1) if x < at else (y != 1 and (x + y // 2) % 2 == 0)


def fx_breathe(t, w):
    r = 8 * (0.5 - 0.5 * math.cos(TAU * t / 8.0))
    return lambda y, x: math.hypot(x - 6, (y - 1) * 1.6) < r


HEART = (".##..##.", "########", "..####..")
HEART_SMALL = ("........", "..#..#..", "...##...")


def fx_heart(t, w):
    p = fx_turn(t, 2)[1]
    rows = HEART if p < 0.12 or 0.22 < p < 0.4 else HEART_SMALL
    return lambda y, x: fx_sprite(rows, 5, x, y)


WIDE_FX = {"ABRISS": fx_abriss, "OSTLER": fx_ostler, "OSTLER2": fx_ostler2, "COMET": fx_comet, "COMETS": fx_comets, "SHOCK": fx_shock, "WARP": fx_warp, "MONSTER": fx_monster,
           "SCAN": fx_scan, "UFO": fx_ufo, "ROCKET": fx_rocket, "TRAIN": fx_train, "CRAWLER": fx_crawler, "SAW": fx_saw,
           "HELIX": fx_helix, "TSUNAMI": fx_tsunami, "BALL": fx_ball, "WHEEL": fx_wheel, "SEARCH": fx_search,
           "LASER": fx_laser, "BULLETS": fx_bullets, "CRASH": fx_crash, "HOLE": fx_hole, "METEORS": fx_meteors,
           "BELT": fx_belt, "STORM": fx_storm, "TRAFFIC": fx_traffic, "TORNADO": fx_tornado, "MEANDER": fx_meander,
           "LIGHTNING": fx_lightning}
LOCAL_FX = {"FIRE": fx_fire, "MATRIX": fx_matrix, "SPARKS": fx_sparks, "BARS": fx_bars, "EKG": fx_ekg, "DISCO": fx_disco,
            "CHECKER": fx_checker, "ORBIT": fx_orbit, "STACK": fx_stack, "BOUNCE": fx_bounce, "SIREN": fx_siren,
            "PUMP": fx_pump, "CURTAIN": fx_curtain, "SPIRAL": fx_spiral, "PLASMA": fx_plasma, "DOMINO": fx_domino,
            "TWINS": fx_twins, "BUILDUP": fx_buildup, "TEKK": fx_tekk, "MILL": fx_mill, "ZIP": fx_zip,
            "BREATHE": fx_breathe, "HEARTS": fx_heart}
FX_NAMES = tuple(WIDE_FX) + tuple(LOCAL_FX)         # dieselbe Reihenfolge wie im FL Tool


def fx_mix(kind, slot):
    """MIX = alle, MIXWIDE = nur die grossen: jeder kommt einmal dran, dann neu gemischt"""
    names = tuple(WIDE_FX) if kind == "MIXWIDE" else FX_NAMES
    k = slot // len(names)
    order = sorted(range(len(names)), key=lambda i: (fx_rnd(k, i, 77), i))
    return names[order[slot % len(names)]]


def fx_mask(name, t, w, offset):
    """30 LEDs einer nano, die bei Spalte offset im Bild der Breite w sitzt"""
    if name in WIDE_FX:
        lit = WIDE_FX[name](t, w)
    else:
        lit, offset = LOCAL_FX[name](t, WIDTH), 0
    return [bool(lit(led_row(i), led_col(i) + offset)) for i in range(30)]


class World:
    """Laeuft an der Uhr des Rechners statt an eigenen Zaehlern: so sind mehrere nanos (jede mit eigenem Skript)
    ohne Absprache immer an derselben Stelle. Der Takt kommt von FL."""
    cut = 0.5

    def __init__(self, kind):
        self.kind = kind
        self.width, self.offset = WIDTH, 0
        self.base = None            # Takte, die vor dem Zaehler von FL lagen
        self.at = -1.0
        self.light = {}
        self.name = None

    def look(self, port):
        """Aus OnIdle, alle paar Sekunden: wer steht noch neben mir und zeigt dasselbe?"""
        same = [p for p in PORTS if SHOWS.get(p, CHASE) == self.kind and (p == port or team.read(p) is not None)]
        if FX_SWAP:
            same.reverse()
        if port in same:
            self.width = len(same) * (WIDTH + FX_GAP) - FX_GAP
            self.offset = same.index(port) * (WIDTH + FX_GAP)
        else:
            self.width, self.offset = WIDTH, 0

    def beats(self):
        """Schlaege seit Mitternacht. Kennt FL den Takt schon, zaehlt die Uhr von FL (faellt genau auf den Schlag),
        die Uhrzeit legt nur fest, der wievielte Takt es ist - das ist auf allen nanos derselbe."""
        clock = engine.clock
        wall = time.time() % 86400.0 * clock.bpm / 60.0
        if not transport_seen:
            return wall
        beats = clock.now()
        if self.base is None:
            self.base = 4 * math.floor((wall - beats) / 4.0 + 0.5)
        return beats + self.base

    def levels(self, seconds, beats):
        now = time.perf_counter()
        if now - self.at < (0.005 if self.kind.startswith("OSTLER") else 0.012):   # 80 Bilder je Sekunde, Ostler 200
            return self.light
        self.at = now
        self.light = self.picture(self.beats())
        return self.light

    def picture(self, t):
        name = self.kind
        if name in FX_MIXES:
            slot = int(t // GAMING_BEATS)
            name = fx_mix(name, slot)
            t -= slot * GAMING_BEATS
            if GAMING_BEATS - t < 0.3:
                self.name = name
                return {}                                   # kurz dunkel vor dem naechsten Effekt
        self.name = name
        lit = fx_mask(name, t * FX_SPEED, self.width, self.offset)
        return {(led_row(i), led_col(i)): 1.0 if lit[i] else 0.0 for i in range(30)}


class Smash(World):
    """CHASE = "ABRISS": die Show spielt den Track mit. Jedes Sample schlaegt an seiner Taste ein, die Kick ueber alle
    nanos. Kick stumm = das Licht stirbt, Kick wieder da = Drop. Steht FL, laeuft die Vorfuehrung."""
    SPARKS = ("hat", "hh", "shaker", "ride", "cymbal", "crash", "perc", "tamb", "click")

    def __init__(self, kind):
        World.__init__(self, kind)
        self.live = False
        self.waves = []
        self.on = {}                    # klang der Kanal beim letzten Mal schon?
        self.kicks = {}                 # Kanal: zuhoerende "Taste" ohne LED
        self.dead = self.drop = None
        self.armed = False
        self.look_at = 0.0

    @staticmethod
    def is_kick(name):
        """Kick, kIkK, KIGG, KIK ... so wie Hardtekk-Kicks eben heissen"""
        name = name.lower()
        return any(part in name for part in ("kick", "kik", "kig", "bassdrum", "bass drum")) or "bd" in name.replace("_", " ").split()

    def find_kicks(self):
        """Im FL Tool gewaehlt, sonst alle Kicks, die an einer Taste irgendeiner nano haengen (wer live wechselt, hat mehrere).
        Haengt keine an einer Taste: der erste Kanal, der wie eine Kick heisst"""
        if KICK_NAME and KICK_NAME in rack:
            return [rack.index(KICK_NAME)]
        linked = set(b.channel for b in buttons.values() if b.channel is not None and not b.auto)
        for port in PORTS:
            for cc in SOLO_CC + MUTE_CC + REC_CC:
                event_id = find_link(port, GROUP_CH - 1, cc)
                if event_id is not None and event_id & 0xFFFF == midi.REC_Chan_Mute:
                    linked.add(event_id >> 16)
        named = [i for i, name in enumerate(rack) if self.is_kick(name)]
        return [i for i in named if i in linked] or named[:1]

    def listen(self, position):
        """Aus OnIdle: was klingt gerade neu, ist die Kick stumm?"""
        self.live = position is not None
        if not self.live:
            self.waves, self.on = [], {}
            self.dead = self.drop = None
            self.armed = False
            return
        now, t = time.perf_counter(), self.beats()
        if now >= self.look_at:
            self.look_at = now + 1.0
            read_rack()
            kicks = {}
            for channel in self.find_kicks():
                button = self.kicks.get(channel)
                if button is None:
                    button = Button("S", GROUP_CH, 0, True)
                    button.channel, button.active = channel, True
                button.hits = []
                button.look_up_steps()
                button.track = fl_try(lambda: channels.getTargetFxTrack(channel, True), lambda: channels.getTargetFxTrack(channel))
                kicks[channel] = button
            self.kicks = kicks
        seen = set(self.kicks)
        if self.kicks:
            alive = [c for c, b in self.kicks.items() if not channel_muted(c) and not (b.track and track_muted(b.track))]
            if not alive and self.dead is None:
                self.dead, self.drop, self.armed = t, None, False
            elif alive and self.dead is not None and not self.armed:
                if t - self.dead < 2:
                    self.dead = None                    # nur gewechselt oder kurz angetippt: kein Drop
                else:
                    self.armed = True                   # Drop genau auf den ersten Schlag der Kick
            struck = [c for c, b in self.kicks.items() if self.hit(c, c in alive and b.sounds(position))]
            if struck and self.armed:
                self.dead, self.drop, self.armed = None, t, False
            elif struck:
                self.waves.append((t, 1, self.place(struck[0]), KICK))
        for button in buttons.values():
            channel = button.channel if button.channel is not None else None if button.track is None else -1 - button.track
            if channel is None or channel in seen or button.row is None:
                continue
            seen.add(channel)
            sound = button.sounds(position) if button.channel is not None else button.active and bool(track_hit(button.track))
            if self.hit(channel, sound):
                name = rack[channel].lower() if 0 <= channel < len(rack) else ""
                self.waves.append((t, button.row, button.column + self.offset, SPARK if any(n in name for n in self.SPARKS) else HIT))
        self.waves = [wave for wave in self.waves if t - wave[0] < 3][-14:]

    def hit(self, key, sound):
        before, self.on[key] = self.on.get(key, False), bool(sound)
        return self.on[key] and not before

    def place(self, kick):
        """Eine nano: von der Taste der Kick aus. Mehrere: aus der Mitte, damit alle dieselbe Welle zeigen"""
        if self.width == WIDTH:
            for button in buttons.values():
                if button.channel == kick and button.column is not None:
                    return button.column
        return (self.width - 1) / 2.0

    def picture(self, t):
        if not self.live:
            return World.picture(self, t)
        lit = fx_smash([(t - at, y, x, kind) for at, y, x, kind in list(self.waves)],
                       None if self.dead is None else t - self.dead, None if self.drop is None else t - self.drop, self.width)
        return {(led_row(i), led_col(i)): 1.0 if lit(led_row(i), led_col(i) + self.offset) else 0.0 for i in range(30)}


def show_over():
    """Laeuft die Lichtshow auch beim Spielen? Abriss immer, der lebt davon"""
    return SAMPLE_SHOW or isinstance(chase, Smash)


def make_chase():
    kind = CHASE
    if SHOWS:
        try:
            kind = SHOWS.get(device.getPortNumber(), CHASE)     # eigene Lichtshow dieser nano?
        except Exception:
            pass                        # beim Laden des Skripts noch kein Port: OnInit holt es nach
    if kind in FX_CODES:
        world = Smash(kind) if kind == "ABRISS" else World(kind)
        try:
            world.look(device.getPortNumber())
        except Exception:
            pass
        return world
    return {"GAMING": Gaming, "TEXT": Banner, "LICHT": Column, "STUDIO": Studio,
            "SEQ": Sequencer, "AUDIO": AudioChase, "BWK": Banner}.get(kind, lambda: None)()


class Ident:
    """Vom FL Tool "Geraet zeigen": alle LEDs dieser nano blinken kurz"""
    cut = 0.5

    def __init__(self):
        self.time = 0.0

    def levels(self, seconds, beats):
        self.time += seconds
        level = 1.0 if self.time % 0.3 < 0.15 else 0.0
        return {(row, column): level for row in range(3) for column in range(WIDTH)}


class Intro:
    """Auffuellen von links, Laufschrift mit INTRO_TEXT, zweimal blitzen.
    Bei "BWK" 4,7 Sekunden, laengerer Text dauert entsprechend laenger."""
    cut = 0.5
    STEP = 0.12     # Sekunden pro Spalte

    def __init__(self):
        self.time = 0.0
        self.done = False
        self.rows = text_rows(INTRO_TEXT)
        self.scroll = (len(self.rows[0]) + 8) * self.STEP

    def levels(self, seconds, beats):
        self.time += seconds
        t = self.time
        if t < 1.4:
            dim = 1 if t < 1.2 else 0
            return {(row, col): clamp(t / 0.9 * (WIDTH + 1) - col) * dim for row, col in CELLS}
        end = 1.4 + self.scroll
        if t < end:
            return text_levels(self.rows, (t - 1.4) / self.STEP)
        self.done = t >= end + 0.8
        return dict.fromkeys(CELLS, 1 - ((t - end) % 0.4) / 0.36)


class LightShow:
    """Lichtshow beim Start (opening) und Beenden von FL. Die LEDs des nanoKONTROL2 kennen nur an/aus -
    jedes "Dimmen" waere schnelles Ein/Aus und flackert. Darum geht hier jede LED einzeln und ruhig
    an bzw. aus, nacheinander in der gewaehlten Reihenfolge - komplett ohne Flackern.
    MITTE: von aussen nach innen (Ende) / von innen nach aussen (Start), trifft sich in der Mitte.
    DIMMEN: als Welle von links nach rechts. FUNKELN: einzeln in zufaelliger Reihenfolge."""
    cut = 0.5
    pwm = False

    def __init__(self, mode, seconds, opening):
        self.mode, self.duration, self.opening = mode, max(1.0, float(seconds)), opening
        self.time = 0.0
        self.done = False
        self.order = {}
        cells = list(CELLS)
        if mode == "DIMMEN":
            ranked = sorted(cells, key=lambda c: (c[1], c[0]))
        elif mode == "FUNKELN":
            ranked = sorted(cells, key=lambda c: (((c[0] * 73856093) ^ (c[1] * 19349663)) & 0xFFFF) % 997)
        else:
            ranked = sorted(cells, key=lambda c: (-self.distance(c), c[1], c[0]))   # aussen zuerst
        count = max(1, len(ranked))
        for rank, cell in enumerate(ranked):
            self.order[cell] = (rank + 0.5) / count          # 0..1: wann diese LED dran ist

    @staticmethod
    def distance(cell):
        row, col = cell
        centre = (WIDTH - 1) / 2.0
        return math.sqrt(((col - centre) / centre) ** 2 + ((row - 1) * 0.3) ** 2)

    def level(self, cell, x):
        """x = 0..1 Fortschritt. Ergebnis 1 (an) oder 0 (aus) - nie dazwischen"""
        u = self.order.get(cell, 1.0)
        if self.opening:
            u = 1.0 - u if self.mode == "MITTE" else u      # Start: Mitte zuerst an
            return 1.0 if x >= u else 0.0
        return 1.0 if x < u else 0.0                       # Ende: in Reihenfolge aus, die Mitte zuletzt

    def levels(self, seconds, beats):
        self.time += seconds
        x = min(self.time / self.duration, 1.0)
        if self.opening:
            self.done = self.time >= self.duration + 0.6       # kurz voll stehen lassen
        else:
            self.done = self.time >= self.duration
        return dict((cell, self.level(cell, x)) for cell in CELLS)


class TvShow(LightShow):
    """Vorschau des alten Fernsehers (beim echten Beenden laeuft play_outro_tv)"""
    def __init__(self):
        LightShow.__init__(self, "TV", 2.4, False)

    def levels(self, seconds, beats):
        self.time += seconds
        t, centre = self.time, LEFT + (WIDTH - LEFT - 1) / 2.0
        self.done = t >= self.duration
        out = {}
        for row, col in CELLS:
            if t < 0.12:
                v = 1.0
            elif t < 0.32:
                v = 1.0 if row == 1 and col >= LEFT else 0.0
            elif t < 0.8:
                half = 3.5 - int((t - 0.32) / 0.12)
                v = 1.0 if row == 1 and col >= LEFT and abs(col - centre) <= half else 0.0
            else:
                v = 1.0 if row == 1 and abs(col - centre) <= 0.5 and t < 2.0 else 0.0
            out[(row, col)] = v
        return out


def preview_show(kind):
    """Lichtshow zum Ansehen (laeuft wie das Intro, solange FL nicht spielt)"""
    kind, _, rest = kind.partition(":")
    if kind == "END":                   # Editor im FL Tool zu: wieder die normale Lichtshow
        return None
    if kind == "OWN":                   # eigener Effekt im Editor: bis END, hoechstens zehn Minuten
        return Studio(600.0)
    if kind == "STILL":                 # ein Bild, an dem gerade gemalt wird
        return Still(rest.split(":")[0])
    if kind == "STUDIO":
        return Studio(8.0)
    if kind == "SEQ":
        return Sequencer(8.0)
    if kind == "OUTRO":
        return TvShow() if OUTRO_MODE == "TV" else LightShow(OUTRO_MODE, OUTRO_SECONDS, False)
    return Intro() if INTRO_MODE == "TEXT" else LightShow(INTRO_MODE, INTRO_SECONDS, True)


class Clock:
    """Durchlaufender Schlagzaehler, rastet sanft auf den Takt von FL ein"""
    def __init__(self):
        self.beats = 0.0
        self.bpm = 120.0
        self.at = time.perf_counter()

    def now(self):
        t = time.perf_counter()
        self.beats += (t - self.at) * self.bpm / 60.0
        self.at = t
        return self.beats

    def sync(self, position):
        self.bpm = tempo() or 120.0
        beats = self.now()
        if position is not None:
            error = (position - beats + 2) % 4 - 2
            self.beats += error * 0.1 if abs(error) < 0.5 else error % 4


class Engine:
    """Einzige Stelle, die waehrend einer Lichtshow LEDs schaltet: legt die klingenden Samples
    (forced) ueber das Bild der Show. Jede LED bekommt pro Bild genau einen Zustand, gesendet wird
    nur, was sich aendert (Button.send). Jede nano hat ihre eigene Engine (eigenes Skript in FL)."""
    ASK = bytes([0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7])   # Standard-Anfrage "Wer bist du?"

    def __init__(self):
        self.lock = _thread.allocate_lock()
        self.clock = Clock()
        self.reset()

    def reset(self):
        self.lost = False       # Geraet antwortet nicht mehr
        self.idle_at = 0.0      # letzter Aufruf aus OnIdle
        self.scene = None       # Intro oder Effekt ueber alle Tasten
        self.forced = ()        # Tasten, die dabei anbleiben (PLAY, RECORD)
        self.faders = ()        # einzelne Tasten mit Modus F, W oder L
        self.frame_at = self.seen_at = self.sent_at = self.last = 0.0
        self.last_beats = self.clock.now()

    def needed(self):
        return self.scene is not None or bool(self.faders)

    def tick(self, now):
        """Naechstes Bild, hoechstens 200 x pro Sekunde"""
        if now < self.frame_at:
            return
        self.frame_at = now + 0.005
        beats = self.clock.now()
        seconds, self.last = min(now - self.last, 0.1), now
        step, self.last_beats = min(max(beats - self.last_beats, 0.0), 0.5), beats
        if self.scene is None:
            for button in self.faders:
                button.fade(beats, now)
            return
        light = self.scene.levels(seconds, step)
        pwm = getattr(self.scene, "pwm", False)
        for button in buttons.values():
            if button.mode == "E":
                button.send(0)
            elif button in self.forced or button.mode == "C":
                button.send(127)            # klingendes Sample hat Vorrang ...
            elif button in self.faders:
                button.fade(beats, now)
            elif pwm:
                button.glimmer(light.get((button.row, button.column), 0), now)
            else:
                lit = light.get((button.row, button.column), 0) > self.scene.cut
                button.send(127 if lit else 0)

    def ask(self, now):
        self.sent_at = now
        device.midiOutSysex(self.ASK)

    def answer(self, data):
        """Antwort des Geraets: naechstes Bild ausgeben und gleich wieder fragen.
        Laeuft im MIDI-Teil von FL, darum hier nichts anderes von FL aufrufen."""
        now = time.perf_counter()
        self.seen_at = now
        if setup.step:
            if self.lock.acquire(False):
                try:
                    setup.answer(data, now)
                finally:
                    self.lock.release()
            return
        if self.lost:                       # wieder angesteckt
            self.lost = False
            setup.start()
            return
        if now - self.idle_at > 0.4:
            return                          # FL haengt oder zeigt einen Dialog: Pause
        if not self.needed() or not SMOOTH:
            return
        if self.lock.acquire(False):
            try:
                if self.needed():
                    self.tick(now)
            finally:
                self.lock.release()
        if now - self.sent_at > 0.0004:     # nie zwei Anfrage-Ketten gleichzeitig
            self.ask(now)

    def wake(self, now):
        """Aus OnIdle: Kette starten oder nach einer Luecke neu anstossen"""
        self.idle_at = now
        if setup.step:                      # erst das Geraet einstellen
            if self.needed():
                self.tick(now)
            setup.ask(now)
            return
        if AUTO_SETUP and self.sent_at - self.seen_at > 3.0 and now - self.sent_at < 1.0:
            self.lost = True                # abgesteckt: danach neu einstellen
        if AUTO_SETUP and now - max(self.seen_at, self.sent_at) > 2.0:
            self.ask(now)                   # nachsehen, ob das Geraet noch da ist
        if self.needed():
            if not SMOOTH or now - self.seen_at > 0.1:
                self.tick(now)
            if SMOOTH and now - max(self.seen_at, self.sent_at) > 0.1:
                self.ask(now)


engine = Engine()


def make_scene():
    """Einstellungen des Geraets, dieselben 339 Byte wie aus dem KORG KONTROL Editor"""
    def control(cc, toggle=0):
        return [1, toggle, cc, 0, 127, 0]       # CC, Momentary/Toggle, Nummer, Aus, An

    data = [GROUP_CH - 1, 0, 1]                 # globaler Kanal, CC Mode, LED External
    for i in range(8):
        data += [16] + control(FADER_CC[i]) + control(KNOB_CC[i])       # 16 = global
        data += control(SOLO_CC[i], 1) + control(MUTE_CC[i], 1) + control(REC_CC[i], 1)
    data += [TRANSPORT_CH - 1]
    for cc in TRACK_CC + [CYCLE_CC] + MARKER_CC + [REW_CC, FF_CC, STOP_CC, PLAY_CC, RECORD_CC]:
        data += control(cc)
    return bytes(data + [127] * 5 + [0] * 16)


def pack(data):
    """7 Byte werden 8 MIDI-Byte, das erste sammelt die obersten Bits"""
    out = bytearray()
    for i in range(0, len(data), 7):
        part = data[i:i + 7]
        out.append(sum((byte >> 7) << bit for bit, byte in enumerate(part)))
        out += bytes(byte & 127 for byte in part)
    return bytes(out)


def unpack(data):
    out = bytearray()
    for i in range(0, len(data), 8):
        for bit, byte in enumerate(data[i + 1:i + 8]):
            out.append(byte | ((data[i] >> bit & 1) << 7))
    return bytes(out)


def old_layout(scene):
    """Welche Nummern hatten Tasten und Regler im Geraet, bevor es eingestellt wurde?"""
    if len(scene) < 318 or scene[1] != 0:
        return {}                               # DAW-Modus (Cubase, Live ...): keine CC-Nummern
    result = {}

    def take(at, channel, new):
        channel = scene[0] if channel == 16 else channel
        if scene[at] == 1 and channel < 16 and scene[at + 2] < 128 and (channel, scene[at + 2]) != new:
            result[new] = (channel, scene[at + 2])

    for i in range(8):
        base = 3 + i * 31
        for k, ccs in enumerate((FADER_CC, KNOB_CC, SOLO_CC, MUTE_CC, REC_CC)):
            take(base + 1 + k * 6, scene[base], (GROUP_CH - 1, ccs[i]))
    for k, cc in enumerate(TRACK_CC + [CYCLE_CC] + MARKER_CC + [REW_CC, FF_CC, STOP_CC, PLAY_CC, RECORD_CC]):
        take(252 + k * 6, scene[251], (TRANSPORT_CH - 1, cc))
    return result


class Setup:
    """Stellt das Geraet ein: erkennen, auslesen, bei Abweichung senden, nachpruefen.
    Schreibt nur in den Arbeitsspeicher des Geraets, nie in den festen Speicher."""
    MODEL = bytes([0x42, 0x13, 0x01])           # KORG nanoKONTROL2
    USED = 319                                  # danach nur noch Fuellbytes
    TRIES = 4

    def __init__(self):
        self.scene = make_scene()
        self.found = None                       # gerade ausgelesene fruehere Belegung (sichert OnIdle)
        self.result = ""                        # "ok" oder was nicht ging (fuer die Diagnose im FL Tool)
        self.start()

    def start(self):
        self.step = "id" if AUTO_SETUP else ""  # "" = fertig
        self.tries = 0
        self.sends = 0
        self.wait_until = 0.0
        self.header = None

    def ask(self, now):
        """Aus OnIdle: aktuellen Schritt senden, ohne Antwort mehrmals"""
        if now < self.wait_until:
            return
        if self.tries >= self.TRIES:
            if self.step == "read" and not self.sends:
                self.go("send", now)            # Auslesen klappt nicht: direkt senden
                return
            if self.step == "id":
                self.send_blind()               # Eingang stumm oder verschluckt SysEx: trotzdem einstellen
            self.finish("keine Antwort vom Geraet (Schritt %s)" % self.step)
            return
        self.tries += 1
        self.wait_until = now + 0.5
        if self.step == "id":
            device.midiOutSysex(Engine.ASK)
        elif self.step == "read":
            device.midiOutSysex(self.header + bytes([0x1F, 0x10, 0x00, 0xF7]))
        elif self.step == "send":
            self.sends += 1
            device.midiOutSysex(self.header + bytes([0x7F, 0x7F, 0x02, 0x03, 0x05, 0x40])
                                + pack(self.scene) + bytes([0xF7]))

    def send_blind(self):
        """Ohne Antwort ist der Kanal des Geraets unbekannt: auf allen 16 senden (wie das FL Tool)"""
        for channel in range(16):
            self.set_channel(channel)
            device.midiOutSysex(self.header + bytes([0x7F, 0x7F, 0x02, 0x03, 0x05, 0x40]) + pack(self.scene) + bytes([0xF7]))

    def go(self, step, now):
        self.step, self.tries, self.wait_until = step, 0, 0.0
        self.ask(now)

    def finish(self, problem=None):
        global refresh_at
        self.step = ""
        self.result = problem or "ok"
        refresh_at = time.perf_counter() + 0.1  # alle LEDs neu senden
        if problem:
            print("OstlerTekkers NanoKonfig: Geraet nicht eingestellt, " + problem)
        elif self.sends:
            print("OstlerTekkers NanoKonfig: nanoKONTROL2 eingestellt")

    def answer(self, data, now):
        data = bytes(data or b"")
        if self.step == "id" and data[1:2] == b"\x7e" and data[3:5] == b"\x06\x02":
            if data[5:8] != self.MODEL:
                self.finish("das ist kein nanoKONTROL2")
                return
            self.set_channel(data[2])
            self.go("read", now)
        elif data[1:2] != b"\x42" or data[3:7] != b"\x00\x01\x13\x00":
            return
        elif self.step == "read" and data[7:8] == b"\x7f" and data[12:13] == b"\x40":
            now_set = unpack(data[13:-1])
            if now_set[:self.USED] != self.scene[:self.USED] and not self.sends:
                self.found = old_layout(now_set)
            if now_set[:self.USED] == self.scene[:self.USED]:
                self.finish()
            elif self.sends < 3:
                self.go("send", now)
            else:
                self.finish("Einstellungen wurden nicht uebernommen")
        elif self.step == "send" and data[7:9] in (b"\x5f\x23", b"\x5f\x24"):  # angenommen / Fehler
            if data[8] == 0x23:
                self.set_channel(self.scene[0])     # ab jetzt gilt der neue Kanal
            self.go("read", now)

    def set_channel(self, channel):
        self.header = bytes([0xF0, 0x42, 0x40 | (channel & 15), 0x00, 0x01, 0x13, 0x00])


setup = Setup()


class Team:
    """Zwei oder drei nanos: Jede hat in FL ihr eigenes Skript, die voneinander nichts wissen.
    Tasten, Fader und Verknuepfungen sind auf jeder getrennt (jede hat ihren Port). Gemeinsam ist
    die Lichtshow: In der Pause laeuft sie auf allen mit demselben Effekt, auch wenn auf einer noch
    Tasten an sind. Ein Tastendruck zeigt kurz die Tasten dieser nano, dann laeuft die Show weiter.
    Eine kleine Datei je nano gleicht den Zaehler der Shows ab und zeigt dem FL Tool, ob das Skript
    laeuft und das Geraet antwortet (Diagnose)."""
    KEYS_SECONDS = 6.0      # so lange zeigt eine nano in der Pause nach einem Druck ihre Tasten
    ALIVE = 12.0            # so lange gilt eine Datei ohne Lebenszeichen

    def __init__(self):
        self.reset()

    def reset(self):
        self.stamp = 0.0    # Zeitpunkt der letzten Bedienung
        self.keys_until = 0.0
        self.ident_until = 0.0
        self.fresh = True   # seit dem Start noch keine Show begonnen
        self.playing = True # zuletzt lief FL: die naechste Pause beginnt mit einem neuen Effekt
        self.shadow = [0.0, 0.0]
        self.started = time.time()
        self.pauses = 0     # wievielte Lichtshow seit dem Start (gleiche Effekte auf allen nanos)
        self.dirty = True
        self.save_at = 0.0
        self.cache = {}

    @staticmethod
    def path(port, kind="state"):
        return None if config_dir is None else "%s/OstlerTekkers_NanoKonfig.%d.%s" % (config_dir, port, kind)

    @staticmethod
    def others():
        own = device.getPortNumber()
        return [port for port in PORTS if port != own and port not in TWINS.get(own, [])] if own in PORTS else []

    def touched(self):
        self.stamp = time.time()
        self.keys_until = time.perf_counter() + self.KEYS_SECONDS
        self.dirty = True

    def active(self):
        return bool(self.others())

    def keep_show(self, now, visible):
        """Zeigt diese nano gerade ihre Tasten, laeuft die Show unsichtbar weiter - so bleibt sie im Gleichschritt"""
        beats = engine.clock.now()
        last, last_beats = self.shadow
        self.shadow = [now, beats]
        if chase is not None and not visible and now - last < 0.5:
            chase.levels(min(now - last, 0.1), min(max(beats - last_beats, 0.0), 0.5))

    def text(self, alive):
        keys = " ".join("%d-%d" % key for key, button in buttons.items() if button.active)
        return "\n".join(["NANO1", "%.3f" % self.stamp, "%.3f" % alive, "%.3f" % self.started, "%d" % self.pauses,
                          "1" if device.isAssigned() else "0", "?" if setup.step else (setup.result or "ok"),
                          "1" if engine.seen_at else "0", keys, "END"])

    def save(self, alive=None):
        path = self.path(device.getPortNumber())
        if path is None or device.getPortNumber() < 0:
            return
        try:
            with open(path, "w") as handle:
                handle.write(self.text(time.time() if alive is None else alive))
        except Exception:
            pass                                # Ordner schreibgeschuetzt: jede nano laeuft fuer sich

    def read(self, port):
        """(stamp, started, pauses, Tasten) einer anderen, laufenden nano - sonst None"""
        try:
            with open(self.path(port), "r") as handle:
                lines = handle.read().split("\n")
            if len(lines) != 10 or lines[0] != "NANO1" or lines[9] != "END":
                return None                     # wird gerade geschrieben
            if abs(time.time() - float(lines[2])) > self.ALIVE:
                return None
            keys = set(tuple(int(n) for n in key.split("-")) for key in lines[8].split())
            return float(lines[1]), float(lines[3]), int(lines[4]), keys
        except Exception:
            return None

    def join(self):
        """Beim Start: laeuft schon laenger eine andere nano, deren Lichtshow-Zaehler uebernehmen"""
        for port in self.others():
            state = self.read(port)
            if state and time.time() - state[1] > 10.0:
                self.pauses = max(self.pauses, state[2] - (0 if transport.isPlaying() and not SAMPLE_SHOW else 1))

    def idle(self, now):
        if self.dirty or now >= self.save_at:
            self.dirty = False
            self.save_at = now + 4.0
            self.save()

    def next_show(self):
        """Neue Lichtshow: auf allen nanos mit demselben Effekt beginnen"""
        self.pauses += 1
        ShowDice.value = (20261224 + self.pauses * 7919) & 0x7FFFFFFF


team = Team()


def keep_old_layout():
    """Ausgelesene fruehere Belegung sichern: Beim naechsten FL-Start steht sie nicht mehr im Geraet"""
    global own_old_ccs
    found, setup.found = setup.found, None
    if not found or found == own_old_ccs:
        return
    own_old_ccs = found
    try:
        with open(team.path(device.getPortNumber(), "alt"), "w") as handle:
            handle.write("\n".join("%d %d %d %d" % (new + old) for new, old in sorted(found.items())) + "\nEND")
    except Exception:
        pass


def load_old_layout():
    global own_old_ccs
    own_old_ccs = {}
    try:
        with open(team.path(device.getPortNumber(), "alt"), "r") as handle:
            lines = handle.read().split("\n")
        if lines[-1] == "END":
            for line in lines[:-1]:
                a, b, c, d = (int(n) for n in line.split())
                own_old_ccs[(a, b)] = (c, d)
    except Exception:
        pass


def play_outro():
    """Lichtshow beim Beenden von FL (blockiert so lange, wie eingestellt)"""
    if OUTRO_MODE == "TV":
        play_outro_tv()
        return
    show = LightShow(OUTRO_MODE, OUTRO_SECONDS, False)
    group = [b for b in buttons.values() if b.mode != "E" and b.row is not None]
    for b in group:
        b.charge, b.fade_at = 0.0, 0.0
    start = last = time.perf_counter()
    while True:
        now = time.perf_counter()
        light = show.levels(now - last, 0.0)
        last = now
        for b in group:
            b.send(127 if light.get((b.row, b.column), 0) >= 0.5 else 0)
        if show.done or now - start > 31:
            break
        time.sleep(0.01)
    for b in group:
        b.send(0)


def play_outro_tv():
    """Wie ein alter Roehrenfernseher beim Ausschalten (ca. 2 Sekunden):
    kurz hell, das Bild klappt zu einer Linie in der Mitte zusammen, die Linie
    schrumpft zu einem Punkt, und der Punkt glimmt ganz langsam aus."""
    group = [b for b in buttons.values() if b.mode != "E"]
    centre = LEFT + (WIDTH - LEFT - 1) / 2.0           # Mitte der S/M/R-Spalten

    def show(lit):
        for b in group:
            b.send(127 if lit(b) else 0)

    show(lambda b: True)                                # Aufblitzen
    time.sleep(0.12)
    show(lambda b: b.row == 1 and b.column >= LEFT)    # Bild klappt zur Linie zusammen
    time.sleep(0.2)
    for half in (3.5, 2.5, 1.5, 0.5):                   # Linie schrumpft zur Mitte
        show(lambda b, h=half: b.row == 1 and b.column >= LEFT and abs(b.column - centre) <= h)
        time.sleep(0.12)
    # Punkt bleibt ruhig stehen und geht dann aus (kein Flackern)
    show(lambda b: b.row == 1 and b.column >= LEFT and abs(b.column - centre) <= 0.5)
    time.sleep(1.2)
    show(lambda b: False)


# =====================================================================
#  FL-Funktionen fuer alle FL-Versionen (Windows und Mac). Neuere FL-Versionen
#  kennen den globalen Kanal-Index als letzten Parameter, aeltere nicht - dann
#  wird ohne ihn gefragt statt abzubrechen (sonst blinken alle Tasten im selben Beat).
# =====================================================================
def fl_try(*calls):
    for fn in calls:
        try:
            return fn()
        except (TypeError, AttributeError):
            continue
        except Exception:
            return None
    return None


def channel_count():
    count = fl_try(lambda: channels.channelCount(True), lambda: channels.channelCount())
    return count or 0


def grid_bit(channel, step):
    return bool(fl_try(lambda: channels.getGridBitWithLoop(channel, step, True),
                       lambda: channels.getGridBitWithLoop(channel, step),
                       lambda: channels.getGridBit(channel, step, True),
                       lambda: channels.getGridBit(channel, step)))


STEP_CACHE = {}         # Kanal -> (Pattern, Laenge, gueltig bis, Steps)


def read_steps(channel, length):
    """Gesetzte Steps eines Kanals. Lange Patterns werden seltener gelesen: Jeder Step ist eine eigene Frage an FL,
    bei 64 Takten und vielen verknuepften Tasten kaeme FL sonst zweimal je Sekunde ins Stocken."""
    now = time.perf_counter()
    pattern = patterns.patternNumber()
    old = STEP_CACHE.get(channel)
    if old is not None and old[0] == pattern and old[1] == length and now < old[2]:
        return old[3]
    steps = [i for i in range(length) if grid_bit(channel, i)]
    wait = 0.0 if length <= 128 else min(6.0, length / 256.0) + (channel % 8) * 0.12
    STEP_CACHE[channel] = (pattern, length, now + wait, steps)
    return steps


def channel_muted(channel):
    return bool(fl_try(lambda: channels.isChannelMuted(channel, True),
                       lambda: channels.isChannelMuted(channel)))


def mixer_track_of(event_id):
    """Mixer-Insert, auf den eine Verknuepfung zeigt (Mute, Lautstaerke, Pan ...), sonst None"""
    first = getattr(midi, "REC_Plug_First", None)
    if event_id is None or first is None or not first <= event_id <= midi.REC_Plug_Last:
        return None
    count = fl_try(lambda: mixer.trackCount()) or 0
    for track in range(count):
        pid = fl_try(lambda: mixer.getTrackPluginId(track, 0))
        if pid is None:
            continue
        for cand in (pid, pid << 16):
            if midi.REC_Plug_General_First <= event_id - cand <= midi.REC_Mixer_Last:
                return track
    return None


def track_muted(track):
    return bool(fl_try(lambda: mixer.isTrackMuted(track)))


PEAK_HOLD = {}


def track_hit(track):
    """Spielt auf dem Insert gerade ein Schlag? Vergleicht den Pegel mit dem zuletzt
    gehaltenen Hoechstwert - so blinkt die Taste mit jedem Schlag statt dauerhaft zu leuchten."""
    peak = fl_try(lambda: mixer.getTrackPeaks(track, midi.PEAK_LR),
                  lambda: mixer.getTrackPeaks(track, 2),
                  lambda: mixer.getTrackPeaks(track, 0))
    if peak is None:
        return None
    hold = max(PEAK_HOLD.get(track, 0.0) * 0.93, peak)
    PEAK_HOLD[track] = hold
    return peak > 0.02 and peak >= hold * 0.72


def channel_activity(channel):
    """Wie laut der Kanal gerade spielt (0..1) - auch bei Piano-Roll-Noten, Loops und im
    Song-Modus. None = diese FL-Version kann das nicht."""
    return fl_try(lambda: channels.getActivityLevel(channel, True),
                  lambda: channels.getActivityLevel(channel))


def channel_name(channel):
    return str(fl_try(lambda: channels.getChannelName(channel, True), lambda: channels.getChannelName(channel)) or "")


rack = []           # Namen aller Kanaele im Channel Rack (Position = Kanalnummer)


def read_rack():
    global rack
    rack = [clean(channel_name(i)) for i in range(min(channel_count(), 500))]


def control_id(button):
    if button.row is not None and button.toggles:
        return "SMR"[button.row] + str(button.column - LEFT + 1)
    return {CYCLE_CC: "CYCLE", REW_CC: "REW", FF_CC: "FF", STOP_CC: "STOP", PLAY_CC: "PLAY", RECORD_CC: "RECORD"}.get(button.cc)


def manual_channel(control):
    """Zuweisung aus dem FL Tool in DIESEM Projekt: ("M", Kanal) gefunden, ("C", None) mehrere Kanaele
    heissen so, ("X", Name) hier nicht vorhanden, ("0", None) absichtlich ohne Sample, (None, None) keine.
    Gesucht wird nach dem Namen - Kanaele wandern, wenn man das Rack umsortiert."""
    entries, own = None, device.getPortNumber() if MAPS else -1
    for port in [own] + TWINS.get(own, []) if MAPS else ():
        entries = entries or MAPS.get(port, {}).get(control)
    if not entries:
        return None, None
    conflict = False
    for name, index in entries:
        if not name:
            continue
        if 0 <= index < len(rack) and rack[index] == name:
            return "M", index
        same = [i for i, other in enumerate(rack) if other == name]
        if len(same) == 1:
            return "M", same[0]
        conflict = conflict or len(same) > 1
    if conflict:
        return "C", None
    if any(not name for name, index in entries):
        return "0", None
    return "X", entries[0][0]


def clean(text):
    return " ".join(str(text or "").split())[:80]


def describe(event_id):
    """(Art, Nummer, Name, Parameter) einer Verknuepfung - nur, was FL wirklich verraet"""
    param = clean(fl_try(lambda: device.getLinkedParamName(event_id)))
    first = getattr(midi, "REC_Plug_First", 1 << 30)
    channel = event_id >> 16
    if event_id < first and channel < channel_count():
        return "CH", channel, clean(rack[channel] if channel < len(rack) else channel_name(channel)), param
    track = mixer_track_of(event_id)
    if track is not None:
        return "MX", track, clean(fl_try(lambda: mixer.getTrackName(track))), param
    return "P", event_id, param, param


def links_text():
    """Alles, was das FL Tool zur Anzeige braucht. Es wird nur gelesen, nie etwas am Projekt geaendert."""
    read_rack()
    lines = ["LINKS1", "P\t" + clean(fl_try(lambda: general.getProjectTitle()))]
    for i, name in enumerate(rack):
        kind = fl_try(lambda: channels.getChannelType(i, True), lambda: channels.getChannelType(i))
        lines.append("C\t%d\t%s\t%s" % (i, "" if kind is None else kind, clean(name)))
    controls = [(control_id(b), b.status & 0x0F, b.cc, functions.get((b.status, b.cc), "LINK"), b) for b in buttons.values()]
    controls += [("F%d" % (i + 1), GROUP_CH - 1, cc, FN_FADER[i], None) for i, cc in enumerate(FADER_CC)]
    controls += [("K%d" % (i + 1), GROUP_CH - 1, cc, FN_KNOB[i], None) for i, cc in enumerate(KNOB_CC)]
    for control, channel, cc, code, button in controls:
        state, wanted = manual_channel(control)
        event_id = linked_event(channel, cc)
        if state == "M":
            row = (state, "CH", wanted, clean(rack[wanted]), "")
        elif state in ("C", "0"):
            row = (state, "", "", "", "")
        elif code != "LINK":
            number = code.partition(":")[2]
            own = int(number) - 1 if code.startswith("CH") and number.isdigit() else None
            row = ("F", "CH" if own is not None else "FN", own if own is not None else "",
                   clean(rack[own]) if own is not None and own < len(rack) else "", code)
        elif event_id is not None:
            row = ("A",) + describe(event_id)
        elif state == "X":
            row = ("X", "", "", clean(wanted), "")
        elif button is not None and button.auto and button.channel is not None and button.channel < len(rack):
            row = ("G", "CH", button.channel, clean(rack[button.channel]), "")
        else:
            row = ("N", "", "", "", "")
        lines.append("L\t%s\t" % control + "\t".join(str(part) for part in row))
    return "\n".join(lines + ["END"])


class Bridge:
    """Verbindung zur Seite "Samples" im FL Tool. Das Tool schreibt "...live" (Lebenszeichen, Zaehler
    fuer "Neu erkennen" und "Geraet zeigen"), das Skript schreibt "<Port>.links" bei jeder Aenderung und,
    nur solange die Seite offen ist, "<Port>.leds" (welche LEDs gerade an sind)."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.text = None
        self.scan_at = self.look_at = self.leds_at = 0.0
        self.live = False
        self.rescan = self.ident = None
        self.leds = None

    @staticmethod
    def write(kind, text):
        path = team.path(device.getPortNumber(), kind)
        if path is None or device.getPortNumber() < 0:
            return
        try:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(text)
        except Exception:
            pass

    def look(self):
        global ident
        self.live = False
        if config_dir is None:
            return
        try:
            with open(config_dir + "/OstlerTekkers_NanoKonfig.live", "r") as handle:
                lines = handle.read().split("\n")
            if len(lines) < 6 or lines[0] != "LIVE1" or lines[5] != "END":
                self.live = self.leds is not None       # wird gerade geschrieben
                return
            self.live = abs(time.time() - float(lines[1])) < 6.0
            rescan, port, count = int(lines[2]), int(lines[3]), int(lines[4])
        except Exception:
            return
        if self.live and self.rescan is not None and rescan != self.rescan:
            self.text, self.scan_at = None, 0.0
        if self.live and self.ident is not None and count != self.ident and port == device.getPortNumber():
            team.ident_until = time.perf_counter() + 2.4
            ident = Ident()
        self.rescan, self.ident = rescan, count

    def idle(self, now):
        if now >= self.look_at:
            self.look_at = now + 0.5
            self.look()
        if now >= self.scan_at:
            self.scan_at = now + 3.0
            text = links_text()
            if text != self.text:
                self.text = text
                self.write("links", text)
        if self.live and now >= self.leds_at:
            self.leds_at = now + 0.1
            leds = "".join("1" if b.sent else "0" for b in buttons.values())
            if leds != self.leds:
                self.leds = leds
                self.write("leds", leds)
        elif not self.live:
            self.leds = None


class Button:
    def __init__(self, setting, channel, cc, toggles):
        mode, _, division = str(setting).replace(" ", "").partition(":")
        self.mode = mode.upper()
        if self.mode not in ("S", "A", "B", "C", "D", "E", "F", "W", "L", "T"):
            print("OstlerTekkers NanoKonfig: unbekannter Modus '%s' bei CC %d, nehme S" % (setting, cc))
            self.mode = "S"
        self.period, self.lit = self.parse(division or "1/4", cc)
        if self.mode == "D":
            self.lit = min(PULSE_BEATS, self.period / 2)
        self.status = 0xB0 | (channel - 1)
        self.cc = cc
        self.toggles = toggles  # True: Geraet sendet 1 Nachricht pro Druck (Toggle)
        self.active = False
        self.column = None      # Spalte 0-12 im Effekt-Feld
        self.row = None         # Zeile 0-2 (S, M, R)
        self.channel = None     # verknuepfter Kanal im Channel Rack
        self.track = None       # verknuepfter Mixer-Insert
        self.manual = False     # Kanal im FL Tool von Hand zugewiesen
        self.linked = False     # hat in FL eine eigene Verknuepfung
        self.auto = False       # Kanal nur automatisch zugeordnet (Spalte = Kanal)
        self.was_auto = False
        self.glow_until = 0.0   # Aktivitaet: LED kurz nachleuchten lassen
        self.hits = []          # Steps, auf denen er spielt
        self.length = 0         # Laenge des Patterns in Steps
        self.sent = None
        self.charge = 0.0       # Modus F: angesammelte Helligkeit
        self.fade_at = 0.0

    @staticmethod
    def parse(division, cc):
        if division in DIVISIONS:
            return DIVISIONS[division]
        try:
            beats = float(division.replace(",", "."))
            if 0.1 <= beats <= 64:
                return beats, beats / 2
        except ValueError:
            pass
        print("OstlerTekkers NanoKonfig: unbekannte Teilung '%s' bei CC %d, nehme 1/4" % (division, cc))
        return DIVISIONS["1/4"]

    def wants_light(self, position):
        """position = Schlaege seit Taktbeginn, None = Wiedergabe steht"""
        if self.manual and self.mode not in ("C", "E") and position is not None:
            return self.sounds(position)
        if self.mode == "C":
            return True
        if self.mode == "T":
            if self.cc == PLAY_CC and transport.isPlaying():
                return True
            if self.cc == RECORD_CC and transport.isRecording():
                return True
            return self.active and self.channel is not None
        if self.mode == "E" or not self.active:
            return False
        if self.mode == "A":
            return True
        if position is None:
            return STOPPED_LIT and self.mode in ("S", "B") and not self.auto
        if self.mode == "S" and self.track is not None:
            hit = track_hit(self.track)                 # Taste blinkt wie der Ton auf dem Insert
            if hit is not None:
                now = time.perf_counter()
                if hit:
                    self.glow_until = now + 0.06
                return now < self.glow_until
        if self.mode == "S" and self.hits:
            return self.on_hit(position * 4)
        if self.mode == "S" and self.channel is not None:
            level = channel_activity(self.channel)
            if level is not None:                       # spielt der Kanal gerade? (Noten, Loops, Song)
                now = time.perf_counter()
                if level > 0.08:
                    self.glow_until = now + 0.06
                return now < self.glow_until
            if self.auto:
                return False                            # automatisch zugeordnet, aber keine Steps: dunkel statt Einheits-Beat
        return (position + 1e-6) % self.period < self.lit

    def sounds(self, position):
        """Klingt der zugewiesene Kanal gerade? Im Pattern-Modus nach den gesetzten Steps (genau im Takt),
        sonst nach dem Pegel des Kanals (Piano Roll, Loops, Song-Modus)"""
        if self.channel is None or not self.active:
            return False
        if self.hits:
            return self.on_hit(position * 4)
        level = channel_activity(self.channel) or 0.0
        now = time.perf_counter()
        if level > 0.08:
            self.glow_until = now + 0.06
        return now < self.glow_until

    def on_hit(self, step):
        step = (step + 1e-6) % self.length
        last = max([h for h in self.hits if h <= step] or [self.hits[-1] - self.length])
        following = min([h for h in self.hits if h > step] or [self.hits[0] + self.length])
        return step - last < min(2.0, (following - last) / 2.0)

    def look_up(self):
        """Welcher Kanal haengt an der Taste, und wann spielt er?"""
        self.channel, self.hits, self.auto, self.track = None, [], False, None
        self.manual = self.linked = False
        code = functions.get((self.status, self.cc)) if "functions" in globals() else None
        own = fn_channel(code)
        count = channel_count()
        state, wanted = manual_channel(control_id(self))
        if state in ("M", "C") or (state == "0"):           # im FL Tool von Hand festgelegt
            self.linked = linked_event(self.status & 0x0F, self.cc) is not None
            self.manual = state == "M"
            if self.manual:
                self.channel = wanted
                self.look_up_steps()
            return
        insert = fn_insert(code)
        if insert is not None:
            self.track = insert                         # Funktion "Mixer-Spur stumm": LED zeigt den Insert
            return
        if own is not None:
            if own >= count:
                return
            event_id = (own << 16) | midi.REC_Chan_Mute     # wie eine Verknuepfung behandeln
        else:
            event_id = linked_event(self.status & 0x0F, self.cc)
        if (event_id is None and AUTO_CHANNELS and not HAS_LINKS and self.mode == "S" and self.row is not None
                and self.column is not None and self.column >= LEFT and (code or "LINK") == "LINK"):
            column = self.column - LEFT                  # Spalte 1-8 = Kanal 1-8 im Channel Rack
            if column < count:
                event_id, self.auto = (column << 16) | midi.REC_Chan_Mute, True
        if event_id is not None and event_id & 0xFFFF != midi.REC_Chan_Mute:
            self.track = mixer_track_of(event_id)        # z. B. Mute von Insert 16
            return
        if event_id is None:
            return
        if event_id >> 16 >= count:
            return
        self.channel = event_id >> 16
        self.look_up_steps()

    def look_up_steps(self):
        if (self.mode != "S" and not self.manual) or transport.getLoopMode() != 0:
            return
        self.length = patterns.getPatternLength(patterns.patternNumber())
        hits = read_steps(self.channel, self.length)
        if len(hits) * 16 >= self.length:
            self.hits = hits

    def follow_channel(self):
        """LED-Zustand = tatsaechlicher Zustand des Kanals (auch bei Mausklick)"""
        if self.channel is not None:
            self.active = not channel_muted(self.channel)   # automatisch: blinkt, solange der Kanal nicht stumm ist
        elif self.track is not None:
            self.active = not track_muted(self.track)       # echter Zustand des Inserts, nicht nur "gedrueckt"
        elif self.was_auto:
            self.active = False
        self.was_auto = self.channel is not None or self.track is not None     # Verknuepfung faellt weg: Taste wieder aus

    def show(self, position):
        self.send(127 if self.wants_light(position) else 0)

    def fades(self):
        return self.active and not self.manual and self.mode in ("F", "W", "L")

    def send(self, value):
        if value != self.sent:
            device.midiOutMsg(self.status | (self.cc << 8) | (value << 16))
            self.sent = value

    def glimmer(self, level, now=None):
        """Zwischenhelligkeit per sehr schnellem Ein/Aus (Sigma-Delta bei jedem Bild, bis 200 x pro
        Sekunde) - so wirkt die LED gleichmaessig heller oder dunkler statt zu flackern"""
        if level >= 0.97:
            self.charge = 0.0
            self.send(127)
            return
        if level <= 0.04:
            self.charge = 0.0
            self.send(0)
            return
        self.charge += level
        if self.charge >= 1.0:
            self.charge -= 1.0
            self.send(127)
        else:
            self.send(0)

    def fade(self, beats, now):
        turn = beats / FADE_BEATS
        level = 0.5 - 0.5 * math.cos(2 * math.pi * turn)
        if self.mode == "W" or (self.mode == "L" and int(turn) % 2):
            self.send(127 if beats % 1.0 < level else 0)    # Leuchtdauer waechst und schrumpft
        else:
            self.glimmer(level)


def build():
    result = {}
    rows = [(SOLO, SOLO_CC, GROUP_CH, True),
            (MUTE, MUTE_CC, GROUP_CH, True),
            (REC, REC_CC, GROUP_CH, True),
            ([CYCLE, REW, FF, STOP, PLAY, RECORD],
             [CYCLE_CC, REW_CC, FF_CC, STOP_CC, PLAY_CC, RECORD_CC],
             TRANSPORT_CH, False)]
    for row, (settings, ccs, channel, toggles) in enumerate(rows):
        for column, (setting, cc) in enumerate(zip(settings, ccs)):
            button = Button(setting, channel, cc, toggles)
            if toggles:
                button.row, button.column = row, LEFT + column
            else:
                button.row, button.column = TRANSPORT_CELLS[cc]
            result[(button.status, cc)] = button
    return result


buttons = build()
HAS_LINKS = False   # Hat der Nutzer eigene Verknuepfungen? Dann blinken nur verknuepfte Tasten.


def find_links():
    """Automatische Kanaele (Spalte = Kanal) nur, solange keine Taste verknuepft ist -
    sonst blinkten Spalten mit Kanaelen, die gar nicht an ihnen haengen."""
    global HAS_LINKS
    found = False
    for button in buttons.values():
        if button.row is None or button.row > 2 or not button.toggles:
            continue
        code = functions.get((button.status, button.cc)) if "functions" in globals() else None
        if fn_channel(code) is not None or linked_event(button.status & 0x0F, button.cc) is not None:
            found = True
            break
    HAS_LINKS = found
intro = None        # laufendes Intro
ident = None        # "Geraet zeigen" aus dem FL Tool
bridge = Bridge()
chase = make_chase()
transport_seen = False  # lief FL seit dem Laden schon einmal? Dann kennt die Uhr den Takt
world_at = 0.0      # naechstes Nachsehen, welche nanos nebeneinander laufen
refresh_at = None   # einmaliges Nachsenden kurz nach dem Start
look_up_at = 0.0    # naechstes Nachsehen von Verknuepfungen und Steps


def tempo():
    bpm = mixer.getCurrentTempo()
    return bpm / 1000.0 if bpm > 1000 else bpm      # FL liefert BPM * 1000


def current_position():
    """Abspielposition in Schlaegen, None = Wiedergabe steht"""
    if not transport.isPlaying():
        return None
    ticks = transport.getSongPos(midi.SONGLENGTH_ABSTICKS)
    return ticks / float(general.getRecPPQ()) + LED_EARLY_MS / 60000.0 * tempo()


def pick_scene(position):
    """Was laeuft ueber alle Tasten? None = jede Taste zeigt sich selbst"""
    global intro
    if intro is not None:
        if position is None and not intro.done:
            return intro
        intro = None
    if chase is None or (position is None and not CHASE_WHEN_STOPPED):
        return None
    if position is not None and show_over():
        return chase                            # beim Spielen: Show laeuft, Samples leuchten darueber
    if position is not None and not CHASE_WHEN_PLAYING:
        return None
    if position is None and (show_over() or team.active()):      # Pause / Stop = Lichtshow auf allen nanos
        return None if time.perf_counter() < team.keys_until and any(b.active for b in buttons.values()) else chase
    for button in buttons.values():
        if button.auto:
            continue                    # automatisch zugeordnete Tasten halten das Lauflicht nicht an
        if button.active and (button.mode != "T" or button.channel is not None):
            return None
    return chase


def render():
    if not device.isAssigned():
        return
    global render_errors, render_error_at
    if engine.lock.acquire(True, 0.02):
        try:
            update_buttons()
        except Exception as error:              # z. B. waehrend FL ein Projekt laedt: naechstes Mal, statt das Protokoll zu fluten
            render_errors += 1
            now = time.perf_counter()
            if now >= render_error_at:
                render_error_at = now + 10.0
                print("OstlerTekkers NanoKonfig: LEDs zeichnen ging nicht (%s: %s)" % (type(error).__name__, error))
        finally:
            engine.lock.release()


render_errors = 0
render_error_at = 0.0


def update_buttons():
    global look_up_at, chase, transport_seen, world_at
    now = time.perf_counter()
    if now >= world_at and isinstance(chase, World):
        world_at = now + 2.0
        chase.look(device.getPortNumber())
    if now >= look_up_at:
        look_up_at = now + 0.5
        if MAPS:
            read_rack()
        find_links()
        for button in buttons.values():
            button.look_up()
    position = current_position()
    engine.clock.sync(position)
    if position is not None:
        transport_seen = True
    for button in buttons.values():
        button.follow_channel()
    scene = pick_scene(position)
    if isinstance(chase, Smash):
        chase.listen(position)
    if intro is None and chase is not None and (show_over() or (position is None and CHASE_WHEN_STOPPED and team.active())):
        if team.fresh or (position is None and team.playing):   # Pause beginnt: auf allen nanos derselbe neue Effekt
            team.fresh, team.playing = False, position is not None
            team.next_show()
            chase = make_chase()
            scene = chase if scene is not None else None
        team.keep_show(now, scene is not None)
    elif scene is not None and scene is chase and scene is not engine.scene:
        team.next_show()
        scene = chase = make_chase()        # nach jeder Pause ein neuer Effekt
    if position is not None:
        team.playing = True
    if now < team.ident_until and ident is not None:
        scene = ident
    if scene is not engine.scene:
        engine.frame_at = 0.0
    engine.scene = scene
    if scene is ident and scene is not None:
        engine.faders = engine.forced = ()
    elif scene is not None and show_over() and position is not None:
        # Rangfolge je LED: 1. klingendes Sample / Beat-Blinken der Taste, 2. Fade der Taste, 3. Lichtshow
        engine.faders = [b for b in buttons.values() if b.fades()]
        engine.forced = [b for b in buttons.values() if b not in engine.faders and b.wants_light(position)]
    elif scene is not None:
        engine.faders = ()
        engine.forced = [b for b in buttons.values() if b.mode == "T" and b.wants_light(position)]
    else:
        engine.faders = [b for b in buttons.values() if b.fades()]
        for button in buttons.values():
            if button not in engine.faders:
                button.show(position)
    engine.wake(now)


def OnInit():
    global refresh_at, look_up_at, intro
    ShowDice.reset()
    engine.reset()
    setup.start()
    load_old_layout()
    team.reset()
    team.join()
    bridge.reset()
    globals()["chase"] = make_chase()   # jetzt steht der Port fest (eigene Lichtshow je nano)
    if not INTRO:
        intro = None
    elif INTRO_MODE == "TEXT":
        intro = Intro()
    else:
        intro = LightShow(INTRO_MODE, INTRO_SECONDS, True)
    look_up_at = 0.0
    refresh_at = time.perf_counter() + 1.0
    for button in buttons.values():
        button.active = False
        button.sent = None
    if not device.isAssigned():
        print("OstlerTekkers NanoKonfig: Kein MIDI-Ausgang! In den MIDI-Einstellungen beim "
              "nanoKONTROL2 unter Output dieselbe Portnummer wie unter Input setzen.")
    render()


def OnDeInit():
    team.save(0.0)                      # abgemeldet
    engine.scene, engine.faders = None, ()
    if device.isAssigned():
        if OUTRO:
            play_outro()
        for button in buttons.values():
            device.midiOutMsg(button.status | (button.cc << 8))


def OnMidiIn(event):
    if event.status == 0xF0:
        event.handled = True        # Antwort auf unsere Anfrage, nichts fuer FL
        engine.answer(getattr(event, 'sysex', None))


def find_link(port, channel, cc):
    event_id = device.findEventID(midi.EncodeRemoteControlID(port, channel, cc), 0)
    # FL 2026 meldet "nicht verknuepft" als 0xFFFFFFFF, laut Doku 0x7FFFFFFF
    return None if event_id & 0x7FFFFFFF == 0x7FFFFFFF else event_id


def linked_event(channel, cc):
    """Verknuepfung einer Taste auf DIESER nano: erst die mit ihrem Port, dann die mit dem Port,
    den dieselbe nano in einer anderen FL-Version hat (Projekt dort gespeichert), dann alte ohne Port"""
    own = device.getPortNumber()
    twins = TWINS.get(own, [])
    event_id = find_link(own, channel, cc)
    for port in twins:
        if event_id is None:
            event_id = find_link(port, channel, cc)
    for old in [cc] + OLD_CCS.get((channel, cc), []):
        if event_id is None:
            event_id = find_link(-1, channel, old)
    # zuletzt: Verknuepfungen aus der Zeit vor der NanoKonfig (andere Nummern im Geraet)
    if event_id is None and AUTO_SETUP:
        ports = [own] + twins + [-1]
        layouts = [own_old_ccs] if own_old_ccs else [FACTORY_CCS]
        for layout in layouts:
            old = layout.get((channel, cc))
            for port in ports:
                if event_id is None and old is not None:
                    event_id = find_link(port, old[0], old[1])
    return event_id


def follow_old_link(event):
    """FL merkt sich bei jeder Verknuepfung die Portnummer. Solche aus der Zeit ohne Port
    (Input "---"), aus einer FL-Version mit anderem Port oder vor der NanoKonfig fuehrt FL hier nicht aus, darum hier nachholen.
    Gibt es eine neue Verknuepfung, gilt nur die, und FL erledigt sie selbst."""
    if event.status & 0xF0 != 0xB0:
        return
    if not event.pmeFlags & midi.PME_System_Safe:
        return                      # Dialog offen, z.B. "Link to controller"
    port = device.getPortNumber()
    channel = event.status & 0x0F
    if port < 0 or find_link(port, channel, event.data1) is not None:
        return
    event_id = linked_event(channel, event.data1)
    if event_id is not None:
        value = int(round(event.data2 / 127.0 * midi.FromMIDI_Max))
        general.processRECEvent(event_id, value, midi.REC_MIDIController)


# =====================================================================
#  Eigene Funktionen der Tasten (ohne "Link to controller")
# =====================================================================
def build_functions():
    result = {}
    group = 0xB0 | (GROUP_CH - 1)
    for codes, ccs in ((FN_SOLO, SOLO_CC), (FN_MUTE, MUTE_CC), (FN_REC, REC_CC)):
        for code, cc in zip(codes, ccs):
            result[(group, cc)] = code
    trans = 0xB0 | (TRANSPORT_CH - 1)
    for code, cc in ((FN_CYCLE, CYCLE_CC), (FN_REW, REW_CC), (FN_FF, FF_CC), (FN_STOP, STOP_CC),
                     (FN_PLAY, PLAY_CC), (FN_RECORD, RECORD_CC), (FN_TRACK_L, TRACK_CC[0]),
                     (FN_TRACK_R, TRACK_CC[1]), (FN_SET, MARKER_CC[0]), (FN_MARKER_L, MARKER_CC[1]),
                     (FN_MARKER_R, MARKER_CC[2])):
        result[(trans, cc)] = code
    if PATTERN_MODE:                                    # Pattern-Modus: TRACK < > = Pattern - / +
        result[(trans, TRACK_CC[0])] = "PAT-"
        result[(trans, TRACK_CC[1])] = "PAT+"
    return result


def fn_channel(code):
    """Kanal (0-basiert), wenn die Taste einen Kanal steuert - fuer die LED"""
    kind, _, number = (code or "").partition(":")
    if kind in ("CHMUTE", "CHSOLO") and number.isdigit():
        return int(number) - 1
    return None


def fn_insert(code):
    """Mixer-Spur, wenn die Taste sie stumm schaltet - fuer die LED (auf allen nanos gleich)"""
    kind, _, number = (code or "").partition(":")
    return int(number) if kind == "MXMUTE" and number.isdigit() else None


def call(fn, *args):
    """Neue FL-Versionen kennen den globalen Kanal-Index, alte nicht"""
    try:
        if fn is channels.muteChannel:
            return fn(*args, -1, True)                  # (Kanal, Wert, globaler Index)
        if fn is channels.soloChannel:
            return fn(*args, True)                      # (Kanal, globaler Index) - hat keinen Wert dazwischen
        return fn(*args)
    except TypeError:
        return fn(*args)


def jump_pattern(step):
    count = patterns.patternCount()
    if count < 1:
        return
    current = patterns.patternNumber()
    target = current
    for _ in range(count):                              # leere Patterns ueberspringen
        target = (target - 1 + step) % count + 1
        try:
            if not patterns.isPatternDefault(target):
                break
        except Exception:
            break
    if target != current:
        patterns.jumpToPattern(target)


def run_function(code):
    kind, _, number = code.partition(":")
    n = int(number) if number.isdigit() else None
    if kind == "CHMUTE" and n and n - 1 < channel_count():
        call(channels.muteChannel, n - 1)
    elif kind == "CHSOLO" and n and n - 1 < channel_count():
        call(channels.soloChannel, n - 1)
    elif kind == "MXMUTE" and n is not None:
        mixer.muteTrack(n)
    elif kind == "MXSOLO" and n is not None:
        mixer.soloTrack(n)
    elif kind == "PLAY":
        transport.start()
    elif kind == "STOP":
        transport.stop()
    elif kind == "REC":
        transport.record()
    elif kind == "LOOPMODE":
        transport.setLoopMode()
    elif kind == "METRO":
        transport.globalTransport(midi.FPT_Metronome, 1)
    elif kind == "PAT+":
        jump_pattern(1)
    elif kind == "PAT-":
        jump_pattern(-1)
    elif kind == "TOSTART":
        transport.setSongPos(0)
    elif kind == "UNDO":
        general.undoUp()


functions = build_functions()


def run_cc_function(code, value):
    """Fader/Drehregler (0..127) auf Mixer- oder Kanal-Lautstaerke/-Panorama"""
    kind, _, number = code.partition(":")
    if not number.isdigit():
        return False
    n = int(number)
    if n < 1 and kind in ("CHVOL", "CHPAN"):
        return False
    v = max(0.0, min(1.0, value / 127.0))
    if kind == "MXVOL":
        fl_try(lambda: mixer.setTrackVolume(n, v * 1.0))
    elif kind == "MXPAN":
        fl_try(lambda: mixer.setTrackPan(n, v * 2.0 - 1.0))
    elif kind == "CHVOL" and n - 1 < channel_count():
        fl_try(lambda: channels.setChannelVolume(n - 1, v, True), lambda: channels.setChannelVolume(n - 1, v))
    elif kind == "CHPAN" and n - 1 < channel_count():
        fl_try(lambda: channels.setChannelPan(n - 1, v * 2.0 - 1.0, True), lambda: channels.setChannelPan(n - 1, v * 2.0 - 1.0))
    else:
        return False
    return True


def cc_function(event):
    """Code fuer einen Fader/Drehregler oder None (= normal an FL / Link to controller)"""
    if event.status != 0xB0 | (GROUP_CH - 1):
        return None
    for codes, ccs in ((FN_FADER, FADER_CC), (FN_KNOB, KNOB_CC)):
        if event.data1 in ccs:
            code = codes[ccs.index(event.data1)]
            return None if code == "LINK" else code
    return None


def OnMidiMsg(event):
    cc_code = cc_function(event)
    if cc_code is not None:
        try:
            run_cc_function(cc_code, event.data2)
        except Exception as error:
            print("OstlerTekkers NanoKonfig: Regler %s ging nicht (%s)" % (cc_code, error))
        event.handled = True
        return
    global intro
    code = functions.get((event.status, event.data1), "LINK")
    if code != "LINK":
        button = buttons.get((event.status, event.data1))
        toggles = button is not None and button.toggles
        if toggles or event.data2 > 0:                  # Toggle: jede Nachricht = ein Druck
            try:
                run_function(code)
            except Exception as error:
                print("OstlerTekkers NanoKonfig: Funktion %s ging nicht (%s)" % (code, error))
        event.handled = True                            # FL soll die Taste nicht zusaetzlich verarbeiten
        if button is not None:
            intro = None
            press(button, event)
        render()
        return
    button = buttons.get((event.status, event.data1))
    if button is not None:
        intro = None
        press(button, event)
    elif event.status == 0xB0 | (GROUP_CH - 1):
        eye = getattr(engine.scene, "effect", None)
        for ccs in (FADER_CC, KNOB_CC):
            if isinstance(eye, Eye) and event.data1 in ccs:
                eye.watch(ccs.index(event.data1))
    follow_old_link(event)
    if button is not None and button.manual and not button.linked and (button.toggles or event.data2 > 0):
        call(channels.muteChannel, button.channel)      # im FL Tool zugewiesen, in FL nicht verknuepft: Kanal an/aus
        event.handled = True
    if button is not None:
        render()        # Taste: LED sofort. Fader/Drehregler aendern keine LED - die zeichnet OnIdle,
                        # so wartet FL bei schnellen Fader-Fahrten nie auf die LED-Sperre (keine Verzoegerung)


def press(button, event):
    button.look_up()
    button.follow_channel()
    if button.toggles:
        # Toggle-Taste: genau eine Nachricht pro Druck, beim Loslassen keine.
        button.active = not button.active
        value = 127 if button.active else 0
        if event.data2 != value:    # nur wenn Geraet und Skript auseinanderliegen
            event.data2 = value
    elif event.data2 > 0:           # Transport: nur der Druck zaehlt
        button.active = not button.active
    team.touched()


def OnUpdateBeatIndicator(value):
    render()


reload_check_at = 0.0


def OnIdle():
    global refresh_at, reload_check_at
    now = time.perf_counter()
    if now >= reload_check_at:                          # einmal pro Sekunde: neue Einstellungen?
        reload_check_at = now + (0.15 if isinstance(intro, (Studio, Still)) else 1.0)     # im Editor sofort
        try:
            reload_if_changed()
        except Exception as error:
            print("OstlerTekkers NanoKonfig: Nachladen fehlgeschlagen (%s)" % error)
    if setup.found is not None:
        keep_old_layout()
    team.idle(now)
    try:
        bridge.idle(now)
    except Exception as error:
        bridge.scan_at = now + 30.0
        print("OstlerTekkers NanoKonfig: Verknuepfungen lesen ging nicht (%s)" % error)
    if refresh_at is not None and time.perf_counter() >= refresh_at:
        refresh_at = None
        for button in buttons.values():
            button.sent = None
    render()
