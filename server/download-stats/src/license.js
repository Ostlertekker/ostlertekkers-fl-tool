// ===================================================================== Lizenzsystem (Kick Builder, NovaStage)
// Konten, einmalige Lizenzschluessel, serverseitige Pruefung und signierter Offline-Nachweis.
//
// Oeffentlich (App):
//   POST /api/account/register   {username, password}            -> {ok, token, username}
//   POST /api/account/login      {username, password}            -> {ok, token, username}
//   POST /api/account/logout     (Authorization: Session <token>)
//   POST /api/account/recovery   (Authorization: Session) -> {ok, recoveryCode}   neuer Wiederherstellungscode
//   POST /api/account/reset      {username, code, password} -> {ok, token, username, recoveryCode}
//   POST /api/account/device     {ticket, code}            -> Geraetewechsel bestaetigen (Wiederherstellungscode)
//
// Ein Konto = eine Person = EIN Hauptgeraet. Anmeldung von einem anderen Geraet -> {error:"new_device", ticket}
// ohne Sitzung. Erst mit dem Wiederherstellungscode wird gewechselt: altes Geraet + alle Sitzungen widerrufen.
// Jede Sitzung ist an ihr Geraet gebunden (Header X-Device); kopierte Sitzungen funktionieren woanders nicht.
//   GET  /api/license/status     (Authorization: Session <token>) -> {ok, username, products, proof, supporter}
//   POST /api/account/supporter  {name, visible} (Session, nur mit Kick Builder) -> {ok, supporter}   Opt-in Supporter-Liste
//   GET  /api/supporters         oeffentlich: {ok, supporters:[{name, since}], others}
//   GET  /api/admin/supporters   Liste mit Benutzernamen
//   POST /api/admin/supporters/hide {username, hidden}
//   POST /api/license/redeem     {key} (Authorization: Session)  -> {ok, products, proof} | {ok:false, error}
// Nur Admin (Authorization: Bearer <ADMIN_PASSWORD>):
//   GET  /api/admin/licenses             Liste
//   POST /api/admin/licenses             {product, note} -> {key} (Schluessel wird NUR hier einmal gezeigt)
//   POST /api/admin/licenses/<id>/revoke {reason}
//   POST /api/admin/licenses/<id>/unrevoke            (Sperre aufheben)
//   POST /api/admin/licenses/<id>/delete              (Eintrag loeschen, nicht bei aktiven Lizenzen)
//   GET  /api/admin/users                             (Konten mit letzter Aktivitaet)
//   POST /api/admin/users/delete {username}           (Konto loeschen)
//   POST /api/admin/licenses/<id>/assign {username}       (nur noch nicht eingeloeste)
//   POST /api/admin/users/grant          {username, product, note}   Konto direkt freischalten, ohne Schluessel
//   GET  /api/admin/audit                Protokoll
//   POST /api/admin/users/reset          {username} -> {code}  Reset-Code fuer ein Konto (48 h, einmalig)
//   POST /api/admin/users/device         {username}            Hauptgeraet freigeben (Verlust/Defekt)
//   GET  /api/admin/security             Sicherheits-Signale
//
// Secret LICENSE_PRIVATE_KEY: RSA-Schluessel (PKCS#8, PEM) - wird von deploy.sh auf deinem Mac erzeugt.
// Der passende oeffentliche Schluessel steckt in der App und prueft den Offline-Nachweis.

// Jedes Produkt hat eigene Schluessel und wird einzeln freigeschaltet. novastage gilt fuer NovaStage UND APC Mini MK2.
export const PRODUCTS = { kickbuilder: "Kick Builder", novastage: "NovaStage + APC Mini MK2" };
const PREFIXES = { kickbuilder: "KB", novastage: "NS" };

const PBKDF2_ITERATIONS = 20000;           // passt in das CPU-Limit von Cloudflare; je Nutzer gespeichert
const SESSION_DAYS = 365;
const PROOF_DAYS = 3;                      // so lange funktioniert der Kick Builder offline (kurz: altes Geraet verliert schnell den Zugriff)
const DEVICE_CHANGES_PER_30_DAYS = 2;      // danach nur noch per Admin-Freigabe
const TICKET_MINUTES = 10;
const ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   // Crockford Base32 (ohne I, L, O, U)

const enc = new TextEncoder();
const now = () => Math.floor(Date.now() / 1000);
const reply = (data, status = 200) =>
  new Response(JSON.stringify(data), { status, headers: { "content-type": "application/json; charset=utf-8",
                                                          "cache-control": "no-store", "x-content-type-options": "nosniff" } });
const fail = (error, status = 400, extra = {}) => reply({ ok: false, error, ...extra }, status);

// ------------------------------------------------------------------ Hilfen
const hex = buf => [...new Uint8Array(buf)].map(b => b.toString(16).padStart(2, "0")).join("");
const b64url = bytes => btoa(String.fromCharCode(...new Uint8Array(bytes))).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
const random = n => crypto.getRandomValues(new Uint8Array(n));
export const sha256 = async s => hex(await crypto.subtle.digest("SHA-256", enc.encode(s)));

function equalHex(a, b) {                                   // zeitkonstanter Vergleich
  if (typeof a !== "string" || typeof b !== "string" || a.length !== b.length) return false;
  let d = 0;
  for (let i = 0; i < a.length; i++) d |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return d === 0;
}

async function pbkdf2(password, saltHex, iterations) {
  const key = await crypto.subtle.importKey("raw", enc.encode(password), "PBKDF2", false, ["deriveBits"]);
  const salt = new Uint8Array(saltHex.match(/../g).map(h => parseInt(h, 16)));
  return hex(await crypto.subtle.deriveBits({ name: "PBKDF2", hash: "SHA-256", salt, iterations }, key, 256));
}

