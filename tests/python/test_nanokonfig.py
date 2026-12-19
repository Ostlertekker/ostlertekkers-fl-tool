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

if __name__ == "__main__":
    unittest.main(verbosity=2)
