// OstlerTekkers FL Tool – Download-Statistik (Cloudflare Worker + D1)
//
//  Oeffentlich:
//    /                 Download-Seite (erkennt Windows/Mac, zeigt beide Knoepfe) – keine Zahlen
//    /dl/windows       zaehlt den Klick und leitet auf den Windows-Installer der neuesten Version weiter
//    /dl/mac           ... Mac-DMG          /dl/pkg  ... Mac-PKG          /dl/msi  ... Windows-MSI (falls vorhanden)
//    /dl/auto          erkennt das Betriebssystem
//    Parameter: ?v=2.0.6 (bestimmte Version), ?src=discord (Quelle, Standard: discord)
//  Nur mit Admin-Passwort (Authorization: Bearer <ADMIN_PASSWORD>):
//    /admin            Dashboard
//    /api/stats        alle Zahlen als JSON
//    /api/refresh      GitHub-Zaehler sofort holen (POST)
//    /api/discord      Discord-Nachricht neu posten/aktualisieren (POST)
//  Zeitplan (alle 15 Min.): GitHub-Zaehler holen, bei neuer Version Discord-Nachricht posten.
//
//    /api/ping         FL Tool meldet ein Update aus dem Tool (POST, oeffentlich): zaehlt echte Updates
//  Eigene Downloads: Wer im Dashboard angemeldet ist, dessen Netz (nur Hash) und Browser (Cookie) gelten als
//    "eigen" und zaehlen nicht mit. Im Dashboard: eigene Netze, einzelne Downloads loeschen, Korrektur fuer
//    eigene GitHub-Downloads von frueher.
//    /api/report       Problembericht aus dem FL Tool (POST, oeffentlich, max. 5 pro Stunde je Absender)
//    /api/reports      Problemberichte ansehen (nur Admin)
//  Secrets: ADMIN_PASSWORD (Pflicht), DISCORD_WEBHOOK_URL (optional), REPORT_WEBHOOK_URL (optional,
//           privater Discord-Kanal fuer Problemberichte), GITHUB_TOKEN (optional, mehr API-Limit)

const TZ = "Europe/Berlin";
const BOT_UA = /bot|crawler|spider|preview|discord|slack|telegram|whatsapp|facebookexternalhit|twitter|curl\/|wget|python-requests|headless/i;

// ------------------------------------------------------------------ Hilfen
import { handleLicense, publicSupporters, clientHash, tooMany, readLimited } from "./license.js";

