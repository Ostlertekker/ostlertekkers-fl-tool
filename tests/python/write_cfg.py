"""Referenz: so schreibt das FL Tool die Datei (gleiche Rechnung wie im Skript)."""
import sys
SALT = "OSTLERTEKKER-666-BWK"
def signature(lines):
    v = 0x811C9DC5
    for b in (SALT + "\n" + "\n".join(lines)).encode("utf-8"):
        v = ((v ^ b) * 0x01000193) & 0xFFFFFFFF
    return "%08x" % v
def write(path, settings):
    lines = ["%s=%s" % (k, v) for k, v in settings]
    with open(path, "w", encoding="utf-8") as f:
        f.write("# Geschrieben von OstlerTekkers FL Tool. Nicht von Hand aendern.\n")
        f.write("\n".join(lines) + "\nSIGNATUR=" + signature(lines) + "\n")
if __name__ == "__main__":
    write(sys.argv[1], [("CHASE","TEXT"),("TEXT","OSTLERTEKKER"),("INTRO_TEXT","OSTLERTEKKER"),
                        ("REC","S,S,S,S,S,S,S,F"),("FADE_BEATS","8"),("CHASE_BEATS","0.25")])
