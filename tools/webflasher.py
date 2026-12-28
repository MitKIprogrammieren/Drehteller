#!/usr/bin/env python3
"""Baut den Webflasher als eine HTML-Datei: webflasher.py VERSION bundle.js AUS.html ADRESSE=DATEI ...
Die Teile werden einzeln geschrieben, dadurch bleibt das gespeicherte WLAN erhalten."""
import base64, json, pathlib, re, sys
version, bundle, aus, *teile = sys.argv[1:]
js = pathlib.Path(bundle).read_text(encoding="utf-8")
m = list(re.finditer(r"export\s*\{([^}]*)\}\s*;?", js))[-1]
namen = {}
for t in m.group(1).split(","):
    lokal, _, aussen = t.strip().partition(" as ")
    namen[(aussen or lokal).strip()] = lokal.strip()
js = js[:m.start()] + "window.__esptool={ESPLoader:%s,Transport:%s};" % (namen["ESPLoader"], namen["Transport"]) + js[m.end():]
daten = []
for t in teile:
    adresse, _, pfad = t.partition("=")
    daten.append({"adresse": int(adresse, 0), "b64": base64.b64encode(pathlib.Path(pfad).read_bytes()).decode()})
html = pathlib.Path(__file__).with_name("webflasher.html").read_text(encoding="utf-8")
html = html.replace("/*ESPTOOL*/", js.replace("</script", "<\\/script")).replace('"__TEILE__"', json.dumps(daten)).replace("__VERSION__", version)
pathlib.Path(aus).write_text(html, encoding="utf-8")
