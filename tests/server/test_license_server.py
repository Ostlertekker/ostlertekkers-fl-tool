"""Tests des Lizenz-Servers gegen einen lokal laufenden Worker (wrangler dev).
Start:  OTFL_SERVER=http://localhost:8799 OTFL_ADMIN=<passwort> OTFL_PUBKEY=<pem> python3 test_license_server.py
"""
import base64, json, os, sys, threading, unittest, urllib.request, urllib.error, uuid
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding

BASE = os.environ.get("OTFL_SERVER", "http://localhost:8799")
ADMIN = os.environ.get("OTFL_ADMIN", "testadmin123")
PUB = serialization.load_pem_public_key(open(os.environ["OTFL_PUBKEY"], "rb").read())

def call(method, path, body=None, session=None, admin=False, device="dev-a", ip=None):
    req = urllib.request.Request(BASE + path, method=method, data=json.dumps(body).encode() if body is not None else None)
    req.add_header("content-type", "application/json")
    if session: req.add_header("authorization", "Session " + session)
    if admin: req.add_header("authorization", "Bearer " + (admin if isinstance(admin, str) else ADMIN))
    if device: req.add_header("x-device", device)
    req.add_header("cf-connecting-ip", ip or uuid.uuid4().hex)        # jeder Testaufruf = eigener Anschluss
    try:
        with urllib.request.urlopen(req, timeout=30) as r: return r.status, json.loads(r.read() or b"{}")
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read() or b"{}")

def b64d(s): return base64.urlsafe_b64decode(s + "=" * (-len(s) % 4))

def verify(proof):
    body, sig = proof.split(".")
    PUB.verify(b64d(sig), body.encode(), padding.PKCS1v15(), hashes.SHA256())   # wirft bei Faelschung
    return json.loads(b64d(body))

def account(prefix="u", full=False):
    name = (prefix + uuid.uuid4().hex[:10]).lower()
    st, r = call("POST", "/api/account/register", {"username": name, "password": "geheim-123", "device": "dev-a"}, ip=uuid.uuid4().hex)
    assert st == 200 and r["ok"], r
    return (name, r["token"], r["recoveryCode"]) if full else (name, r["token"])

def login(name, pw):
    return call("POST", "/api/account/login", {"username": name, "password": pw}, ip=uuid.uuid4().hex)

def new_key(note="test", product="kickbuilder"):
    st, r = call("POST", "/api/admin/licenses", {"product": product, "note": note}, admin=True)
    assert st == 200 and r["ok"], r
    return r

