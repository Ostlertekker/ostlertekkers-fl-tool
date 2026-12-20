"""Tests des Lizenz-Servers gegen einen lokal laufenden Worker (wrangler dev).
Start:  OTFL_SERVER=http://localhost:8799 OTFL_ADMIN=<passwort> OTFL_PUBKEY=<pem> python3 test_license_server.py
"""
import base64, json, os, sys, threading, unittest, urllib.request, urllib.error, uuid
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding

BASE = os.environ.get("OTFL_SERVER", "http://localhost:8799")
ADMIN = os.environ.get("OTFL_ADMIN", "testadmin123")
PUB = serialization.load_pem_public_key(open(os.environ["OTFL_PUBKEY"], "rb").read())

def call(method, path, body=None, session=None, admin=False, device=None, ip=None):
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

def account(prefix="u"):
    name = (prefix + uuid.uuid4().hex[:10]).lower()
    st, r = call("POST", "/api/account/register", {"username": name, "password": "geheim-123", "device": "dev-a"}, ip=uuid.uuid4().hex)
    assert st == 200 and r["ok"], r
    return name, r["token"]

def new_key(note="test"):
    st, r = call("POST", "/api/admin/licenses", {"product": "kickbuilder", "note": note}, admin=True)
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

    def test_07_09_restore_after_reinstall_and_second_device(self):
        name, tok = account()
        call("POST", "/api/license/redeem", {"key": new_key()["key"]}, session=tok)
        # Neuinstallation / zweites Geraet: nur neu anmelden, kein neuer Schluessel
        st, r = call("POST", "/api/account/login", {"username": name, "password": "geheim-123", "device": "dev-b"}, ip=uuid.uuid4().hex)
        self.assertEqual(st, 200)
        st, s = call("GET", "/api/license/status", session=r["token"], device="dev-b")
        self.assertIn("kickbuilder", s["products"]); self.assertEqual(verify(s["proof"])["d"], "dev-b")
        st, s1 = call("GET", "/api/license/status", session=tok, device="dev-a")          # erstes Geraet bleibt gueltig
        self.assertIn("kickbuilder", s1["products"])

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

if __name__ == "__main__":
    unittest.main(verbosity=2)