// Passwort-Hash zusaetzlich mit einem Server-Geheimnis versiegeln ("Pepper", aus dem Lizenz-Schluessel abgeleitet). Wer nur die
// Datenbank kopiert, kann Passwoerter damit nicht durchprobieren. Alte Eintraege werden beim naechsten Anmelden umgestellt.
async function sealHash(env, hash) {
  if (!env.LICENSE_PRIVATE_KEY) return hash;
  const key = await crypto.subtle.importKey("raw", enc.encode("otfl-pepper|" + env.LICENSE_PRIVATE_KEY.replace(/\s+/g, "")), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  return "v2:" + hex(await crypto.subtle.sign("HMAC", key, enc.encode(hash)));
}
async function passwordFits(env, hash, stored) { return equalHex(String(stored).startsWith("v2:") ? await sealHash(env, hash) : hash, stored); }

// Lizenzschluessel: KB-XXXXX-XXXXX-XXXXX-XXXXX-XXXXX bzw. NS-... (25 Zeichen Base32 = 125 Bit Zufall)
export function newKey(product = "kickbuilder") {
  const bytes = random(25);
  let s = "";
  for (const b of bytes) s += ALPHABET[b & 31];
  return PREFIXES[product] + "-" + s.match(/.{5}/g).join("-");
}

export function normalizeKey(input) {
  let s = String(input || "").toUpperCase().replace(/[\s\-_]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1");
  const prefix = Object.values(PREFIXES).find(p => s.startsWith(p));
  if (!prefix) return null;
  s = s.slice(prefix.length);
  if (s.length !== 25 || [...s].some(c => !ALPHABET.includes(c))) return null;
  return prefix + s;
}

export const keyHash = canonical => sha256("otfl-license|" + canonical);

// Wiederherstellungscode: R-XXXX-XXXX-XXXX-XXXX (16 Zeichen Base32 = 80 Bit Zufall)
export function newRecoveryCode() {
  let s = "";
  for (const b of random(16)) s += ALPHABET[b & 31];
  return "R-" + s.match(/.{4}/g).join("-");
}

export function normalizeRecovery(input) {
  let s = String(input || "").toUpperCase().replace(/[\s\-_]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1");
  if (s.length === 17 && s.startsWith("R")) s = s.slice(1);      // mit oder ohne "R-" davor
  if (s.length !== 16 || [...s].some(c => !ALPHABET.includes(c))) return null;
  return "R" + s;
}

const recoveryHash = canonical => sha256("otfl-recovery|" + canonical);

async function issueRecovery(env, userId) {                // ersetzt den bisherigen eigenen Code
  const code = newRecoveryCode();
  await env.DB.batch([
    env.DB.prepare("DELETE FROM recovery_codes WHERE user_id = ? AND kind = 'user'").bind(userId),
    env.DB.prepare("INSERT INTO recovery_codes (user_id, code_hash, kind, created_at) VALUES (?, ?, 'user', ?)")
      .bind(userId, await recoveryHash(normalizeRecovery(code)), now()),
  ]);
  return code;
}

// Absender-Kennung fuer Limits: Hash mit Server-Geheimnis (ohne Geheimnis liesse sich eine IPv4-Adresse durch Ausprobieren zurueckrechnen).
// IPv6: ein Anschluss hat ein ganzes /64-Netz, darum zaehlt nur der vordere Teil.
export function sourceOf(request) {
  const ip = request.headers.get("cf-connecting-ip") || "local";
  if (!ip.includes(":")) return ip;
  const [head, tail] = ip.toLowerCase().split("::"), h = head.split(":").filter(Boolean), t = tail === undefined ? [] : tail.split(":").filter(Boolean);
  const all = tail === undefined ? h : [...h, ...Array(Math.max(0, 8 - h.length - t.length)).fill("0"), ...t];
  return all.slice(0, 4).map(x => x.replace(/^0+(?=.)/, "")).join(":");
}
export async function clientHash(env, request, salt) {
  return (await sha256(salt + "|" + (env.ADMIN_PASSWORD || "") + "|" + sourceOf(request))).slice(0, 24);
}

// Zu viele Versuche? (zaehlt jeden Versuch; nur Hashes, keine IP-Adressen)
export async function tooMany(env, key, max, windowSeconds) {
  const t = now();
  const r = await env.DB.prepare("SELECT COUNT(*) AS n FROM attempts WHERE key = ? AND ts > ?").bind(key, t - windowSeconds).first();
  await env.DB.prepare("INSERT INTO attempts (key, ts) VALUES (?, ?)").bind(key, t).run();
  if (Math.random() < 0.02) await env.DB.prepare("DELETE FROM attempts WHERE ts < ?").bind(t - 86400).run();
  return (r ? r.n : 0) >= max;
}

// Koerper lesen, aber hoechstens max Bytes (sonst null) - eine riesige Anfrage fuellt so nie den Speicher
export async function readLimited(request, max) {
  if (+(request.headers.get("content-length") || 0) > max) return null;
  if (!request.body) return "";
  const reader = request.body.getReader(), parts = []; let size = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    size += value.byteLength;
    if (size > max) { await reader.cancel().catch(() => {}); return null; }
    parts.push(value);
  }
  const all = new Uint8Array(size); let at = 0;
  for (const p of parts) { all.set(p, at); at += p.byteLength; }
  return new TextDecoder().decode(all);
}

async function readJson(request) {
  const text = await readLimited(request, 4096);
  if (text === null) return null;
  try { const v = JSON.parse(text); return v && typeof v === "object" ? v : null; } catch { return null; }
}

async function audit(env, licenseId, who, action, metadata) {
  await env.DB.prepare("INSERT INTO license_audit_logs (license_id, admin_id, action, timestamp, metadata) VALUES (?, ?, ?, ?, ?)")
    .bind(licenseId ?? null, who, action, now(), metadata ? JSON.stringify(metadata) : null).run();
}

// ------------------------------------------------------------------ Signierter Offline-Nachweis
function pemToDer(pem) {
  const body = String(pem).replace(/-----[^-]+-----/g, "").replace(/\s+/g, "");
  return Uint8Array.from(atob(body), c => c.charCodeAt(0));
}

async function signProof(env, payload) {
  if (!env.LICENSE_PRIVATE_KEY) return null;
  const key = await crypto.subtle.importKey("pkcs8", pemToDer(env.LICENSE_PRIVATE_KEY),
                                            { name: "RSASSA-PKCS1-v1_5", hash: "SHA-256" }, false, ["sign"]);
  const body = b64url(enc.encode(JSON.stringify(payload)));
  const sig = await crypto.subtle.sign("RSASSA-PKCS1-v1_5", key, enc.encode(body));
  return body + "." + b64url(sig);
}

async function productsOf(env, userId) {
  const rows = (await env.DB.prepare(
    `SELECT e.product_id FROM user_entitlements e JOIN licenses l ON l.id = e.license_id
     WHERE e.user_id = ? AND e.status = 'ACTIVE' AND l.status = 'REDEEMED' AND (l.expires_at IS NULL OR l.expires_at > ?)`)
    .bind(userId, now()).all()).results;
  return rows.map(r => r.product_id);
}

async function statusFor(env, user) {
  const products = await productsOf(env, user.id);
  const t = now();
  const proof = await signProof(env, { v: 1, u: user.id, n: user.username, d: user.device,
                                       p: products, iat: t, exp: t + PROOF_DAYS * 86400 });
  return { ok: true, username: user.username, products, proof, configured: !!env.LICENSE_PRIVATE_KEY,
           supporter: await supporterOf(env, user.id) };
}

// ------------------------------------------------------------------ Supporter-Liste (Opt-in)
const SUPPORT_PRODUCT = "kickbuilder";
async function supporterOf(env, userId) {
  const s = await env.DB.prepare("SELECT name, visible, hidden_by_admin FROM supporters WHERE user_id = ?").bind(userId).first();
  return s ? { name: s.name, visible: !!s.visible, hidden: !!s.hidden_by_admin } : null;
}
// Discord-Name: 2-32 Zeichen, Buchstaben (auch Umlaute), Ziffern, Leerzeichen, . _ - #; keine Links/Erwaehnungen
function cleanSupporterName(v) {
  const n = String(v || "").normalize("NFC").replace(/[\u0000-\u001f\u007f\u200b-\u200f\u2028-\u202e]/g, "").replace(/\s+/g, " ").trim();
  if (n.length < 2 || n.length > 32) return null;
  if (!/^[\p{L}\p{N} ._\-#]+$/u.test(n)) return null;
  if (/https?|www\.|discord\.gg|@everyone|@here/i.test(n)) return null;
  return n;
}
async function setSupporter(request, env, user) {
  if (await tooMany(env, "sup:" + user.id, 20, 3600)) return fail("rate_limited", 429);
  if (!(await productsOf(env, user.id)).includes(SUPPORT_PRODUCT)) return fail("not_owner", 403);
  const body = (await readJson(request)) || {};
  const visible = body.visible === true;
  if (!visible) {
    await env.DB.prepare("DELETE FROM supporters WHERE user_id = ?").bind(user.id).run();     // austragen = Name weg
    await audit(env, null, "user:" + user.id, "SUPPORTER_OFF", null);
    return reply({ ok: true, supporter: null });
  }
  const name = cleanSupporterName(body.name);
  if (!name) return fail("bad_name");
  await env.DB.prepare(`INSERT INTO supporters (user_id, name, visible, hidden_by_admin, updated_at) VALUES (?, ?, 1, 0, ?)
                        ON CONFLICT (user_id) DO UPDATE SET name = excluded.name, visible = 1, updated_at = excluded.updated_at`)
    .bind(user.id, name, now()).run();
  await audit(env, null, "user:" + user.id, "SUPPORTER_ON", { name });
  return reply({ ok: true, supporter: await supporterOf(env, user.id) });
}
// Oeffentliche Liste: nur Kaeufer mit aktiver Lizenz, die zugestimmt haben; Rest nur als Anzahl
export async function publicSupporters(env) {
  const t = now();
  const active = `FROM user_entitlements e JOIN licenses l ON l.id = e.license_id
                  WHERE e.product_id = ? AND e.status = 'ACTIVE' AND l.status = 'REDEEMED' AND (l.expires_at IS NULL OR l.expires_at > ?)`;
  const list = (await env.DB.prepare(`SELECT s.name, e.granted_at AS since FROM supporters s
                  JOIN user_entitlements e ON e.user_id = s.user_id JOIN licenses l ON l.id = e.license_id
                  WHERE e.product_id = ? AND e.status = 'ACTIVE' AND l.status = 'REDEEMED' AND (l.expires_at IS NULL OR l.expires_at > ?)
                    AND s.visible = 1 AND s.hidden_by_admin = 0
                  ORDER BY e.granted_at ASC LIMIT 2000`).bind(SUPPORT_PRODUCT, t).all()).results;
  const total = await env.DB.prepare("SELECT COUNT(*) AS n " + active).bind(SUPPORT_PRODUCT, t).first();
  const n = total ? total.n : 0;
  return { ok: true, supporters: list.map(r => ({ name: r.name, since: r.since })), others: Math.max(0, n - list.length), updated: t };
}
async function adminSupporters(env) {
  return (await env.DB.prepare(`SELECT u.username, s.name, s.visible, s.hidden_by_admin, s.updated_at FROM supporters s
                                JOIN users u ON u.id = s.user_id ORDER BY s.updated_at DESC LIMIT 2000`).all()).results;
}
async function adminHideSupporter(request, env) {
  const body = (await readJson(request)) || {};
  const username = String(body.username || "").trim().toLowerCase();
  const user = await env.DB.prepare("SELECT id FROM users WHERE username = ?").bind(username).first();
  if (!user) return fail("user_not_found", 404);
  await env.DB.prepare("UPDATE supporters SET hidden_by_admin = ? WHERE user_id = ?").bind(body.hidden ? 1 : 0, user.id).run();
  await audit(env, null, "admin", body.hidden ? "SUPPORTER_HIDE" : "SUPPORTER_SHOW", { username });
  return reply({ ok: true });
}

// ------------------------------------------------------------------ Geraete und Sicherheits-Signale
const deviceOf = v => String(v || "").trim().slice(0, 64);
const deviceHash = d => sha256("otfl-device|" + d);

async function event(env, userId, kind, detail) {
  await env.DB.prepare("INSERT INTO security_events (user_id, kind, at, detail) VALUES (?, ?, ?, ?)")
    .bind(userId ?? null, kind, now(), detail ? JSON.stringify(detail) : null).run();
}

async function activeDevice(env, userId) {
  return env.DB.prepare("SELECT id, device_hash FROM devices WHERE user_id = ? AND status = 'ACTIVE'").bind(userId).first();
}

// Geraet als Hauptgeraet eintragen; altes Geraet und ALLE Sitzungen widerrufen
async function makeMainDevice(env, userId, devHash, via) {
  const t = now();
  await env.DB.batch([
    env.DB.prepare("UPDATE devices SET status = 'REVOKED', revoked_at = ? WHERE user_id = ? AND status = 'ACTIVE'").bind(t, userId),
    env.DB.prepare("DELETE FROM sessions WHERE user_id = ?").bind(userId),
    env.DB.prepare("INSERT INTO devices (user_id, device_hash, status, via, registered_at) VALUES (?, ?, 'ACTIVE', ?, ?)").bind(userId, devHash, via, t),
  ]);
}

async function changesIn30Days(env, userId) {
  const r = await env.DB.prepare("SELECT COUNT(*) AS n FROM devices WHERE user_id = ? AND via = 'recovery' AND registered_at > ?")
    .bind(userId, now() - 30 * 86400).first();
  return r ? r.n : 0;
}

// grober Netz-Hash (/24 bzw. /48), nur um auffaellig haeufige Wechsel einer Sitzung zu bemerken - nie zum Sperren
async function netHash(env, request) {
  const ip = request.headers.get("cf-connecting-ip") || "";
  const prefix = ip.includes(":") ? ip.split(":").slice(0, 3).join(":") : ip.split(".").slice(0, 3).join(".");
  return (await sha256("otfl-net|" + (env.ADMIN_PASSWORD || "") + "|" + prefix)).slice(0, 16);
}

async function noteNetwork(env, request, tokenHash, userId) {
  const net = await netHash(env, request);
  const t = now();
  const row = await env.DB.prepare("SELECT last_net, changes, window_start FROM session_seen WHERE token_hash = ?").bind(tokenHash).first();
  if (!row) {
    await env.DB.prepare("INSERT INTO session_seen (token_hash, last_net, changes, window_start) VALUES (?, ?, 0, ?)").bind(tokenHash, net, t).run();
    return;
  }
  if (row.last_net === net) return;
  const fresh = t - row.window_start > 3600;
  const changes = fresh ? 1 : row.changes + 1;
  await env.DB.prepare("UPDATE session_seen SET last_net = ?, changes = ?, window_start = ? WHERE token_hash = ?")
    .bind(net, changes, fresh ? t : row.window_start, tokenHash).run();
  if (changes === 4) await event(env, userId, "NETWORK_HOPPING", { changesWithinHour: changes });   // nur Hinweis
}

// ------------------------------------------------------------------ Konten und Sitzungen
const validName = u => typeof u === "string" && /^[a-z0-9_.-]{3,24}$/.test(u);
const validPassword = p => typeof p === "string" && p.length >= 8 && p.length <= 128;

// Neue Sitzung: nur EINE pro Konto (alte Sitzungen desselben Geraets werden ersetzt)
async function newSession(env, userId, devHash) {
  const token = b64url(random(32));
  const t = now();
  await env.DB.batch([
    env.DB.prepare("DELETE FROM sessions WHERE user_id = ?").bind(userId),
    env.DB.prepare("INSERT INTO sessions (token_hash, user_id, device, created_at, last_seen, expires_at) VALUES (?, ?, ?, ?, ?, ?)")
      .bind(await sha256("session|" + token), userId, devHash, t, t, t + SESSION_DAYS * 86400),
  ]);
  return token;
}

// Angemeldeter Nutzer - nur mit gueltiger Sitzung, vom SELBEN Geraet, das gerade Hauptgeraet ist.
// Ergebnis: {user} oder {error} (not_logged_in | device_replaced | device_mismatch)
async function sessionUser(request, env) {
  const h = request.headers.get("authorization") || "";
  const token = h.startsWith("Session ") ? h.slice(8).trim() : "";
  if (!token || token.length > 100) return { error: "not_logged_in" };
  const tokenHash = await sha256("session|" + token);
  const row = await env.DB.prepare(
    `SELECT u.id, u.username, u.disabled, s.expires_at, s.device FROM sessions s JOIN users u ON u.id = s.user_id WHERE s.token_hash = ?`)
    .bind(tokenHash).first();
  if (!row) {
    return { error: "not_logged_in" };
  }
  if (row.disabled || row.expires_at < now()) return { error: "not_logged_in" };
  const devHash = await deviceHash(deviceOf(request.headers.get("x-device")));
  if (devHash !== row.device) {                                  // Sitzung auf ein anderes Geraet kopiert
    await event(env, row.id, "SESSION_OTHER_DEVICE", null);
    return { error: "device_mismatch" };
  }
  const main = await activeDevice(env, row.id);
  if (!main || main.device_hash !== row.device) return { error: "device_replaced" };
  await env.DB.prepare("UPDATE sessions SET last_seen = ? WHERE token_hash = ?").bind(now(), tokenHash).run();
  await noteNetwork(env, request, tokenHash, row.id);
  return { user: { id: row.id, username: row.username, tokenHash, devHash } };
}

async function register(request, env) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  const username = String(body.username || "").trim().toLowerCase();
  if (!validName(username)) return fail("bad_username");
  if (!validPassword(body.password)) return fail("bad_password");
  const device = deviceOf(body.device || request.headers.get("x-device"));
  if (!device) return fail("bad_request");
  if (await tooMany(env, "reg|" + (await clientHash(env, request, "reg")), 5, 3600)) return fail("rate_limited", 429);
  if (await env.DB.prepare("SELECT 1 FROM users WHERE username = ?").bind(username).first()) return fail("username_taken", 409);
  const salt = hex(random(16));
  const hash = await pbkdf2(body.password, salt, PBKDF2_ITERATIONS);
  let userId;
  try {
    const r = await env.DB.prepare("INSERT INTO users (username, pw_hash, pw_salt, pw_iter, created_at) VALUES (?, ?, ?, ?, ?)")
      .bind(username, await sealHash(env, hash), salt, PBKDF2_ITERATIONS, now()).run();
    userId = r.meta.last_row_id;
  } catch { return fail("username_taken", 409); }      // gleichzeitig angelegt
  const devHash = await deviceHash(device);
  await makeMainDevice(env, userId, devHash, "first");
  return reply({ ok: true, token: await newSession(env, userId, devHash), username,
                 recoveryCode: await issueRecovery(env, userId) });
}

async function login(request, env) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  const username = String(body.username || "").trim().toLowerCase();
  if (await tooMany(env, "login|" + (await clientHash(env, request, "login|" + username)), 10, 900)) return fail("rate_limited", 429);
  if (await tooMany(env, "login-ip|" + (await clientHash(env, request, "login-ip")), 40, 900)) return fail("rate_limited", 429);      // viele Namen von einem Anschluss
  const user = validName(username)
    ? await env.DB.prepare("SELECT id, username, pw_hash, pw_salt, pw_iter, disabled FROM users WHERE username = ?").bind(username).first()
    : null;
  // Auch ohne Konto rechnen, damit die Antwortzeit nichts verraet
  const hash = await pbkdf2(String(body.password || ""), user ? user.pw_salt : "00000000000000000000000000000000",
                            user ? user.pw_iter : PBKDF2_ITERATIONS);
  const fits = await passwordFits(env, hash, user ? user.pw_hash : "v2:" + "0".repeat(64));
  if (!user || user.disabled || !fits) {
    if (user) await event(env, user.id, "LOGIN_FAILED", null);
    return fail("wrong_login", 401);
  }
  if (!user.pw_hash.startsWith("v2:") && env.LICENSE_PRIVATE_KEY)
    await env.DB.prepare("UPDATE users SET pw_hash = ? WHERE id = ? AND pw_hash = ?").bind(await sealHash(env, hash), user.id, user.pw_hash).run();
  const device = deviceOf(body.device || request.headers.get("x-device"));
  if (!device) return fail("bad_request");
  const devHash = await deviceHash(device);
  const main = await activeDevice(env, user.id);
  if (!main) await makeMainDevice(env, user.id, devHash, "first");        // Konto ohne Geraet (z. B. nach Admin-Freigabe)
  else if (main.device_hash !== devHash) {
    // Unbekanntes Geraet: KEIN Zugriff. Wechsel nur mit Wiederherstellungscode.
    const ticket = b64url(random(24));
    await env.DB.prepare("INSERT INTO device_tickets (ticket_hash, user_id, device_hash, expires_at) VALUES (?, ?, ?, ?)")
      .bind(await sha256("ticket|" + ticket), user.id, devHash, now() + TICKET_MINUTES * 60).run();
    await event(env, user.id, "NEW_DEVICE_BLOCKED", null);
    const left = Math.max(0, DEVICE_CHANGES_PER_30_DAYS - (await changesIn30Days(env, user.id)));
    return fail("new_device", 403, { ticket, changesLeft: left });
  }
  return reply({ ok: true, token: await newSession(env, user.id, devHash), username: user.username });
}

// ------------------------------------------------------------------ Passwort zuruecksetzen
async function resetPassword(request, env) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  const username = String(body.username || "").trim().toLowerCase();
  if (await tooMany(env, "reset|" + (await clientHash(env, request, "reset|" + username)), 5, 3600)) return fail("rate_limited", 429);
  if (!validPassword(body.password)) return fail("bad_password");
  const canonical = normalizeRecovery(body.code);
  const user = validName(username) ? await env.DB.prepare("SELECT id, username, disabled FROM users WHERE username = ?").bind(username).first() : null;
  if (!canonical || !user || user.disabled) return fail("invalid_code");
  const hash = await recoveryHash(canonical);
  const row = await env.DB.prepare("SELECT id, kind, expires_at FROM recovery_codes WHERE user_id = ? AND code_hash = ?").bind(user.id, hash).first();
  if (!row) return fail("invalid_code");
  if (row.expires_at && row.expires_at <= now()) return fail("code_expired");
  const devHash = await deviceHash(deviceOf(body.device || request.headers.get("x-device")));
  const main = await activeDevice(env, user.id);
  const otherDevice = main && main.device_hash !== devHash;
  if (otherDevice && row.kind === "user" && (await changesIn30Days(env, user.id)) >= DEVICE_CHANGES_PER_30_DAYS) {
    await event(env, user.id, "DEVICE_LIMIT_REACHED", { via: "reset" });
    return fail("device_limit", 429);                  // Reset vom fremden Geraet = Geraetewechsel -> gleiches Limit
  }
  const salt = hex(random(16));
  const pw = await pbkdf2(body.password, salt, PBKDF2_ITERATIONS);
  // Einmalig: Code loeschen, neues Passwort setzen, alle alten Anmeldungen beenden (falls jemand Fremdes drin war)
  const used = await env.DB.prepare("DELETE FROM recovery_codes WHERE id = ?").bind(row.id).run();
  if (!used.meta.changes) return fail("invalid_code");                         // gleichzeitig schon benutzt
  await env.DB.batch([
    env.DB.prepare("UPDATE users SET pw_hash = ?, pw_salt = ?, pw_iter = ? WHERE id = ?").bind(await sealHash(env, pw), salt, PBKDF2_ITERATIONS, user.id),
    env.DB.prepare("DELETE FROM sessions WHERE user_id = ?").bind(user.id),
  ]);
  await audit(env, null, "user:" + user.id, "PASSWORD_RESET", { via: row.kind });
  if (!main) await makeMainDevice(env, user.id, devHash, "first");
  else if (otherDevice) {
    await makeMainDevice(env, user.id, devHash, row.kind === "admin" ? "admin" : "recovery");
    await event(env, user.id, "DEVICE_CHANGED", { via: row.kind, during: "reset" });
  }
  await event(env, user.id, "PASSWORD_RESET", { via: row.kind });
  return reply({ ok: true, token: await newSession(env, user.id, devHash), username: user.username,
                 recoveryCode: await issueRecovery(env, user.id) });
}

// Geraetewechsel: Ticket (vom Login) + Wiederherstellungscode (oder Reset-Code vom Admin)
async function confirmDevice(request, env) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  const ticketHash = await sha256("ticket|" + String(body.ticket || ""));
  const ticket = await env.DB.prepare("SELECT user_id, device_hash, expires_at FROM device_tickets WHERE ticket_hash = ?").bind(ticketHash).first();
  if (!ticket || ticket.expires_at <= now()) return fail("ticket_expired");
  if (await tooMany(env, "device|" + ticket.user_id, 5, 3600)) return fail("rate_limited", 429);
  const canonical = normalizeRecovery(body.code);
  const row = canonical ? await env.DB.prepare("SELECT id, kind, expires_at FROM recovery_codes WHERE user_id = ? AND code_hash = ?")
    .bind(ticket.user_id, await recoveryHash(canonical)).first() : null;
  if (!row) { await event(env, ticket.user_id, "DEVICE_CHANGE_WRONG_CODE", null); return fail("invalid_code"); }
  if (row.expires_at && row.expires_at <= now()) return fail("code_expired");
  if (row.kind === "user" && (await changesIn30Days(env, ticket.user_id)) >= DEVICE_CHANGES_PER_30_DAYS) {
    await event(env, ticket.user_id, "DEVICE_LIMIT_REACHED", null);
    return fail("device_limit", 429);
  }
  const used = await env.DB.prepare("DELETE FROM device_tickets WHERE ticket_hash = ?").bind(ticketHash).run();
  if (!used.meta.changes) return fail("ticket_expired");                        // schon benutzt
  await env.DB.prepare("DELETE FROM recovery_codes WHERE id = ?").bind(row.id).run();
  await makeMainDevice(env, ticket.user_id, ticket.device_hash, row.kind === "admin" ? "admin" : "recovery");
  await event(env, ticket.user_id, "DEVICE_CHANGED", { via: row.kind });
  await audit(env, null, "user:" + ticket.user_id, "DEVICE_CHANGE", { via: row.kind });
  const user = await env.DB.prepare("SELECT id, username FROM users WHERE id = ?").bind(ticket.user_id).first();
  return reply({ ok: true, token: await newSession(env, user.id, ticket.device_hash), username: user.username,
                 recoveryCode: await issueRecovery(env, user.id) });
}

