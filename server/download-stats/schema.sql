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
