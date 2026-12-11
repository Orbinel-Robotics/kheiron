"""Robot finto per provare la web app del tablet senza scheda.

Serve webapp/index.html e risponde agli stessi comandi del firmware (rete.h). I programmi
caricati si controllano con ./test_orb (stesso codice del firmware) e l'esecuzione avanza di
una riga ogni mezzo secondo.

    clang++ -std=c++17 -I../kheiron test_orb.cpp -o test_orb
    python3 -I finto_robot.py        # poi aprire http://127.0.0.1:8771
"""
import json
import pathlib
import re
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

QUI = pathlib.Path(__file__).resolve().parent
PAGINA = QUI.parent / "kheiron" / "webapp" / "index.html"
PROGRAMMI: dict[str, str] = {
    "prova.orb": "ORB 1\nROBOT kheiron-6\n\nSPEED 50\nHOME\nGRIP 20\nLOOP 3\n  PTP 30 -20 40 0 30 0\n"
                 "  PTP 30 -35 45 0 30 0 V20     ; discesa lenta\n  GRIP 12\n  WAIT 0.5\nENDLOOP\nHOME\nEND\n",
}
blocco = threading.Lock()
s = {"stato": "PRONTO", "programma": None, "riga": 0, "completato": False, "loop": None,
     "fungo": False, "computer": False, "errore": None}


def controlla(testo: str) -> dict:
    with tempfile.NamedTemporaryFile("w", suffix=".orb", delete=False) as f:
        f.write(testo)
    uscita = subprocess.run([str(QUI / "test_orb"), f.name], capture_output=True, text=True).stdout
    errori = []
    for r in uscita.splitlines():
        m = re.match(r"\s+(E\d\d) riga (\d+): (.*)", r)
        if m:
            errori.append({"codice": m[1], "riga": int(m[2]), "messaggio": m[3]})
    return {"motivo": "il programma contiene errori", "totale": len(errori), "errori": errori}


def esecuzione():
    """Avanza di una riga eseguibile ogni mezzo secondo, con i LOOP."""
    while True:
        time.sleep(0.5)
        with blocco:
            if s["stato"] != "IN_ESECUZIONE":
                continue
            righe = PROGRAMMI[s["programma"]].split("\n")
            giri = s.setdefault("_giri", [])
            while True:
                s["riga"] += 1
                if s["riga"] > len(righe):
                    s.update(stato="PRONTO", riga=0, completato=True, loop=None)
                    break
                parole = righe[s["riga"] - 1].split(";")[0].split()
                if not parole or parole[0] in ("ORB", "ROBOT", "SPEED"):
                    continue
                if parole[0] == "LOOP":
                    giri.append([s["riga"], int(parole[1]), 1])
                    continue
                if parole[0] == "ENDLOOP":
                    g = giri[-1]
                    if g[2] < g[1]:
                        g[2] += 1
                        s["riga"] = g[0]
                    else:
                        giri.pop()
                    continue
                if parole[0] == "END":
                    s.update(stato="PRONTO", riga=0, completato=True, loop=None)
                    break
                break
            s["loop"] = [giri[-1][2], giri[-1][1]] if giri and s["stato"] == "IN_ESECUZIONE" else None


class Gestore(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def json(self, codice, dati):
        corpo = json.dumps(dati).encode()
        self.send_response(codice)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(corpo)))
        self.end_headers()
        self.wfile.write(corpo)

    def rifiuta(self, codice, motivo):
        self.json(codice, {"motivo": motivo})

    def nome(self):
        return parse_qs(urlparse(self.path).query).get("nome", [""])[0]

    def do_GET(self):
        p = urlparse(self.path).path
        if p == "/":
            corpo = PAGINA.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(corpo)))
            self.end_headers()
            self.wfile.write(corpo)
        elif p == "/api/stato":
            with blocco:
                d = {k: v for k, v in s.items() if not k.startswith("_")}
            d.update(robot="kheiron-6", rete="Kheiron-A1B2", comando=True,
                     giunti=[0.0, -20.0, 40.0, 0.0, 30.0, 0.0], pinza=12.0, temperatura=31, tensione=12.4)
            self.json(200, d)
        elif p == "/api/programmi":
            self.json(200, {"programmi": [{"nome": n, "byte": len(t.encode())} for n, t in PROGRAMMI.items()],
                            "liberi": 1400 * 1024})
        elif p == "/api/programma":
            t = PROGRAMMI.get(self.nome())
            if t is None:
                return self.rifiuta(404, "programma non trovato")
            corpo = t.encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(corpo)))
            self.end_headers()
            self.wfile.write(corpo)
        else:
            self.rifiuta(404, "non trovato")

    def do_DELETE(self):
        n = self.nome()
        if PROGRAMMI.pop(n, None) is None:
            return self.rifiuta(404, "programma non trovato")
        if s["programma"] == n:
            s["programma"] = None
        self.json(200, {"ok": True})

    def do_POST(self):
        p = urlparse(self.path).path
        lunghezza = int(self.headers.get("Content-Length", 0))
        corpo = self.rfile.read(lunghezza)
        with blocco:
            attivo = s["stato"] in ("IN_ESECUZIONE", "IN_PAUSA", "ERRORE")
            if p == "/api/programmi":
                m = re.search(rb'filename="([^"]+)"\r\n.*?\r\n\r\n(.*)\r\n--', corpo, re.S)
                if not m:
                    return self.rifiuta(400, "nessun file ricevuto")
                nome, testo = m[1].decode(), m[2].decode("utf-8", "replace")
                if not nome.lower().endswith(".orb"):
                    return self.rifiuta(409, "il file deve finire con .orb")
                esito = controlla(testo)
                if esito["errori"]:
                    return self.json(422, esito)
                PROGRAMMI[nome] = testo
                return self.json(200, {"ok": True, "nome": nome})
            if p == "/api/seleziona":
                if attivo:
                    return self.rifiuta(409, "ferma il programma in corso prima di sceglierne un altro")
                s.update(programma=self.nome(), stato="PRONTO", riga=0, completato=False, errore=None)
            elif p == "/api/avvia":
                if attivo:
                    return self.rifiuta(409, "c'è già un programma in corso")
                esito = controlla(PROGRAMMI[s["programma"]])
                if esito["errori"]:
                    return self.json(422, esito)
                s.update(stato="IN_ESECUZIONE", riga=0, completato=False, errore=None, _giri=[])
            elif p == "/api/pausa":
                if s["stato"] != "IN_ESECUZIONE":
                    return self.rifiuta(409, "il programma non è in esecuzione")
                s["stato"] = "IN_PAUSA"
            elif p == "/api/riprendi":
                if s["stato"] not in ("IN_PAUSA", "ERRORE"):
                    return self.rifiuta(409, "non c'è niente da riprendere")
                s.update(stato="IN_ESECUZIONE", errore=None)
            elif p == "/api/stop":
                s.update(stato="FERMO", riga=0, loop=None, errore=None)
            elif p == "/api/guasto":                     # solo nel robot finto: simula un errore
                s.update(stato="ERRORE", errore={"codice": "E52", "riga": s["riga"],
                         "messaggio": "il robot non raggiunge la posizione: un giunto è bloccato o troppo carico"})
            else:
                return self.rifiuta(404, "non trovato")
        self.json(200, {"ok": True})


threading.Thread(target=esecuzione, daemon=True).start()
print("Robot finto su http://127.0.0.1:8771")
ThreadingHTTPServer(("127.0.0.1", 8771), Gestore).serve_forever()