class LicenseServer(unittest.TestCase):
    def test_01_create_license(self):
        r = new_key()
        self.assertRegex(r["key"], r"^KB-[0-9A-Z]{5}(-[0-9A-Z]{5}){4}$")
        st, lst = call("GET", "/api/admin/licenses", admin=True)
        row = next(l for l in lst["licenses"] if l["id"] == r["id"])
        self.assertEqual(row["status"], "CREATED")
        self.assertNotIn("key", row, "Schluessel darf nie wieder angezeigt werden")

    def test_02_activate_and_signed_proof(self):
        name, tok = account()
        key = new_key()["key"]
        st, r = call("POST", "/api/license/redeem", {"key": key.lower().replace("-", " "), "device": "dev-a"}, session=tok)
        self.assertEqual(st, 200, r); self.assertIn("kickbuilder", r["products"])
        payload = verify(r["proof"])
        self.assertEqual(payload["n"], name); self.assertEqual(payload["d"], "dev-a")
        self.assertIn("kickbuilder", payload["p"]); self.assertGreater(payload["exp"], payload["iat"])

    def test_03_same_account_again(self):
        name, tok = account()
        key = new_key()["key"]
        call("POST", "/api/license/redeem", {"key": key}, session=tok)
        st, r = call("POST", "/api/license/redeem", {"key": key}, session=tok)
        self.assertEqual(st, 200); self.assertTrue(r.get("already"))

    def test_04_other_account_cannot_redeem(self):
        _, tok1 = account(); _, tok2 = account()
        key = new_key()["key"]
        call("POST", "/api/license/redeem", {"key": key}, session=tok1)
        st, r = call("POST", "/api/license/redeem", {"key": key}, session=tok2)
        self.assertEqual((st, r["error"]), (409, "already_redeemed"))

    def test_05_invalid_key(self):
        _, tok = account()
        for k in ["", "KB-AAAAA", "XX-" + "A" * 25, "KB-ZZZZZ-ZZZZZ-ZZZZZ-ZZZZZ-ZZZZZ"]:
            st, r = call("POST", "/api/license/redeem", {"key": k}, session=tok)
            self.assertEqual(r["error"], "invalid_key", k)

    def test_06_revoked_key(self):
        _, tok = account()
        lic = new_key()
        st, r = call("POST", "/api/admin/licenses/%d/revoke" % lic["id"], {"reason": "test"}, admin=True)
        self.assertTrue(r["ok"])
        st, r = call("POST", "/api/license/redeem", {"key": lic["key"]}, session=tok)
        self.assertEqual(r["error"], "revoked")

    def test_06b_revoking_redeemed_removes_access(self):
        _, tok = account()
        lic = new_key()
        call("POST", "/api/license/redeem", {"key": lic["key"]}, session=tok)
        call("POST", "/api/admin/licenses/%d/revoke" % lic["id"], {}, admin=True)
        st, r = call("GET", "/api/license/status", session=tok)
        self.assertNotIn("kickbuilder", r["products"])

    def test_07_09_reinstall_same_device_and_device_change(self):
        name, tok, code = account(full=True)
        call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        # Neuinstallation auf DEMSELBEN Rechner: einfach anmelden
        st, r = call("POST", "/api/account/login", {"username": name, "password": "geheim-123", "device": "dev-a"}, ip=uuid.uuid4().hex)
        self.assertEqual(st, 200)
        self.assertIn("kickbuilder", call("GET", "/api/license/status", session=r["token"])[1]["products"])
        # Neuer Rechner: erst blockiert, dann Wechsel mit Wiederherstellungscode
        st, r2 = call("POST", "/api/account/login", {"username": name, "password": "geheim-123", "device": "dev-b"}, ip=uuid.uuid4().hex, device="dev-b")
        self.assertEqual((st, r2["error"]), (403, "new_device")); self.assertNotIn("token", r2)
        st, r3 = call("POST", "/api/account/device", {"ticket": r2["ticket"], "code": code}, device="dev-b")
        self.assertEqual(st, 200, r3)
        st, s = call("GET", "/api/license/status", session=r3["token"], device="dev-b")
        self.assertIn("kickbuilder", s["products"]); self.assertEqual(verify(s["proof"])["d"], "dev-b")
        st, old = call("GET", "/api/license/status", session=r["token"], device="dev-a")
        self.assertEqual((st, old["error"]), (401, "not_logged_in"), "altes Geraet ist abgemeldet")
        p = verify(s["proof"]); self.assertLessEqual(p["exp"] - p["iat"], 3 * 86400, "Offline-Nachweis hoechstens 3 Tage")

    def test_10_wrong_password_and_unknown_user(self):
        name, _ = account()
        self.assertEqual(call("POST", "/api/account/login", {"username": name, "password": "falsch-123"}, ip=uuid.uuid4().hex)[0], 401)
        self.assertEqual(call("POST", "/api/account/login", {"username": "gibtsnicht99", "password": "x" * 9}, ip=uuid.uuid4().hex)[0], 401)

    def test_11_duplicate_username(self):
        name, _ = account()
        st, r = call("POST", "/api/account/register", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex)
        self.assertEqual((st, r["error"]), (409, "username_taken"))

    def test_12_concurrent_activation_exactly_one_wins(self):
        key = new_key()["key"]
        tokens = [account()[1] for _ in range(6)]
        results = []
        def go(t): results.append(call("POST", "/api/license/redeem", {"key": key}, session=t))
        threads = [threading.Thread(target=go, args=(t,)) for t in tokens]
        [t.start() for t in threads]; [t.join() for t in threads]
        wins = [r for st, r in results if st == 200]
        self.assertEqual(len(wins), 1, results)

    def test_12b_account_cannot_own_twice(self):
        _, tok = account()
        call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        second = new_key()
        st, r = call("POST", "/api/license/redeem", {"key": second["key"]}, session=tok)
        self.assertEqual(r["error"], "already_owned")
        st, lst = call("GET", "/api/admin/licenses", admin=True)
        self.assertEqual(next(l for l in lst["licenses"] if l["id"] == second["id"])["status"], "CREATED", "zweiter Schluessel darf nicht verbraucht werden")

    def test_13_admin_requires_password(self):
        for st, r in [call("GET", "/api/admin/licenses"), call("GET", "/api/admin/licenses", admin="falsch"),
                      call("POST", "/api/admin/licenses", {"product": "kickbuilder"}), call("GET", "/api/admin/audit")]:
            self.assertEqual(st, 401)
        _, tok = account()
        self.assertEqual(call("GET", "/api/admin/licenses", session=tok)[0], 401)

    def test_13b_redeem_requires_login(self):
        self.assertEqual(call("POST", "/api/license/redeem", {"key": new_key()["key"]})[0], 401)
        self.assertEqual(call("GET", "/api/license/status", session="erfunden")[0], 401)

    def test_14_forged_proof_rejected(self):
        _, tok = account()
        call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        proof = call("GET", "/api/license/status", session=tok)[1]["proof"]
        body, sig = proof.split(".")
        payload = json.loads(b64d(body)); payload["exp"] += 10 ** 8
        forged = base64.urlsafe_b64encode(json.dumps(payload).encode()).decode().rstrip("=") + "." + sig
        with self.assertRaises(Exception): verify(forged)

    def test_15_rate_limit_redeem(self):
        _, tok = account()
        codes = [call("POST", "/api/license/redeem", {"key": "KB-00000-00000-00000-00000-0000" + str(i % 10)}, session=tok)[1].get("error") for i in range(12)]
        self.assertIn("rate_limited", codes)

    def test_16_assign_and_audit(self):
        name, tok = account()
        lic = new_key("zuordnen")
        st, r = call("POST", "/api/admin/licenses/%d/assign" % lic["id"], {"username": name}, admin=True)
        self.assertTrue(r["ok"], r)
        self.assertIn("kickbuilder", call("GET", "/api/license/status", session=tok)[1]["products"])
        st, r = call("POST", "/api/admin/licenses/%d/assign" % lic["id"], {"username": account()[0]}, admin=True)
        self.assertEqual(r["error"], "not_assignable", "eingeloeste Lizenz darf nicht still uebertragen werden")
        actions = [e["action"] for e in call("GET", "/api/admin/audit", admin=True)[1]["entries"] if e["license_id"] == lic["id"]]
        self.assertIn("ASSIGN", actions); self.assertIn("CREATE", actions)

    def test_17_logout_invalidates_session(self):
        _, tok = account()
        call("POST", "/api/account/logout", session=tok)
        self.assertEqual(call("GET", "/api/license/status", session=tok)[0], 401)

    def test_18_reset_with_recovery_code(self):
        name, tok, code = account(full=True)
        self.assertRegex(code, r"^R-[0-9A-Z]{4}(-[0-9A-Z]{4}){3}$")
        call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        st, r = call("POST", "/api/account/reset", {"username": name, "code": code.lower().replace("-", " "), "password": "neues-pass-1"})
        self.assertEqual(st, 200, r)
        self.assertNotEqual(r["recoveryCode"], code, "nach dem Zuruecksetzen gibt es einen neuen Code")
        self.assertEqual(call("GET", "/api/license/status", session=tok)[0], 401, "alte Anmeldungen werden beendet")
        self.assertIn("kickbuilder", call("GET", "/api/license/status", session=r["token"])[1]["products"], "Lizenz bleibt erhalten")
        self.assertEqual(login(name, "geheim-123")[0], 401, "altes Passwort gilt nicht mehr")
        self.assertEqual(login(name, "neues-pass-1")[0], 200)
        st, r2 = call("POST", "/api/account/reset", {"username": name, "code": code, "password": "noch-eins-12"})
        self.assertEqual(r2["error"], "invalid_code", "Code ist nur einmal gueltig")

    def test_19_reset_rejects_wrong_code_and_other_user(self):
        name, _, code = account(full=True)
        other, _, _ = account(full=True)
        self.assertEqual(call("POST", "/api/account/reset", {"username": other, "code": code, "password": "neues-pass-1"})[1]["error"], "invalid_code")
        self.assertEqual(call("POST", "/api/account/reset", {"username": name, "code": "R-AAAA-AAAA-AAAA-AAAA", "password": "neues-pass-1"})[1]["error"], "invalid_code")
        self.assertEqual(call("POST", "/api/account/reset", {"username": name, "code": code, "password": "kurz"})[1]["error"], "bad_password")
        self.assertEqual(login(name, "geheim-123")[0], 200, "nichts geaendert")

    def test_20_reset_rate_limited(self):
        name, _, _ = account(full=True)
        ip = uuid.uuid4().hex
        errs = [call("POST", "/api/account/reset", {"username": name, "code": "R-AAAA-AAAA-AAAA-AAA%d" % i, "password": "neues-pass-1"}, ip=ip)[1]["error"] for i in range(7)]
        self.assertIn("rate_limited", errs)

    def test_21_new_recovery_code_while_logged_in(self):
        name, tok, old = account(full=True)
        st, r = call("POST", "/api/account/recovery", session=tok)
        self.assertEqual(st, 200); new = r["recoveryCode"]
        self.assertEqual(call("POST", "/api/account/reset", {"username": name, "code": old, "password": "neues-pass-1"})[1]["error"], "invalid_code", "alter Code ungueltig")
        self.assertEqual(call("POST", "/api/account/reset", {"username": name, "code": new, "password": "neues-pass-1"})[0], 200)
        self.assertEqual(call("POST", "/api/account/recovery")[0], 401)

    def test_22_admin_reset_code(self):
        name, _ = account()
        self.assertEqual(call("POST", "/api/admin/users/reset", {"username": name})[0], 401, "nur Admin")
        st, r = call("POST", "/api/admin/users/reset", {"username": name}, admin=True)
        self.assertEqual(st, 200); self.assertEqual(r["hours"], 48)
        self.assertEqual(call("POST", "/api/account/reset", {"username": name, "code": r["code"], "password": "vom-admin-1"})[0], 200)
        self.assertEqual(login(name, "vom-admin-1")[0], 200)
        self.assertEqual(call("POST", "/api/admin/users/reset", {"username": "gibtsnicht42"}, admin=True)[1]["error"], "user_not_found")
        actions = [e["action"] for e in call("GET", "/api/admin/audit", admin=True)[1]["entries"]]
        self.assertIn("RESET_CODE", actions); self.assertIn("PASSWORD_RESET", actions)

    def test_23_second_person_same_login_other_device_blocked(self):
        name, tok = account()
        call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        st, r = call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex, device="pc-vom-kumpel")
        self.assertEqual((st, r["error"]), (403, "new_device")); self.assertNotIn("token", r)
        # Sitzung (Token) kopiert und auf anderem Rechner benutzt -> abgelehnt
        st, r = call("GET", "/api/license/status", session=tok, device="pc-vom-kumpel")
        self.assertEqual((st, r["error"]), (401, "device_mismatch"))
        self.assertIn("kickbuilder", call("GET", "/api/license/status", session=tok)[1]["products"], "Besitzer bleibt ungestoert")

    def test_24_single_session_per_account(self):
        name, tok = account()
        st, r = call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex)
        self.assertEqual(st, 200)
        self.assertEqual(call("GET", "/api/license/status", session=tok)[0], 401, "nur EINE Sitzung pro Konto")
        self.assertEqual(call("GET", "/api/license/status", session=r["token"])[0], 200)

    def test_25_device_change_limit_and_admin_release(self):
        name, tok, code = account(full=True)
        for dev in ["dev-b", "dev-c"]:
            st, t = call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex, device=dev)
            st, r = call("POST", "/api/account/device", {"ticket": t["ticket"], "code": code}, device=dev)
            self.assertEqual(st, 200, r); code = r["recoveryCode"]
        st, t = call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex, device="dev-d")
        self.assertEqual(t["changesLeft"], 0)
        st, r = call("POST", "/api/account/device", {"ticket": t["ticket"], "code": code}, device="dev-d")
        self.assertEqual((st, r["error"]), (429, "device_limit"))
        self.assertEqual(call("POST", "/api/admin/users/device", {"username": name})[0], 401, "nur Admin")
        st, r = call("POST", "/api/admin/users/device", {"username": name}, admin=True)
        self.assertTrue(r["ok"])
        st, r = call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex, device="dev-d")
        self.assertEqual(st, 200, "nach Admin-Freigabe wird der neue Rechner Hauptgeraet")

    def test_26_ticket_single_use_and_wrong_code(self):
        name, tok, code = account(full=True)
        st, t = call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex, device="dev-x")
        self.assertEqual(call("POST", "/api/account/device", {"ticket": t["ticket"], "code": "R-AAAA-AAAA-AAAA-AAAA"}, device="dev-x")[1]["error"], "invalid_code")
        self.assertEqual(call("POST", "/api/account/device", {"ticket": "erfunden", "code": code}, device="dev-x")[1]["error"], "ticket_expired")
        self.assertEqual(call("POST", "/api/account/device", {"ticket": t["ticket"], "code": code}, device="dev-x")[0], 200)
        self.assertEqual(call("POST", "/api/account/device", {"ticket": t["ticket"], "code": code}, device="dev-x")[1]["error"], "ticket_expired")
        self.assertEqual(call("GET", "/api/license/status", session=tok)[0], 401, "altes Geraet abgemeldet")

    def test_27_forgot_password_on_new_computer(self):
        name, tok, code = account(full=True)
        st, r = call("POST", "/api/account/reset", {"username": name, "code": code, "password": "neu-am-pc-2"}, device="neuer-pc")
        self.assertEqual(st, 200, r)
        self.assertEqual(call("GET", "/api/license/status", session=tok)[0], 401, "altes Geraet abgemeldet")
        self.assertEqual(call("GET", "/api/license/status", session=r["token"], device="neuer-pc")[0], 200)

    def test_28_security_events_visible_to_admin(self):
        name, tok = account()
        call("POST", "/api/account/login", {"username": name, "password": "geheim-123"}, ip=uuid.uuid4().hex, device="fremd")
        call("GET", "/api/license/status", session=tok, device="fremd")
        call("POST", "/api/account/login", {"username": name, "password": "falsch-falsch"}, ip=uuid.uuid4().hex)
        ev = [e["kind"] for e in call("GET", "/api/admin/security", admin=True)[1]["events"] if e["username"] == name]
        for k in ["NEW_DEVICE_BLOCKED", "SESSION_OTHER_DEVICE", "LOGIN_FAILED"]: self.assertIn(k, ev)
        self.assertEqual(call("GET", "/api/admin/security")[0], 401)

    def test_29_unrevoke_restores_access(self):
        name, tok = account()
        r = new_key(); key, lid = r["key"], r["id"]
        call("POST", "/api/license/redeem", {"key": key, "device": "dev-a"}, session=tok)
        call("POST", f"/api/admin/licenses/{lid}/revoke", {"reason": "test"}, admin=True)
        st, s1 = call("GET", "/api/license/status", session=tok)
        self.assertNotIn("kickbuilder", s1.get("products", []))
        st, u = call("POST", f"/api/admin/licenses/{lid}/unrevoke", {}, admin=True)
        self.assertEqual(st, 200, u)
        st, s2 = call("GET", "/api/license/status", session=tok)
        self.assertIn("kickbuilder", s2["products"]); verify(s2["proof"])
        st, lst = call("GET", "/api/admin/licenses", admin=True)
        self.assertEqual(next(l for l in lst["licenses"] if l["id"] == lid)["status"], "REDEEMED")

    def test_30_unrevoke_unused_key_is_redeemable_again(self):
        r = new_key(); lid, key = r["id"], r["key"]
        call("POST", f"/api/admin/licenses/{lid}/revoke", {}, admin=True)
        name, tok = account()
        st, x = call("POST", "/api/license/redeem", {"key": key, "device": "dev-a"}, session=tok, ip=uuid.uuid4().hex)
        self.assertNotEqual(st, 200)
        call("POST", f"/api/admin/licenses/{lid}/unrevoke", {}, admin=True)
        st, x = call("POST", "/api/license/redeem", {"key": key, "device": "dev-a"}, session=tok, ip=uuid.uuid4().hex)
        self.assertEqual(st, 200, x); self.assertIn("kickbuilder", x["products"])

    def test_31_delete_license_entry(self):
        r = new_key(); lid = r["id"]
        st, x = call("POST", f"/api/admin/licenses/{lid}/delete", {}, admin=True)
        self.assertEqual(st, 200, x)
        st, lst = call("GET", "/api/admin/licenses", admin=True)
        self.assertFalse(any(l["id"] == lid for l in lst["licenses"]))
        name, tok = account(); r2 = new_key()
        call("POST", "/api/license/redeem", {"key": r2["key"], "device": "dev-a"}, session=tok)
        st, x = call("POST", f"/api/admin/licenses/{r2['id']}/delete", {}, admin=True)
        self.assertEqual(st, 409, "aktive Lizenz darf nicht geloescht werden")
        self.assertEqual(call("POST", f"/api/admin/licenses/{r2['id']}/delete", {})[0], 401, "nur mit Admin-Passwort")

    def test_32_delete_user(self):
        name, tok = account()
        r = new_key(); call("POST", "/api/license/redeem", {"key": r["key"], "device": "dev-a"}, session=tok)
        st, us = call("GET", "/api/admin/users", admin=True)
        row = next(u for u in us["users"] if u["username"] == name)
        self.assertEqual(row["active"], 1)
        st, x = call("POST", "/api/admin/users/delete", {"username": name}, admin=True)
        self.assertEqual(st, 200, x)
        st, us = call("GET", "/api/admin/users", admin=True)
        self.assertFalse(any(u["username"] == name for u in us["users"]))
        self.assertEqual(call("GET", "/api/license/status", session=tok)[0], 401, "Sitzung des geloeschten Kontos ist ungueltig")
        self.assertNotEqual(login(name, "geheim-123")[0], 200)
        st, lst = call("GET", "/api/admin/licenses", admin=True)
        lic = next(l for l in lst["licenses"] if l["id"] == r["id"])
        self.assertEqual(lic["status"], "REVOKED"); self.assertIn("gelöscht", lic["admin_note"])
        # Name ist wieder frei, Lizenz kann entsperrt und neu eingeloest werden
        st, rr = call("POST", "/api/account/register", {"username": name, "password": "geheim-456", "device": "dev-b"}, ip=uuid.uuid4().hex)
        self.assertEqual(st, 200, rr)
        call("POST", f"/api/admin/licenses/{r['id']}/unrevoke", {}, admin=True)
        st, x = call("POST", "/api/license/redeem", {"key": r["key"], "device": "dev-b"}, session=rr["token"], device="dev-b", ip=uuid.uuid4().hex)
        self.assertEqual(st, 200, x)
        self.assertEqual(call("POST", "/api/admin/users/delete", {"username": "gibtesnicht99"}, admin=True)[0], 404)

    # ------------------------------------------------------------ Supporter-Liste (Opt-in)
    def test_33_two_separate_products(self):
        name, tok = account()
        nova = new_key(product="novastage")["key"]
        self.assertRegex(nova, r"^NS-[0-9A-Z]{5}(-[0-9A-Z]{5}){4}$")
        st, r = call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        self.assertEqual((r["products"], r["product"]), (["kickbuilder"], "kickbuilder"), "Kick Builder schaltet NovaStage nicht frei")
        st, r = call("POST", "/api/license/redeem", {"key": "KB" + nova[2:]}, session=tok)
        self.assertEqual(r["error"], "invalid_key", "umbenannter Schluessel gilt nicht")
        st, r = call("POST", "/api/license/redeem", {"key": nova.lower()}, session=tok)
        self.assertEqual((sorted(r["products"]), r["product"]), (["kickbuilder", "novastage"], "novastage"))
        self.assertEqual(sorted(verify(r["proof"])["p"]), ["kickbuilder", "novastage"])
        _, other = account()
        st, r = call("POST", "/api/license/redeem", {"key": new_key(product="novastage")["key"]}, session=other)
        self.assertEqual(verify(r["proof"])["p"], ["novastage"])

    def test_34_admin_grant(self):
        name, tok = account()
        self.assertEqual(call("POST", "/api/admin/users/grant", {"username": name, "product": "novastage"})[0], 401)
        self.assertEqual(call("POST", "/api/admin/users/grant", {"username": name, "product": "constructor"}, admin=True)[1]["error"], "unknown_product")
        self.assertEqual(call("POST", "/api/admin/users/grant", {"username": "gibtsnicht99", "product": "novastage"}, admin=True)[0], 404)
        st, r = call("POST", "/api/admin/users/grant", {"username": name.upper(), "product": "novastage"}, admin=True)
        self.assertTrue(r["ok"], r)
        self.assertEqual(call("GET", "/api/license/status", session=tok)[1]["products"], ["novastage"])
        self.assertEqual(call("POST", "/api/admin/users/grant", {"username": name, "product": "novastage"}, admin=True)[1]["error"], "already_owned")
        u = next(u for u in call("GET", "/api/admin/users", admin=True)[1]["users"] if u["username"] == name)
        self.assertEqual(u["products"], "novastage")
        lic = next(l for l in call("GET", "/api/admin/licenses", admin=True)[1]["licenses"] if l["username"] == name)
        call("POST", "/api/admin/licenses/%d/revoke" % lic["id"], {}, admin=True)
        self.assertEqual(call("GET", "/api/license/status", session=tok)[1]["products"], [])
        # nach einer Sperre geht ein neuer Schluessel wieder
        st, r = call("POST", "/api/license/redeem", {"key": new_key(product="novastage")["key"]}, session=tok)
        self.assertEqual((st, r.get("products")), (200, ["novastage"]), r)

    def test_40_supporter_opt_in_only(self):
        name, tok = account("s")
        st, x = call("POST", "/api/account/supporter", {"name": "Tekkno", "visible": True}, session=tok)
        self.assertEqual(st, 403, "ohne Kick Builder kein Eintrag"); self.assertEqual(x["error"], "not_owner")
        r = new_key(note="GEHEIME NOTIZ discord: privat#1"); call("POST", "/api/license/redeem", {"key": r["key"], "device": "dev-a"}, session=tok)
        st, pub = call("GET", "/api/supporters")
        self.assertEqual(st, 200)
        self.assertFalse(any("GEHEIME" in s["name"] or s["name"] == name for s in pub["supporters"]), "ohne Zustimmung nie in der Liste, Admin-Notiz nie oeffentlich")
        self.assertGreaterEqual(pub["others"], 1, "zaehlt als weiterer Supporter")
        st, x = call("POST", "/api/account/supporter", {"name": "  OSTLER  Fan_99 ", "visible": True}, session=tok)
        self.assertEqual(st, 200, x); self.assertEqual(x["supporter"]["name"], "OSTLER Fan_99")
        st, pub = call("GET", "/api/supporters")
        self.assertIn("OSTLER Fan_99", [s["name"] for s in pub["supporters"]], "sofort nach dem Eintragen sichtbar")
        st, stt = call("GET", "/api/license/status", session=tok)
        self.assertEqual(stt["supporter"]["name"], "OSTLER Fan_99")
        for bad in ["x", "a" * 33, "https://evil", "@everyone", "<script>", "discord.gg/abc"]:
            self.assertEqual(call("POST", "/api/account/supporter", {"name": bad, "visible": True}, session=tok)[1].get("error"), "bad_name", bad)
        self.assertEqual(call("POST", "/api/account/supporter", {"name": "Jürgen Ölmann", "visible": True}, session=tok)[0], 200, "Umlaute erlaubt")
        # austragen -> weg
        st, x = call("POST", "/api/account/supporter", {"visible": False}, session=tok)
        self.assertEqual(st, 200); self.assertIsNone(x["supporter"])
        st, pub = call("GET", "/api/supporters")
        self.assertNotIn("Jürgen Ölmann", [s["name"] for s in pub["supporters"]])

    def test_41_supporter_admin_hide_and_revoke(self):
        name, tok = account("s")
        r = new_key(); call("POST", "/api/license/redeem", {"key": r["key"], "device": "dev-a"}, session=tok)
        nm = "Hide" + uuid.uuid4().hex[:6]
        call("POST", "/api/account/supporter", {"name": nm, "visible": True}, session=tok)
        self.assertIn(nm, [s["name"] for s in call("GET", "/api/supporters")[1]["supporters"]])
        self.assertEqual(call("POST", "/api/admin/supporters/hide", {"username": name, "hidden": True})[0], 401, "nur Admin")
        st, x = call("POST", "/api/admin/supporters/hide", {"username": name, "hidden": True}, admin=True)
        self.assertEqual(st, 200, x)
        self.assertNotIn(nm, [s["name"] for s in call("GET", "/api/supporters")[1]["supporters"]], "ausgeblendet")
        st, lst = call("GET", "/api/admin/supporters", admin=True)
        self.assertTrue(any(s["username"] == name and s["hidden_by_admin"] == 1 for s in lst["supporters"]))
        call("POST", "/api/admin/supporters/hide", {"username": name, "hidden": False}, admin=True)
        self.assertIn(nm, [s["name"] for s in call("GET", "/api/supporters")[1]["supporters"]])
        # gesperrte Lizenz -> nicht mehr in der Liste
        call("POST", f"/api/admin/licenses/{r['id']}/revoke", {"reason": "test"}, admin=True)
        self.assertNotIn(nm, [s["name"] for s in call("GET", "/api/supporters")[1]["supporters"]], "nur aktive Kaeufer")
        # Konto loeschen -> Eintrag weg
        call("POST", "/api/admin/users/delete", {"username": name}, admin=True)
        st, lst = call("GET", "/api/admin/supporters", admin=True)
        self.assertFalse(any(s["username"] == name for s in lst["supporters"]))

    # ---- Sicherheit
    def test_50_admin_brute_force(self):
        ip = "203.0.113.7"
        for _ in range(10): self.assertEqual(call("GET", "/api/admin/users", admin="falsch-" + uuid.uuid4().hex, ip=ip)[0], 401)
        self.assertEqual(call("GET", "/api/admin/users", admin=True, ip=ip)[0], 401, "nach 10 falschen Versuchen hilft auch das richtige Passwort nicht")
        self.assertEqual(call("GET", "/api/admin/users", admin=True)[0], 200, "andere Anschluesse sind nicht betroffen")

    def test_51_ipv6_block_counts_as_one(self):
        for i in range(10): call("GET", "/api/admin/users", admin="falsch", ip="2001:db8:1:2::%x" % (i + 1))
        self.assertEqual(call("GET", "/api/admin/users", admin=True, ip="2001:db8:1:2:abcd::9")[0], 401)
        self.assertEqual(call("GET", "/api/admin/users", admin=True, ip="2001:db8:1:3::9")[0], 200)

    def test_52_credential_stuffing(self):
        ip = "203.0.113.8"; codes = [call("POST", "/api/account/login", {"username": "nutzer%d" % i, "password": "falsch-123"}, ip=ip)[0] for i in range(41)]
        self.assertEqual((codes[0], codes[39], codes[40]), (401, 401, 429))

    def test_53_oversized_and_broken_bodies(self):
        big = {"username": "a" * 6000, "password": "x" * 10}
        self.assertEqual(call("POST", "/api/account/login", big)[1]["error"], "bad_request")
        self.assertEqual(call("POST", "/api/report", {"message": "x" * 900000})[0], 413)
        for path in ("/api/report", "/api/ping", "/api/account/register", "/api/account/login", "/api/account/reset", "/api/account/device"):
            for raw in (b"null", b"[]", b"{", b"123", b'"x"', b"\xff\xfe"):
                req = urllib.request.Request(BASE + path, method="POST", data=raw, headers={"content-type": "application/json", "cf-connecting-ip": uuid.uuid4().hex})
                try: st = urllib.request.urlopen(req, timeout=30).status
                except urllib.error.HTTPError as e: st = e.code
                self.assertLess(st, 500, (path, raw))

    def test_54_sql_and_html_in_input(self):
        for evil in ("x' OR '1'='1", "admin'--", "<script>alert(1)</script>"):
            self.assertEqual(call("POST", "/api/account/register", {"username": evil, "password": "geheim-123", "device": "d"})[1]["error"], "bad_username")
            self.assertEqual(call("POST", "/api/account/login", {"username": evil, "password": "geheim-123", "device": "d"})[0], 401)
        st, r = call("POST", "/api/admin/licenses", {"product": "kickbuilder", "note": "<img src=x onerror=alert(1)>"}, admin=True); self.assertTrue(r["ok"])

    def test_55_no_foreign_access(self):
        name, tok = account(); _, other = account()
        for path, body in (("/api/admin/users", None), ("/api/admin/licenses", None), ("/api/stats", None), ("/api/reports", None), ("/api/own", None)):
            self.assertEqual(call("GET", path, session=tok)[0], 401, path)
        self.assertEqual(call("GET", "/api/license/status", session=tok, device="anderes-geraet")[1]["error"], "device_mismatch")
        self.assertEqual(call("GET", "/api/license/status", session=other)[1]["username"] == name, False)

    def test_56_security_headers(self):
        for path in ("/", "/admin", "/gibtsnicht", "/api/supporters"):
            try: r = urllib.request.urlopen(BASE + path, timeout=30)
            except urllib.error.HTTPError as e: r = e
            self.assertIn("max-age", r.headers["strict-transport-security"]); self.assertEqual(r.headers["x-content-type-options"], "nosniff")
            if "html" in r.headers["content-type"]:
                self.assertIn("frame-ancestors 'none'", r.headers["content-security-policy"]); self.assertIn("default-src 'none'", r.headers["content-security-policy"])
        page = urllib.request.urlopen(BASE + "/admin", timeout=30).read().decode(); self.assertIn('integrity="sha384-', page)

if __name__ == "__main__":
    unittest.main(verbosity=2)
