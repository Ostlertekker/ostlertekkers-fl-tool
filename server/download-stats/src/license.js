// ===================================================================== Lizenzsystem (Kick Builder)
// Konten, einmalige Lizenzschluessel, serverseitige Pruefung und signierter Offline-Nachweis.
//
// Oeffentlich (App):
//   POST /api/account/register   {username, password}            -> {ok, token, username}
//   POST /api/account/login      {username, password}            -> {ok, token, username}
//   POST /api/account/logout     (Authorization: Session <token>)
//   GET  /api/license/status     (Authorization: Session <token>) -> {ok, username, products, proof}
//   POST /api/license/redeem     {key} (Authorization: Session)  -> {ok, products, proof} | {ok:false, error}
// Nur Admin (Authorization: Bearer <ADMIN_PASSWORD>):
//   GET  /api/admin/licenses             Liste
//   POST /api/admin/licenses             {product, note} -> {key} (Schluessel wird NUR hier einmal gezeigt)
//   POST /api/admin/licenses/<id>/revoke {reason}
//   POST /api/admin/licenses/<id>/assign {username}       (nur noch nicht eingeloeste)
//   GET  /api/admin/audit                Protokoll
//
// Secret LICENSE_PRIVATE_KEY: RSA-Schluessel (PKCS#8, PEM) - wird von deploy.sh auf deinem Mac erzeugt.
// Der passende oeffentliche Schluessel steckt in der App und prueft den Offline-Nachweis.

export const PRODUCTS = { kickbuilder: "Kick Builder" };

const PBKDF2_ITERATIONS = 20000;           // passt in das CPU-Limit von Cloudflare; je Nutzer gespeichert
const SESSION_DAYS = 365;
const PROOF_DAYS = 14;                     // so lange funktioniert der Kick Builder offline
const KEY_PREFIX = "KB";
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

// Lizenzschluessel: KB-XXXXX-XXXXX-XXXXX-XXXXX-XXXXX (25 Zeichen Base32 = 125 Bit Zufall)
export function newKey() {
  const bytes = random(25);
  let s = "";
  for (const b of bytes) s += ALPHABET[b & 31];
  return KEY_PREFIX + "-" + s.match(/.{5}/g).join("-");
}

export function normalizeKey(input) {
  let s = String(input || "").toUpperCase().replace(/[\s\-_]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1");
  if (!s.startsWith(KEY_PREFIX)) return null;
  s = s.slice(KEY_PREFIX.length);
  if (s.length !== 25 || [...s].some(c => !ALPHABET.includes(c))) return null;
  return KEY_PREFIX + s;
}

export const keyHash = canonical => sha256("otfl-license|" + canonical);

async function clientHash(request, salt) {
  return (await sha256(salt + "|" + (request.headers.get("cf-connecting-ip") || "local"))).slice(0, 24);
}

// Zu viele Versuche? (zaehlt jeden Versuch; nur Hashes, keine IP-Adressen)
async function tooMany(env, key, max, windowSeconds) {
  const t = now();
  const r = await env.DB.prepare("SELECT COUNT(*) AS n FROM attempts WHERE key = ? AND ts > ?").bind(key, t - windowSeconds).first();
  await env.DB.prepare("INSERT INTO attempts (key, ts) VALUES (?, ?)").bind(key, t).run();
  if (Math.random() < 0.02) await env.DB.prepare("DELETE FROM attempts WHERE ts < ?").bind(t - 86400).run();
  return (r ? r.n : 0) >= max;
}

async function readJson(request) {
  const text = await request.text();
  if (text.length > 4096) return null;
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

async function statusFor(env, user, device) {
  const products = await productsOf(env, user.id);
  const t = now();
  const proof = await signProof(env, { v: 1, u: user.id, n: user.username, d: String(device || "").slice(0, 64),
                                       p: products, iat: t, exp: t + PROOF_DAYS * 86400 });
  return { ok: true, username: user.username, products, proof, configured: !!env.LICENSE_PRIVATE_KEY };
}

// ------------------------------------------------------------------ Konten und Sitzungen
const validName = u => typeof u === "string" && /^[a-z0-9_.-]{3,24}$/.test(u);
const validPassword = p => typeof p === "string" && p.length >= 8 && p.length <= 128;

async function newSession(env, userId, device) {
  const token = b64url(random(32));
  const t = now();
  await env.DB.prepare("INSERT INTO sessions (token_hash, user_id, device, created_at, last_seen, expires_at) VALUES (?, ?, ?, ?, ?, ?)")
    .bind(await sha256("session|" + token), userId, String(device || "").slice(0, 64), t, t, t + SESSION_DAYS * 86400).run();
  return token;
}

async function sessionUser(request, env) {
  const h = request.headers.get("authorization") || "";
  const token = h.startsWith("Session ") ? h.slice(8).trim() : "";
  if (!token || token.length > 100) return null;
  const tokenHash = await sha256("session|" + token);
  const row = await env.DB.prepare(
    `SELECT u.id, u.username, u.disabled, s.expires_at FROM sessions s JOIN users u ON u.id = s.user_id WHERE s.token_hash = ?`)
    .bind(tokenHash).first();
  if (!row || row.disabled || row.expires_at < now()) return null;
  await env.DB.prepare("UPDATE sessions SET last_seen = ? WHERE token_hash = ?").bind(now(), tokenHash).run();
  return { id: row.id, username: row.username, tokenHash };
}

async function register(request, env) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  const username = String(body.username || "").trim().toLowerCase();
  if (!validName(username)) return fail("bad_username");
  if (!validPassword(body.password)) return fail("bad_password");
  if (await tooMany(env, "reg|" + (await clientHash(request, "reg")), 5, 3600)) return fail("rate_limited", 429);
  if (await env.DB.prepare("SELECT 1 FROM users WHERE username = ?").bind(username).first()) return fail("username_taken", 409);
  const salt = hex(random(16));
  const hash = await pbkdf2(body.password, salt, PBKDF2_ITERATIONS);
  let userId;
  try {
    const r = await env.DB.prepare("INSERT INTO users (username, pw_hash, pw_salt, pw_iter, created_at) VALUES (?, ?, ?, ?, ?)")
      .bind(username, hash, salt, PBKDF2_ITERATIONS, now()).run();
    userId = r.meta.last_row_id;
  } catch { return fail("username_taken", 409); }      // gleichzeitig angelegt
  return reply({ ok: true, token: await newSession(env, userId, body.device), username });
}

async function login(request, env) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  const username = String(body.username || "").trim().toLowerCase();
  if (await tooMany(env, "login|" + (await clientHash(request, "login|" + username)), 10, 900)) return fail("rate_limited", 429);
  const user = validName(username)
    ? await env.DB.prepare("SELECT id, username, pw_hash, pw_salt, pw_iter, disabled FROM users WHERE username = ?").bind(username).first()
    : null;
  // Auch ohne Konto rechnen, damit die Antwortzeit nichts verraet
  const hash = await pbkdf2(String(body.password || ""), user ? user.pw_salt : "00000000000000000000000000000000",
                            user ? user.pw_iter : PBKDF2_ITERATIONS);
  if (!user || user.disabled || !equalHex(hash, user.pw_hash)) return fail("wrong_login", 401);
  return reply({ ok: true, token: await newSession(env, user.id, body.device), username: user.username });
}