async function adminReleaseDevice(request, env) {
  const body = (await readJson(request)) || {};
  const user = await env.DB.prepare("SELECT id, username FROM users WHERE username = ?").bind(String(body.username || "").trim().toLowerCase()).first();
  if (!user) return fail("user_not_found", 404);
  await env.DB.batch([
    env.DB.prepare("UPDATE devices SET status = 'REVOKED', revoked_at = ? WHERE user_id = ? AND status = 'ACTIVE'").bind(now(), user.id),
    env.DB.prepare("DELETE FROM sessions WHERE user_id = ?").bind(user.id),
  ]);
  await event(env, user.id, "ADMIN_DEVICE_RELEASE", null);
  await audit(env, null, "admin", "DEVICE_RELEASE", { username: user.username });
  return reply({ ok: true, username: user.username });
}

async function adminResetCode(request, env) {
  const body = (await readJson(request)) || {};
  const username = String(body.username || "").trim().toLowerCase();
  const user = await env.DB.prepare("SELECT id, username FROM users WHERE username = ?").bind(username).first();
  if (!user) return fail("user_not_found", 404);
  const code = newRecoveryCode();
  await env.DB.batch([
    env.DB.prepare("DELETE FROM recovery_codes WHERE user_id = ? AND kind = 'admin'").bind(user.id),
    env.DB.prepare("INSERT INTO recovery_codes (user_id, code_hash, kind, created_at, expires_at) VALUES (?, ?, 'admin', ?, ?)")
      .bind(user.id, await recoveryHash(normalizeRecovery(code)), now(), now() + 48 * 3600),
  ]);
  await audit(env, null, "admin", "RESET_CODE", { username: user.username });
  return reply({ ok: true, code, username: user.username, hours: 48 });
}