const json = (data, status = 200) =>
  new Response(JSON.stringify(data), { status, headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store", "x-content-type-options": "nosniff" } });

// Seiten duerfen nur laden, was sie wirklich brauchen. Chart.js: feste Version mit Pruefsumme (SRI) - eine veraenderte Datei startet der Browser nicht.
const CHART_URL = "https://cdn.jsdelivr.net/npm/chart.js@4.4.1/dist/chart.umd.js";
const CHART_SRI = "sha384-dug+JxfBvklEQdJ4AYuBBAIScUz0bVN73xpy273gcAwHjb3qI0fXmuYNaNfdyYJG";
const CSP_BASE = "default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'; ";
const CSP_PUBLIC = CSP_BASE + "script-src 'unsafe-inline'";
const CSP_ADMIN = CSP_BASE + "script-src 'unsafe-inline' " + CHART_URL + "; connect-src 'self'; img-src data:";

const html = (body, status = 200, csp = CSP_PUBLIC) =>
  new Response(body, { status, headers: { "content-type": "text/html; charset=utf-8", "content-security-policy": csp, "cache-control": "no-store", "x-robots-tag": "noindex", "referrer-policy": "no-referrer",
                                     "x-frame-options": "DENY", "x-content-type-options": "nosniff" } });

const now = () => Math.floor(Date.now() / 1000);

function classify(name) {
  const n = name.toLowerCase();
  if (n.endsWith(".exe")) return { os: "windows", kind: "exe" };
  if (n.endsWith(".msi")) return { os: "windows", kind: "msi" };
  if (n.endsWith(".dmg")) return { os: "mac", kind: "dmg" };
  if (n.endsWith(".pkg")) return { os: "mac", kind: "pkg" };
  return null;                               // SHA256SUMS.txt usw. zaehlen nicht
}

async function sha256(text) {
  const d = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
  return [...new Uint8Array(d)].map(b => b.toString(16).padStart(2, "0")).join("");
}

async function isAdmin(request, env) {
  if (!env.ADMIN_PASSWORD) return false;
  const h = request.headers.get("authorization") || "";
  if (!h.startsWith("Bearer ")) return false;
  const given = h.slice(7);
  const who = "admin|" + (await clientHash(env, request, "admin"));          // hoechstens 10 falsche Passwoerter in 15 Minuten je Anschluss
  const wrong = await env.DB.prepare("SELECT COUNT(*) AS n FROM attempts WHERE key = ? AND ts > ?").bind(who, now() - 900).first();
  if (wrong && wrong.n >= 10) return false;
  const [a, b] = await Promise.all([sha256("otfl:" + given), sha256("otfl:" + env.ADMIN_PASSWORD)]);
  let diff = 0;
  for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);   // zeitkonstant
  if (diff !== 0) {
    await env.DB.prepare("INSERT INTO attempts (key, ts) VALUES (?, ?)").bind(who, now()).run();
    await new Promise(r => setTimeout(r, 800));                                         // Raten bremsen
  }
  return diff === 0;
}

// Beginn von heute / dieser Woche (Montag) / diesem Monat in deutscher Zeit, als Unix-Sekunden
function periodStarts() {
  const d = new Date();
  const parts = Object.fromEntries(new Intl.DateTimeFormat("en-GB", { timeZone: TZ, year: "numeric", month: "2-digit", day: "2-digit",
    hour: "2-digit", minute: "2-digit", second: "2-digit", hour12: false, weekday: "short" }).formatToParts(d).map(p => [p.type, p.value]));
  const hour = parts.hour === "24" ? 0 : +parts.hour;
  const localAsUtc = Date.UTC(+parts.year, +parts.month - 1, +parts.day, hour, +parts.minute, +parts.second);
  const offset = localAsUtc - Math.floor(d.getTime() / 1000) * 1000;                  // Versatz Berlin <-> UTC
  const midnight = (y, m, day) => Math.floor((Date.UTC(y, m, day) - offset) / 1000);
  const wd = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"].indexOf(parts.weekday);
  const today = midnight(+parts.year, +parts.month - 1, +parts.day);
  return { today, week: today - wd * 86400, month: midnight(+parts.year, +parts.month - 1, 1), offset };
}

// ------------------------------------------------------------------ Eigene Downloads erkennen
let schemaReady = false;
async function ensureSchema(env) {
  if (schemaReady) return;
  try { await env.DB.prepare("ALTER TABLE events ADD COLUMN iph TEXT").run(); } catch {}          // gibt es schon -> egal
  await env.DB.prepare("CREATE TABLE IF NOT EXISTS owner_nets (iph TEXT PRIMARY KEY, first INTEGER NOT NULL, last INTEGER NOT NULL, label TEXT)").run();
  schemaReady = true;
}
// Netz-Kennung: Hash aus IP + Geheimnis (Admin-Passwort) -> nicht zurueckrechenbar, keine IP gespeichert
async function netHash(env, ip) { return ip ? (await sha256("otfl-net|" + (env.ADMIN_PASSWORD || "") + "|" + ip)).slice(0, 20) : null; }
async function ownerCookieValue(env) { return (await sha256("otfl-owner|" + (env.ADMIN_PASSWORD || ""))).slice(0, 32); }
function cookie(request, name) {
  const m = (request.headers.get("cookie") || "").match(new RegExp("(?:^|;\\s*)" + name + "=([^;]+)"));
  return m ? m[1] : null;
}
async function isOwnerRequest(request, env, iph) {
  if (env.ADMIN_PASSWORD && cookie(request, "otfl_owner") === (await ownerCookieValue(env))) return true;
  if (!iph) return false;
  const r = await env.DB.prepare("SELECT 1 AS x FROM owner_nets WHERE iph = ?").bind(iph).first();
  return !!r;
}
async function markOwnerNet(env, request) {
  const iph = await netHash(env, request.headers.get("cf-connecting-ip") || "");
  if (!iph) return;
  const t = now();
  await env.DB.prepare("INSERT INTO owner_nets (iph, first, last) VALUES (?, ?, ?) ON CONFLICT(iph) DO UPDATE SET last = excluded.last").bind(iph, t, t).run();
}
// alle Klick-/Update-Ereignisse, die dem Eigentuemer gehoeren (auch nachtraeglich, sobald sein Netz bekannt ist)
const OWNER_SQL = "(iph IS NOT NULL AND iph IN (SELECT iph FROM owner_nets))";

async function meta(env, key, value) {
  if (value === undefined) {
    const r = await env.DB.prepare("SELECT value FROM meta WHERE key = ?").bind(key).first();
    return r ? r.value : null;
  }
  await env.DB.prepare("INSERT INTO meta (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value").bind(key, String(value)).run();
}

// ------------------------------------------------------------------ GitHub
async function githubReleases(env) {
  const headers = { "user-agent": "fltool-downloads", accept: "application/vnd.github+json" };
  if (env.GITHUB_TOKEN) headers.authorization = "Bearer " + env.GITHUB_TOKEN;
  const all = [];
  let useToken = !!env.GITHUB_TOKEN;
  for (let page = 1; page <= 10; page++) {
    const api = env.GITHUB_API || "https://api.github.com";       // GITHUB_API nur fuer Tests
    let r = await fetch(`${api}/repos/${env.GITHUB_REPO}/releases?per_page=100&page=${page}`, { headers });
    if (useToken && [401, 403, 404].includes(r.status)) {          // Schluessel falsch/abgelaufen: solange das Repo oeffentlich ist, geht es ohne
      useToken = false; delete headers.authorization;
      r = await fetch(`${api}/repos/${env.GITHUB_REPO}/releases?per_page=100&page=${page}`, { headers });
    }
    if (!r.ok) throw new Error("GitHub antwortet " + r.status);
    const list = await r.json();
    all.push(...list);
    if (list.length < 100) break;
  }
  return all.filter(r => !r.draft);
}

// Alle Versionen, 2 Minuten im Speicher: Anfragen nach alten Versionen oder Dateien duerfen das GitHub-Limit nicht aufbrauchen
let releaseCache = { at: 0, list: null };
async function cachedReleases(env) {
  if (!releaseCache.list || now() - releaseCache.at > 120) releaseCache = { at: now(), list: await githubReleases(env) };
  return releaseCache.list;
}

const versionOf = tag => String(tag || "").replace(/^v/i, "");

// Neueste Version (fuer die Download-Links) – 5 Minuten zwischengespeichert, damit Klicks schnell sind
async function latestRelease(env, wanted) {
  const cached = await meta(env, "latest_json");
  const at = +(await meta(env, "latest_at")) || 0;
  let releases = null;
  if (!wanted && cached && now() - at < 300) return JSON.parse(cached);
  try { releases = wanted ? await cachedReleases(env) : await githubReleases(env); }
  catch (e) {                                    // GitHub lehnt ab (z. B. Abfragelimit): Downloads muessen trotzdem gehen
    const web = await latestFromWeb(env);
    if (web && (!wanted || versionOf(wanted) === web.version)) return web;
    if (!wanted && cached) return JSON.parse(cached);
    throw e;
  }
  const stable = releases.filter(r => !r.prerelease);
  const pick = wanted ? releases.find(r => versionOf(r.tag_name) === versionOf(wanted)) : stable[0];
  if (!pick) return null;
  const slim = { version: versionOf(pick.tag_name), notes: pick.body || "", url: pick.html_url,
                 assets: pick.assets.map(a => ({ name: a.name, url: a.browser_download_url, id: a.id, size: a.size })) };
  if (!wanted) { await meta(env, "latest_json", JSON.stringify(slim)); await meta(env, "latest_at", now()); }
  return slim;
}

// Neueste Version ohne GitHub-API (kein Abfragelimit): github.com/<repo>/releases/latest leitet auf die Version um.
// Geht nur, solange das Repo oeffentlich ist.
async function latestFromWeb(env) {
  try {
    const web = (env.GITHUB_WEB || "https://github.com") + "/" + env.GITHUB_REPO;      // GITHUB_WEB nur fuer Tests
    const r = await fetch(web + "/releases/latest", { redirect: "manual", headers: { "user-agent": "fltool-downloads" } });
    const m = (r.headers.get("location") || "").match(/\/releases\/tag\/([^/?#]+)$/);
    if (!m) return null;
    const names = ["OstlerTekkers-FL-Tool-Windows-Setup.exe", "OstlerTekkers-FL-Tool-Mac.dmg", "OstlerTekkers-FL-Tool-Mac.pkg", "SHA256SUMS.txt"];
    return { version: versionOf(m[1]), notes: "", url: `${web}/releases/tag/${m[1]}`, fallback: true,
             assets: names.map(name => ({ name, url: `${web}/releases/download/${m[1]}/${name}` })) };
  } catch { return null; }
}

// Zustand fuer das Deploy-Skript: verraet nur, ob der GitHub-Schluessel funktioniert, nie den Schluessel
async function handleHealth(env) {
  const cached = await meta(env, "health_json");
  if (cached && now() - (+(await meta(env, "health_at")) || 0) < 30) return json(JSON.parse(cached));
  const api = env.GITHUB_API || "https://api.github.com";
  const ask = async auth => {
    const headers = { "user-agent": "fltool-downloads", accept: "application/vnd.github+json" };
    if (auth) headers.authorization = "Bearer " + env.GITHUB_TOKEN;
    try { return (await fetch(`${api}/repos/${env.GITHUB_REPO}/releases?per_page=1&page=1`, { headers })).status; } catch { return 0; }
  };
  const res = { ok: true, github_ohne_schluessel: await ask(false), schluessel: "fehlt" };
  if (env.GITHUB_TOKEN) { const st = await ask(true); res.schluessel = st === 200 ? "ok" : "ungueltig"; res.github_mit_schluessel = st; }
  await meta(env, "health_json", JSON.stringify(res)); await meta(env, "health_at", now());
  return json(res);
}

// Zaehler aller Release-Dateien holen und speichern
async function syncGitHub(env) {
  releaseCache = { at: 0, list: null };
  const releases = await githubReleases(env);
  const t = now();
  const stmts = [];
  let total = 0, win = 0, mac = 0;
  for (const rel of releases) {
    const v = versionOf(rel.tag_name);
    for (const a of rel.assets) {
      const c = classify(a.name);
      if (!c) continue;
      total += a.download_count;
      if (c.os === "windows") win += a.download_count; else mac += a.download_count;
      stmts.push(env.DB.prepare(`INSERT INTO gh_counts (version, asset, os, kind, count, updated) VALUES (?, ?, ?, ?, ?, ?)
        ON CONFLICT(version, asset) DO UPDATE SET count = excluded.count, updated = excluded.updated`).bind(v, a.name, c.os, c.kind, a.download_count, t));
    }
  }
  const last = await env.DB.prepare("SELECT total FROM gh_history ORDER BY ts DESC LIMIT 1").first();
  const lastHour = await env.DB.prepare("SELECT ts FROM gh_history ORDER BY ts DESC LIMIT 1").first();
  if (!last || last.total !== total || t - (lastHour ? lastHour.ts : 0) > 3600)
    stmts.push(env.DB.prepare("INSERT OR REPLACE INTO gh_history (ts, total, win, mac) VALUES (?, ?, ?, ?)").bind(t, total, win, mac));
  stmts.push(env.DB.prepare("DELETE FROM dedupe WHERE ts < ?").bind(t - 2 * 86400));
  if (stmts.length) await env.DB.batch(stmts);
  await meta(env, "gh_synced", t);
  const stable = releases.filter(r => !r.prerelease);
  return { total, win, mac, latest: stable[0] ? versionOf(stable[0].tag_name) : null };
}

// ------------------------------------------------------------------ Discord (Webhook = Bot-Nachricht im Kanal)
async function baseUrl(env) { return env.PUBLIC_URL || (await meta(env, "base_url")) || ""; }

async function postDiscord(env, forceNew) {
  if (!env.DISCORD_WEBHOOK_URL) return { ok: false, error: "Kein DISCORD_WEBHOOK_URL gesetzt." };
  const rel = await latestRelease(env);
  if (!rel) return { ok: false, error: "Noch keine Version auf GitHub." };
  const base = await baseUrl(env);
  if (!base) return { ok: false, error: "Basis-Adresse unbekannt – einmal /admin öffnen." };
  const has = k => rel.assets.some(a => classify(a.name)?.kind === k);
  const lines = [`🪟 **Windows:** ${base}/dl/windows`];
  if (has("msi")) lines.push(`🪟 **Windows (MSI):** ${base}/dl/msi`);
  lines.push(`🍎 **Mac (DMG):** ${base}/dl/mac`);
  if (has("pkg")) lines.push(`🍎 **Mac (Installer-PKG):** ${base}/dl/pkg`);
  const notes = rel.notes.replace(/\r/g, "").slice(0, 900);
  const body = {
    username: "OSTLERTEKKER FL Tool",
    embeds: [{
      title: `OstlerTekkers FL Tool ${rel.version}`,
      url: `${base}/`,
      color: 0xe4066c,
      description: lines.join("\n") + (notes ? `\n\n**Neu:**\n${notes}` : ""),
      footer: { text: "Die Links liefern immer die neueste Version." },
      timestamp: new Date().toISOString(),
    }],
    allowed_mentions: { parse: [] },
  };
  const hook = env.DISCORD_WEBHOOK_URL.replace(/\/$/, "");
  const msgId = await meta(env, "discord_msg_id");
  const sameVersion = (await meta(env, "discord_version")) === rel.version;
  let r;
  if (msgId && sameVersion && !forceNew) {           // gleiche Version: vorhandene Nachricht bearbeiten
    const { username, ...edit } = body;                // beim Bearbeiten erlaubt Discord keinen Namen
    r = await fetch(`${hook}/messages/${msgId}`, { method: "PATCH", headers: { "content-type": "application/json" }, body: JSON.stringify(edit) });
    if (r.status === 404) r = null;                     // Nachricht geloescht -> neu posten
  }
  if (!r) {
    r = await fetch(`${hook}?wait=true`, { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(body) });
    if (r.ok) { const m = await r.json(); await meta(env, "discord_msg_id", m.id); }
  }
  if (!r.ok) return { ok: false, error: "Discord antwortet " + r.status + ": " + (await r.text()).slice(0, 200) };
  await meta(env, "discord_version", rel.version);
  await meta(env, "discord_posted", now());
  return { ok: true, version: rel.version };
}

// ------------------------------------------------------------------ Download-Link mit Zaehlung
async function handleDownload(request, env, ctx, target, url) {
  const ua = request.headers.get("user-agent") || "";
  if (target === "auto") target = /Macintosh|Mac OS X/i.test(ua) && !/iPhone|iPad/i.test(ua) ? "mac" : /Windows/i.test(ua) ? "windows" : null;
  if (!target) return Response.redirect(new URL("/", url).toString() + url.search, 302);
  const wantKind = { windows: "exe", win: "exe", exe: "exe", msi: "msi", mac: "dmg", dmg: "dmg", pkg: "pkg" }[target];
  if (!wantKind) return html("Unbekannter Download.", 404);

  const wanted = url.searchParams.get("v");
  if (wanted && !/^v?\d{1,4}(\.\d{1,4}){1,3}$/i.test(wanted)) return html("Diese Version gibt es nicht.", 404);
  const rel = await latestRelease(env, wanted);
  if (!rel) return html("Diese Version gibt es nicht.", 404);
  let asset = rel.assets.find(a => classify(a.name)?.kind === wantKind);
  if (!asset && wantKind === "msi") asset = rel.assets.find(a => classify(a.name)?.kind === "exe");   // kein MSI -> EXE
  if (!asset && wantKind === "pkg") asset = rel.assets.find(a => classify(a.name)?.kind === "dmg");
  if (!asset) return html("Für dieses System gibt es in dieser Version keine Datei.", 404);
  const c = classify(asset.name);

  // Link-Vorschauen (Discord, WhatsApp ...) und Bots nicht mitzaehlen, eigene Downloads auch nicht
  const ip = request.headers.get("cf-connecting-ip") || "";
  const iph = await netHash(env, ip);
  const counted = request.method === "GET" && !BOT_UA.test(ua) && !(await isOwnerRequest(request, env, iph));
  if (counted) {
    const src = (url.searchParams.get("src") || "discord").toLowerCase().replace(/[^a-z0-9_-]/g, "").slice(0, 20) || "discord";
    ctx.waitUntil((async () => {
      const t = now();
      const key = await sha256([env.ADMIN_PASSWORD || "", ip, ua, c.kind, rel.version, Math.floor(t / 120)].join("|"));   // nur Hash, keine IP gespeichert
      const dup = await env.DB.prepare("INSERT OR IGNORE INTO dedupe (key, ts) VALUES (?, ?)").bind(key, t).run();
      if (dup.meta.changes === 0) return;
      await env.DB.prepare("INSERT INTO events (ts, source, os, kind, version, country, iph) VALUES (?, ?, ?, ?, ?, ?, ?)")
        .bind(t, src, c.os, c.kind, rel.version, request.cf?.country || null, iph).run();
    })());
  }
  // ueber den eigenen Server ausliefern (geht auch, wenn das GitHub-Repo privat ist)
  return new Response(null, { status: 302, headers: { location: fileUrl(url, asset), "cache-control": "no-store" } });
}

// ------------------------------------------------------------------ Dateien ueber den eigenen Server (Repo darf privat sein)
const fileUrl = (url, a) => a.id ? `${url.origin}/file/${a.id}/${encodeURIComponent(a.name)}` : a.url;

// Eine Release-Datei ausliefern. Nur Dateien aus den Releases dieses Repos (kein offener Proxy).
// Mit GITHUB_TOKEN (noetig, sobald das Repo privat ist) holt der Server die Datei selbst, sonst Weiterleitung.
async function handleFile(request, env, id) {
  if (!/^\d{1,15}$/.test(id)) return html("Unbekannte Datei.", 404);
  let asset = null;
  const cached = await latestRelease(env);
  if (cached) asset = cached.assets.find(a => String(a.id) === id) || null;
  if (!asset) {                                                          // aeltere Version
    const rels = await cachedReleases(env);
    for (const r of rels) { const a = r.assets.find(x => String(x.id) === id); if (a) { asset = { name: a.name, url: a.browser_download_url, id: a.id, size: a.size }; break; } }
  }
  if (!asset) return html("Diese Datei gibt es nicht.", 404);
  if (!env.GITHUB_TOKEN) return new Response(null, { status: 302, headers: { location: asset.url, "cache-control": "no-store" } });
  const api = env.GITHUB_API || "https://api.github.com";
  const r = await fetch(`${api}/repos/${env.GITHUB_REPO}/releases/assets/${id}`, {
    headers: { "user-agent": "fltool-downloads", accept: "application/octet-stream", authorization: "Bearer " + env.GITHUB_TOKEN },
    redirect: "follow" });
  if (!r.ok && [401, 403, 404].includes(r.status))               // Schluessel geht nicht: direkt zu GitHub (oeffentliches Repo)
    return new Response(null, { status: 302, headers: { location: asset.url, "cache-control": "no-store" } });
  if (!r.ok || !r.body) return html("Download gerade nicht moeglich (GitHub " + r.status + "). Bitte gleich nochmal versuchen.", 502);
  const h = new Headers({ "content-type": "application/octet-stream", "cache-control": "no-store",
                          "content-disposition": `attachment; filename="${asset.name.replace(/[^A-Za-z0-9._-]/g, "_")}"` });
  const len = r.headers.get("content-length"); if (len) h.set("content-length", len);
  if (request.method === "HEAD") return new Response(null, { status: 200, headers: h });
  return new Response(r.body, { status: 200, headers: h });
}

// Update-Info fuer das FL Tool im Format von GitHubs "releases/latest" (das Tool fragt hier statt bei GitHub)
async function handleUpdateInfo(env, url) {
  const rel = await latestRelease(env);
  if (!rel) return json({ error: "keine Version" }, 404);
  if (rel.fallback) return json({ error: "GitHub-Abfrage gerade nicht moeglich" }, 503);      // das Tool fragt dann selbst bei GitHub
  return new Response(JSON.stringify({
    tag_name: "v" + rel.version, name: rel.version, body: rel.notes,
    assets: rel.assets.map(a => ({ name: a.name, size: a.size || 0, browser_download_url: fileUrl(url, a) })) }),
    { headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store" } });
}

// ------------------------------------------------------------------ Update aus dem FL Tool (echte Updates zaehlen)
async function handlePing(request, env) {
  let r;
  try { r = JSON.parse((await readLimited(request, 2000)) ?? "?"); } catch { return json({ ok: false }, 400); }
  if (!r || typeof r !== "object") return json({ ok: false }, 400);
  const os = r.os === "windows" ? "windows" : r.os === "mac" ? "mac" : null;
  const version = /^\d{1,3}(\.\d{1,4}){1,3}$/.test(String(r.version)) ? String(r.version) : "";
  if (!os || !version || r.kind !== "update") return json({ ok: false }, 400);
  const ip = request.headers.get("cf-connecting-ip") || "";
  if (await tooMany(env, "ping|" + (await clientHash(env, request, "ping")), 10, 86400)) return json({ ok: true, counted: false });      // niemand kann die Zahlen aufblasen
  const iph = await netHash(env, ip);
  const t = now();
  // gleiches Netz + gleiche Version zaehlt einmal pro Tag (Wiederholungen nach Abbruch)
  const key = await sha256(["ping", iph || "", version, os, Math.floor(t / 86400)].join("|"));
  const dup = await env.DB.prepare("INSERT OR IGNORE INTO dedupe (key, ts) VALUES (?, ?)").bind(key, t).run();
  if (dup.meta.changes === 0) return json({ ok: true, counted: false });
  await env.DB.prepare("INSERT INTO events (ts, source, os, kind, version, country, iph) VALUES (?, 'update', ?, ?, ?, ?, ?)")
    .bind(t, os, os === "windows" ? "exe" : "pkg", version, request.cf?.country || null, iph).run();
  return json({ ok: true, counted: true });
}

// ------------------------------------------------------------------ Problemberichte
async function handleReport(request, env) {
  const text = await readLimited(request, 800000);                       // 150 000 Zeichen Protokoll koennen als UTF-8/JSON groesser sein
  if (text === null) return json({ ok: false, error: "Zu gross" }, 413);
  let r;
  try { r = JSON.parse(text); } catch { return json({ ok: false, error: "Ungueltig" }, 400); }
  if (!r || typeof r !== "object") return json({ ok: false, error: "Ungueltig" }, 400);
  const clip = (v, n) => String(v || "").slice(0, n);
  const sender = (await clientHash(env, request, "report")).slice(0, 16);
  const t = now();
  const recent = await env.DB.prepare("SELECT COUNT(*) AS n FROM reports WHERE sender = ? AND ts > ?").bind(sender, t - 3600).first();
  if (recent && recent.n >= 5) return json({ ok: false, error: "Zu viele Berichte – bitte spaeter nochmal." }, 429);
  const today = await env.DB.prepare("SELECT COUNT(*) AS n FROM reports WHERE ts > ?").bind(t - 86400).first();
  if (today && today.n >= 300) return json({ ok: false, error: "Heute sind schon sehr viele Berichte da – bitte morgen nochmal." }, 429);      // Datenbank nicht zumuellen lassen
  const rep = { version: clip(r.version, 20), os: clip(r.os, 60), lang: clip(r.lang, 5), message: clip(r.message, 2000), log: clip(r.log, 150000) };
  await env.DB.prepare("INSERT INTO reports (ts, version, os, lang, message, log, sender) VALUES (?, ?, ?, ?, ?, ?, ?)")
    .bind(t, rep.version, rep.os, rep.lang, rep.message, rep.log, sender).run();
  if (env.REPORT_WEBHOOK_URL) {
    const form = new FormData();
    form.append("payload_json", JSON.stringify({
      username: "FL Tool – Problem",
      embeds: [{ title: "Problembericht · Version " + (rep.version || "?"), color: 0xff6b3d,
                 description: (rep.message || "(kein Text)").slice(0, 1800),
                 fields: [{ name: "System", value: rep.os || "?", inline: true }, { name: "Sprache", value: rep.lang || "?", inline: true }],
                 timestamp: new Date().toISOString() }],
      allowed_mentions: { parse: [] },
    }));
    if (rep.log) form.append("files[0]", new Blob([rep.log], { type: "text/plain" }), "protokoll.txt");
    try { await fetch(env.REPORT_WEBHOOK_URL, { method: "POST", body: form }); } catch {}
  }
  return json({ ok: true });
}

// ------------------------------------------------------------------ Statistik
async function stats(env) {
  const p = periodStarts();
  const q = (sql, ...b) => env.DB.prepare(sql).bind(...b).all().then(r => r.results);
  const one = (sql, ...b) => env.DB.prepare(sql).bind(...b).first();

  // Versionen vor dem oeffentlichen Start (Standard 2.0.60, Discord 24.12.2026) hat nur OSTLERTEKKER selbst geladen -> zaehlen nicht
  const countFrom = (await meta(env, "count_from")) || "2.0.60";
  const vnum = v => String(v).split(".").map(n => parseInt(n, 10) || 0);
  const atLeast = (v, f) => { const a = vnum(v), b = vnum(f); for (let i = 0; i < Math.max(a.length, b.length); i++) { const d = (a[i] || 0) - (b[i] || 0); if (d) return d > 0; } return true; };
  const ghAll = await q("SELECT version, asset, os, kind, count, updated FROM gh_counts");
  const gh = ghAll.filter(r => atLeast(r.version, countFrom));
  const preLaunch = ghAll.filter(r => !atLeast(r.version, countFrom)).reduce((a, r) => a + r.count, 0);
  // Discord-/Tracking-Klicks (ohne eigene, ohne Update-Meldungen)
  const dsc = await q(`SELECT version, os, kind, COUNT(*) AS n FROM events WHERE source <> 'update' AND NOT ${OWNER_SQL} GROUP BY version, os, kind`);
  const dscBySrc = await q(`SELECT source, COUNT(*) AS n FROM events WHERE NOT ${OWNER_SQL} GROUP BY source`);
  const upd = await q(`SELECT version, os, COUNT(*) AS n FROM events WHERE source = 'update' AND NOT ${OWNER_SQL} GROUP BY version, os`);
  const own = await q(`SELECT os, COUNT(*) AS n FROM events WHERE ${OWNER_SQL} GROUP BY os`);
  const ownNets = (await one("SELECT COUNT(*) AS n FROM owner_nets"))?.n || 0;
  const corrWin = Math.max(0, +(await meta(env, "own_gh_win")) || 0), corrMac = Math.max(0, +(await meta(env, "own_gh_mac")) || 0);
  const ownWin = own.filter(r => r.os === "windows").reduce((a, r) => a + r.n, 0), ownMac = own.filter(r => r.os === "mac").reduce((a, r) => a + r.n, 0);

  const sum = (arr, f, k = "count") => arr.filter(f).reduce((s, r) => s + r[k], 0);
  const dTotal = sum(dsc, () => true, "n");
  const rawTotal = sum(gh, () => true);
  // Echte Nutzer-Downloads = GitHub-Zaehler minus eigene (erkannte Klicks/Updates + Korrektur fuer frueher)
  const ghWin = Math.max(0, sum(gh, r => r.os === "windows") - ownWin - corrWin), ghMac = Math.max(0, sum(gh, r => r.os === "mac") - ownMac - corrMac);
  const ghTotal = Math.max(ghWin + ghMac, dTotal);   // Discord-Links laden von GitHub -> GitHub-Zaehler enthaelt sie
  const dWin = sum(dsc, r => r.os === "windows", "n"), dMac = sum(dsc, r => r.os === "mac", "n");
  const uWin = sum(upd, r => r.os === "windows", "n"), uMac = sum(upd, r => r.os === "mac", "n");

  // Zeitraeume: Discord exakt aus den Klicks; GitHub aus dem Zaehler-Verlauf (Differenz)
  const ghAt = async ts => {
    const before = await one("SELECT total, win, mac FROM gh_history WHERE ts <= ? ORDER BY ts DESC LIMIT 1", ts);
    if (before) return { ...before, complete: true };
    const first = await one("SELECT total, win, mac FROM gh_history ORDER BY ts ASC LIMIT 1");
    return first ? { ...first, complete: false } : { total: ghTotal, win: ghWin, mac: ghMac, complete: false };
  };
  // Zuwachs = roher Zaehler jetzt minus roher Zaehler damals. Der Verlauf enthaelt alte Versionen und eigene Downloads,
  // darum nie mit ghTotal (schon bereinigt) vergleichen. Eigene Downloads aus dem Zeitraum gehen danach ab.
  const latestHist = await one("SELECT total, win, mac FROM gh_history ORDER BY ts DESC LIMIT 1");
  const period = async (start) => {
    const base = await ghAt(start), cur = latestHist || base;
    const mine = await q(`SELECT os, COUNT(*) AS n FROM events WHERE ts >= ? AND ${OWNER_SQL} GROUP BY os`, start);
    const mw = mine.filter(r => r.os === "windows").reduce((s, r) => s + r.n, 0), mm = mine.filter(r => r.os === "mac").reduce((s, r) => s + r.n, 0);
    const d = await q(`SELECT os, COUNT(*) AS n FROM events WHERE ts >= ? AND source <> 'update' AND NOT ${OWNER_SQL} GROUP BY os`, start);
    const dw = d.filter(r => r.os === "windows").reduce((s, r) => s + r.n, 0), dm = d.filter(r => r.os === "mac").reduce((s, r) => s + r.n, 0);
    const windows = Math.max(dw, cur.win - base.win - mw), mac = Math.max(dm, cur.mac - base.mac - mm), g = windows + mac;
    return { total: g, github: Math.max(0, g - dw - dm), discord: dw + dm, windows, mac, complete: base.complete };
  };

  // Versionen
  const versions = {};
  for (const r of gh) {
    const v = versions[r.version] ||= { version: r.version, github: {}, discord: {}, total: 0 };
    v.github[r.kind] = (v.github[r.kind] || 0) + r.count; v.total += r.count;
  }
  for (const r of dsc) {
    const v = versions[r.version] ||= { version: r.version, github: {}, discord: {}, total: 0 };
    v.discord[r.kind] = (v.discord[r.kind] || 0) + r.n;
  }
  const cmp = (a, b) => b.version.split(".").map(Number).reduce((acc, n, i) => acc || n - (a.version.split(".").map(Number)[i] || 0), 0);

  // Verlauf der letzten 60 Tage (pro Tag, deutsche Zeit)
  const days = 60, startDay = p.today - (days - 1) * 86400;
  const hist = await q("SELECT ts, total FROM gh_history WHERE ts >= ? ORDER BY ts", startDay - 86400);
  const dEv = await q(`SELECT ts, os FROM events WHERE ts >= ? AND source <> 'update' AND NOT ${OWNER_SQL}`, startDay);
  const history = [];
  for (let i = 0; i < days; i++) {
    const a = startDay + i * 86400, b = a + 86400;
    const inDay = hist.filter(h => h.ts >= a && h.ts < b);
    const prev = hist.filter(h => h.ts < a).pop();
    const endVal = inDay.length ? inDay[inDay.length - 1].total : null;
    const ghDay = endVal !== null && prev ? Math.max(0, endVal - prev.total) : (endVal !== null && inDay.length > 1 ? Math.max(0, endVal - inDay[0].total) : 0);
    const dd = dEv.filter(e => e.ts >= a && e.ts < b);
    history.push({ day: new Date((a + 43200) * 1000).toISOString().slice(0, 10), github: ghDay,
                   discord: dd.length, discordWin: dd.filter(e => e.os === "windows").length, discordMac: dd.filter(e => e.os === "mac").length });
  }

  const firstHist = await one("SELECT MIN(ts) AS t FROM gh_history");
  return {
    generated: now(),
    githubSynced: +(await meta(env, "gh_synced")) || null,
    trackingSince: firstHist?.t || null,
    latest: (JSON.parse((await meta(env, "latest_json")) || "null") || {}).version || null,
    discordPosted: { version: await meta(env, "discord_version"), at: +(await meta(env, "discord_posted")) || null, webhook: !!env.DISCORD_WEBHOOK_URL },
    totals: {
      all: ghTotal,                                   // echte Downloads (ohne eigene; Discord-Links laden auch von GitHub)
      github: Math.max(0, ghTotal - dTotal),          // direkt ueber GitHub (inkl. Updates aus dem Tool)
      discord: dTotal,
      updates: uWin + uMac, updatesWindows: uWin, updatesMac: uMac,      // vom FL Tool gemeldete Updates (ab 2.0.65)
      raw: rawTotal,                                  // GitHub-Zaehler ohne Abzug (ab countFrom)
      countFrom, preLaunch,                           // aeltere Versionen (nur eigene Tests) – nicht mitgezaehlt
      own: { detected: ownWin + ownMac, correction: corrWin + corrMac, correctionWin: corrWin, correctionMac: corrMac, nets: ownNets },
      windows: Math.max(ghWin, dWin), mac: Math.max(ghMac, dMac),
      discordWindows: dWin, discordMac: dMac,
      byKind: ["exe", "msi", "dmg", "pkg"].reduce((o, k) => (o[k] = sum(gh, r => r.kind === k), o), {}),     // roh (GitHub)
      bySource: dscBySrc,
    },
    periods: { today: await period(p.today), week: await period(p.week), month: await period(p.month) },
    versions: Object.values(versions).sort(cmp),
    history,
    links: { base: await baseUrl(env) },
  };
}

// ------------------------------------------------------------------ Seiten
function publicPage(base) {
  return `<!doctype html><html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>OstlerTekkers FL Tool – Download</title><meta name="robots" content="noindex">
<style>body{margin:0;min-height:100vh;display:grid;place-items:center;background:#161618;color:#ececf0;font:15px -apple-system,'Segoe UI',Arial,sans-serif}
main{text-align:center;padding:40px}h1{font-size:26px;margin:0 0 6px}p{color:#9a9aa3;margin:0 0 28px}
a.b{display:inline-block;margin:6px;padding:14px 22px;border-radius:10px;background:#2c2c31;color:#fff;text-decoration:none;font-weight:600;border:1px solid #313137}
a.b.hot{background:#e4066c;border-color:#e4066c}small{display:block;margin-top:26px;color:#6f6f78}</style></head><body><main>
<h1>OstlerTekkers FL Tool</h1><p>Neueste Version für dein System herunterladen</p>
<a class="b" id="w" href="/dl/windows${base}">Windows</a><a class="b" id="m" href="/dl/mac${base}">macOS</a>
<small>© OSTLERTEKKER</small></main>
<script>var u=navigator.userAgent;document.getElementById(/Mac/.test(u)?'m':/Win/.test(u)?'w':'x')?.classList.add('hot')</script></body></html>`;
}

function adminPage() {
  return `<!doctype html><html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>FL Tool – Download-Statistik</title><meta name="robots" content="noindex,nofollow">
<script src="${CHART_URL}" integrity="${CHART_SRI}" crossorigin="anonymous"></script>
<style>
:root{--bg:#161618;--panel:#222226;--line:#313137;--txt:#ececf0;--dim:#9a9aa3;--acc:#e4066c;--win:#2ee6ff;--mac:#c9b6ff;--dc:#5865f2}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--txt);font:14px -apple-system,'Segoe UI',Arial,sans-serif}
header{display:flex;align-items:center;gap:12px;padding:18px 28px;border-bottom:1px solid var(--line)}header h1{font-size:17px;margin:0;flex:1}
header span{color:var(--dim);font-size:12px}button{background:#2c2c31;color:var(--txt);border:1px solid var(--line);border-radius:8px;padding:8px 14px;font:inherit;cursor:pointer}
button.hot{background:var(--acc);border-color:var(--acc)}main{padding:24px 28px;max-width:1300px;margin:auto}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin-bottom:18px}
.card{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:16px}.card b{display:block;font-size:28px;margin-top:6px}
.card small{color:var(--dim)}.card i{font-style:normal;color:var(--dim);font-size:12px}
.row{display:grid;grid-template-columns:2fr 1fr;gap:12px;margin-bottom:18px}@media(max-width:900px){.row{grid-template-columns:1fr}}
h2{font-size:13px;margin:0 0 12px;color:var(--dim);text-transform:uppercase;letter-spacing:.06em}
table{width:100%;border-collapse:collapse}th,td{padding:8px 10px;border-bottom:1px solid var(--line);text-align:right}th:first-child,td:first-child{text-align:left}
th{color:var(--dim);font-weight:500;font-size:12px}code{background:#2c2c31;padding:3px 7px;border-radius:6px}
#login{max-width:340px;margin:18vh auto;text-align:center}#login input{width:100%;padding:12px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt);font:inherit;margin:14px 0}
.links div{margin:6px 0}.note{color:var(--dim);font-size:12px;margin-top:8px}.err{color:#ff6b6b}
</style></head><body>
<div id="login"><h1>Download-Statistik</h1><p class="note">Nur für OSTLERTEKKER.</p>
<input id="pw" type="password" placeholder="Admin-Passwort" autofocus><button class="hot" onclick="login()">Anmelden</button><p id="lerr" class="err"></p></div>
<div id="app" hidden>
<header><h1>OstlerTekkers FL Tool – Downloads</h1><span id="upd"></span>
<button onclick="act('/api/refresh')">GitHub jetzt abrufen</button><button onclick="act('/api/discord')">Discord-Nachricht aktualisieren</button>
<button onclick="sessionStorage.removeItem('pw');location.reload()">Abmelden</button></header>
<main>
<div class="grid" id="cards"></div>
<p class="note" id="ownnote"></p>
<div class="grid" id="periods"></div>
<div class="row"><div class="card"><h2>Verlauf (60 Tage)</h2><canvas id="ch1" height="110"></canvas></div>
<div class="card"><h2>Windows / macOS</h2><canvas id="ch2" height="220"></canvas></div></div>
<div class="row"><div class="card"><h2>Downloads pro Version</h2><canvas id="ch3" height="120"></canvas></div>
<div class="card links"><h2>Deine Links für Discord</h2><div id="links"></div><p class="note" id="dinfo"></p></div></div>
<div class="card"><h2>Pro Version und Datei</h2><table id="tbl"></table>
<p class="note">Pro Datei: Rohzähler von GitHub (inklusive deiner eigenen – abgezogen werden sie oben in den Gesamtzahlen). „Discord“ = Klicks auf deine Tracking-Links ohne deine eigenen; Link-Vorschauen und Bots zählen nicht.</p></div>
<div class="card" style="margin-top:12px"><h2>Eigene Downloads (werden nicht mitgezählt)</h2>
<p class="note">Sobald du hier angemeldet bist, gelten dieser Browser und dein aktuelles Netz als „eigen“: Deine Klicks auf die Discord-Links und deine Updates aus dem FL Tool zählen nicht mehr mit – auch rückwirkend, sobald das Netz bekannt ist. Gespeichert wird nur ein Hash, keine IP.</p>
<table id="owntbl"></table>
<div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-top:12px">
<span class="note" style="flex-basis:100%">Eigene Downloads direkt über GitHub aus der Zeit vor dieser Erkennung (z. B. deine Updates auf dem Mac) – diese Anzahl wird von den GitHub-Zahlen abgezogen:</span>
<label class="note">Windows <input id="cwin" type="number" min="0" style="width:90px;padding:8px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt)"></label>
<label class="note">macOS <input id="cmac" type="number" min="0" style="width:90px;padding:8px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt)"></label>
<button onclick="saveCorr()">Speichern</button></div>
<div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-top:12px">
<span class="note" style="flex-basis:100%">Gezählt wird ab dieser Version (öffentlicher Start im Discord). Ältere Versionen hast nur du geladen – sie zählen nicht:</span>
<input id="cfrom" placeholder="2.0.60" style="width:110px;padding:8px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt)">
<button onclick="saveFrom()">Speichern</button></div>
<details style="margin-top:12px"><summary class="note">Letzte Downloads (Discord-Links und Updates) – eigene von früher hier löschen</summary>
<div style="margin:8px 0"><button onclick="delSel()">Ausgewählte löschen</button></div><table id="evtbl"></table></details></div>
<div class="card" style="margin-top:12px"><h2>Problemberichte</h2><div id="reports" class="note">–</div></div>
<div class="card" style="margin-top:12px"><h2>Lizenzen</h2>
<div class="note">Kick Builder und NovaStage haben getrennte Schlüssel. Ein NovaStage-Schlüssel (NS-…) gilt für NovaStage und den APC Mini MK2.</div>
<div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:6px 0 10px">
<select id="lprod" style="padding:10px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt);font:inherit"><option value="kickbuilder">Kick Builder (KB-…)</option><option value="novastage">NovaStage + APC Mini MK2 (NS-…)</option></select>
<input id="lnote" placeholder="Notiz (z. B. Käufer, Bestellnummer)" maxlength="300" style="flex:1;min-width:220px;padding:10px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt);font:inherit">
<button class="hot" onclick="createLic()">Neuen Schlüssel erstellen</button></div>
<div id="lnew" class="note"></div>
<label class="note" style="display:block;margin-top:12px">Anzeigen: <select id="lfilter" onchange="loadLic()" style="padding:6px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt);font:inherit"><option value="">Alle</option><option value="kickbuilder">Kick Builder</option><option value="novastage">NovaStage + APC</option></select></label>
<table id="ltbl" style="margin-top:8px"></table>
<div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-top:14px">
<span class="note" style="flex-basis:100%">Passwort vergessen und Wiederherstellungscode verloren? Reset-Code für das Konto erstellen (48 Stunden gültig, einmalig) und dem Käufer schicken:</span>
<input id="ruser" placeholder="Benutzername" maxlength="24" style="flex:1;min-width:180px;padding:10px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt);font:inherit">
<button onclick="resetCode()">Reset-Code erstellen</button></div>
<div id="rnew" class="note"></div>
<details style="margin-top:10px"><summary class="note">Protokoll</summary><div id="laudit" class="note"></div></details></div>
<div class="card" style="margin-top:12px"><h2>Supporter-Liste</h2>
<p class="note">Käufer tragen sich im FL Tool selbst ein (freiwillig). Die Liste ist öffentlich unter <code>/api/supporters</code> und erscheint im FL Tool unter Updates. Unpassende Namen hier ausblenden.</p>
<table id="stbl"></table></div>
<div class="card" style="margin-top:12px"><h2>Sicherheit · Konten</h2>
<div class="note">Jedes Konto ist an EIN Gerät gebunden. Computer verloren oder kaputt? Gerät freigeben – die nächste Anmeldung (egal wo) wird das neue Hauptgerät.</div>
<div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:8px 0">
<input id="duser" placeholder="Benutzername" maxlength="24" style="flex:1;min-width:180px;padding:10px;border-radius:8px;border:1px solid var(--line);background:#2c2c31;color:var(--txt);font:inherit">
<button onclick="releaseDevice()">Gerät freigeben</button></div><div id="dnew" class="note"></div>
<table id="sectbl" style="margin-top:8px"></table></div>
<div class="card" style="margin-top:12px"><h2>Konten</h2>
<div class="note">Alle Konten mit letzter Aktivität. Mit „+ Kick Builder“ und „+ NovaStage“ schaltest du ein Konto direkt frei, ohne Schlüssel. „Löschen“ entfernt das Konto komplett (Anmeldungen, Gerät, Codes, Ereignisse). Seine Lizenzen bleiben als gesperrte Einträge stehen und können danach entsperrt (wieder einlösbar) oder gelöscht werden.</div>
<div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:8px 0">
<label class="note"><input type="checkbox" id="uold" onchange="loadUsers()"> nur alte Konten (über 90 Tage inaktiv)</label></div>
<table id="utbl" style="margin-top:8px"></table></div>
<p class="note" id="since"></p>
</main></div>
<script>
let pw=sessionStorage.getItem('pw'),charts={};
const fmt=n=>(n||0).toLocaleString('de-DE'),dt=t=>t?new Date(t*1000).toLocaleString('de-DE'):'–';
async function api(p,opt={}){const r=await fetch(p,{...opt,headers:{authorization:'Bearer '+pw}});if(r.status===401)throw 401;return r.json()}
async function login(){pw=document.getElementById('pw').value;try{await api('/api/stats');sessionStorage.setItem('pw',pw);start()}catch(e){document.getElementById('lerr').textContent='Falsches Passwort.'}}
document.getElementById('pw').addEventListener('keydown',e=>e.key==='Enter'&&login());
async function act(p){const r=await api(p,{method:'POST'});alert(r.ok?'Erledigt.':(r.error||'Fehler'));load()}
function card(t,v,s){return '<div class="card"><small>'+t+'</small><b>'+fmt(v)+'</b>'+(s?'<i>'+s+'</i>':'')+'</div>'}
function chart(id,cfg){if(typeof Chart==='undefined')return;charts[id]?.destroy();Chart.defaults.color='#9a9aa3';Chart.defaults.borderColor='#313137';charts[id]=new Chart(document.getElementById(id),cfg)}
const escL=x=>String(x==null?'':x).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const pillL=st=>{const c={CREATED:'#8e8e93',REDEEMED:'#30d158',REVOKED:'#ff453a',EXPIRED:'#ff9f0a'}[st]||'#8e8e93';
 return '<span style="font-size:11px;font-weight:600;padding:3px 8px;border-radius:99px;color:'+c+';background:'+c+'22">'+({CREATED:'Erstellt',REDEEMED:'Eingelöst',REVOKED:'Gesperrt',EXPIRED:'Abgelaufen'}[st]||escL(st))+'</span>'};
const dL=t=>t?new Date(t*1000).toLocaleString('de-DE'):'–';
const prodL={kickbuilder:'Kick Builder',novastage:'NovaStage + APC'};
async function loadLic(){try{
 const r=await api('/api/admin/licenses');const f=document.getElementById('lfilter').value;const L=(r.licenses||[]).filter(l=>!f||l.product_id===f);
 let t='<tr><th>ID</th><th>Produkt</th><th>Status</th><th>Schlüssel</th><th>Konto</th><th>Erstellt</th><th>Eingelöst</th><th>Notiz</th><th></th></tr>';
 for(const l of L){t+='<tr><td>'+l.id+'</td><td>'+escL(prodL[l.product_id]||l.product_id)+'</td><td style="text-align:left">'+pillL(l.status)+'</td><td>…'+escL(l.key_hint)+'</td><td>'+escL(l.username||'–')+'</td><td>'+dL(l.created_at)+'</td><td>'+dL(l.redeemed_at)+'</td><td>'+escL(l.admin_note)+'</td><td>'
  +(l.status==='CREATED'?'<button onclick="assignLic('+l.id+')">Zuordnen</button> ':'')
  +(l.status!=='REVOKED'?'<button onclick="revokeLic('+l.id+')">Sperren</button>':'<button class="hot" onclick="unrevokeLic('+l.id+')">Entsperren</button> ')
  +(l.status!=='REDEEMED'?'<button onclick="deleteLic('+l.id+')">Löschen</button>':'')+'</td></tr>'}
 document.getElementById('ltbl').innerHTML=L.length?t:'<tr><td class="note">Noch keine Lizenzen.</td></tr>';
 const a=await api('/api/admin/audit');document.getElementById('laudit').innerHTML=(a.entries||[]).map(e=>dL(e.timestamp)+' · Lizenz '+escL(e.license_id)+' · '+escL(e.action)+' · '+escL(e.admin_id)+' '+escL(e.metadata||'')).join('<br>')||'–';
}catch(e){}}
async function createLic(){const note=document.getElementById('lnote').value;
 const r=await api('/api/admin/licenses',{method:'POST',body:JSON.stringify({product:document.getElementById('lprod').value,note})});
 document.getElementById('lnew').innerHTML=r.ok?'Neuer Schlüssel (wird nur JETZT angezeigt – kopieren und dem Käufer schicken):<br><code style="font-size:18px;user-select:all">'+escL(r.key)+'</code>':'Fehler: '+escL(r.error);
 document.getElementById('lnote').value='';loadLic()}
const kindL={NEW_DEVICE_BLOCKED:'Anmeldung von neuem Gerät blockiert',DEVICE_CHANGED:'Gerät gewechselt',DEVICE_LIMIT_REACHED:'Gerätewechsel-Limit erreicht',
 DEVICE_CHANGE_WRONG_CODE:'Gerätewechsel: falscher Code',SESSION_OTHER_DEVICE:'Sitzung auf anderem Gerät benutzt (kopiert?)',LOGIN_FAILED:'Falsches Passwort',
 NETWORK_HOPPING:'Sehr häufige Netzwechsel (nur Hinweis)',PASSWORD_RESET:'Passwort zurückgesetzt',ADMIN_DEVICE_RELEASE:'Gerät vom Admin freigegeben'};
async function loadSec(){try{const r=await api('/api/admin/security');const E=r.events||[];
 let t='<tr><th>Zeit</th><th>Konto</th><th>Ereignis</th></tr>';for(const e of E)t+='<tr><td>'+dL(e.at)+'</td><td>'+escL(e.username||'–')+'</td><td style="text-align:left">'+escL(kindL[e.kind]||e.kind)+'</td></tr>';
 document.getElementById('sectbl').innerHTML=E.length?t:'<tr><td class="note">Noch keine Ereignisse.</td></tr>'}catch(e){}}
async function releaseDevice(){const username=document.getElementById('duser').value.trim();if(!username)return;
 if(!confirm('Gerät von '+username+' freigeben? Der Nutzer wird überall abgemeldet.'))return;
 const r=await api('/api/admin/users/device',{method:'POST',body:JSON.stringify({username})});
 document.getElementById('dnew').innerHTML=r.ok?'Freigegeben: <b>'+escL(r.username)+'</b> kann sich jetzt auf dem neuen Rechner anmelden.':'Fehler: '+(r.error==='user_not_found'?'Konto nicht gefunden':escL(r.error));
 document.getElementById('duser').value='';loadSec()}
async function resetCode(){const username=document.getElementById('ruser').value.trim();if(!username)return;
 const r=await api('/api/admin/users/reset',{method:'POST',body:JSON.stringify({username})});
 document.getElementById('rnew').innerHTML=r.ok?'Reset-Code für <b>'+escL(r.username)+'</b> (48 Stunden, nur jetzt sichtbar): <code style="font-size:16px;user-select:all">'+escL(r.code)+'</code><br>Der Käufer: FL Tool → Kick Builder → Anmelden → „Passwort vergessen?“':'Fehler: '+(r.error==='user_not_found'?'Konto nicht gefunden':escL(r.error));
 document.getElementById('ruser').value='';loadLic()}
async function revokeLic(id){if(!confirm('Lizenz '+id+' sperren? Der Käufer verliert den Zugriff.'))return;const reason=prompt('Grund (optional):')||'';
 await api('/api/admin/licenses/'+id+'/revoke',{method:'POST',body:JSON.stringify({reason})});loadLic()}
async function unrevokeLic(id){if(!confirm('Sperre von Lizenz '+id+' aufheben? Hat sie ein Konto, bekommt es den Zugriff zurück – sonst ist der Schlüssel wieder einlösbar.'))return;
 const r=await api('/api/admin/licenses/'+id+'/unrevoke',{method:'POST'});if(!r.ok)alert('Fehler: '+(r.error==='already_owned'?'Das Konto hat das Produkt inzwischen über eine andere Lizenz':r.error));loadLic()}
async function deleteLic(id){if(!confirm('Eintrag '+id+' endgültig löschen?'))return;
 const r=await api('/api/admin/licenses/'+id+'/delete',{method:'POST'});if(!r.ok)alert('Fehler: '+(r.error==='still_active'?'Aktive Lizenz – erst sperren':r.error));loadLic()}
async function loadSup(){try{const r=await api('/api/admin/supporters');const S=r.supporters||[];
 document.getElementById('stbl').innerHTML=S.length?'<tr><th>Name</th><th>Konto</th><th>Stand</th><th></th></tr>'+S.map(x=>'<tr><td>'+escL(x.name)+(x.hidden_by_admin?' <span class="note">(ausgeblendet)</span>':'')+'</td><td>'+escL(x.username)+'</td><td>'+dL(x.updated_at)+'</td><td><button data-u="'+escL(x.username)+'" data-h="'+(x.hidden_by_admin?'0':'1')+'" onclick="hideSup(this)">'+(x.hidden_by_admin?'Einblenden':'Ausblenden')+'</button></td></tr>').join(''):'<tr><td class="note">Noch niemand eingetragen.</td></tr>'}catch(e){}}
async function hideSup(b){await api('/api/admin/supporters/hide',{method:'POST',body:JSON.stringify({username:b.dataset.u,hidden:b.dataset.h==='1'})});loadSup()}
const ownU=u=>String(u.products||'').split(',').filter(Boolean);
const licU=u=>ownU(u).map(p=>'<span style="color:#30d158">'+escL(prodL[p]||p)+'</span>').join(', ')||'–';
const grantU=u=>[['kickbuilder','+ Kick Builder'],['novastage','+ NovaStage']].filter(p=>!ownU(u).includes(p[0])).map(p=>'<button data-u="'+escL(u.username)+'" data-p="'+p[0]+'" onclick="grantUser(this)">'+p[1]+'</button> ').join('');
async function grantUser(b){if(!confirm(prodL[b.dataset.p]+' für „'+b.dataset.u+'“ freischalten?'))return;
 const r=await api('/api/admin/users/grant',{method:'POST',body:JSON.stringify({username:b.dataset.u,product:b.dataset.p})});if(!r.ok)alert('Fehler: '+(r.error==='already_owned'?'Das Konto hat das schon':r.error));loadUsers();loadLic()}
async function loadUsers(){try{const r=await api('/api/admin/users');let U=r.users||[];
 const old=document.getElementById('uold').checked,lim=Date.now()/1000-90*86400;
 const last=u=>Math.max(u.last_seen||0,u.last_event||0,u.created_at||0);
 if(old)U=U.filter(u=>last(u)<lim);
 let t='<tr><th>Konto</th><th>Erstellt</th><th>Zuletzt aktiv</th><th>Lizenzen</th><th></th></tr>';
 for(const u of U)t+='<tr><td>'+escL(u.username)+'</td><td>'+dL(u.created_at)+'</td><td>'+dL(last(u))+'</td><td>'+licU(u)+'</td><td>'+grantU(u)+'<button data-u="'+escL(u.username)+'" onclick="deleteUser(this.dataset.u)">Löschen</button></td></tr>';
 document.getElementById('utbl').innerHTML=U.length?t:'<tr><td class="note">'+(old?'Keine alten Konten.':'Noch keine Konten.')+'</td></tr>'}catch(e){}}
async function deleteUser(username){if(!confirm('Konto „'+username+'“ endgültig löschen? Das kann nicht rückgängig gemacht werden.'))return;
 const r=await api('/api/admin/users/delete',{method:'POST',body:JSON.stringify({username})});if(!r.ok)alert('Fehler: '+r.error);loadUsers();loadLic();loadSec()}
async function assignLic(id){const username=prompt('Benutzername des Kontos:');if(!username)return;
 const r=await api('/api/admin/licenses/'+id+'/assign',{method:'POST',body:JSON.stringify({username})});if(!r.ok)alert('Fehler: '+r.error);loadLic()}
const srcL={discord:'Discord-Link',update:'Update aus dem Tool'};
async function loadOwn(){try{const r=await api('/api/own');const N=r.nets||[],E=r.events||[];
 document.getElementById('owntbl').innerHTML=N.length?'<tr><th>Netz</th><th>Zuerst</th><th>Zuletzt</th><th>Downloads darin</th><th></th></tr>'+N.map(n=>'<tr><td>'+(n.current?'<b>dieses Netz</b>':'Netz …'+escL(n.iph.slice(-6)))+'</td><td>'+dL(n.first)+'</td><td>'+dL(n.last)+'</td><td>'+fmt(n.n)+'</td><td>'+(n.current?'':'<button data-i="'+escL(n.iph)+'" onclick="forgetNet(this.dataset.i)">Nicht mehr meins</button>')+'</td></tr>').join(''):'<tr><td class="note">Noch kein Netz bekannt.</td></tr>';
 document.getElementById('cwin').value=r.correction.windows||0;document.getElementById('cmac').value=r.correction.mac||0;
 document.getElementById('evtbl').innerHTML=E.length?'<tr><th></th><th>Zeit</th><th>Art</th><th>System</th><th>Version</th><th>Land</th><th></th></tr>'+E.map(e=>'<tr><td><input type="checkbox" class="evsel" value="'+e.id+'"></td><td>'+dL(e.ts)+'</td><td>'+escL(srcL[e.source]||e.source)+'</td><td>'+(e.os==='mac'?'macOS':'Windows')+' ('+escL(e.kind)+')</td><td>'+escL(e.version)+'</td><td>'+escL(e.country||'–')+'</td><td>'+(e.own?'<span class="note">eigen – zählt nicht</span>':'')+'</td></tr>').join(''):'<tr><td class="note">Noch keine.</td></tr>'
}catch(e){}}
async function forgetNet(i){if(!confirm('Dieses Netz nicht mehr als deins behandeln? Downloads daraus zählen dann wieder.'))return;await api('/api/own/forget',{method:'POST',body:JSON.stringify({iph:i})});load()}
async function saveCorr(){const r=await api('/api/own/correction',{method:'POST',body:JSON.stringify({windows:document.getElementById('cwin').value,mac:document.getElementById('cmac').value})});alert(r.ok?'Gespeichert.':'Fehler');load()}
async function saveFrom(){const r=await api('/api/own/from',{method:'POST',body:JSON.stringify({version:document.getElementById('cfrom').value})});alert(r.ok?'Gespeichert.':(r.error||'Fehler'));load()}
async function delSel(){const ids=[...document.querySelectorAll('.evsel:checked')].map(x=>+x.value);if(!ids.length)return;
 if(!confirm(ids.length+' Download(s) endgültig löschen? Nur eigene Test-Downloads löschen.'))return;await api('/api/own/delete',{method:'POST',body:JSON.stringify({ids})});load()}
async function load(){loadLic();loadSec();loadUsers();loadSup();loadOwn();
 let s;try{s=await api('/api/stats')}catch(e){if(e===401){sessionStorage.removeItem('pw');location.reload()}return}
 const T=s.totals;
 document.getElementById('cards').innerHTML=card('Echte Downloads',T.all,'ohne deine eigenen')+card('GitHub (direkt + Updates)',T.github)+card('Discord-Links',T.discord,'Win '+fmt(T.discordWindows)+' · Mac '+fmt(T.discordMac))
  +card('Updates aus dem Tool',T.updates,'Win '+fmt(T.updatesWindows)+' · Mac '+fmt(T.updatesMac)+' · ab 2.0.65')
  +card('Windows',T.windows,'echte Downloads')+card('macOS',T.mac,'echte Downloads');
 const O=T.own;document.getElementById('ownnote').textContent='Gezählt ab Version '+T.countFrom+' (ältere, nur eigene Tests: '+fmt(T.preLaunch)+'). Abgezogen: '+fmt(O.detected)+' eigene erkannte Downloads + '+fmt(O.correction)+' Korrektur (GitHub ab '+T.countFrom+' roh: '+fmt(T.raw)+'). Eigene Netze: '+fmt(O.nets)+'.';
 if(!document.getElementById('cfrom').value)document.getElementById('cfrom').value=T.countFrom;
 const P=s.periods,pc=(t,x)=>card(t,x.total,'GitHub '+fmt(x.github)+' · Discord '+fmt(x.discord)+(x.complete?'':' · Aufzeichnung läuft erst seit kurzem'));
 document.getElementById('periods').innerHTML=pc('Heute',P.today)+pc('Diese Woche',P.week)+pc('Diesen Monat',P.month);
 document.getElementById('upd').textContent='GitHub abgerufen: '+dt(s.githubSynced)+' · neueste Version: '+(s.latest||'–');
 chart('ch1',{type:'line',data:{labels:s.history.map(h=>h.day.slice(5)),datasets:[
  {label:'GitHub',data:s.history.map(h=>h.github),borderColor:'#e4066c',backgroundColor:'#e4066c33',fill:true,tension:.3},
  {label:'Discord',data:s.history.map(h=>h.discord),borderColor:'#5865f2',backgroundColor:'#5865f233',fill:true,tension:.3}]},options:{plugins:{legend:{position:'bottom'}},scales:{y:{beginAtZero:true,ticks:{precision:0}}}}});
 chart('ch2',{type:'doughnut',data:{labels:['Windows','macOS'],datasets:[{data:[T.windows,T.mac],backgroundColor:['#2ee6ff','#c9b6ff'],borderWidth:0}]},options:{plugins:{legend:{position:'bottom'}}}});
 const V=[...s.versions].reverse(),k=(v,x)=>(v.github[x]||0);
 chart('ch3',{type:'bar',data:{labels:V.map(v=>v.version),datasets:[{label:'EXE',data:V.map(v=>k(v,'exe')),backgroundColor:'#2ee6ff'},{label:'MSI',data:V.map(v=>k(v,'msi')),backgroundColor:'#1aa6c0'},
  {label:'DMG',data:V.map(v=>k(v,'dmg')),backgroundColor:'#c9b6ff'},{label:'PKG',data:V.map(v=>k(v,'pkg')),backgroundColor:'#8a6cff'}]},options:{plugins:{legend:{position:'bottom'}},scales:{x:{stacked:true},y:{stacked:true,beginAtZero:true,ticks:{precision:0}}}}});
 let t='<tr><th>Version</th><th>EXE</th><th>MSI</th><th>DMG</th><th>PKG</th><th>davon Discord</th><th>Gesamt</th></tr>';
 for(const v of s.versions){const d=Object.values(v.discord).reduce((a,b)=>a+b,0);t+='<tr><td>'+v.version+'</td><td>'+fmt(k(v,'exe'))+'</td><td>'+fmt(k(v,'msi'))+'</td><td>'+fmt(k(v,'dmg'))+'</td><td>'+fmt(k(v,'pkg'))+'</td><td>'+fmt(d)+'</td><td><b>'+fmt(v.total)+'</b></td></tr>'}
 document.getElementById('tbl').innerHTML=t;
 const b=s.links.base||location.origin;
 document.getElementById('links').innerHTML=['/','/dl/windows','/dl/mac','/dl/pkg'].map(p=>'<div><code>'+b+p+'</code></div>').join('');
 const D=s.discordPosted;document.getElementById('dinfo').textContent=D.webhook?('Discord-Nachricht: Version '+(D.version||'–')+' · '+dt(D.at)+'. Bei jeder neuen Version postet der Bot automatisch.'):'Discord-Bot nicht eingerichtet (DISCORD_WEBHOOK_URL fehlt).';
 try{const R=await api('/api/reports');const esc=x=>String(x||'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
  document.getElementById('reports').innerHTML=R.length?R.map(r=>'<details style="margin:6px 0"><summary><b>'+dt(r.ts)+'</b> · '+esc(r.version)+' · '+esc(r.os)+' – '+esc((r.message||'(kein Text)').slice(0,90))+'</summary><p>'+esc(r.message)+'</p><pre style="white-space:pre-wrap;max-height:300px;overflow:auto;background:#1a1a1d;padding:10px;border-radius:8px">'+esc(r.log)+'</pre></details>').join(''):'Noch keine Berichte.'}catch(e){}
 document.getElementById('since').textContent='Aufzeichnung seit '+dt(s.trackingSince)+'. Die Seite aktualisiert sich jede Minute.';
}
function start(){document.getElementById('login').hidden=true;document.getElementById('app').hidden=false;load();setInterval(load,60000)}
if(pw)api('/api/stats').then(start).catch(()=>{sessionStorage.removeItem('pw')});
</script></body></html>`;
}

// ------------------------------------------------------------------ Einstieg
async function route(request, env, ctx) {
    const url = new URL(request.url);
    const path = url.pathname.replace(/\/+$/, "") || "/";
    await ensureSchema(env);
    if (!(await meta(env, "base_url")) && !url.hostname.includes("localhost") && url.protocol === "https:")
      ctx.waitUntil(meta(env, "base_url", url.origin));
    try {
      if (path === "/") return html(publicPage(url.search.replace(/[^A-Za-z0-9_=&%.\-?]/g, "")));
      { const m = url.pathname.match(/^\/file\/(\d+)\/([^/]+)$/); if (m) return await handleFile(request, env, m[1]); }
      if (path === "/api/health" && request.method === "GET") return await handleHealth(env);
      if (path === "/api/update/latest" && request.method === "GET") return await handleUpdateInfo(env, url);
      if (path.startsWith("/dl/")) return await handleDownload(request, env, ctx, path.slice(4).toLowerCase(), url);
      if (path === "/admin") { if ((await meta(env, "base_url")) === null) await meta(env, "base_url", url.origin); return html(adminPage(), 200, CSP_ADMIN); }
      if (path === "/api/report" && request.method === "POST") return await handleReport(request, env);
      if (path === "/api/ping" && request.method === "POST") return await handlePing(request, env);
      if (path === "/api/supporters" && request.method === "GET")       // oeffentliche Supporter-Liste (nur Opt-in), 60 s Cache
        return new Response(JSON.stringify(await publicSupporters(env)), { headers: { "content-type": "application/json; charset=utf-8",
                                                                                        "cache-control": "public, max-age=60", "access-control-allow-origin": "*" } });
      if (path.startsWith("/api/account/") || path.startsWith("/api/license/") || path.startsWith("/api/admin/")) {
        const r = await handleLicense(request, env, path, isAdmin);
        if (r) return r;
      }
      if (path.startsWith("/api/")) {
        if (!(await isAdmin(request, env))) return json({ error: "Nicht angemeldet" }, 401);
        if (path === "/api/stats") {
          // wer hier angemeldet ist, ist der Eigentuemer: Netz merken + Browser markieren -> eigene Downloads zaehlen nicht
          await markOwnerNet(env, request);
          const res = json(await stats(env));
          res.headers.append("set-cookie", "otfl_owner=" + (await ownerCookieValue(env)) + "; Path=/; Max-Age=31536000; Secure; HttpOnly; SameSite=Lax");
          return res;
        }
        if (path === "/api/own" && request.method === "GET") {
          const nets = (await env.DB.prepare("SELECT o.iph, o.first, o.last, (SELECT COUNT(*) FROM events e WHERE e.iph = o.iph) AS n FROM owner_nets o ORDER BY o.last DESC").all()).results;
          const myNet = await netHash(env, request.headers.get("cf-connecting-ip") || "");
          const ev = (await env.DB.prepare(`SELECT id, ts, source, os, kind, version, country, ${OWNER_SQL} AS own FROM events ORDER BY ts DESC LIMIT 150`).all()).results;
          return json({ nets: nets.map(n => ({ ...n, current: n.iph === myNet })), events: ev,
                        correction: { windows: +(await meta(env, "own_gh_win")) || 0, mac: +(await meta(env, "own_gh_mac")) || 0 } });
        }
        if (path === "/api/own/forget" && request.method === "POST") {
          const b = await request.json().catch(() => ({}));
          await env.DB.prepare("DELETE FROM owner_nets WHERE iph = ?").bind(String(b.iph || "")).run();
          return json({ ok: true });
        }
        if (path === "/api/own/delete" && request.method === "POST") {      // einzelne eigene Downloads von frueher loeschen
          const b = await request.json().catch(() => ({}));
          const ids = (Array.isArray(b.ids) ? b.ids : [b.id]).map(x => parseInt(x, 10)).filter(x => x > 0).slice(0, 500);
          if (!ids.length) return json({ ok: false, error: "Keine Auswahl" }, 400);
          for (let i = 0; i < ids.length; i += 90) {                             // D1 erlaubt hoechstens 100 Werte je Abfrage
            const part = ids.slice(i, i + 90);
            await env.DB.prepare(`DELETE FROM events WHERE id IN (${part.map(() => "?").join(",")})`).bind(...part).run();
          }
          return json({ ok: true, deleted: ids.length });
        }
        if (path === "/api/own/from" && request.method === "POST") {         // ab welcher Version gezaehlt wird
          const b = await request.json().catch(() => ({}));
          const v = String(b.version || "").replace(/[^0-9.]/g, "").slice(0, 20);
          if (!/^\d+(\.\d+)*$/.test(v)) return json({ ok: false, error: "Version wie 2.0.60 angeben" }, 400);
          await meta(env, "count_from", v);
          return json({ ok: true, version: v });
        }
        if (path === "/api/own/correction" && request.method === "POST") {  // eigene GitHub-Downloads aus der Zeit vor der Erkennung
          const b = await request.json().catch(() => ({}));
          const w = Math.max(0, Math.min(100000, parseInt(b.windows, 10) || 0)), m = Math.max(0, Math.min(100000, parseInt(b.mac, 10) || 0));
          await meta(env, "own_gh_win", w); await meta(env, "own_gh_mac", m);
          return json({ ok: true, windows: w, mac: m });
        }
        if (path === "/api/refresh" && request.method === "POST") return json({ ok: true, ...(await syncGitHub(env)) });
        if (path === "/api/discord" && request.method === "POST") return json(await postDiscord(env, false));
        if (path === "/api/reports")
          return json((await env.DB.prepare("SELECT id, ts, version, os, lang, message, log FROM reports ORDER BY ts DESC LIMIT 50").all()).results);
        return json({ error: "Unbekannt" }, 404);
      }
      if (path === "/robots.txt") return new Response("User-agent: *\nDisallow: /\n");
      return html("Nicht gefunden.", 404);
    } catch (e) {
      console.error("Fehler bei " + path + ": " + (e && e.stack || e));          // Einzelheiten nur ins Server-Protokoll, nie zum Besucher
      return json({ ok: false, error: "server" }, 500);
    }
}

export default {
  async fetch(request, env, ctx) {
    const res = await route(request, env, ctx), out = new Response(res.body, res);
    out.headers.set("strict-transport-security", "max-age=31536000; includeSubDomains");
    out.headers.set("x-content-type-options", "nosniff");
    return out;
  },

  async scheduled(event, env, ctx) {
    await ensureSchema(env);
    const r = await syncGitHub(env);
    // neue Version -> automatisch im Discord ankuendigen
    if (env.DISCORD_WEBHOOK_URL && r.latest && (await meta(env, "discord_version")) !== r.latest) {
      await meta(env, "latest_at", 0);                 // Zwischenspeicher verwerfen
      await postDiscord(env, true);
    }
  },
};
