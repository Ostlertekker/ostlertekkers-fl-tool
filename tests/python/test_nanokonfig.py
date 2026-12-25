"""Automatische Tests fuer das FL-Skript "OstlerTekkers NanoKonfig".
FL Studio wird durch kleine Nachbildungen (stubs/) ersetzt. Start: python3 tests/python/test_nanokonfig.py
"""
import importlib, os, shutil, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "Resources", "device_OstlerTekkers_NanoKonfig.py")
sys.path.insert(0, os.path.join(HERE, "stubs"))
sys.path.insert(0, HERE)
import write_cfg
os.environ["HOME"] = tempfile.mkdtemp()      # keine echten Einstellungen des Rechners lesen
os.environ["USERPROFILE"] = os.environ["HOME"]

class E:
    def __init__(s, st, d1, d2): s.status, s.data1, s.data2, s.handled, s.pmeFlags = st, d1, d2, False, 0

class NanoKonfigTests(unittest.TestCase):
    def load(self, settings):
        self.dir = tempfile.mkdtemp()
        shutil.copy(SCRIPT, self.dir)
        if settings is not None:
            write_cfg.write(os.path.join(self.dir, "OstlerTekkers_NanoKonfig.cfg"), settings)
        sys.path.insert(0, self.dir)
        for name in ("device_OstlerTekkers_NanoKonfig", "channels", "mixer", "transport", "patterns"):
            sys.modules.pop(name, None)
        m = importlib.import_module("device_OstlerTekkers_NanoKonfig")
        sys.path.remove(self.dir)
        return m

    def tearDown(self):
        shutil.rmtree(getattr(self, "dir", ""), ignore_errors=True)

    def test_two_nanos_same_show(self):
        """Zwei nanoKONTROL2 = zwei Skript-Instanzen: gleiche Effekt-Reihenfolge der Lichtshow (Gaming)"""
        import time
        a = self.load(None)
        time.sleep(0.05)                       # zweites Geraet startet etwas spaeter
        b = self.load(None)
        self.assertIsNot(a, b)
        seqs = []
        for m in (a, b):
            m.ShowDice.reset()
            g = m.Gaming()
            names = []
            for _ in range(12):
                g.next_effect()
                names.append(type(g.effect).__name__)
            seqs.append(names)
        self.assertEqual(seqs[0], seqs[1])
        self.assertGreater(len(set(seqs[0])), 2, "trotzdem abwechslungsreich")

    def test_two_nanos_share_links(self):
        """Zwei nanos auf Port 1 und 2: Verknuepfungen der einen gelten auch auf der anderen"""
        import channels, device, general, midi
        old = (device.getPortNumber, device.findEventID)
        old_rec = getattr(general, "processRECEvent", None)
        try:
            for cfg_ports, shared in (("1,2", True), (None, False), ("1,3", False)):
                m = self.load([("PORTS", cfg_ports)] if cfg_ports else [("CHASE", "TEXT")])
                import channels
                fader, snare = m.FADER_CC[0], m.SOLO_CC[6]
                ch = m.GROUP_CH - 1
                mute = (1 << 16) | midi.REC_Chan_Mute
                links = {(1, ch, fader): 777, (1, ch, snare): mute, (7, ch, m.FADER_CC[1]): 999}   # Port 7 = fremder Controller
                midi.EncodeRemoteControlID = lambda p, c, cc: (p, c, cc)
                device.findEventID = lambda code, f: links.get(code, 0xFFFFFFFF)
                device.getPortNumber = lambda: 2                     # dieses Skript laeuft auf der zweiten nano
                calls = []
                general.processRECEvent = lambda e, v, f: calls.append((e, v))
                m.OnInit()
                def move(cc, value):
                    ev = E(0xB0 | ch, cc, value); ev.pmeFlags = midi.PME_System_Safe
                    m.OnMidiMsg(ev)
                move(fader, 127)
                self.assertEqual(calls, [(777, midi.FromMIDI_Max)] if shared else [], "Fader 1, PORTS=%s" % cfg_ports)
                self.assertEqual(m.linked_event(ch, snare), mute if shared else None, "LED-Taste folgt derselben Verknuepfung")
                del calls[:]
                move(m.FADER_CC[1], 64)
                self.assertEqual(calls, [], "Verknuepfungen fremder Controller bleiben unberuehrt")
                links[(2, ch, fader)] = 555                          # eigene Verknuepfung auf Port 2 geht vor (macht FL selbst)
                self.assertEqual(m.linked_event(ch, fader), 555)
                move(fader, 10)
                self.assertEqual(calls, [])
        finally:
            device.getPortNumber, device.findEventID = old
            if old_rec is not None: general.processRECEvent = old_rec

    def two(self, ports="1,2"):
        """Zwei Instanzen im selben Ordner, jede mit eigenem device-Modul (eigener Port, eigener Ausgang)"""
        import types, device
        a = self.load([("PORTS", ports), ("INTRO", "false"), ("AUTO_CHANNELS", "false")] if ports else [("INTRO", "false"), ("AUTO_CHANNELS", "false")])
        sys.modules.pop(a.__name__)
        sys.path.insert(0, self.dir)
        b = importlib.import_module(a.__name__)
        sys.path.remove(self.dir)
        for m, port in ((a, 1), (b, 2)):
            d = types.SimpleNamespace(sent=[], getPortNumber=lambda port=port: port, isAssigned=lambda: True,
                                      findEventID=lambda c, f: 0xFFFFFFFF, midiOutSysex=lambda x: None)
            d.midiOutMsg = d.sent.append
            m.device = d
            m.OnInit()
        return a, b

    def test_two_nanos_same_buttons(self):
        """Taste auf einer nano an: Beat-Blinken auf BEIDEN, Lichtshow haelt auf beiden an - und umgekehrt"""
        a, b = self.two()
        play = [False]
        import transport
        for m in (a, b): m.transport.isPlaying = lambda: play[0]
        def idle():
            for m in (a, b, a, b): m.OnIdle()
        idle()
        self.assertIsNotNone(a.engine.scene); self.assertIsNotNone(b.engine.scene)
        self.assertEqual(type(a.engine.scene).__name__, type(b.engine.scene).__name__)
        for first, second in ((a, b), (b, a)):
            key = (0xB0 | (a.GROUP_CH - 1), a.MUTE_CC[2] if first is a else a.SOLO_CC[4])
            first.OnMidiMsg(E(key[0], key[1], 127)); idle()
            self.assertTrue(first.buttons[key].active and second.buttons[key].active)
            self.assertIsNone(second.engine.scene, "Lichtshow ist auf der anderen nano auch aus")
            self.assertEqual(second.buttons[key].sent, 127)
            second.OnMidiMsg(E(key[0], key[1], 127)); idle()         # auf der ANDEREN wieder ausschalten
            self.assertFalse(first.buttons[key].active or second.buttons[key].active)
            self.assertIsNotNone(first.engine.scene); self.assertIsNotNone(second.engine.scene)
        # nach vielen Pausen beginnt die Lichtshow auf beiden mit demselben Effekt
        for _ in range(6):
            play[0] = True; idle(); play[0] = False; idle()
            if hasattr(a.chase, "next_effect"):
                a.chase.next_effect(); b.chase.next_effect(); b_name = type(b.chase.effect).__name__
                self.assertEqual(type(a.chase.effect).__name__, b_name)
                a.chase.next_effect()                                # eine laeuft weiter als die andere
        self.assertEqual(a.team.pauses, b.team.pauses)

    def test_two_nanos_plugged_later_and_single(self):
        a, b = self.two()
        key = (0xB0 | (a.GROUP_CH - 1), a.SOLO_CC[0])
        a.OnMidiMsg(E(key[0], key[1], 127)); a.OnIdle()
        b.OnInit(); b.OnIdle()                                       # zweite nano neu angesteckt
        self.assertTrue(b.buttons[key].active)
        a.OnDeInit(); b.OnInit(); b.OnIdle()                         # FL neu gestartet: nichts Altes uebernehmen
        self.assertFalse(b.buttons[key].active)
        a, b = self.two(None)                                        # nicht als Gruppe eingetragen: jede fuer sich
        a.OnMidiMsg(E(key[0], key[1], 127)); a.OnIdle(); b.OnIdle()
        self.assertFalse(b.buttons[key].active)

    def test_links_from_before(self):
        """Verknuepfungen aus der Zeit vor der NanoKonfig gelten weiter (Werk und eigener KORG-Editor)"""
        a, b = self.two()
        gch, tch = a.GROUP_CH - 1, a.TRANSPORT_CH - 1
        links = {(1, 0, 0): 11, (-1, 0, 41): 12, (1, 0, 64): 13, (1, 5, 90): 14, (9, 0, 1): 99}
        for m in (a, b):
            m.midi.EncodeRemoteControlID = lambda p, c, cc: (p, c, cc)
            m.device.findEventID = lambda code, f: links.get(code, 0xFFFFFFFF)
        for m in (a, b):
            self.assertEqual(m.linked_event(gch, m.FADER_CC[0]), 11)
            self.assertEqual(m.linked_event(tch, m.PLAY_CC), 12)
            self.assertEqual(m.linked_event(gch, m.REC_CC[0]), 13)
            self.assertIsNone(m.linked_event(gch, m.FADER_CC[1]), "Port 9 gehoert einem anderen Controller")
            links[(2, gch, m.FADER_CC[0])] = 55
            self.assertEqual(b.linked_event(gch, m.FADER_CC[0]), 55, "neue Verknuepfung geht vor")
            del links[(2, gch, m.FADER_CC[0])]
        # eigenes Layout: Fader 3 = Kanal 6, CC 90
        scene = bytearray(a.make_scene())
        at = 3 + 2 * 31
        scene[at] = 5; scene[at + 3] = 90
        self.assertEqual(a.old_layout(bytes(scene))[(gch, a.FADER_CC[2])], (5, 90))
        self.assertEqual(a.old_layout(a.make_scene()), {})
        # ueber den echten Ablauf: Geraet antwortet mit seinem Layout
        a.setup.start(); a.setup.ask(1.0)
        a.setup.answer(bytes([0xF0, 0x7E, 0, 6, 2, 0x42, 0x13, 1, 0, 0, 0xF7]), 1.1)
        self.assertEqual(a.setup.step, "read")
        a.setup.answer(a.setup.header + bytes([0x7F, 0x7F, 2, 3, 5, 0x40]) + a.pack(bytes(scene)) + b"\xf7", 1.2)
        self.assertEqual(a.setup.step, "send")
        a.OnIdle()
        self.assertEqual(a.linked_event(gch, a.FADER_CC[2]), 14)
        a.own_old_ccs = {}; a.OnInit()                               # naechster FL-Start: aus der Datei
        self.assertEqual(a.linked_event(gch, a.FADER_CC[2]), 14)

    def test_mixer_mute_function_led(self):
        a, b = self.two()
        for m in (a, b):
            m.functions[(0xB0 | (m.GROUP_CH - 1), m.SOLO_CC[0])] = "MXMUTE:4"
            btn = m.buttons[(0xB0 | (m.GROUP_CH - 1), m.SOLO_CC[0])]; btn.look_up()
            self.assertEqual(btn.track, 4)

    def test_studio_matches_reference(self):
        """Lichtstudio: Skript rechnet exakt wie die Referenz (gegen die auch das FL Tool geprueft wird)"""
        import json
        m = self.load(None)
        with open(os.path.join(HERE, "..", "data", "studio_masks.json")) as f:
            cases = json.load(f)
        self.assertGreaterEqual(len(cases), 300)
        for c in cases:
            for k, want in enumerate(c["masks"]):
                lit = m.studio_mask(c["fx"], c["leds"], c["rate"], c["dir"], c["frames"], k * 0.0625 + 0.01)
                got = sum(1 << i for i in range(30) if lit[i])
                self.assertEqual(got, want, "%s %s %s Schritt %d" % (c["fx"], c["dir"], c["leds"], k))

    def test_seq_matches_reference(self):
        """Sequencer: Skript rechnet exakt wie die Referenz (gegen die auch das FL Tool geprueft wird)"""
        import json
        m = self.load(None)
        with open(os.path.join(HERE, "..", "data", "seq_masks.json")) as f:
            cases = json.load(f)
        self.assertGreaterEqual(len(cases), 32)
        for c in cases:
            for k, want in enumerate(c["masks"]):
                lit = m.seq_mask(c["steps"], c["rate"], c["length"], c["loop"], k * 0.0625 + 0.01)
                self.assertEqual(sum(1 << i for i in range(30) if lit[i]), want)

    def test_audio_matches_reference(self):
        """Audio-reaktiv: Skript rechnet exakt wie die Referenz (gegen die auch das FL Tool geprueft wird)"""
        import json
        m = self.load(None)
        with open(os.path.join(HERE, "..", "data", "audio_masks.json")) as f:
            data = json.load(f)
        self.assertEqual(len(data["cases"]), 18)
        lit_any = set()
        for c in data["cases"]:
            st = m.AudioState()
            for k, s in enumerate(data["signal"]):
                lit = m.audio_update(st, c["mode"], c["gain"], s["level"], s["bands"], s["dt"])
                got = sum(1 << i for i in range(30) if lit[i])
                self.assertEqual(got, c["masks"][k], "%s %s Schritt %d" % (c["mode"], c["gain"], k))
                if got: lit_any.add(c["mode"])
        self.assertEqual(lit_any, set(m.AUDIO_MODES), "jeder Modus leuchtet irgendwann")

    def test_audio_chase_reads_mixer(self):
        """CHASE=AUDIO liest den Pegel aus dem Mixer und blitzt bei einem Schlag"""
        m = self.load([("CHASE", "AUDIO"), ("AUDIO_MODE", "KICK"), ("AUDIO_TRACK", "3"), ("AUDIO_GAIN", "1")])
        self.assertEqual(m.CHASE, "AUDIO"); self.assertEqual(m.AUDIO_TRACK, 3)
        import mixer
        peaks = {3: 0.0}
        mixer.getTrackPeaks = lambda t, mode=0: peaks.get(t, 0.0)
        c = m.make_chase()
        for _ in range(10): c.levels(0.016, 0.04)
        peaks[3] = 0.9
        lv = c.levels(0.016, 0.04)
        self.assertEqual(sum(1 for v in lv.values() if v > 0), 16, "Kick Flash: S und M leuchten")

    def test_fader_functions(self):
        """FN_FADER/FN_KNOB: Fader stellt Mixer-Lautstaerke ein, LINK laesst FL machen, Unsinn wird verworfen"""
        m = self.load([("FN_FADER", "MXVOL:1,LINK,LINK,LINK,LINK,LINK,LINK,MXVOL:0"), ("FN_KNOB", "MXPAN:1,CHVOL:2,LINK,LINK,LINK,LINK,LINK,LINK")])
        self.assertEqual(m.FN_FADER[0], "MXVOL:1")
        import mixer, channels
        got = {}
        mixer.setTrackVolume = lambda t, v, *a: got.__setitem__(("vol", t), v)
        mixer.setTrackPan = lambda t, v, *a: got.__setitem__(("pan", t), v)
        channels.channelCount = lambda *a: 8
        channels.setChannelVolume = lambda c, v, *a: got.__setitem__(("ch", c), v)
        e = E(0xB1, 72, 127); m.OnMidiMsg(e)
        self.assertTrue(e.handled); self.assertAlmostEqual(got[("vol", 1)], 1.0)
        e = E(0xB1, 74, 0); m.OnMidiMsg(e); self.assertAlmostEqual(got[("vol", 0)], 0.0)
        e = E(0xB1, 16, 0); m.OnMidiMsg(e); self.assertAlmostEqual(got[("pan", 1)], -1.0)
        e = E(0xB1, 17, 127); m.OnMidiMsg(e); self.assertAlmostEqual(got[("ch", 1)], 1.0)
        e = E(0xB1, 73, 50); m.OnMidiMsg(e); self.assertFalse(e.handled, "LINK bleibt bei FL")
        m2 = self.load([("FN_FADER", "MXVOL:1,XX,LINK,LINK,LINK,LINK,LINK,LINK")])
        self.assertEqual(m2.FN_FADER, ["LINK"] * 8, "ungueltige Liste wird ignoriert")

    def test_seq_follows_song_position(self):
        """CHASE=SEQ: beim Spielen zaehlt die echte Song-Position, nicht die eigene Uhr"""
        steps = ["0" * 30] * 16
        steps[0] = "1" + "0" * 29
        steps[5] = "0" * 7 + "1" + "0" * 22
        m = self.load([("CHASE", "SEQ"), ("SEQ_STEPS", "/".join(steps)), ("SEQ_RATE", "0.25"), ("SEQ_LEN", "16"),
                       ("SEQ_LOOP", "false"), ("LED_EARLY_MS", "0")])
        self.assertEqual((m.CHASE, m.SEQ_LEN, m.SEQ_LOOP, m.SEQ_STEPS[5][7]), ("SEQ", 16, False, "1"))
        seq = m.make_chase()
        self.assertIsInstance(seq, m.Sequencer)
        import transport, general, midi
        transport.isPlaying = lambda: True
        general.getRecPPQ = lambda: 96
        transport.getSongPos = lambda mode=None: int(96 * 1.25 + 1)          # Schlag 1,25 = Schritt 5
        lv = seq.levels(0.01, 0.01)
        self.assertEqual([c for c, v in lv.items() if v], [(0, 12)], "Schritt 6 (Index 5): S8")
        transport.getSongPos = lambda mode=None: int(96 * 4.5)               # nach dem ersten Durchlauf
        self.assertEqual([c for c, v in seq.levels(0.01, 0.01).items() if v], [], "ohne Schleife: aus")
        transport.isPlaying = lambda: False
        pv = m.preview_show("SEQ")
        for _ in range(100):
            pv.levels(0.1, 0.1)
        self.assertTrue(pv.done)

    def test_seq_rejects_bad_steps(self):
        m = self.load([("SEQ_STEPS", "/".join(["1" * 30] * 15)), ("SEQ_LEN", "99")])
        self.assertEqual(m.SEQ_STEPS, ["0" * 30] * 16)
        self.assertEqual(m.SEQ_LEN, 16)

    def test_studio_from_tool_config(self):
        """CHASE=STUDIO mit Einstellungen aus dem Tool: Lauflicht laeuft, Vorschau endet von selbst"""
        m = self.load([("CHASE", "STUDIO"), ("STUDIO_FX", "RUN"), ("STUDIO_DIR", "RL"), ("STUDIO_RATE", "0.5"),
                       ("STUDIO_LEDS", "1" * 8 + "0" * 22), ("STUDIO_FRAMES", "1" * 30 + "/" + "0" * 30)])
        self.assertEqual((m.CHASE, m.STUDIO_FX, m.STUDIO_DIR, m.STUDIO_RATE), ("STUDIO", "RUN", "RL", 0.5))
        self.assertEqual(len(m.STUDIO_FRAMES), 2)
        ch = m.make_chase()
        self.assertIsInstance(ch, m.Studio)
        lv = ch.levels(0.01, 0.0)
        self.assertEqual([c for c, v in lv.items() if v], [(0, 12)], "RL beginnt rechts bei S8")
        lv = ch.levels(0.01, 0.5)
        self.assertEqual([c for c, v in lv.items() if v], [(0, 11)])
        pv = m.preview_show("STUDIO")
        for _ in range(100):
            pv.levels(0.1, 0.1)
        self.assertTrue(pv.done, "Vorschau endet nach 8 Sekunden")

    def test_studio_rejects_bad_values(self):
        m = self.load([("STUDIO_FX", "LASER"), ("STUDIO_LEDS", "12" * 15), ("STUDIO_DIR", "UP"), ("STUDIO_FRAMES", "111")])
        self.assertEqual((m.STUDIO_FX, m.STUDIO_LEDS, m.STUDIO_DIR, m.STUDIO_FRAMES), ("RUN", "1" * 30, "LR", []))

    def test_functions_from_tool(self):
        m = self.load([("FN_SOLO", "CHMUTE:1,CHSOLO:2,MXMUTE:0,MXSOLO:5,PLAY,STOP,REC,NONE"),
                       ("FN_PLAY", "METRO"), ("PATTERN_MODE", "true")])
        self.assertTrue(m.PATTERN_MODE)
        G = 0xB0 | (m.GROUP_CH - 1)
        m.OnInit()
        for cc in m.SOLO_CC:
            e = E(G, cc, 127); m.OnMidiMsg(e); self.assertTrue(e.handled)
        import channels, mixer, transport
        self.assertTrue(channels.calls, "Kanal-Funktionen muessen ausgeloest werden")
        self.assertTrue(mixer.calls, "Mixer-Funktionen muessen ausgeloest werden")
        self.assertTrue(transport.calls, "Transport-Funktionen muessen ausgeloest werden")
        m.OnDeInit()

    def test_invalid_config_value_is_ignored(self):
        m = self.load([("FN_REC", "EVIL,LINK,LINK,LINK,LINK,LINK,LINK,LINK")])
        self.assertNotIn("EVIL", m.FN_REC)

    def test_tampered_signature_falls_back(self):
        m_default = self.load(None)
        default = list(m_default.FN_SOLO)
        self.tearDown()
        path = None
        m = self.load([("FN_SOLO", "PLAY,PLAY,PLAY,PLAY,PLAY,PLAY,PLAY,PLAY")])
        self.assertIn("PLAY", m.FN_SOLO)
        self.tearDown()
        self.dir = tempfile.mkdtemp()
        cfg = os.path.join(self.dir, "OstlerTekkers_NanoKonfig.cfg")
        write_cfg.write(cfg, [("FN_SOLO", "PLAY,PLAY,PLAY,PLAY,PLAY,PLAY,PLAY,PLAY")])
        text = open(cfg, encoding="utf-8").read().replace("FN_SOLO=PLAY", "FN_SOLO=STOP", 1)
        open(cfg, "w", encoding="utf-8").write(text)
        shutil.copy(SCRIPT, self.dir)
        sys.path.insert(0, self.dir)
        sys.modules.pop("device_OstlerTekkers_NanoKonfig", None)
        m2 = importlib.import_module("device_OstlerTekkers_NanoKonfig")
        sys.path.remove(self.dir)
        self.assertEqual(list(m2.FN_SOLO), default, "veraenderte Datei darf nicht gelten")

    def test_pattern_mode_skips_empty(self):
        m = self.load([("PATTERN_MODE", "true")])
        T = 0xB0 | (m.TRANSPORT_CH - 1)
        m.OnInit()
        import patterns
        patterns.cur = 1
        for v in (127, 0, 127, 0): m.OnMidiMsg(E(T, m.TRACK_CC[1], v))
        self.assertEqual(patterns.cur, 4, "Pattern 3 ist leer und wird uebersprungen")
        for v in (127, 0): m.OnMidiMsg(E(T, m.TRACK_CC[0], v))
        self.assertEqual(patterns.cur, 2)
        m.OnDeInit()

    def test_link_buttons_not_captured(self):
        m = self.load([("FN_REC", "LINK,LINK,LINK,LINK,LINK,LINK,LINK,LINK")])
        G = 0xB0 | (m.GROUP_CH - 1)
        m.OnInit()
        e = E(G, m.REC_CC[0], 127); m.OnMidiMsg(e)
        self.assertFalse(e.handled, "LINK-Tasten gehoeren FL")
        m.OnDeInit()

    def test_fader_does_not_wait_for_leds(self):
        """Fader/Drehregler (LINK): keine LED-Arbeit im MIDI-Pfad, FL bekommt die Nachricht sofort"""
        m = self.load(None)
        G = 0xB0 | (m.GROUP_CH - 1)
        m.OnInit()
        calls = []
        orig = m.update_buttons
        m.update_buttons = lambda: calls.append(1) or orig()
        for cc in m.FADER_CC + m.KNOB_CC:
            for v in (0, 64, 127):
                e = E(G, cc, v); m.OnMidiMsg(e)
                self.assertFalse(e.handled, "LINK-Fader gehoeren FL")
                self.assertEqual(e.data2, v, "Wert bleibt unveraendert")
        self.assertEqual(calls, [], "Fader-Nachrichten loesen keine LED-Berechnung aus")
        e = E(G, m.SOLO_CC[0], 127); m.OnMidiMsg(e)
        self.assertEqual(len(calls), 1, "Tasten aktualisieren die LED sofort")
        m.OnIdle()
        self.assertEqual(len(calls), 2, "OnIdle zeichnet die LEDs weiter")
        m.update_buttons = orig
        m.OnDeInit()

    def test_cc_tables_match_app(self):
        """CC-Belegung im Skript == Belegung in der App (NanoMidi.h und NanoLive.h)"""
        import re
        m = self.load(None)
        src = os.path.join(HERE, "..", "..", "Source")
        for fn in ("NanoMidi.h", "NanoLive.h"):
            with open(os.path.join(src, fn), encoding="utf-8") as f:
                text = f.read()
            for name, want in (("solo", m.SOLO_CC), ("mute", m.MUTE_CC), ("rec", m.REC_CC), ("fader", m.FADER_CC), ("knob", m.KNOB_CC)):
                g = re.search(name + r"CC\b[^=]*=\s*\{([^}]*)\}", text)
                self.assertIsNotNone(g, fn + " " + name)
                self.assertEqual([int(x) for x in g.group(1).split(",")], list(want), fn + " " + name)
            self.assertIn("groupCh = %d, transportCh = %d" % (m.GROUP_CH, m.TRANSPORT_CH), text)
        all_group = m.SOLO_CC + m.MUTE_CC + m.REC_CC + m.FADER_CC + m.KNOB_CC
        self.assertEqual(len(all_group), len(set(all_group)), "keine doppelte CC-Nummer auf dem Gruppenkanal")
        trans = [m.CYCLE_CC, m.REW_CC, m.FF_CC, m.STOP_CC, m.PLAY_CC, m.RECORD_CC] + m.TRACK_CC + m.MARKER_CC
        self.assertEqual(len(trans), len(set(trans)), "keine doppelte CC-Nummer auf dem Transportkanal")
        m.OnDeInit()

    def test_live_reload_without_restart(self):
        m = self.load([("FADE_BEATS", "8"), ("FN_PLAY", "PLAY")])
        m.OnInit()
        self.assertEqual(m.FADE_BEATS, 8)
        cfg = os.path.join(self.dir, "OstlerTekkers_NanoKonfig.cfg")
        write_cfg.write(cfg, [("FADE_BEATS", "48"), ("EYE_SECONDS", "40"), ("FN_PLAY", "METRO"), ("PATTERN_MODE", "true")])
        self.assertTrue(m.reload_if_changed(), "geaenderte Datei muss erkannt werden")
        self.assertEqual(m.FADE_BEATS, 48)
        self.assertEqual(m.EYE_SECONDS, 40)
        self.assertTrue(m.PATTERN_MODE)
        T = 0xB0 | (m.TRANSPORT_CH - 1)
        self.assertEqual(m.functions[(T, m.PLAY_CC)], "METRO", "Tastenfunktion muss sofort gelten")
        self.assertEqual(m.functions[(T, m.TRACK_CC[1])], "PAT+")
        self.assertFalse(m.reload_if_changed(), "ohne Aenderung nichts tun")
        open(cfg, "a", encoding="utf-8").write("FADE_BEATS=2\n")      # Signatur passt nicht mehr
        self.assertFalse(m.reload_if_changed())
        self.assertEqual(m.FADE_BEATS, 48, "veraenderte Datei darf nichts uebernehmen")
        m.OnIdle()
        m.OnDeInit()

    # ---------------- Beat-Sync pro Kanal (Windows / aeltere FL-Versionen)
    def _patterns(self, channels, old_api=False, steps=None):
        """Kanal 0 = Kick (jeder 4. Step), 1 = Snare (Step 4, 12), 2 = Hat (jeder 2.), 3 = leer"""
        steps = steps or {0: {0, 4, 8, 12}, 1: {4, 12}, 2: set(range(0, 16, 2)), 3: set()}
        if old_api:
            channels.channelCount = lambda: 4
            channels.getGridBitWithLoop = lambda c, i: i in steps.get(c, set())
            channels.isChannelMuted = lambda c: False
        else:
            channels.channelCount = lambda x=True: 4
            channels.getGridBitWithLoop = lambda c, i, x=True: i in steps.get(c, set())
            channels.isChannelMuted = lambda c, x=True: False

    def _lit_per_step(self, m, button):
        return [m.Button.wants_light(button, step / 4.0) for step in range(16)]

    def test_beat_sync_each_channel_own_rhythm_old_fl(self):
        """Aeltere FL-Version (kein globaler Index) + Tasten ohne Verknuepfung: jede Spalte blinkt mit ihrem Kanal"""
        m = self.load(None)
        import channels
        self._patterns(channels, old_api=True)
        m.OnInit()
        solo = [m.buttons[(0xB0 | (m.GROUP_CH - 1), cc)] for cc in m.SOLO_CC]
        for b in solo:
            b.look_up(); b.follow_channel()
        self.assertEqual([b.channel for b in solo[:4]], [0, 1, 2, 3])
        kick, snare, hat = (self._lit_per_step(m, b) for b in solo[:3])
        self.assertTrue(kick[0] and kick[4] and not kick[2], "Kick blinkt auf 1, 5, 9, 13")
        self.assertTrue(snare[4] and snare[12] and not snare[0], "Snare nur auf 5 und 13")
        self.assertTrue(hat[2] and hat[6], "Hat auf jedem zweiten Step")
        self.assertNotEqual(kick, snare, "Kick und Snare duerfen nicht im selben Rhythmus blinken")
        self.assertFalse(any(self._lit_per_step(m, solo[3])), "leerer Kanal bleibt dunkel")
        self.assertFalse(any(self._lit_per_step(m, solo[5])), "Spalte ohne Kanal (nur 4 Kanaele) bleibt dunkel")

    def test_beat_sync_new_fl_too(self):
        m = self.load(None)
        import channels
        self._patterns(channels)
        m.OnInit()
        b = m.buttons[(0xB0 | (m.GROUP_CH - 1), m.MUTE_CC[1])]
        b.look_up(); b.follow_channel()
        self.assertEqual(b.channel, 1)
        self.assertEqual(b.hits, [4, 12])

    def test_own_links_switch_off_auto_columns(self):
        """Sobald eine Taste verknuepft ist, blinken nur verknuepfte Tasten - keine Spalte mit fremdem Kanal"""
        m = self.load(None)
        import channels, device, midi
        self._patterns(channels)
        snare_cc = m.SOLO_CC[6]
        links = {snare_cc: (1 << 16) | midi.REC_Chan_Mute}             # Taste 7 = Snare (Kanal 1)
        midi.EncodeRemoteControlID = lambda p, c, cc: cc
        device.findEventID = lambda code, f: links.get(code, 0xFFFFFFFF)
        m.OnInit()
        m.find_links()
        solo = [m.buttons[(0xB0 | (m.GROUP_CH - 1), cc)] for cc in m.SOLO_CC]
        for b in solo:
            b.look_up(); b.follow_channel()
        self.assertTrue(m.HAS_LINKS)
        self.assertEqual(solo[6].channel, 1, "verknuepfte Taste blinkt mit der Snare")
        self.assertEqual([b.channel for b in solo[:4]], [None] * 4, "Spalte 1-4 blinkt nicht mehr mit Kanal 1-4")
        lit = self._lit_per_step(m, solo[6])
        self.assertTrue(lit[4] and lit[12] and not lit[0], "Snare-Taste blinkt auf 5 und 13")
        self.assertFalse(any(self._lit_per_step(m, solo[2])), "unverknuepfte Spalte 3 bleibt dunkel")

    def test_insert_link_blinks_with_insert_sound(self):
        """Taste mit Mixer-Insert 16 verknuepft: blinkt mit dem Ton auf Insert 16, folgt dessen Mute"""
        m = self.load(None)
        import channels, device, midi, mixer, time as _t
        self._patterns(channels)
        right_s, right_m = m.SOLO_CC[7], m.MUTE_CC[7]
        mute16 = midi.REC_Plug_Mute + ((16 << 6) << 16)
        links = {right_s: mute16, right_m: mute16}
        midi.EncodeRemoteControlID = lambda p, c, cc: cc
        device.findEventID = lambda code, f: links.get(code, 0xFFFFFFFF)
        state = {"peak": 0.0, "muted": False}
        mixer.trackCount = lambda: 20
        mixer.getTrackPluginId = lambda t, i: (t << 6) + i
        mixer.getTrackPeaks = lambda t, mode: state["peak"] if t == 16 else 0.0
        mixer.isTrackMuted = lambda t: state["muted"] if t == 16 else False
        m.OnInit()
        b = m.buttons[(0xB0 | (m.GROUP_CH - 1), right_s)]
        b.look_up(); b.follow_channel()
        self.assertEqual(b.track, 16)
        self.assertIsNone(b.channel)
        self.assertTrue(b.active)
        self.assertFalse(b.wants_light(0.5), "Insert still: Taste aus (kein Viertel-Takt-Blinken)")
        state["peak"] = 0.9
        self.assertTrue(b.wants_light(0.5), "Schlag auf Insert 16: Taste an")
        state["peak"] = 0.3
        _t.sleep(0.08)
        self.assertFalse(b.wants_light(0.6), "Schlag klingt aus: Taste wieder aus")
        state["muted"] = True
        b.follow_channel()
        self.assertFalse(b.active, "Insert 16 stumm: Taste folgt dem echten Zustand")

    def test_auto_channels_can_be_switched_off(self):
        m = self.load([("AUTO_CHANNELS", "false")])
        import channels
        self._patterns(channels)
        m.OnInit()
        b = m.buttons[(0xB0 | (m.GROUP_CH - 1), m.SOLO_CC[0])]
        b.look_up()
        self.assertIsNone(b.channel)

    def test_activity_fallback_for_piano_roll(self):
        """Noten in der Piano Roll (keine Steps): LED folgt dem, was der Kanal gerade spielt"""
        m = self.load(None)
        import channels
        self._patterns(channels, steps={0: set()})
        level = {"v": 0.0}
        channels.getActivityLevel = lambda c, x=True: level["v"] if c == 0 else 0.0
        m.OnInit()
        b = m.buttons[(0xB0 | (m.GROUP_CH - 1), m.SOLO_CC[0])]
        b.look_up(); b.follow_channel()
        self.assertEqual(b.hits, [])
        self.assertFalse(b.wants_light(0.0))
        level["v"] = 0.9
        self.assertTrue(b.wants_light(0.3), "spielt der Kanal, leuchtet die LED - egal wo im Beat")
        del channels.getActivityLevel

    def test_auto_buttons_do_not_stop_the_chase(self):
        m = self.load(None)
        import channels
        self._patterns(channels)
        m.OnInit()
        m.intro = None
        for b in m.buttons.values():
            b.look_up(); b.follow_channel()
        self.assertIsNotNone(m.pick_scene(None), "Lauflicht bei Stop laeuft weiter")

    # ---------------- Lichtshow beim Start / Beenden
    def test_outro_middle_edges_first(self):
        m = self.load([("OUTRO_MODE", "MITTE"), ("OUTRO_SECONDS", "8")])
        self.assertEqual(m.OUTRO_MODE, "MITTE")
        self.assertEqual(m.OUTRO_SECONDS, 8)
        show = m.LightShow("MITTE", 8, False)
        centre, edge = (1, 6), (1, 12)
        self.assertEqual(show.level(centre, 0.0), 1.0)
        self.assertEqual(show.level(edge, 0.0), 1.0)
        off_at = lambda cell: next(x / 1000.0 for x in range(1001) if show.level(cell, x / 1000.0) == 0.0)
        self.assertLess(off_at(edge), off_at(centre), "aussen geht zuerst aus, die Mitte zuletzt")
        self.assertEqual(show.level(centre, 1.0), 0.0)
        opening = m.LightShow("MITTE", 4, True)
        on_at = lambda cell: next(x / 1000.0 for x in range(1001) if opening.level(cell, x / 1000.0) == 1.0)
        self.assertLess(on_at(centre), on_at(edge), "beim Start: Mitte zuerst")

    def test_shows_never_flicker(self):
        """Jede LED wechselt in einer Lichtshow genau einmal - kein Flackern, keine Zwischenstufen"""
        m = self.load(None)
        for mode in ("MITTE", "DIMMEN", "FUNKELN"):
            for opening in (True, False):
                show = m.LightShow(mode, 3, opening)
                self.assertFalse(getattr(show, "pwm", False))
                for cell in m.CELLS:
                    values = [show.level(cell, x / 200.0) for x in range(201)]
                    self.assertTrue(all(v in (0.0, 1.0) for v in values), mode)
                    changes = sum(1 for i in range(1, len(values)) if values[i] != values[i - 1])
                    self.assertEqual(changes, 1, "%s %s %s" % (mode, opening, cell))
                times = sorted(next(x for x in range(201) if show.level(c, x / 200.0) != show.level(c, 0.0)) for c in m.CELLS)
                self.assertGreater(len(set(times)), len(m.CELLS) * 0.6, "nacheinander, nicht alle auf einmal")

    def test_all_show_modes_run_and_end(self):
        import time as _t
        for mode in ("MITTE", "DIMMEN", "FUNKELN", "TV"):
            m = self.load([("OUTRO_MODE", mode), ("OUTRO_SECONDS", "1")])
            m.OnInit()
            t0 = _t.perf_counter(); m.OnDeInit(); took = _t.perf_counter() - t0
            self.assertLess(took, 3.5, mode)
            if mode != "TV":
                self.assertGreater(took, 0.9, mode + " dauert so lange wie eingestellt")
        for mode in ("MITTE", "DIMMEN", "FUNKELN"):
            show = m.LightShow(mode, 2, True)
            for _ in range(60): show.levels(0.05, 0)
            self.assertTrue(show.done, mode)

    def test_bad_show_mode_ignored(self):
        m = self.load([("OUTRO_MODE", "BOOM"), ("INTRO_MODE", "TV"), ("OUTRO_SECONDS", "999")])
        self.assertEqual(m.OUTRO_MODE, "MITTE")
        self.assertEqual(m.INTRO_MODE, "TEXT", "TV gibt es nur beim Beenden")
        self.assertEqual(m.OUTRO_SECONDS, 30)

    def test_glimmer_is_fast_and_even(self):
        """Halbe Helligkeit = abwechselnd an/aus bei jedem Bild (kein langsames Flackern)"""
        m = self.load(None)
        b = list(m.buttons.values())[0]
        b.sent = None
        out = []
        for _ in range(40):
            b.glimmer(0.5); out.append(b.sent)
        longest, run = 0, 0
        for i in range(1, len(out)):
            run = run + 1 if out[i] == out[i - 1] else 0
            longest = max(longest, run)
        self.assertLessEqual(longest, 1, "bei 50 % nie laenger als 2 Bilder am Stueck gleich")
        on = [b.glimmer(0.2) or b.sent for _ in range(100)].count(127)
        self.assertTrue(15 <= on <= 25, "20 % Helligkeit = etwa jedes 5. Bild an")

    def test_preview_from_tool_plays_show_while_fl_runs(self):
        m = self.load([("OUTRO_MODE", "MITTE")])
        m.OnInit()
        m.intro = None
        cfg = os.path.join(self.dir, "OstlerTekkers_NanoKonfig.cfg")
        write_cfg.write(cfg, [("OUTRO_MODE", "DIMMEN"), ("PREVIEW", "OUTRO:1")])
        self.assertTrue(m.reload_if_changed())
        self.assertIsInstance(m.intro, m.LightShow)
        self.assertEqual(m.intro.mode, "DIMMEN")
        self.assertFalse(m.intro.opening)
        m.intro = None
        write_cfg.write(cfg, [("OUTRO_MODE", "TV"), ("PREVIEW", "OUTRO:2")])
        m.reload_if_changed()
        self.assertIsInstance(m.intro, m.TvShow)
        for _ in range(60): m.intro.levels(0.05, 0)
        self.assertTrue(m.intro.done)
        write_cfg.write(cfg, [("INTRO_MODE", "FUNKELN"), ("PREVIEW", "INTRO:3")])
        m.reload_if_changed()
        self.assertTrue(m.intro.opening and m.intro.mode == "FUNKELN")

if __name__ == "__main__":
    unittest.main(verbosity=2)
