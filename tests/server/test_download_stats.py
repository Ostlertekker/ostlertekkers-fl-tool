"""Tests der Download-Statistik (eigene Downloads zaehlen nicht) gegen einen lokal laufenden Worker (wrangler dev).
Der Worker muss mit GITHUB_API=http://localhost:8798 laufen; dieses Skript startet dort ein nachgebautes GitHub.
Start:  OTFL_SERVER=http://localhost:8799 OTFL_ADMIN=<passwort> python3 test_download_stats.py
"""
import json, os, threading, time, unittest, urllib.request, urllib.error, uuid
from http.server import BaseHTTPRequestHandler, HTTPServer

BASE = os.environ.get("OTFL_SERVER", "http://localhost:8799")
ADMIN = os.environ.get("OTFL_ADMIN", "testadmin123")
BROWSER = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/130 Safari/537.36"

RELEASES = [{"tag_name": "v9.9.2", "draft": False, "prerelease": False, "body": "", "html_url": "https://example.com/r",
             "assets": [{"id": 501, "size": 9, "name": "OstlerTekkers-FL-Tool-Windows-Setup.exe", "download_count": 40, "browser_download_url": "https://example.com/w.exe"},
                        {"id": 502, "size": 9, "name": "OstlerTekkers-FL-Tool-Mac.pkg", "download_count": 30, "browser_download_url": "https://example.com/m.pkg"},
                        {"id": 503, "size": 9, "name": "OstlerTekkers-FL-Tool-Mac.dmg", "download_count": 10, "browser_download_url": "https://example.com/m.dmg"},
                        {"id": 504, "size": 9, "name": "SHA256SUMS.txt", "download_count": 99, "browser_download_url": "https://example.com/s.txt"}]},
            {"tag_name": "v1.0.0", "draft": False, "prerelease": False, "body": "", "html_url": "https://example.com/old",
             "assets": [{"id": 401, "size": 9, "name": "OstlerTekkers-FL-Tool-Mac.pkg", "download_count": 7, "browser_download_url": "https://example.com/old.pkg"}]}]

COUNT = {"api": 0}
MODE = {"api": "ok"}      # ok | badtoken (Schluessel abgelehnt) | limit (API lehnt alles ab)

class FakeGitHub(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.endswith("/releases/latest"):               # github.com-Seite: leitet auf die neueste Version um
            self.send_response(302); self.send_header("location", "http://localhost:8798/x/y/releases/tag/v9.9.2"); self.end_headers(); return
        COUNT["api"] += 1
        if MODE["api"] == "limit" or (MODE["api"] == "badtoken" and self.headers.get("authorization")):
            self.send_response(403 if MODE["api"] == "limit" else 401); self.end_headers(); self.wfile.write(b"{}"); return
        if "/releases/assets/" in self.path:                     # Datei aus privatem Repo: nur mit Token
            if self.headers.get("authorization") != "Bearer test-token" or self.headers.get("accept") != "application/octet-stream":
                self.send_response(404); self.end_headers(); return
            data = ("DATEI-" + self.path.rsplit("/", 1)[1]).encode()
            self.send_response(200); self.send_header("content-length", str(len(data))); self.end_headers(); self.wfile.write(data); return
        body = json.dumps(RELEASES if "page=1" in self.path else []).encode()
        self.send_response(200); self.send_header("content-type", "application/json"); self.end_headers(); self.wfile.write(body)
    def log_message(self, *a): pass

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k): return None
OPENER = urllib.request.build_opener(NoRedirect)

def call(method, path, body=None, admin=False, ip=None, ua=BROWSER, cookie=None):
    req = urllib.request.Request(BASE + path, method=method, data=json.dumps(body).encode() if body is not None else None)
    req.add_header("content-type", "application/json")
    req.add_header("user-agent", ua)
    req.add_header("cf-connecting-ip", ip or uuid.uuid4().hex)
    if admin: req.add_header("authorization", "Bearer " + ADMIN)
    if cookie: req.add_header("cookie", cookie)
    try:
        with OPENER.open(req, timeout=30) as r:
            raw = r.read(); return r.status, (json.loads(raw) if raw[:1] in (b"{", b"[") else raw), r.headers
    except urllib.error.HTTPError as e:
        raw = e.read(); return e.code, (json.loads(raw) if raw[:1] in (b"{", b"[") else raw), e.headers