// ------------------------------------------------------------------ Einloesen
async function redeem(request, env, user) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  if (!env.LICENSE_PRIVATE_KEY) return fail("not_configured", 503);
  const ip = await clientHash(env, request, "redeem");
  if (await tooMany(env, "redeem-user|" + user.id, 10, 3600) || await tooMany(env, "redeem-ip|" + ip, 20, 3600))
    return fail("rate_limited", 429);
  const canonical = normalizeKey(body.key);
  if (!canonical) return fail("invalid_key");
  const lic = await env.DB.prepare("SELECT * FROM licenses WHERE key_hash = ?").bind(await keyHash(canonical)).first();
  if (!lic) return fail("invalid_key");
  const t = now();
  if (lic.status === "REVOKED") return fail("revoked");
  if (lic.status === "EXPIRED" || (lic.expires_at && lic.expires_at <= t)) return fail("expired");
  if (lic.status === "REDEEMED")
    return lic.user_id === user.id ? reply({ ...(await statusFor(env, user)), product: lic.product_id, already: true }) : fail("already_redeemed", 409);
  if ((await productsOf(env, user.id)).includes(lic.product_id)) return fail("already_owned", 409);   // Schluessel nicht verbrauchen

  // Atomar: nur EIN Konto kann den Schluessel bekommen (Transaktion; UNIQUE verhindert Doppelte)
  try {
    await env.DB.batch([
      env.DB.prepare("UPDATE licenses SET status = 'REDEEMED', user_id = ?, redeemed_at = ? WHERE id = ? AND status = 'CREATED'")
        .bind(user.id, t, lic.id),
      env.DB.prepare("DELETE FROM user_entitlements WHERE user_id = ? AND product_id = ? AND status = 'REVOKED'").bind(user.id, lic.product_id),   // alte Sperre blockiert keinen neuen Kauf
      env.DB.prepare(`INSERT INTO user_entitlements (user_id, product_id, license_id, granted_at)
                      SELECT ?, ?, ?, ? WHERE EXISTS (SELECT 1 FROM licenses WHERE id = ? AND status = 'REDEEMED' AND user_id = ?)`)
        .bind(user.id, lic.product_id, lic.id, t, lic.id, user.id),
    ]);
  } catch {
    return fail("already_owned", 409);
  }
  const check = await env.DB.prepare("SELECT status, user_id FROM licenses WHERE id = ?").bind(lic.id).first();
  if (!check || check.user_id !== user.id) return fail("already_redeemed", 409);       // jemand war schneller
  await audit(env, lic.id, "user:" + user.id, "REDEEM", { product: lic.product_id });
  return reply({ ...(await statusFor(env, user)), product: lic.product_id });
}