// ------------------------------------------------------------------ Einloesen
async function redeem(request, env, user) {
  const body = await readJson(request);
  if (!body) return fail("bad_request");
  if (!env.LICENSE_PRIVATE_KEY) return fail("not_configured", 503);
  const ip = await clientHash(request, "redeem");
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
    return lic.user_id === user.id ? reply({ ...(await statusFor(env, user, body.device)), already: true }) : fail("already_redeemed", 409);
  if ((await productsOf(env, user.id)).includes(lic.product_id)) return fail("already_owned", 409);   // Schluessel nicht verbrauchen

  // Atomar: nur EIN Konto kann den Schluessel bekommen (Transaktion; UNIQUE verhindert Doppelte)
  try {
    await env.DB.batch([
      env.DB.prepare("UPDATE licenses SET status = 'REDEEMED', user_id = ?, redeemed_at = ? WHERE id = ? AND status = 'CREATED'")
        .bind(user.id, t, lic.id),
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
  return reply(await statusFor(env, user, body.device));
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
  if (!PRODUCTS[product]) return fail("unknown_product");
  const note = String(body.note || "").slice(0, 300);
  for (let attempt = 0; attempt < 3; attempt++) {
    const key = newKey();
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
      env.DB.prepare(`INSERT INTO user_entitlements (user_id, product_id, license_id, granted_at)
                      SELECT ?, ?, ?, ? WHERE EXISTS (SELECT 1 FROM licenses WHERE id = ? AND status = 'REDEEMED' AND user_id = ?)`)
        .bind(user.id, lic.product_id, id, t, id, user.id),
    ]);
  } catch { return fail("already_owned", 409); }
  await audit(env, id, "admin", "ASSIGN", { username: user.username });
  return reply({ ok: true });
}

// ------------------------------------------------------------------ Verteiler
// Gibt eine Antwort zurueck oder null, wenn der Pfad nicht zum Lizenzsystem gehoert.
export async function handleLicense(request, env, path, isAdmin) {
  const post = request.method === "POST";
  if (path === "/api/account/register" && post) return register(request, env);
  if (path === "/api/account/login" && post) return login(request, env);
  if (path === "/api/account/logout" && post) {
    const user = await sessionUser(request, env);
    if (user) await env.DB.prepare("DELETE FROM sessions WHERE token_hash = ?").bind(user.tokenHash).run();
    return reply({ ok: true });
  }
  if (path === "/api/license/status" || (path === "/api/license/redeem" && post)) {
    const user = await sessionUser(request, env);
    if (!user) return fail("not_logged_in", 401);
    if (path === "/api/license/status") return reply(await statusFor(env, user, request.headers.get("x-device")));
    return redeem(request, env, user);
  }
  if (path.startsWith("/api/admin/")) {
    if (!(await isAdmin(request, env))) return fail("not_admin", 401);
    if (path === "/api/admin/licenses" && request.method === "GET") return reply({ ok: true, licenses: await adminList(env) });
    if (path === "/api/admin/licenses" && post) return adminCreate(request, env);
    const m = path.match(/^\/api\/admin\/licenses\/(\d+)\/(revoke|assign)$/);
    if (m && post) return m[2] === "revoke" ? adminRevoke(request, env, Number(m[1])) : adminAssign(request, env, Number(m[1]));
    if (path === "/api/admin/audit")
      return reply({ ok: true, entries: (await env.DB.prepare("SELECT * FROM license_audit_logs ORDER BY id DESC LIMIT 200").all()).results });
    return fail("unknown", 404);
  }
  return null;
}