def stats(ip):
    st, s, h = call("GET", "/api/stats", admin=True, ip=ip)
    assert st == 200, s
    return s, h

class DownloadStats(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.gh = HTTPServer(("127.0.0.1", 8798), FakeGitHub)
        threading.Thread(target=cls.gh.serve_forever, daemon=True).start()
        st, r, _ = call("POST", "/api/refresh", admin=True, ip="10.0.0.250")
        assert st == 200 and r.get("ok"), r

    def test_all(self):
        owner_ip, user_ip, user2 = "10.1.1.1", "10.2.2.2", "10.3.3.3"
        # Nutzer klickt Discord-Link -> zaehlt (Weiterleitung auf GitHub)
        st, _, h = call("GET", "/dl/windows", ip=user_ip)
        self.assertEqual(st, 302); self.assertTrue(h["location"].endswith("/file/501/OstlerTekkers-FL-Tool-Windows-Setup.exe"), h["location"])
        # Datei kommt ueber den eigenen Server (Repo darf privat sein), nur Dateien aus den Releases
        st, data, h = call("GET", "/file/501/OstlerTekkers-FL-Tool-Windows-Setup.exe", ip=user_ip)
        self.assertEqual(st, 200); self.assertEqual(data, b"DATEI-501"); self.assertIn("attachment", h["content-disposition"])
        st, data, _ = call("GET", "/file/401/OstlerTekkers-FL-Tool-Mac.pkg", ip=user_ip)
        self.assertEqual((st, data), (200, b"DATEI-401"), "aeltere Version auch")
        st, _, _ = call("GET", "/file/999/x.exe", ip=user_ip); self.assertEqual(st, 404, "fremde Datei-ID: nein")
        # Update-Info fuer das Tool (statt GitHub)
        st, info, _ = call("GET", "/api/update/latest", ip=user_ip)
        self.assertEqual(st, 200); self.assertEqual(info["tag_name"], "v9.9.2")
        urls = {a["name"]: a["browser_download_url"] for a in info["assets"]}
        self.assertTrue(urls["OstlerTekkers-FL-Tool-Mac.pkg"].endswith("/file/502/OstlerTekkers-FL-Tool-Mac.pkg"))
        self.assertTrue(urls["SHA256SUMS.txt"].endswith("/file/504/SHA256SUMS.txt"))
        call("GET", "/dl/windows", ip=user_ip)                        # Doppelklick -> zaehlt nicht nochmal
        s0, _ = stats("10.9.9.9")                                     # (dieses Admin-Netz wird "eigen")
        self.assertEqual(s0["totals"]["discord"], 1, s0["totals"])
        # Eigentuemer meldet sich im Dashboard an -> Netz + Cookie
        s1, h1 = stats(owner_ip)
        ck = h1.get("set-cookie", "")
        self.assertIn("otfl_owner=", ck); self.assertIn("HttpOnly", ck)
        cookie = ck.split(";")[0]
        # Eigentuemer klickt den Link aus seinem Netz -> zaehlt nicht
        st, _, _ = call("GET", "/dl/mac", ip=owner_ip); self.assertEqual(st, 302)
        # ... und aus einem fremden Netz, aber mit seinem Browser (Cookie) -> zaehlt auch nicht
        st, _, _ = call("GET", "/dl/pkg", ip="10.4.4.4", cookie=cookie); self.assertEqual(st, 302)
        # Link-Vorschau von Discord -> zaehlt nie
        call("GET", "/dl/mac", ip="10.5.5.5", ua="Mozilla/5.0 (compatible; Discordbot/2.0; +https://discordapp.com)")
        # Updates aus dem Tool: Nutzer zaehlt (einmal), Eigentuemer nicht
        st, r, _ = call("POST", "/api/ping", {"kind": "update", "version": "9.9.2", "os": "mac"}, ip=user2)
        self.assertEqual(st, 200); self.assertTrue(r["counted"])
        st, r, _ = call("POST", "/api/ping", {"kind": "update", "version": "9.9.2", "os": "mac"}, ip=user2)
        self.assertFalse(r["counted"], "gleiches Netz + Version zaehlt einmal pro Tag")
        call("POST", "/api/ping", {"kind": "update", "version": "9.9.2", "os": "mac"}, ip=owner_ip)
        st, r, _ = call("POST", "/api/ping", {"kind": "bogus", "version": "x", "os": "linux"}, ip=user2)
        self.assertEqual(st, 400)
        s2, _ = stats(owner_ip)
        T = s2["totals"]
        self.assertEqual(T["discord"], 1, T)
        self.assertEqual(T["updates"], 1, T)
        self.assertEqual(T["raw"], 80, "SHA256SUMS zaehlt nicht")
        self.assertEqual(T["countFrom"], "2.0.60"); self.assertEqual(T["preLaunch"], 7, "Version vor dem Start zaehlt nicht")
        self.assertEqual(T["own"]["detected"], 1, "eigenes Update aus dem eigenen Netz erkannt")
        self.assertEqual(T["all"], 80 - 1)
        # Korrektur fuer eigene GitHub-Downloads von frueher
        st, r, _ = call("POST", "/api/own/correction", {"windows": 3, "mac": 5}, admin=True, ip=owner_ip)
        self.assertTrue(r["ok"])
        s3, _ = stats(owner_ip)
        self.assertEqual(s3["totals"]["all"], 80 - 1 - 8)
        self.assertEqual(s3["totals"]["windows"], 40 - 3)
        self.assertEqual(s3["totals"]["mac"], 40 - 1 - 5)
        # Liste: eigene markiert, einzelne Eintraege loeschbar
        st, own, _ = call("GET", "/api/own", admin=True, ip=owner_ip)
        self.assertTrue(any(n["current"] for n in own["nets"]))
        user_click = next(e for e in own["events"] if e["source"] == "discord")
        self.assertEqual(user_click["own"], 0)
        st, r, _ = call("POST", "/api/own/delete", {"ids": [user_click["id"]]}, admin=True, ip=owner_ip)
        self.assertTrue(r["ok"])
        s4, _ = stats(owner_ip)
        self.assertEqual(s4["totals"]["discord"], 0)
        # Netz "nicht mehr meins" -> Update von dort zaehlt wieder
        nid = next(n["iph"] for n in own["nets"] if n["current"])
        call("POST", "/api/own/forget", {"iph": nid}, admin=True, ip="10.8.8.8")
        st, own2, _ = call("GET", "/api/own", admin=True, ip="10.8.8.8")
        self.assertFalse(any(n["iph"] == nid for n in own2["nets"]))
        # Startversion aendern
        st, r, _ = call("POST", "/api/own/from", {"version": "0.1"}, admin=True, ip=owner_ip); self.assertTrue(r["ok"])
        s5, _ = stats(owner_ip); self.assertEqual(s5["totals"]["preLaunch"], 0); self.assertEqual(s5["totals"]["raw"], 87)
        st, r, _ = call("POST", "/api/own/from", {"version": "abc"}, admin=True, ip=owner_ip); self.assertEqual(st, 400)
        call("POST", "/api/own/from", {"version": "2.0.60"}, admin=True, ip=owner_ip)
        # Ohne Passwort keine Daten
        st, _, _ = call("GET", "/api/own", ip=user_ip); self.assertEqual(st, 401)
        st, _, _ = call("POST", "/api/own/correction", {"windows": 0}, ip=user_ip); self.assertEqual(st, 401)
        # Dashboard-Seite laedt
        st, page, _ = call("GET", "/admin", ip=user_ip)
        self.assertEqual(st, 200); self.assertIn(b"Eigene Downloads", page)

    def test_periods(self):
        """Heute/Woche/Monat: neue Downloads zaehlen voll, auch wenn es alte Versionen und eigene Korrekturen gibt"""
        call("POST", "/api/own/correction", {"windows": 3, "mac": 5}, admin=True, ip="10.6.0.1")
        a, _ = stats("10.6.0.1")
        RELEASES[0]["assets"][0]["download_count"] += 6; RELEASES[0]["assets"][1]["download_count"] += 4
        try:
            time.sleep(1.1); st, r, _ = call("POST", "/api/refresh", admin=True, ip="10.6.0.1"); self.assertTrue(r["ok"])
            b, _ = stats("10.6.0.1")
            own = b["totals"]["own"]["detected"]                       # eigenes Mac-Update aus test_all: geht vom Zuwachs ab
            for k in ("today", "week", "month"):
                self.assertEqual(b["periods"][k]["windows"] - a["periods"][k]["windows"], 6, k)
                self.assertEqual(b["periods"][k]["mac"] - a["periods"][k]["mac"], 4 - own, k)
                self.assertEqual(b["periods"][k]["total"] - a["periods"][k]["total"], 10 - own, k)
        finally:
            RELEASES[0]["assets"][0]["download_count"] -= 6; RELEASES[0]["assets"][1]["download_count"] -= 4
            time.sleep(1.1); call("POST", "/api/refresh", admin=True, ip="10.6.0.1"); call("POST", "/api/own/correction", {"windows": 0, "mac": 0}, admin=True, ip="10.6.0.1")

class GitHubDown(unittest.TestCase):
    """GitHub lehnt ab: Discord-Links muessen trotzdem eine Datei liefern (Fehler 500 vom 25.12.2026)"""
    def tearDown(self): MODE["api"] = "ok"
    def test_a_badtoken(self):
        MODE["api"] = "limit"; call("POST", "/api/refresh", admin=True); MODE["api"] = "badtoken"       # Zwischenspeicher leeren
        st, h, _ = call("GET", "/api/health"); self.assertEqual((st, h["schluessel"]), (200, "ungueltig"))
        st, _, h = call("GET", "/dl/windows?v=9.9.2", ip="10.7.0.1")           # bestimmte Version
        self.assertEqual(st, 302); self.assertIn("/file/501/", h["location"])
        st, _, h = call("GET", "/file/501/x.exe", ip="10.7.0.1")
        self.assertEqual(st, 302); self.assertEqual(h["location"], "https://example.com/w.exe")
    def test_b_limit(self):
        MODE["api"] = "limit"; call("POST", "/api/refresh", admin=True)
        for t, end in (("windows", "Windows-Setup.exe"), ("mac", "Mac.dmg"), ("pkg", "Mac.pkg")):
            st, _, h = call("GET", f"/dl/{t}?v=9.9.2", ip="10.7.0.2")
            self.assertEqual(st, 302); self.assertTrue(h["location"].endswith("/releases/download/v9.9.2/OstlerTekkers-FL-Tool-" + end), h["location"])

class ZAbuse(unittest.TestCase):
    def test_a_ping_cannot_inflate(self):
        ip = "203.0.113.9"; res = [call("POST", "/api/ping", {"kind": "update", "os": "mac", "version": "7.7.%d" % i}, ip=ip)[1] for i in range(12)]
        self.assertEqual(sum(1 for r in res if r.get("counted")), 10)
        self.assertEqual(call("POST", "/api/ping", {"kind": "update", "os": "mac", "version": "9<script>"})[0], 400)
    def test_b_old_versions_do_not_hammer_github(self):
        call("POST", "/api/refresh", admin=True); before = COUNT["api"]
        for _ in range(8): call("GET", "/dl/pkg?v=1.0.0"); call("GET", "/file/999/x")
        self.assertLessEqual(COUNT["api"] - before, 2, "alte Versionen kommen aus dem Zwischenspeicher")
        self.assertEqual(call("GET", "/dl/pkg?v=../../x")[0], 404)
    def test_c_errors_reveal_nothing(self):
        MODE["api"] = "limit"; st, r, _ = call("POST", "/api/refresh", admin=True); MODE["api"] = "ok"
        self.assertEqual((st, r), (500, {"ok": False, "error": "server"}))
    def test_d_delete_many(self):
        st, r, _ = call("POST", "/api/own/delete", {"ids": list(range(900000, 900250))}, admin=True); self.assertEqual((st, r["deleted"]), (200, 250))

if __name__ == "__main__":
    unittest.main(verbosity=2)
