"""Automatische Tests fuer das FL-Skript "OstlerTekkers NanoKonfig".
FL Studio wird durch kleine Nachbildungen (stubs/) ersetzt. Start: python3 tests/python/test_nanokonfig.py
"""
import importlib, os, shutil, sys, tempfile, types, unittest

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
        self.loaded = getattr(self, "loaded", []) + [m]
        return m

    def tearDown(self):
        for m in getattr(self, "loaded", []):
            if not getattr(self, "errors_expected", False):
                self.assertEqual(m.render_errors, 0, "Fehler beim Zeichnen der LEDs")
        shutil.rmtree(getattr(self, "dir", ""), ignore_errors=True)

    def test_key_functions_on_old_fl(self):
        """Aeltere FL-Versionen: channelCount() und muteChannel() ohne die neuen Parameter"""
        m = self.load([("FN_SOLO", "CHMUTE:2," + ",".join(["LINK"] * 7))])
        muted = []
        old = m.channels.channelCount, m.channels.muteChannel
        def count(): return 4
        def mute(index): muted.append(index)
        try:
            m.channels.channelCount, m.channels.muteChannel = count, mute
            m.run_function("CHMUTE:2"); m.run_function("CHMUTE:9")
            self.assertEqual(muted, [1])
        finally:
            m.channels.channelCount, m.channels.muteChannel = old

    def test_reload_stays_in_its_folder(self):
        """Datei kurz gesperrt (Windows, FL Tool schreibt): nicht auf eine alte Datei in Dokumente ausweichen"""
        m = self.load([("TEXT", "NEU")])
        other = os.path.join(os.environ["HOME"], "Documents", "Image-Line", "FL Studio", "Settings", "Hardware", "OstlerTekkers NanoKonfig")
        os.makedirs(other, exist_ok=True)
        write_cfg.write(os.path.join(other, "OstlerTekkers_NanoKonfig.cfg"), [("TEXT", "ALT")])
        try:
            cfg = os.path.join(self.dir, "OstlerTekkers_NanoKonfig.cfg")
            os.rename(cfg, cfg + ".weg")
            self.assertFalse(m.reload_if_changed()); self.assertEqual(m.TEXT, "NEU")
            os.rename(cfg + ".weg", cfg)
            write_cfg.write(cfg, [("TEXT", "DANACH")])
            self.assertTrue(m.reload_if_changed()); self.assertEqual(m.TEXT, "DANACH")
        finally:
            shutil.rmtree(other)

    def test_device_without_answer_is_set_up_anyway(self):
        """Eingang liefert keine Antwort (Treiber verschluckt SysEx): Einstellungen auf allen 16 Kanaelen senden"""
        m = self.load(None)
        sent, old = [], m.device.midiOutSysex
        m.device.midiOutSysex = sent.append
        try:
            m.setup.start(); now = 100.0
            for _ in range(8): m.setup.ask(now); now += 0.6
            blind = [x for x in sent if x[:2] == b"\xf0\x42"]
            self.assertEqual([x[2] for x in blind], [0x40 | c for c in range(16)])
            self.assertTrue(all(len(x) == len(blind[0]) and x[-1] == 0xF7 for x in blind))
            self.assertEqual(m.setup.step, ""); self.assertIn("keine Antwort", m.setup.result)
        finally:
            m.device.midiOutSysex = old

    def test_long_pattern_does_not_flood_fl(self):
        """64 Takte, alle Tasten verknuepft: FL wird nicht zweimal je Sekunde nach jedem Step gefragt"""
        m = self.load([("INTRO", "false")])
        asked = [0]
        def bit(channel, step, *rest):
            asked[0] += 1
            return step % 4 == 0
        old = m.grid_bit
        m.grid_bit = bit
        try:
            for _ in range(20): steps = m.read_steps(3, 1024)
            self.assertEqual(asked[0], 1024); self.assertEqual(len(steps), 256)
            asked[0] = 0
            for _ in range(3): m.read_steps(3, 64)
            self.assertEqual(asked[0], 192, "kurze Patterns sofort")
        finally:
            m.grid_bit = old

    def test_stress_with_random_input(self):
        """Zufaellige Tasten, Einstellungen, Zustaende und Fehler von FL: das Skript faengt sich immer wieder"""
        import random
        self.errors_expected = True
        rnd = random.Random(666)
        codes = ["LINK", "CHMUTE:1", "CHSOLO:3", "MXMUTE:0", "MXSOLO:5", "PLAY", "STOP", "REC", "LOOPMODE", "METRO", "PAT+", "PAT-", "TOSTART", "UNDO"]
        for run in range(12):
            pick = lambda n: ",".join(rnd.choice(codes) for _ in range(n))
            m = self.load([("FN_SOLO", pick(8)), ("FN_MUTE", pick(8)), ("FN_REC", pick(8)), ("CHASE", rnd.choice(["GAMING", "TEXT", "LICHT", "STUDIO", "MIX", "KOMET", "ABRISS"])),
                           ("SOLO", ",".join(rnd.choice(["S", "A", "B:1/8", "C", "D", "E", "F", "W", "L", "Q"]) for _ in range(8))), ("PORTS", rnd.choice(["1", "1,2", "1,2,3"])),
                           ("SAMPLE_SHOW", rnd.choice(["true", "false"])), ("INTRO", rnd.choice(["true", "false"]))])
            playing, broken = [False], [False]
            def flaky(fn):
                def inner(*a, **k):
                    if broken[0] and rnd.random() < 0.3: raise RuntimeError("Operation unsafe at current time")
                    return fn(*a, **k)
                return inner
            keep = []
            for mod, names in ((m.channels, ("channelCount", "isChannelMuted", "getChannelName")), (m.mixer, ("getCurrentTempo",)), (m.transport, ("getSongPos", "getLoopMode"))):
                for n in names:
                    if hasattr(mod, n): keep.append((mod, n, getattr(mod, n))); setattr(mod, n, flaky(getattr(mod, n)))
            keep.append((m.transport, "isPlaying", m.transport.isPlaying)); m.transport.isPlaying = lambda: playing[0]
            try:
                m.OnInit()
                for step in range(400):
                    broken[0] = 100 < step < 200
                    if rnd.random() < 0.05: playing[0] = not playing[0]
                    r = rnd.random()
                    if r < 0.4: m.OnIdle()
                    elif r < 0.5: m.OnUpdateBeatIndicator(rnd.randrange(3))
                    elif r < 0.6: m.OnMidiIn(types.SimpleNamespace(status=0xF0, handled=False, sysex=rnd.choice([None, b"", bytes(rnd.randrange(128) for _ in range(rnd.randrange(400))), b"\xf0\x7e\x00\x06\x02\x42\x13\x01\x00\xf7", b"\xf0\x42\x40\x00\x01\x13\x00\x7f\x7f\x02\x03\x05\x40\x00\xf7"])))
                    else:
                        try: m.OnMidiMsg(E(rnd.choice([0xB0, 0xB1, 0xBF, 0x90]), rnd.randrange(128), rnd.choice([0, 64, 127])))
                        except RuntimeError: self.assertTrue(broken[0])
                before = m.render_errors
                for _ in range(50): m.OnIdle()
                self.assertEqual(m.render_errors, before, "nach den Fehlern laeuft alles wieder")
                self.assertTrue(m.engine.lock.acquire(False)); m.engine.lock.release()
            finally:
                for mod, n, f in keep: setattr(mod, n, f)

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

    def test_two_nanos_own_links(self):
        """Zwei nanos auf Port 1 und 2: jede hat ihre eigenen Verknuepfungen"""
        import channels, device, general, midi
        old = (device.getPortNumber, device.findEventID)
        old_rec = getattr(general, "processRECEvent", None)
        try:
            for cfg_ports, shared in (("1,2", False), (None, False), ("1,3", False)):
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

    def two(self, ports="1,2", extra=(("SAMPLE_SHOW", "false"),)):
        """Zwei Instanzen im selben Ordner, jede mit eigenem device-Modul (eigener Port, eigener Ausgang)"""
        import device
        a = self.load(([("PORTS", ports)] if ports else []) + [("INTRO", "false"), ("AUTO_CHANNELS", "false")]
                      + list(extra))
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

    def test_two_nanos_separate_keys_shared_show(self):
        """Tasten sind auf jeder nano getrennt, die Lichtshow laeuft in der Pause auf BEIDEN"""
        a, b = self.two()
        play = [False]
        for m in (a, b): m.transport.isPlaying = lambda: play[0]
        def idle(n=2):
            for _ in range(n):
                for m in (a, b): m.OnIdle()
        idle()
        self.assertTrue(a.engine.scene and b.engine.scene)
        self.assertEqual(type(a.engine.scene).__name__, type(b.engine.scene).__name__)
        key = (0xB0 | (a.GROUP_CH - 1), a.MUTE_CC[2])
        a.OnMidiMsg(E(key[0], key[1], 127)); idle()
        self.assertTrue(a.buttons[key].active); self.assertFalse(b.buttons[key].active, "getrennt")
        self.assertIsNone(a.engine.scene, "nach dem Druck kurz die eigenen Tasten"); self.assertEqual(a.buttons[key].sent, 127)
        self.assertIsNotNone(b.engine.scene, "die andere zeigt weiter die Show")
        a.team.keys_until = 0.0; idle()
        self.assertIsNotNone(a.engine.scene, "danach wieder Show auf beiden, obwohl eine Taste an ist")
        for _ in range(6):                                           # Pausen: beide mit demselben Effekt
            play[0] = True; idle()
            self.assertIsNone(a.engine.scene); self.assertIsNone(b.engine.scene)
            play[0] = False; idle()
            self.assertTrue(a.engine.scene and b.engine.scene)
            a.chase.next_effect(); b.chase.next_effect()
            self.assertEqual(type(a.chase.effect).__name__, type(b.chase.effect).__name__)
        self.assertEqual(a.team.pauses, b.team.pauses)
        # verknuepfter, nicht stummer Kanal haelt die Show auch nicht mehr auf einer nano an
        shown = a.chase
        a.team.keys_until = a.time.perf_counter() + 9; idle()
        self.assertIsNone(a.engine.scene); a.team.keys_until = 0.0; idle()
        self.assertIs(a.chase, shown, "kein neuer Effekt nur auf einer nano")

    def test_single_nano_unchanged(self):
        """Eine nano: aktive Taste haelt die Lichtshow in der Pause an, wie bisher"""
        a, b = self.two(None)
        a.transport.isPlaying = lambda: False
        key = (0xB0 | (a.GROUP_CH - 1), a.SOLO_CC[0])
        a.OnIdle(); self.assertIsNotNone(a.engine.scene)
        a.OnMidiMsg(E(key[0], key[1], 127)); a.team.keys_until = 0.0; a.OnIdle()
        self.assertIsNone(a.engine.scene)

    # ------------------------------------------------ Samples: Erkennung, Zuweisung, LEDs ueber der Lichtshow
    RACK = ["Kick", "Snare", "HiHat", "Clap", "Vocal", "FX", "Percussion", "Bass"]

    @staticmethod
    def hexname(name):
        return name.encode("utf-8").hex()

    def studio(self, extra=(), links=None, rack=None, ports="1,2", count=2):
        """Nachgebautes FL: Rack mit Namen und Pegeln, Verknuepfungen je Port. links = {(Port, Taste): Ereignis}"""
        a, b = self.two(ports, tuple(extra))
        fl = types.SimpleNamespace(rack=list(rack or self.RACK), level={}, muted=set(), play=False, links=dict(links or {}), title="Tekk 1", calls=[])
        for m, port in ((a, 1), (b, 2)):
            m.channels.channelCount = lambda *x: len(fl.rack)
            m.channels.getChannelName = lambda i, *x: fl.rack[i]
            m.channels.getChannelType = lambda i, *x: 0
            m.channels.getActivityLevel = lambda i, *x: fl.level.get(i, 0.0)
            m.channels.getGridBitWithLoop = lambda *x: False
            m.channels.isChannelMuted = lambda i, *x: i in fl.muted
            def mute(i, *x):
                fl.calls.append(i); fl.muted ^= {i}
            m.channels.muteChannel = mute
            m.transport.isPlaying = lambda: fl.play
            m.general.getProjectTitle = lambda: fl.title
            m.transport.getSongPos = lambda *x, t0=m.time.perf_counter(): (m.time.perf_counter() - t0) * 2.5 * m.general.getRecPPQ()    # 150 BPM
            m.midi.EncodeRemoteControlID = lambda p, c, cc: (p, c, cc)
            ids = {(p, cc): cid for cid, cc in list(zip(m.CONTROL_IDS, m.SOLO_CC + m.MUTE_CC + m.REC_CC)) for p in (1, 2)}
            m.device.findEventID = lambda code, f, ids=ids, g=m.GROUP_CH - 1: fl.links.get((code[0], ids.get((code[0], code[2])))
                                                                                         if code[1] == g else None, 0xFFFFFFFF)
            m.device.getLinkedParamName = lambda e: "Mute" if e & 0xFFFF == 1 else "Channel volume"
            m.look_up_at = 0.0; m.bridge.scan_at = 0.0
        def run(n=3):
            for _ in range(n):
                a.look_up_at = b.look_up_at = 0.0
                a.OnIdle(); b.OnIdle()
        fl.run = run
        run()
        return a, b, fl

    def table(self, port):
        with open(os.path.join(self.dir, "OstlerTekkers_NanoKonfig.%d.links" % port), encoding="utf-8") as f:
            lines = f.read().split("\n")
        self.assertEqual((lines[0], lines[-1]), ("LINKS1", "END"))
        return {l.split("\t")[1]: l.split("\t")[2:] for l in lines if l.startswith("L\t")}, lines

    def lit(self, m, control):
        """Leuchtet die LED im fertigen Bild wegen eines Samples?"""
        return any(m.control_id(x) == control for x in m.engine.forced)

    def test_samples_found_from_links(self):
        """Test 1, 3: vorhandene Verknuepfungen je nano werden gelesen, nichts wird erfunden"""
        links = {(1, "S1"): (0 << 16) | 1, (1, "S2"): (1 << 16) | 1, (1, "M3"): (2 << 16) | 0, (2, "S1"): (4 << 16) | 1}
        a, b, fl = self.studio(links=links)
        one, lines = self.table(1); two, _ = self.table(2)
        self.assertEqual(one["S1"], ["A", "CH", "0", "Kick", "Mute"])
        self.assertEqual(one["S2"][3], "Snare")
        self.assertEqual(one["M3"], ["A", "CH", "2", "HiHat", "Channel volume"])
        self.assertEqual(one["S4"], ["N", "", "", "", ""], "nicht verknuepft = nicht zugeordnet")
        self.assertEqual(two["S1"][3], "Vocal"); self.assertEqual(two["S2"][0], "N")
        self.assertEqual(len(one), 46); self.assertIn("P\tTekk 1", lines); self.assertIn("C\t0\t0\tKick", lines)
        self.assertEqual(fl.calls, [], "Erkennen aendert nichts am Projekt")

    def test_show_runs_in_play_pause_stop(self):
        """Test 2, 4, 5: Lichtshow laeuft bei Stop, Pause und Play auf beiden, auch mit aktiven Tasten"""
        a, b, fl = self.studio(links={(1, "S1"): 1, (2, "S1"): (1 << 16) | 1})
        for play in (False, True, False, True):
            fl.play = play; fl.run()
            for m in (a, b):
                self.assertIs(m.engine.scene, m.chase, "Play" if play else "Pause")
                sent = len(m.device.sent); end = m.time.perf_counter() + 1.2
                while m.time.perf_counter() < end:
                    m.OnIdle(); m.time.sleep(0.01)
                self.assertGreater(len(m.device.sent), sent, "Animation friert nicht ein")
        self.assertEqual(a.team.pauses, b.team.pauses)

    def test_sample_leds_over_show(self):
        """Test 6, 7, 8: klingende Samples leuchten auf ihrer LED, mehrere zugleich, dasselbe Sample auf zwei Tasten"""
        links = {(1, "S1"): 1, (1, "S2"): (1 << 16) | 1, (2, "R5"): 1}
        a, b, fl = self.studio(links=links)
        fl.play = True; fl.run()
        self.assertFalse(self.lit(a, "S1") or self.lit(a, "S2") or self.lit(b, "R5"))
        fl.level = {0: 0.9}; fl.run()
        self.assertTrue(self.lit(a, "S1") and self.lit(b, "R5")); self.assertFalse(self.lit(a, "S2"))
        self.assertFalse(self.lit(b, "S1"), "auf nano 2 ist S1 nicht zugewiesen")
        s1 = next(x for x in a.buttons.values() if a.control_id(x) == "S1")
        for _ in range(12):
            a.time.sleep(0.006); a.OnIdle(); self.assertEqual(s1.sent, 127, "Sample hat Vorrang, kein Flackern")
        fl.level = {0: 0.9, 1: 0.5}; fl.run()
        self.assertTrue(self.lit(a, "S1") and self.lit(a, "S2"))
        fl.level = {}; a.time.sleep(0.08); fl.run()
        self.assertFalse(self.lit(a, "S1") or self.lit(a, "S2")); self.assertIs(a.engine.scene, a.chase, "Lichtshow uebernimmt wieder")
        fl.muted = {0}; fl.level = {0: 0.9}; fl.run()
        self.assertFalse(self.lit(a, "S1"), "stummer Kanal leuchtet nicht")

    def test_only_changes_are_sent(self):
        """Keine doppelten MIDI-Ausgaben: nie zweimal derselbe Zustand hintereinander fuer eine LED"""
        a, b, fl = self.studio(links={(1, "S1"): 1})
        fl.play = True; a.device.sent.clear(); last = {}
        for i in range(120):
            fl.level = {0: 0.9 if i % 20 < 8 else 0.0}; a.OnIdle(); a.time.sleep(0.006)
        for msg in a.device.sent:
            key, value = msg & 0xFFFF, msg >> 16
            self.assertNotEqual(last.get(key), value); last[key] = value

    def test_manual_assignment(self):
        """Test 4, 9, 12: eigene Zuweisung je nano, nach Namen, bleibt beim Umsortieren und in anderen Projekten richtig"""
        h = self.hexname
        maps = [("MAP1", "S1:%s@4;S2:@-1;S3:%s@9;M1:%s@7" % (h("Vocal"), h("Gibtsnicht"), h("Bass"))), ("MAP2", "S1:%s@5" % h("FX"))]
        a, b, fl = self.studio(extra=maps, links={(1, "S1"): 1, (1, "S2"): (1 << 16) | 1})
        one, _ = self.table(1); two, _ = self.table(2)
        self.assertEqual(one["S1"], ["M", "CH", "4", "Vocal", ""], "von Hand geht vor Erkennung")
        self.assertEqual(one["S2"][0], "0"); self.assertEqual(one["S3"], ["X", "", "", "Gibtsnicht", ""]); self.assertEqual(two["S1"][3], "FX")
        fl.play = True; fl.level = {4: 0.9}; fl.run()
        self.assertTrue(self.lit(a, "S1")); self.assertFalse(self.lit(b, "S1") or self.lit(a, "S2"))
        # Rack umsortiert: gleicher Name, andere Nummer
        fl.rack = ["Vocal", "Kick", "Snare", "HiHat"]; fl.level = {0: 0.9}; fl.run(); self.assertTrue(self.lit(a, "S1"))
        # zwei Kanaele mit demselben Namen, keiner an der gemerkten Stelle: Konflikt statt raten
        fl.rack = ["Vocal", "Vocal", "Snare"]; a.bridge.scan_at = 0.0; fl.run()
        self.assertEqual(self.table(1)[0]["S1"][0], "C"); self.assertFalse(self.lit(a, "S1"))
        # anderes Projekt ohne diesen Namen: automatische Erkennung gilt wieder
        fl.rack = ["Kick 2", "Snare 2"]; fl.title = "Tekk 2"; a.bridge.scan_at = 0.0; fl.run()
        one, lines = self.table(1)
        self.assertEqual(one["S1"], ["A", "CH", "0", "Kick 2", "Mute"]); self.assertIn("P\tTekk 2", lines)

    def test_manual_press_mutes_only_when_not_linked(self):
        h = self.hexname
        a, b, fl = self.studio(extra=[("MAP1", "S1:%s@4;S2:%s@5" % (h("Vocal"), h("FX")))], links={(1, "S2"): (1 << 16) | 1})
        g = 0xB0 | (a.GROUP_CH - 1)
        a.OnMidiMsg(E(g, a.SOLO_CC[0], 127)); self.assertEqual(fl.calls, [4])
        a.OnMidiMsg(E(g, a.SOLO_CC[1], 127)); self.assertEqual(fl.calls, [4], "in FL verknuepft: FL schaltet selbst")

    def test_relink_and_rescan(self):
        """Test 9: Verknuepfung in FL geaendert, "Neu erkennen" schreibt sofort neu, eigene Zuweisung bleibt"""
        import time
        a, b, fl = self.studio(extra=[("MAP1", "M1:%s@7" % self.hexname("Bass"))], links={(1, "S1"): 1})
        def live(rescan, port=0, ident=0):
            with open(os.path.join(self.dir, "OstlerTekkers_NanoKonfig.live"), "w") as f:
                f.write("LIVE1\n%.3f\n%d\n%d\n%d\nEND" % (time.time(), rescan, port, ident))
            for m in (a, b): m.bridge.look_at = 0.0
        live(1); fl.run()
        fl.links = {(1, "S1"): (3 << 16) | 1}; live(2); fl.run()
        one, _ = self.table(1)
        self.assertEqual(one["S1"][3], "Clap"); self.assertEqual(one["M1"][0], "M")
        self.assertTrue(os.path.exists(os.path.join(self.dir, "OstlerTekkers_NanoKonfig.1.leds")))
        with open(os.path.join(self.dir, "OstlerTekkers_NanoKonfig.1.leds")) as f: self.assertEqual(len(f.read()), 30)
        live(2, 2, 1); fl.run()
        self.assertIsInstance(b.engine.scene, b.Ident); self.assertIs(a.engine.scene, a.chase, "nur die gewaehlte nano blinkt")
        b.team.ident_until = 0.0; fl.run(); self.assertIs(b.engine.scene, b.chase)

    def test_one_unplugged_other_keeps_running(self):
        """Test 10: Ausgang der einen nano wirft Fehler / fehlt - die andere laeuft weiter"""
        a, b, fl = self.studio(links={(2, "S1"): 1})
        a.device.isAssigned = lambda: False
        fl.play = True; fl.level = {0: 0.9}; sent = len(b.device.sent); before = len(a.device.sent)
        for _ in range(60): fl.run(1); b.time.sleep(0.01)
        self.assertEqual(len(a.device.sent), before); self.assertTrue(self.lit(b, "S1")); self.assertGreater(len(b.device.sent), sent)

    def test_own_show_per_device(self):
        a, b, fl = self.studio(extra=[("CHASE", "GAMING"), ("SHOW2", "TEXT")])
        self.assertEqual((type(a.chase).__name__, type(b.chase).__name__), ("Gaming", "Banner"))
        a, b, fl = self.studio(extra=[("SHOW1", "OFF")])
        self.assertIsNone(a.chase); self.assertIsNotNone(b.chase)

    def test_big_show_masks(self):
        """Jeder Effekt leuchtet, bewegt sich und ist auf mehreren nanos ein durchgehendes Bild"""
        m = self.load(None)
        self.assertEqual(m.FX_CODES, m.FX_MIXES + m.FX_NAMES); self.assertEqual(len(m.FX_NAMES), 53)
        for name in m.FX_NAMES:
            pictures = [tuple(m.fx_mask(name, k / 8.0 + 0.01, 13, 0)) for k in range(400)]
            self.assertGreater(len(set(pictures)), 1, name)
            on = sum(map(sum, pictures)) / 400.0 / 30
            self.assertTrue(0.04 < on < 0.8, "%s %.2f" % (name, on))
        for name in m.WIDE_FX:
            both = [[any(m.fx_mask(name, k / 8.0 + 0.01, 27, off)) for k in range(400)] for off in (0, 14)]
            self.assertTrue(any(both[0]) and any(both[1]), name)
        self.assertEqual(len(set(m.fx_mix("MIX", i) for i in range(53))), 53, "jeder kommt dran")
        self.assertTrue(all(m.fx_mix("MIXWIDE", i) in m.WIDE_FX for i in range(60)))

    def test_big_show_wanders_between_nanos(self):
        """Zwei nanos zeigen ein gemeinsames Bild, ohne Absprache an derselben Stelle"""
        a, b, fl = self.studio(extra=[("CHASE", "COMET")])
        fl.play = True; fl.run(3); fl.play = False; fl.run(3)
        self.assertEqual((type(a.chase).__name__, type(b.chase).__name__), ("World", "World"))
        for m in (a, b): m.team.save()
        for m, port in ((a, 1), (b, 2)): m.chase.look(port)
        self.assertEqual([(m.chase.width, m.chase.offset) for m in (a, b)], [(27, 0), (27, 14)])
        self.assertLess(abs(a.chase.beats() - b.chase.beats()), 0.1, "gleiche Zeit")
        for m, port in ((a, 1), (b, 2)): m.FX_SWAP = True; m.chase.look(port)
        self.assertEqual([m.chase.offset for m in (a, b)], [14, 0])
        a, b, fl = self.studio(extra=[("CHASE", "COMET"), ("SHOW2", "FIRE")])
        for m, port in ((a, 1), (b, 2)): m.chase.look(port)
        self.assertEqual([(m.chase.width, m.chase.offset) for m in (a, b)], [(13, 0), (13, 0)], "verschiedene Effekte: jede fuer sich")

    def test_big_show_on_the_beat(self):
        m = self.load([("CHASE", "PUMP"), ("FX_SPEED", "2")])
        self.assertEqual(m.FX_SPEED, 2.0); self.assertEqual(m.chase.kind, "PUMP")
        m.transport_seen = True; w = m.chase
        for _ in range(5):
            m.time.sleep(0.003); gap = (w.beats() - m.engine.clock.beats) % 4
            self.assertTrue(gap < 0.01 or gap > 3.99, "volle Schlaege fallen auf den Takt")
        self.assertEqual(self.load([("CHASE", "MIX")]).chase.kind, "MIX"); self.assertEqual(self.load([("CHASE", "UNSINN")]).CHASE, "GAMING")

    def test_smash_plays_along(self):
        """Abriss: Samples schlagen an ihrer Taste ein, Kick stumm = Licht stirbt, Kick zurueck = Drop auf den ersten Schlag"""
        a, b, fl = self.studio(extra=[("CHASE", "ABRISS"), ("SAMPLE_SHOW", "false")], rack=["Bass", "Kick Hart", "Hat 1"], links={(1, "S1"): (0 << 16) | 1, (1, "M3"): (2 << 16) | 1})
        s = a.chase; clock = [1000.0]
        for m in (a, b): m.chase.beats = lambda: clock[0]
        def step(beats=0.25, **level):
            clock[0] += beats; fl.level = {i: level.get(n, 0.0) for i, n in enumerate(("bass", "kick", "hat"))}
            for m in (a, b): m.time.sleep(0.07)
            fl.run(1)
        fl.play = True; step(); step()
        self.assertTrue(s.live); self.assertIs(a.engine.scene, s, "laeuft beim Spielen, auch wenn die Show sonst nur in der Pause laeuft")
        self.assertEqual(list(s.kicks), [1], "Kick am Namen erkannt, obwohl sie an keiner Taste haengt")
        step(bass=0.9); self.assertEqual([w[1:] for w in s.waves], [(0, 5, a.HIT)])
        step(bass=0.9); self.assertEqual(len(s.waves), 1, "ein langer Ton ist ein Einschlag")
        step(kick=0.9); step(hat=0.9)
        self.assertEqual([w[3] for w in s.waves], [a.HIT, a.KICK, a.SPARK]); self.assertEqual([w[3] for w in b.chase.waves], [b.KICK], "die Kick kommt auf beiden an")
        fl.muted = {1}; step(); self.assertIsNotNone(s.dead); clock[0] += 5; dying = sum(s.picture(clock[0]).values()); clock[0] += 5
        self.assertTrue(0 < dying < 30); self.assertLessEqual(sum(s.picture(clock[0]).values()), 1, "nur noch der Herzschlag")
        fl.muted = set(); step(); self.assertIsNone(s.drop, "wartet auf den Schlag"); step(kick=0.9)
        self.assertEqual((s.dead, s.drop), (None, clock[0])); self.assertEqual(sum(s.picture(clock[0] + 0.1).values()), 30, "Drop: alles an"); self.assertEqual(b.chase.drop, clock[0])
        step(); fl.muted = {1}; step(); fl.muted = set(); step(kick=0.9); self.assertIsNone(s.dead); self.assertEqual(s.waves[-1][3], a.KICK, "nur angetippt: kein Drop")
        fl.play = False; fl.run(2); self.assertFalse(a.chase.live, "Pause: Vorfuehrung"); self.assertTrue(any(a.chase.picture(k / 7.0) for k in range(9)))
        a, b, fl = self.studio(extra=[("CHASE", "ABRISS"), ("KICK_NAME", "Hat 1".encode().hex())], rack=["Bass", "Kick", "Hat 1"])
        fl.play = True; fl.run(2); self.assertEqual(list(a.chase.kicks), [2], "im FL Tool gewaehlt")
        a, b, fl = self.studio(extra=[("CHASE", "ABRISS")], rack=["Bass", "Lead"]); fl.play = True; fl.run(2); self.assertEqual(a.chase.kicks, {}); self.assertIsNone(a.chase.dead)

    def test_smash_with_many_kicks(self):
        """Echtes Hardtekk-Projekt: mehrere Kicks an den Tasten, eigenwillig geschrieben. Wechseln ist kein Ende"""
        rack = ["Lead", "ATAKK kIkK", "Seekick alt", "CrunchKIGG 5", "METAL SERUM KIGG_3", "Bring Me The Horizon", "OSTLA SNARE", "Viking"]
        a, b, fl = self.studio(extra=[("CHASE", "ABRISS")], rack=rack, links={(1, "S1"): (3 << 16) | 1, (2, "M1"): (4 << 16) | 1, (1, "M8"): (1 << 16) | 1, (1, "S8"): (6 << 16) | 1})
        fl.muted = {1, 4}; fl.play = True; fl.run(2)
        for m in (a, b): self.assertEqual(sorted(m.chase.kicks), [1, 3, 4], "nur Kicks an Tasten, auf beiden nanos dieselben"); self.assertIsNone(m.chase.dead)
        clock = [500.0]
        for m in (a, b): m.chase.beats = lambda: clock[0]
        fl.muted = {1, 3}; clock[0] += 1; fl.run(1); self.assertIsNone(a.chase.dead, "Kick gewechselt: es geht weiter")
        fl.muted = {1, 3, 4}; clock[0] += 1; fl.run(1); self.assertEqual((a.chase.dead, b.chase.dead), (501.0 + 1, 502.0), "alle Kicks weg")
        fl.muted = {3, 4}; clock[0] += 4; fl.run(1); fl.level = {1: 0.9}; fl.run(1); self.assertEqual((a.chase.drop, b.chase.drop), (506.0, 506.0), "Drop mit einer anderen Kick")
        self.assertTrue(all(a.Smash.is_kick(n) for n in ("Kick", "kIkK", "KIGG_3", "BD 1", "Ostl serum kick"))); self.assertFalse(any(a.Smash.is_kick(n) for n in ("Viking", "Snare", "King", "Bass")))

    def test_same_nano_other_port_in_other_fl_version(self):
        """Eine nano, zwei FL-Versionen (Port 145 und Port 1): Verknuepfungen und Zuweisungen aus der anderen Version gelten"""
        import device, general, midi
        old = (device.getPortNumber, device.findEventID, device.midiOutMsg, midi.EncodeRemoteControlID)
        old_rec = getattr(general, "processRECEvent", None)
        try:
            for here, there in ((1, 145), (145, 1)):
                m = self.load([("INTRO", "false"), ("SAMPLE_SHOW", "false"), ("PORTS", "1,145"), ("TWINS", "1:145;145:1"), ("MAP%d" % there, "M3:%s@3" % self.hexname("Clap"))])
                g = m.GROUP_CH - 1
                state, calls, leds = {"muted": True}, [], {}
                mute = (1 << 16) | midi.REC_Chan_Mute
                links = {(there, g, m.MUTE_CC[1]): mute, (there, g, m.FADER_CC[0]): 777, (9, g, m.MUTE_CC[4]): 999}
                midi.EncodeRemoteControlID = lambda p, c, cc: (p, c, cc)
                device.findEventID = lambda code, f: links.get(code, 0xFFFFFFFF)
                device.getPortNumber = lambda: here
                device.midiOutMsg = lambda x: leds.__setitem__((x & 0xFF, x >> 8 & 0x7F), x >> 16)
                m.channels.getChannelName = lambda i, *x: ["Kick", "Snare", "Hat", "Clap"][i]
                m.channels.isChannelMuted = lambda i, *x: state["muted"] if i == 1 else False
                def rec(event, value, flags):
                    calls.append(event)
                    if event == mute: state["muted"] = value == 0
                general.processRECEvent = rec
                m.OnInit()
                def press(cc, value=127):
                    ev = E(0xB0 | g, cc, value); ev.pmeFlags = midi.PME_System_Safe
                    m.OnMidiMsg(ev)
                key = (0xB0 | g, m.MUTE_CC[1])
                press(m.MUTE_CC[1])
                self.assertEqual(calls, [mute], "M2 schaltet den Kanal"); self.assertEqual(leds.get(key), 127, "M2 leuchtet")
                m.team.keys_until = 0.0; m.look_up_at = 0.0; m.render()
                self.assertFalse(m.team.active(), "kein zweites Geraet"); self.assertEqual(leds.get(key), 127, "bleibt in der Pause an")
                press(m.MUTE_CC[1], 0)
                self.assertEqual(calls, [mute] * 2); self.assertEqual(leds.get(key), 0)
                press(m.FADER_CC[0], 64); self.assertEqual(calls[-1], 777, "Fader auch")
                m.read_rack(); self.assertEqual(m.manual_channel("M3"), ("M", 3), "Zuweisung aus dem FL Tool")
                self.assertIsNone(m.linked_event(g, m.MUTE_CC[4]), "fremder Controller bleibt unberuehrt")
                links[(here, g, m.MUTE_CC[1])] = 5; n = len(calls)
                self.assertEqual(m.linked_event(g, m.MUTE_CC[1]), 5, "neue Verknuepfung geht vor"); press(m.MUTE_CC[1]); self.assertEqual(len(calls), n, "die macht FL selbst")
        finally:
            device.getPortNumber, device.findEventID, device.midiOutMsg, midi.EncodeRemoteControlID = old
            if old_rec is not None: general.processRECEvent = old_rec

    def test_bad_twins_are_ignored(self):
        for text in ("1", "1:", "x:2", "1:999", "1:1", ";;:", "1:2:3"):
            self.assertEqual(self.load([("TWINS", text)]).TWINS, {}, text)

    def test_bad_map_is_ignored(self):
        m = self.load([("MAP1", "S1:zz@1;Q9:4b@1;S2:4b69636b@x;S3:4b69636b@2")])
        self.assertEqual(m.MAPS, {1: {"S3": [("Kick", 2)]}})

    def test_links_from_before(self):
        """Verknuepfungen aus der Zeit vor der NanoKonfig gelten weiter (Werk und eigener KORG-Editor)"""
        a, b = self.two()
        gch, tch = a.GROUP_CH - 1, a.TRANSPORT_CH - 1
        links = {(1, 0, 0): 11, (-1, 0, 41): 12, (1, 0, 64): 13, (1, 5, 90): 14, (9, 0, 1): 99}
        for m in (a, b):
            m.midi.EncodeRemoteControlID = lambda p, c, cc: (p, c, cc)
            m.device.findEventID = lambda code, f: links.get(code, 0xFFFFFFFF)
        for m in (a, b):
            self.assertEqual(m.linked_event(gch, m.FADER_CC[0]), 11 if m is a else None)
            self.assertEqual(m.linked_event(tch, m.PLAY_CC), 12)
            self.assertEqual(m.linked_event(gch, m.REC_CC[0]), 13 if m is a else None)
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
        self.assertIn(("mute", 0, True), channels.calls); self.assertIn(("solo", 1, True), channels.calls, "globaler Kanal, auch bei gefilterter Gruppe")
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

    def test_editor_in_tool_shows_own_effect_and_single_picture(self):
        m = self.load([])
        m.OnInit()
        m.intro = None
        cfg = os.path.join(self.dir, "OstlerTekkers_NanoKonfig.cfg")
        frames = "1" + "0" * 29 + "/" + "0" * 29 + "1"
        base = [("STUDIO_FX", "CUSTOM"), ("STUDIO_RATE", "1"), ("STUDIO_FRAMES", frames)]
        write_cfg.write(cfg, base + [("PREVIEW", "OWN:88881")])
        self.assertTrue(m.reload_if_changed())
        lit = lambda beats: [k for k, v in m.pick_scene(None).levels(0.05, beats).items() if v > 0]
        self.assertEqual(lit(0.5), [(0, 5)])
        self.assertEqual(lit(1.0), [(2, 4)])
        for _ in range(400): m.intro.levels(0.05, 0.1)          # 20 Sekunden: laeuft weiter
        self.assertFalse(m.intro.done)
        write_cfg.write(cfg, base + [("PREVIEW", "STILL:20000003:88882")])
        m.reload_if_changed()
        self.assertEqual(sorted(lit(0)), [(0, 5), (0, 6), (2, 4)])
        write_cfg.write(cfg, base)                              # normales Speichern beendet die Vorschau nicht
        m.reload_if_changed()
        self.assertIsInstance(m.intro, m.Still)
        write_cfg.write(cfg, base + [("PREVIEW", "END:88883")])
        m.reload_if_changed()
        self.assertIsNone(m.intro)
        write_cfg.write(cfg, base + [("PREVIEW", "STILL:QUATSCH:88884")])
        m.reload_if_changed()
        self.assertIsNot(m.pick_scene(None), m.intro or 0)

if __name__ == "__main__":
    unittest.main(verbosity=2)
