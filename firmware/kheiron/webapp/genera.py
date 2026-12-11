"""Comprime la web app del tablet (index.html) in webapp.h, che il firmware serve a "/".

Da rilanciare dopo ogni modifica a index.html, prima di compilare:
    python3 -I webapp/genera.py
"""
import gzip
import pathlib

qui = pathlib.Path(__file__).resolve().parent
pagina = (qui / "index.html").read_bytes()
compressa = gzip.compress(pagina, compresslevel=9, mtime=0)

righe = []
for i in range(0, len(compressa), 20):
    righe.append("  " + ", ".join(f"0x{b:02x}" for b in compressa[i:i + 20]) + ",")

(qui.parent / "webapp.h").write_text(
    "// Generato da webapp/genera.py a partire da webapp/index.html: non modificare a mano.\n"
    "#pragma once\n"
    "#include <Arduino.h>\n\n"
    f"const size_t WEBAPP_GZ_LEN = {len(compressa)};\n"
    "const uint8_t WEBAPP_GZ[] PROGMEM = {\n" + "\n".join(righe) + "\n};\n",
    encoding="utf-8",
)
print(f"index.html: {len(pagina)} byte, compressa {len(compressa)} byte -> webapp.h")
