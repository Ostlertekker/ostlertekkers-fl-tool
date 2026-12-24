"""Tests der Download-Statistik (eigene Downloads zaehlen nicht) gegen einen lokal laufenden Worker (wrangler dev).
Der Worker muss mit GITHUB_API=http://localhost:8798 laufen; dieses Skript startet dort ein nachgebautes GitHub.
Start:  OTFL_SERVER=http://localhost:8799 OTFL_ADMIN=<passwort> python3 test_download_stats.py
"""
import json, os, threading, unittest, urllib.request, urllib.error, uuid
from http.server import BaseHTTPRequestHandler, HTTPServer

BASE = os.environ.get("OTFL_SERVER", "http://localhost:8799")
ADMIN = os.environ.get("OTFL_ADMIN", "testadmin123")
BROWSER = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/130 Safari/537.36"

RELEASES = [{"tag_name": "v9.9.2", "draft": False, "prerelease": False, "body": "", "html_url": "https://example.com/r",
             "assets": [{"name": "OstlerTekkers-FL-Tool-Windows-Setup.exe", "download_count": 40, "browser_download_url": "https://example.com/w.exe"},
                        {"name": "OstlerTekkers-FL-Tool-Mac.pkg", "download_count": 30, "browser_download_url": "https://example.com/m.pkg"},
                        {"name": "OstlerTekkers-FL-Tool-Mac.dmg", "download_count": 10, "browser_download_url": "https://example.com/m.dmg"},
                        {"name": "SHA256SUMS.txt", "download_count": 99, "browser_download_url": "https://example.com/s.txt"}]},
            {"tag_name": "v1.0.0", "draft": False, "prerelease": False, "body": "", "html_url": "https://example.com/old",
             "assets": [{"name": "OstlerTekkers-FL-Tool-Mac.pkg", "download_count": 7, "browser_download_url": "https://example.com/old.pkg"}]}]

class FakeGitHub(BaseHTTPRequestHandler):
    def do_GET(self):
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
        self.assertEqual(st, 302); self.assertTrue(h["location"].endswith("w.exe"))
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

if __name__ == "__main__":
    unittest.main(verbosity=2)