// ------------------------------------------------------------------ Admin
async function adminList(env) {
  return (await env.DB.prepare(
    `SELECT l.id, l.product_id, l.status, l.key_hint, l.created_at, l.redeemed_at, l.revoked_at, l.expires_at, l.admin_note,
            u.username FROM licenses l LEFT JOIN users u ON u.id = l.user_id ORDER BY l.id DESC LIMIT 500`).all()).results;
}

async function adminCreate(request, env) {
  const body = (await readJson(request)) || {};
  const product = String(body.product || "kickbuilder");
  if (!Object.hasOwn(PRODUCTS, product)) return fail("unknown_product");
  const note = String(body.note || "").slice(0, 300);
  for (let attempt = 0; attempt < 3; attempt++) {
    const key = newKey(product);
    const canonical = normalizeKey(key);
    try {
      const r = await env.DB.prepare("INSERT INTO licenses (key_hash, key_hint, product_id, status, created_at, admin_note) VALUES (?, ?, ?, 'CREATED', ?, ?)")
        .bind(await keyHash(canonical), key.slice(-4), product, now(), note).run();
      await audit(env, r.meta.last_row_id, "admin", "CREATE", { product, note });
      return reply({ ok: true, id: r.meta.last_row_id, key, product });
    } catch { /* extrem unwahrscheinlicher Doppel-Hash: neuer Versuch */ }
  }
  return fail("create_failed", 500);
}

