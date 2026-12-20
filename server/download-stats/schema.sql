-- Download-Statistik fuer OstlerTekkers FL Tool (Cloudflare D1 / SQLite)
CREATE TABLE IF NOT EXISTS events (          -- jeder gezaehlte Klick auf einen Discord-/Tracking-Link
  id      INTEGER PRIMARY KEY AUTOINCREMENT,
  ts      INTEGER NOT NULL,                  -- Unix-Zeit in Sekunden (UTC)
  source  TEXT    NOT NULL,                  -- 'discord' oder anderer ?src=
  os      TEXT    NOT NULL,                  -- 'windows' | 'mac'
  kind    TEXT    NOT NULL,                  -- 'exe' | 'msi' | 'dmg' | 'pkg'
  version TEXT    NOT NULL,
  country TEXT
);
CREATE INDEX IF NOT EXISTS events_ts ON events (ts);

CREATE TABLE IF NOT EXISTS gh_counts (       -- letzter Stand der GitHub-Zaehler je Datei
  version TEXT NOT NULL,
  asset   TEXT NOT NULL,
  os      TEXT NOT NULL,
  kind    TEXT NOT NULL,
  count   INTEGER NOT NULL,
  updated INTEGER NOT NULL,
  PRIMARY KEY (version, asset)
);

CREATE TABLE IF NOT EXISTS gh_history (      -- Verlauf: Summe aller GitHub-Downloads zu einem Zeitpunkt
  ts     INTEGER PRIMARY KEY,
  total  INTEGER NOT NULL,
  win    INTEGER NOT NULL,
  mac    INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS dedupe (          -- gleicher Klick innerhalb 2 Minuten zaehlt nur einmal (nur Hash, keine IP)
  key TEXT PRIMARY KEY,
  ts  INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS meta (
  key   TEXT PRIMARY KEY,
  value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS reports (         -- "Problem melden" aus dem FL Tool
  id      INTEGER PRIMARY KEY AUTOINCREMENT,
  ts      INTEGER NOT NULL,
  version TEXT,
  os      TEXT,
  lang    TEXT,
  message TEXT,
  log     TEXT,
  sender  TEXT                               -- Hash (fuer Spam-Schutz), keine IP
);
CREATE INDEX IF NOT EXISTS reports_ts ON reports (ts);

-- ================================================================ Lizenzsystem (Kick Builder)
CREATE TABLE IF NOT EXISTS users (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  username   TEXT    NOT NULL UNIQUE,          -- klein geschrieben
  pw_hash    TEXT    NOT NULL,                 -- PBKDF2-SHA256 (hex)
  pw_salt    TEXT    NOT NULL,                 -- zufaellig je Nutzer (hex)
  pw_iter    INTEGER NOT NULL,
  created_at INTEGER NOT NULL,
  disabled   INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS sessions (          -- Anmeldung pro Geraet (nur Hash des Tokens)
  token_hash TEXT    PRIMARY KEY,
  user_id    INTEGER NOT NULL REFERENCES users (id),
  device     TEXT,
  created_at INTEGER NOT NULL,
  last_seen  INTEGER NOT NULL,
  expires_at INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS sessions_user ON sessions (user_id);

CREATE TABLE IF NOT EXISTS licenses (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  key_hash    TEXT    NOT NULL UNIQUE,         -- SHA-256 des Schluessels, nie der Schluessel selbst
  key_hint    TEXT,                            -- letzte 4 Zeichen (zum Wiedererkennen im Dashboard)
  product_id  TEXT    NOT NULL,
  status      TEXT    NOT NULL CHECK (status IN ('CREATED','REDEEMED','REVOKED','EXPIRED')),
  user_id     INTEGER REFERENCES users (id),
  created_at  INTEGER NOT NULL,
  redeemed_at INTEGER,
  revoked_at  INTEGER,
  expires_at  INTEGER,                         -- NULL = ohne Ablauf (Standard)
  admin_note  TEXT
);
CREATE INDEX IF NOT EXISTS licenses_user ON licenses (user_id);

CREATE TABLE IF NOT EXISTS user_entitlements (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id    INTEGER NOT NULL REFERENCES users (id),
  product_id TEXT    NOT NULL,
  license_id INTEGER NOT NULL REFERENCES licenses (id),
  granted_at INTEGER NOT NULL,
  status     TEXT    NOT NULL DEFAULT 'ACTIVE' CHECK (status IN ('ACTIVE','REVOKED')),
  UNIQUE (user_id, product_id)                 -- ein Konto kann ein Produkt nicht doppelt einloesen
);

CREATE TABLE IF NOT EXISTS license_audit_logs (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  license_id INTEGER REFERENCES licenses (id),
  admin_id   TEXT,                             -- 'admin' oder 'user:<id>'
  action     TEXT    NOT NULL,
  timestamp  INTEGER NOT NULL,
  metadata   TEXT
);
CREATE INDEX IF NOT EXISTS audit_ts ON license_audit_logs (timestamp);

CREATE TABLE IF NOT EXISTS attempts (          -- Schutz gegen Durchprobieren (nur Hashes)
  key TEXT    NOT NULL,
  ts  INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS attempts_key ON attempts (key, ts);
