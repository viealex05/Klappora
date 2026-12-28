#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Prueft die WLAN-Uebertragung: wlan.py ADRESSE:PORT CODE
import hashlib, http.client, json, os, socket, sys, threading, time
from urllib.parse import quote
ZIEL, CODE = sys.argv[1], sys.argv[2]
fehler = 0; T0 = time.time()
def ist(name, a, b=True):
    global fehler
    ok = a == b; fehler += not ok
    print(f"{time.time()-T0:5.1f} "+("ok     " if ok else "FEHLER ") + name + ("" if ok else f": {a!r} statt {b!r}"), flush=True)
def api(art, was, code=CODE, daten=None, roh=False, **q):
    c = http.client.HTTPConnection(ZIEL, timeout=30)
    k = {"X-Code": code} if code is not None else {}
    c.request(art, "/api/" + was + "?" + "&".join(f"{a}={quote(str(b), safe='')}" for a, b in q.items()), daten, k)
    r = c.getresponse(); t = r.read(); c.close()
    return r.status, t if roh else json.loads(t)
def hoch(pfad, daten, **q):
    s, j = api("POST", "beginn", pfad=pfad, groesse=len(daten), **q)
    if s != 200: return s, j
    return api("PUT", "datei", daten=daten[j["ab"]:], pfad=pfad, ab=j["ab"], **q)
def namen(o): return {e["n"]: e.get("g", "o") for e in api("GET", "liste", pfad=o)[1]["eintraege"]}

# Zugang
ist("ohne Code abgewiesen", api("GET", "info", code=None)[0], 401)
ist("falscher Code abgewiesen", api("GET", "liste", code="abc", pfad="/")[0], 401)
ist("Code in der Adresse nur beim Laden", api("POST", "weg", code=None, pfad="/Bilder/Bucht.bmp")[0], 401)
ist("info", api("GET", "info")[0], 200)
# Uebertragen
d = os.urandom(1024 * 1024 + 777); t = time.time()
ist("hochladen", hoch("/Spiele/Größe & Übung #1 100%.bin", d)[0], 200)
print(f"       {len(d) / 1024 / (time.time() - t):.0f} KB/s"); t = time.time()
s, r = api("GET", "datei", code=None, roh=True, pfad="/Spiele/Größe & Übung #1 100%.bin")
ist("ohne Code kein Laden", s, 401)
c = http.client.HTTPConnection(ZIEL, timeout=60); c.request("GET", "/api/datei?pfad=" + quote("/Spiele/Größe & Übung #1 100%.bin") + "&code=" + CODE)
r = c.getresponse().read(); ist("herunterladen gleich", hashlib.md5(r).digest() == hashlib.md5(d).digest())
print(f"       {len(d) / 1024 / (time.time() - t):.0f} KB/s")
ist("leere Datei", hoch("/Spiele/leer.txt", b"")[0], 200)
ist("Groessen in der Liste", [namen("/Spiele").get(x) for x in ("Größe & Übung #1 100%.bin", "leer.txt")], [len(d), 0])
# Vorhandenes
ist("Vorhandenes geschuetzt", hoch("/Spiele/leer.txt", b"x"), (409, {"fehler": "da"}))
ist("ersetzen", hoch("/Spiele/leer.txt", b"neu", ersetzen=1)[0], 200)
ist("Altes im Papierkorb", "leer.txt" in namen("/_klappora/papierkorb"))
# Abbruch und Fortsetzen
h, p = ZIEL.split(":"); s = socket.create_connection((h, int(p)))
s.sendall(f"PUT /api/datei?pfad=/abbruch.bin&ab=0 HTTP/1.1\r\nHost: x\r\nX-Code: {CODE}\r\nContent-Length: {len(d)}\r\n\r\n".encode() + d[:400000]); time.sleep(3); s.close(); time.sleep(1)
s_, j = api("POST", "beginn", pfad="/abbruch.bin", groesse=len(d))
ist("Teil bleibt erhalten", 0 < j["ab"] <= 400000)
ist("falsche Stelle abgewiesen", api("PUT", "datei", daten=b"xx", pfad="/abbruch.bin", ab=5)[1], {"fehler": "stelle"})
ist("fortsetzen", hoch("/abbruch.bin", d)[0], 200)
s_, r = api("GET", "datei", roh=True, pfad="/abbruch.bin"); ist("fortgesetzte Datei gleich", r == d)
# Untaetige Verbindungen blockieren nicht
leer = [socket.create_connection((h, int(p))) for _ in range(3)]
ist("untaetige Verbindungen stoeren nicht", api("GET", "info")[0], 200); [x.close() for x in leer]
# Ordner, Umbenennen, Loeschen
ist("Ordner anlegen", api("POST", "ordner", pfad="/Neu Ä")[0], 200)
ist("Umbenennen", api("POST", "name", pfad="/abbruch.bin", neu="/fertig.bin")[0], 200)
ist("Verschieben ueber Umbenennen geht nicht", api("POST", "name", pfad="/fertig.bin", neu="/Neu Ä/f.bin")[0], 400)
ist("Loeschen", api("POST", "weg", pfad="/fertig.bin")[0], 200)
n = namen("/"); ist("Ergebnis im Hauptordner", ("Neu Ä" in n, "abbruch.bin" in n, "fertig.bin" in n), (True, False, False))
# Schutz
for x in ("/../x", "/a/../../x", "x", "/a\\b", "/a:b", "", "/a./b"): ist("Pfad abgewiesen " + repr(x), api("GET", "liste", pfad=x)[0], 400)
for x in ("/BOOT.NDS", "/boot.nds", "/_klappora", "/_klappora/eos/SCFW.SC", "/_KLAPPORA"):
    ist("Systemdatei geschuetzt " + x, api("POST", "weg", pfad=x), (403, {"fehler": "system"}))
ist("Systemdatei nicht ersetzbar", hoch("/BOOT.NDS", b"x", ersetzen=1)[0], 403)
ist("zu gross", api("POST", "beginn", pfad="/g.bin", groesse=5 * 2**30)[1], {"fehler": "zugross"})
ist("kein Platz", api("POST", "beginn", pfad="/g.bin", groesse=2**30)[1], {"fehler": "voll"})
ist("Zielordner fehlt", api("POST", "beginn", pfad="/gibtsnicht/a", groesse=1)[0], 409)
s = socket.create_connection((h, int(p))); s.sendall(b"GET /" + b"a" * 20000); s.settimeout(5)
try: ist("ueberlanger Kopf", s.recv(10), b"")
except OSError as e: ist("ueberlanger Kopf", isinstance(e, ConnectionResetError))
ist("lebt noch", api("GET", "info")[0], 200)
print("Fehler:", fehler); sys.exit(fehler > 0)