async function adminRevoke(request, env, id) {
  const body = (await readJson(request)) || {};
  const lic = await env.DB.prepare("SELECT id, status FROM licenses WHERE id = ?").bind(id).first();
  if (!lic) return fail("not_found", 404);
  if (lic.status === "REVOKED") return reply({ ok: true });
  await env.DB.batch([
    env.DB.prepare("UPDATE licenses SET status = 'REVOKED', revoked_at = ? WHERE id = ?").bind(now(), id),
    env.DB.prepare("UPDATE user_entitlements SET status = 'REVOKED' WHERE license_id = ?").bind(id),
  ]);
  await audit(env, id, "admin", "REVOKE", { reason: String(body.reason || "").slice(0, 300), previous: lic.status });
  return reply({ ok: true });
}

// Gesperrte Lizenz wieder freigeben: war sie einem Konto zugeordnet, bekommt dieses Konto den Zugriff zurueck,
// sonst ist der Schluessel wieder einloesbar.
async function adminUnrevoke(env, id) {
  const lic = await env.DB.prepare("SELECT l.id, l.status, l.user_id, l.product_id, u.id AS uid FROM licenses l LEFT JOIN users u ON u.id = l.user_id WHERE l.id = ?").bind(id).first();
  if (!lic) return fail("not_found", 404);
  if (lic.status !== "REVOKED") return reply({ ok: true });
  const t = now();
  if (lic.uid) {
    if ((await productsOf(env, lic.uid)).includes(lic.product_id)) return fail("already_owned", 409);   // hat das Produkt inzwischen anders
    await env.DB.batch([
      env.DB.prepare("UPDATE licenses SET status = 'REDEEMED', revoked_at = NULL WHERE id = ?").bind(id),
      env.DB.prepare("UPDATE user_entitlements SET status = 'ACTIVE' WHERE license_id = ?").bind(id),
      env.DB.prepare(`INSERT INTO user_entitlements (user_id, product_id, license_id, granted_at)
                      SELECT ?, ?, ?, ? WHERE NOT EXISTS (SELECT 1 FROM user_entitlements WHERE license_id = ?)`).bind(lic.uid, lic.product_id, id, t, id),
    ]);
  } else {
    await env.DB.prepare("UPDATE licenses SET status = 'CREATED', revoked_at = NULL, user_id = NULL, redeemed_at = NULL WHERE id = ?").bind(id).run();
  }
  await audit(env, id, "admin", "UNREVOKE", { to: lic.uid ? "REDEEMED" : "CREATED" });
  return reply({ ok: true });
}

// Eintrag aus der Liste loeschen (nur gesperrte oder nie eingeloeste Schluessel)
async function adminDeleteLicense(env, id) {
  const lic = await env.DB.prepare("SELECT id, status FROM licenses WHERE id = ?").bind(id).first();
  if (!lic) return fail("not_found", 404);
  if (lic.status === "REDEEMED") return fail("still_active", 409);
  await env.DB.batch([
    env.DB.prepare("DELETE FROM user_entitlements WHERE license_id = ?").bind(id),
    env.DB.prepare("DELETE FROM license_audit_logs WHERE license_id = ?").bind(id),
    env.DB.prepare("DELETE FROM licenses WHERE id = ?").bind(id),
  ]);
  await audit(env, null, "admin", "DELETE_LICENSE", { id, status: lic.status });
  return reply({ ok: true });
}

// Konten fuer das Dashboard (mit letzter Aktivitaet)
async function adminUsers(env) {
  return (await env.DB.prepare(
    `SELECT u.id, u.username, u.created_at, u.disabled,
            (SELECT MAX(last_seen) FROM sessions s WHERE s.user_id = u.id) AS last_seen,
            (SELECT MAX(at) FROM security_events e WHERE e.user_id = u.id) AS last_event,
            (SELECT COUNT(*) FROM user_entitlements x WHERE x.user_id = u.id AND x.status = 'ACTIVE') AS active,
            (SELECT GROUP_CONCAT(x.product_id) FROM user_entitlements x JOIN licenses l ON l.id = x.license_id
              WHERE x.user_id = u.id AND x.status = 'ACTIVE' AND l.status = 'REDEEMED') AS products,
            (SELECT COUNT(*) FROM licenses l WHERE l.user_id = u.id) AS licenses
       FROM users u ORDER BY u.id DESC LIMIT 1000`).all()).results;
}

// Konto komplett loeschen: Anmeldungen, Geraete, Codes, Ereignisse und Freischaltungen.
// Lizenzen des Kontos bleiben als gesperrte Eintraege in der Liste (Notiz "Konto geloescht"), damit nichts verloren geht.
async function adminDeleteUser(request, env) {
  const body = (await readJson(request)) || {};
  const username = String(body.username || "").trim().toLowerCase();
  const user = await env.DB.prepare("SELECT id, username FROM users WHERE username = ?").bind(username).first();
  if (!user) return fail("user_not_found", 404);
  const t = now(), id = user.id;
  await env.DB.batch([
    env.DB.prepare("DELETE FROM session_seen WHERE token_hash IN (SELECT token_hash FROM sessions WHERE user_id = ?)").bind(id),
    env.DB.prepare("DELETE FROM sessions WHERE user_id = ?").bind(id),
    env.DB.prepare("DELETE FROM devices WHERE user_id = ?").bind(id),
    env.DB.prepare("DELETE FROM device_tickets WHERE user_id = ?").bind(id),
    env.DB.prepare("DELETE FROM recovery_codes WHERE user_id = ?").bind(id),
    env.DB.prepare("DELETE FROM security_events WHERE user_id = ?").bind(id),
    env.DB.prepare("DELETE FROM user_entitlements WHERE user_id = ?").bind(id),
    env.DB.prepare("DELETE FROM supporters WHERE user_id = ?").bind(id),
    env.DB.prepare(`UPDATE licenses SET status = CASE WHEN status = 'CREATED' THEN 'CREATED' ELSE 'REVOKED' END,
                    revoked_at = CASE WHEN status = 'CREATED' THEN revoked_at ELSE ? END, user_id = NULL,
                    admin_note = TRIM(COALESCE(admin_note, '') || ' (Konto ' || ? || ' gelöscht)') WHERE user_id = ?`).bind(t, user.username, id),
    env.DB.prepare("DELETE FROM users WHERE id = ?").bind(id),
  ]);
  await audit(env, null, "admin", "DELETE_USER", { username: user.username });
  return reply({ ok: true, username: user.username });
}

async function adminAssign(request, env, id) {
  const body = (await readJson(request)) || {};
  const username = String(body.username || "").trim().toLowerCase();
  const user = await env.DB.prepare("SELECT id, username FROM users WHERE username = ?").bind(username).first();
  if (!user) return fail("user_not_found", 404);
  const lic = await env.DB.prepare("SELECT * FROM licenses WHERE id = ?").bind(id).first();
  if (!lic) return fail("not_found", 404);
  if (lic.status !== "CREATED") return fail("not_assignable", 409);      // eingeloeste nie still uebertragen
  if ((await productsOf(env, user.id)).includes(lic.product_id)) return fail("already_owned", 409);
  const t = now();
  try {
    await env.DB.batch([
      env.DB.prepare("UPDATE licenses SET status = 'REDEEMED', user_id = ?, redeemed_at = ? WHERE id = ? AND status = 'CREATED'").bind(user.id, t, id),
      env.DB.prepare("DELETE FROM user_entitlements WHERE user_id = ? AND product_id = ? AND status = 'REVOKED'").bind(user.id, lic.product_id),   // alte Sperre blockiert keinen neuen Kauf
      env.DB.prepare(`INSERT INTO user_entitlements (user_id, product_id, license_id, granted_at)
                      SELECT ?, ?, ?, ? WHERE EXISTS (SELECT 1 FROM licenses WHERE id = ? AND status = 'REDEEMED' AND user_id = ?)`)
        .bind(user.id, lic.product_id, id, t, id, user.id),
    ]);
  } catch { return fail("already_owned", 409); }
  await audit(env, id, "admin", "ASSIGN", { username: user.username });
  return reply({ ok: true });
}

// Konto direkt freischalten: legt eine Lizenz an und ordnet sie sofort zu (der Schluessel wird nie gebraucht und nie gezeigt)
async function adminGrant(request, env) {
  const body = (await readJson(request)) || {};
  const product = String(body.product || "");
  if (!Object.hasOwn(PRODUCTS, product)) return fail("unknown_product");
  const username = String(body.username || "").trim().toLowerCase();
  const user = await env.DB.prepare("SELECT id, username FROM users WHERE username = ?").bind(username).first();
  if (!user) return fail("user_not_found", 404);
  if ((await productsOf(env, user.id)).includes(product)) return fail("already_owned", 409);
  const t = now(), key = newKey(product), hash = await keyHash(normalizeKey(key));
  const note = String(body.note || "Direkt freigeschaltet").slice(0, 300);
  try {
    await env.DB.batch([
      env.DB.prepare("DELETE FROM user_entitlements WHERE user_id = ? AND product_id = ? AND status = 'REVOKED'").bind(user.id, product),
      env.DB.prepare(`INSERT INTO licenses (key_hash, key_hint, product_id, status, user_id, created_at, redeemed_at, admin_note)
                      VALUES (?, ?, ?, 'REDEEMED', ?, ?, ?, ?)`).bind(hash, key.slice(-4), product, user.id, t, t, note),
      env.DB.prepare(`INSERT INTO user_entitlements (user_id, product_id, license_id, granted_at)
                      SELECT ?, ?, id, ? FROM licenses WHERE key_hash = ?`).bind(user.id, product, t, hash),
    ]);
  } catch { return fail("already_owned", 409); }
  await audit(env, null, "admin", "GRANT", { username: user.username, product });
  return reply({ ok: true, username: user.username, product });
}

// ------------------------------------------------------------------ Verteiler
// Gibt eine Antwort zurueck oder null, wenn der Pfad nicht zum Lizenzsystem gehoert.
export async function handleLicense(request, env, path, isAdmin) {
  const post = request.method === "POST";
  if (path === "/api/account/register" && post) return register(request, env);
  if (path === "/api/account/login" && post) return login(request, env);
  if (path === "/api/account/reset" && post) return resetPassword(request, env);
  if (path === "/api/account/device" && post) return confirmDevice(request, env);
  if (path === "/api/account/recovery" && post) {
    const { user, error } = await sessionUser(request, env);
    if (!user) return fail(error, 401);
    await audit(env, null, "user:" + user.id, "RECOVERY_CODE", null);
    return reply({ ok: true, recoveryCode: await issueRecovery(env, user.id) });
  }
  if (path === "/api/account/supporter" && post) {
    const { user, error } = await sessionUser(request, env);
    if (!user) return fail(error, 401);
    return setSupporter(request, env, user);
  }
  if (path === "/api/account/logout" && post) {
    const { user } = await sessionUser(request, env);
    if (user) await env.DB.prepare("DELETE FROM sessions WHERE token_hash = ?").bind(user.tokenHash).run();
    return reply({ ok: true });
  }
  if (path === "/api/license/status" || (path === "/api/license/redeem" && post)) {
    const { user, error } = await sessionUser(request, env);
    if (!user) return fail(error, 401);
    user.device = deviceOf(request.headers.get("x-device"));
    if (path === "/api/license/status") return reply(await statusFor(env, user));
    return redeem(request, env, user);
  }
  if (path.startsWith("/api/admin/")) {
    if (!(await isAdmin(request, env))) return fail("not_admin", 401);
    if (path === "/api/admin/licenses" && request.method === "GET") return reply({ ok: true, licenses: await adminList(env) });
    if (path === "/api/admin/licenses" && post) return adminCreate(request, env);
    const m = path.match(/^\/api\/admin\/licenses\/(\d+)\/(revoke|assign|unrevoke|delete)$/);
    if (m && post) {
      const id = Number(m[1]);
      if (m[2] === "revoke") return adminRevoke(request, env, id);
      if (m[2] === "unrevoke") return adminUnrevoke(env, id);
      if (m[2] === "delete") return adminDeleteLicense(env, id);
      return adminAssign(request, env, id);
    }
    if (path === "/api/admin/supporters" && request.method === "GET") return reply({ ok: true, supporters: await adminSupporters(env) });
    if (path === "/api/admin/supporters/hide" && post) return adminHideSupporter(request, env);
    if (path === "/api/admin/users" && request.method === "GET") return reply({ ok: true, users: await adminUsers(env) });
    if (path === "/api/admin/users/grant" && post) return adminGrant(request, env);
    if (path === "/api/admin/users/delete" && post) return adminDeleteUser(request, env);
    if (path === "/api/admin/users/reset" && post) return adminResetCode(request, env);
    if (path === "/api/admin/users/device" && post) return adminReleaseDevice(request, env);
    if (path === "/api/admin/security")
      return reply({ ok: true, events: (await env.DB.prepare(
        `SELECT e.id, e.kind, e.at, e.detail, u.username FROM security_events e LEFT JOIN users u ON u.id = e.user_id ORDER BY e.id DESC LIMIT 200`).all()).results });
    if (path === "/api/admin/audit")
      return reply({ ok: true, entries: (await env.DB.prepare("SELECT * FROM license_audit_logs ORDER BY id DESC LIMIT 200").all()).results });
    return fail("unknown", 404);
  }
  return null;
}
