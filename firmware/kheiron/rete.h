// Wi-Fi del robot e comandi per il tablet (HTTP, risposte in JSON).
// Elenco dei comandi: Orbinel/docs/controller-kheiron.md, sezione 7.
#pragma once
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "esecutore.h"
#include "orb.h"
#include "webapp.h"

extern Esecutore esec;
extern bool arresto;
extern unsigned long ultimoUsb;                  // ultimo pacchetto arrivato dal computer

WebServer server(80);
char nomeRete[20];

// Il tablet al comando: il primo che avvia o carica. Gli altri vedono e possono solo
// mettere in pausa o fermare. Si libera dopo 10 s senza contatti a programma fermo.
IPAddress ipComando;
unsigned long ultimoContatto = 0;
const unsigned long SCOLLEGATO_MS = 2000;        // oltre, durante l'esecuzione: E61
const unsigned long LIBERO_MS = 10000;
const unsigned long COMPUTER_MS = 3000;          // computer considerato collegato

orb::Validatore *validatore = nullptr;           // grande: uno solo, riusato

bool computerCollegato() { return ultimoUsb && millis() - ultimoUsb < COMPUTER_MS; }

// --- JSON ---
void aggiungiTesto(String &s, const char *t) {
  s += '"';
  for (const char *p = t; *p; p++) {
    char c = *p;
    if (c == '"' || c == '\\') { s += '\\'; s += c; }
    else if ((uint8_t)c < 0x20) { char u[8]; snprintf(u, sizeof(u), "\\u%04x", c); s += u; }
    else s += c;
  }
  s += '"';
}

void aggiungiErrore(String &s, const orb::Errore &e) {
  s += "{\"codice\":";
  aggiungiTesto(s, e.codice);
  s += ",\"riga\":";
  s += e.riga;
  s += ",\"messaggio\":";
  aggiungiTesto(s, e.messaggio);
  s += '}';
}

void rispondi(int codice, const String &json) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(codice, "application/json; charset=utf-8", json);
}

void rifiuta(int codice, const char *motivo) {
  String s = "{\"motivo\":";
  aggiungiTesto(s, motivo);
  s += '}';
  rispondi(codice, s);
}

void rispondiErrori(const orb::Validatore &v) {
  String s = "{\"motivo\":\"il programma contiene errori\",\"totale\":";
  s += v.totale;
  s += ",\"errori\":[";
  for (int i = 0; i < v.conservati; i++) {
    if (i) s += ',';
    aggiungiErrore(s, v.errori[i]);
  }
  s += "]}";
  rispondi(422, s);
}

bool comandoLibero() {
  return ipComando == IPAddress() || (!esec.attivo() && millis() - ultimoContatto > LIBERO_MS);
}

bool haComando() {
  IPAddress ip = server.client().remoteIP();
  if (ip == ipComando || comandoLibero()) {
    ipComando = ip;
    ultimoContatto = millis();
    return true;
  }
  rifiuta(409, "un altro tablet sta comandando il robot");
  return false;
}

// Nome del programma: lettere, cifre, - _ . e niente percorsi. Gli spazi diventano trattini.
bool nomeValido(const String &dato, char *nome, size_t n) {
  int barra = max(dato.lastIndexOf('/'), dato.lastIndexOf('\\'));
  String b = dato.substring(barra + 1);
  b.trim();
  size_t k = 0;
  for (size_t i = 0; i < b.length(); i++) {
    char c = b[i];
    if (c == ' ') c = '-';
    if (!(isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.')) continue;
    if (k >= n - 1) return false;                // troppo lungo
    nome[k++] = c;
  }
  nome[k] = 0;
  if (k < 5) return false;
  char *punto = nome + k - 4;
  if (strcasecmp(punto, ".orb")) return false;
  strcpy(punto, ".orb");
  return nome[0] != '.';
}

// --- Pagine ---
void paginaApp() {
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", (const char *)WEBAPP_GZ, WEBAPP_GZ_LEN);
}

void apiStato() {
  IPAddress ip = server.client().remoteIP();
  if (ip == ipComando) ultimoContatto = millis();
  String s;
  s.reserve(512);
  s += "{\"robot\":\"";
  s += ROBOT_KHEIRON.modello;
  s += "\",\"rete\":";
  aggiungiTesto(s, nomeRete);
  s += ",\"stato\":\"";
  s += nomeStato(esec.stato);
  s += "\",\"programma\":";
  if (esec.programma[0]) aggiungiTesto(s, esec.programma); else s += "null";
  s += ",\"riga\":";
  s += esec.riga;
  s += ",\"completato\":";
  s += esec.completato ? "true" : "false";
  s += ",\"loop\":";
  if (esec.attivo() && esec.nGiri > 0) {
    const Esecutore::Giro &g = esec.giri[esec.nGiri - 1];
    s += '[';
    s += g.fatti;
    s += ',';
    s += g.totale;
    s += ']';
  } else {
    s += "null";
  }
  s += ",\"giunti\":";
  if (esec.giuntiNoti) {
    s += '[';
    for (int j = 0; j < 6; j++) {
      if (j) s += ',';
      s += String(esec.giunti[j], 1);
    }
    s += "],\"pinza\":";
    s += String(esec.pinza, 1);
    s += ",\"temperatura\":";
    s += esec.temperaturaMax;
    s += ",\"tensione\":";
    s += String(esec.tensioneMin, 1);
  } else {
    s += "null,\"pinza\":null,\"temperatura\":null,\"tensione\":null";
  }
  s += ",\"fungo\":";
  s += arresto ? "true" : "false";
  s += ",\"computer\":";
  s += computerCollegato() ? "true" : "false";
  s += ",\"comando\":";
  s += (ip == ipComando || comandoLibero()) ? "true" : "false";
  s += ",\"errore\":";
  if (esec.conErrore) aggiungiErrore(s, esec.errore); else s += "null";
  s += '}';
  rispondi(200, s);
}

void apiElenco() {
  String s = "{\"programmi\":[";
  File cartella = LittleFS.open(CARTELLA);
  bool primo = true;
  if (cartella) {
    for (File f = cartella.openNextFile(); f; f = cartella.openNextFile()) {
      if (!primo) s += ',';
      primo = false;
      s += "{\"nome\":";
      aggiungiTesto(s, f.name());
      s += ",\"byte\":";
      s += (unsigned)f.size();
      s += '}';
      f.close();
    }
  }
  s += "],\"liberi\":";
  s += (unsigned)(LittleFS.totalBytes() - LittleFS.usedBytes());
  s += '}';
  rispondi(200, s);
}

void apiTesto() {
  char nome[40], p[64];
  if (!nomeValido(server.arg("nome"), nome, sizeof(nome))) return rifiuta(400, "nome del programma non valido");
  Esecutore::percorso(nome, p, sizeof(p));
  File f = LittleFS.open(p, "r");
  if (!f) return rifiuta(404, "programma non trovato");
  server.sendHeader("Cache-Control", "no-store");
  server.streamFile(f, "text/plain; charset=utf-8");
  f.close();
}

// Caricamento: il file arriva a pezzi in un file provvisorio, poi si controlla tutto.
const char *const PROVVISORIO = "/carico.tmp";
File carico;
bool caricoRifiutato = false, caricoTroppoGrande = false;
const char *motivoCarico = nullptr;
char nomeCarico[40];

void caricamento() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    caricoRifiutato = caricoTroppoGrande = false;
    motivoCarico = nullptr;
    if (esec.attivo()) { caricoRifiutato = true; motivoCarico = "non si caricano programmi mentre uno è in corso"; return; }
    if (!nomeValido(u.filename, nomeCarico, sizeof(nomeCarico))) {
      caricoRifiutato = true;
      motivoCarico = "il file deve finire con .orb e avere un nome di lettere, cifre e trattini (massimo 35 caratteri)";
      return;
    }
    carico = LittleFS.open(PROVVISORIO, "w");
    if (!carico) { caricoRifiutato = true; motivoCarico = "memoria del robot non disponibile"; }
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (caricoRifiutato || caricoTroppoGrande) return;
    if (u.totalSize > (size_t)orb::MAX_BYTE) { caricoTroppoGrande = true; return; }
    if (carico.write(u.buf, u.currentSize) != u.currentSize) { caricoRifiutato = true; motivoCarico = "memoria del robot piena"; }
  } else if (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED) {
    if (carico) carico.close();
  }
}

void fineCaricamento() {
  if (carico) carico.close();
  if (!haComando()) { LittleFS.remove(PROVVISORIO); return; }
  if (caricoRifiutato) {
    LittleFS.remove(PROVVISORIO);
    return rifiuta(409, motivoCarico ? motivoCarico : "caricamento non riuscito");
  }
  orb::Validatore &v = *validatore;
  v.azzera();
  if (caricoTroppoGrande) {
    LittleFS.remove(PROVVISORIO);
    v.fine(orb::MAX_BYTE + 1);
    return rispondiErrori(v);
  }
  File f = LittleFS.open(PROVVISORIO, "r");
  if (!f) return rifiuta(400, "nessun file ricevuto");
  SorgenteFile s{f};
  orb::controlla(s, v);
  f.close();
  if (!v.valido()) { LittleFS.remove(PROVVISORIO); return rispondiErrori(v); }
  char p[64];
  Esecutore::percorso(nomeCarico, p, sizeof(p));
  LittleFS.remove(p);
  if (!LittleFS.rename(PROVVISORIO, p)) return rifiuta(500, "salvataggio non riuscito");
  String r = "{\"ok\":true,\"nome\":";
  aggiungiTesto(r, nomeCarico);
  r += '}';
  rispondi(200, r);
}

void apiElimina() {
  if (!haComando()) return;
  char nome[40], p[64];
  if (!nomeValido(server.arg("nome"), nome, sizeof(nome))) return rifiuta(400, "nome del programma non valido");
  if (esec.attivo() && !strcmp(esec.programma, nome)) return rifiuta(409, "il programma è in uso: fermalo prima");
  Esecutore::percorso(nome, p, sizeof(p));
  if (!LittleFS.remove(p)) return rifiuta(404, "programma non trovato");
  esec.dimentica(nome);
  rispondi(200, "{\"ok\":true}");
}

void apiSeleziona() {
  if (!haComando()) return;
  char nome[40];
  if (!nomeValido(server.arg("nome"), nome, sizeof(nome))) return rifiuta(400, "nome del programma non valido");
  const char *motivo = "";
  if (!esec.seleziona(nome, motivo)) return rifiuta(409, motivo);
  rispondi(200, "{\"ok\":true}");
}

void apiAvvia() {
  if (computerCollegato())
    return rifiuta(409, "il robot è collegato a Motion sul computer: chiudi il collegamento in Motion e riprova");
  if (!haComando()) return;
  orb::Validatore &v = *validatore;
  v.azzera();
  const char *motivo = "";
  if (esec.avvia(v, motivo)) return rispondi(200, "{\"ok\":true}");
  if (!v.valido()) return rispondiErrori(v);
  rifiuta(409, motivo);
}

void apiRiprendi() {
  if (computerCollegato())
    return rifiuta(409, "il robot è collegato a Motion sul computer: chiudi il collegamento in Motion e riprova");
  if (!haComando()) return;
  const char *motivo = "";
  if (!esec.riprendi(motivo)) return rifiuta(409, motivo);
  rispondi(200, "{\"ok\":true}");
}

// Pausa e Stop li può dare qualsiasi tablet collegato: fermare deve essere sempre possibile.
void apiPausa() {
  const char *motivo = "";
  if (!esec.pausa(motivo)) return rifiuta(409, motivo);
  rispondi(200, "{\"ok\":true}");
}

void apiStop() {
  esec.stop();
  rispondi(200, "{\"ok\":true}");
}

void avviaRete() {
  static orb::Validatore v(ROBOT_KHEIRON);
  validatore = &v;

  WiFi.mode(WIFI_AP);
  WiFi.softAP("Kheiron", PASSWORD_WIFI);         // nome provvisorio: serve per leggere l'indirizzo
  uint8_t mac[6];
  WiFi.softAPmacAddress(mac);
  snprintf(nomeRete, sizeof(nomeRete), "Kheiron-%02X%02X", mac[4], mac[5]);
  WiFi.softAP(nomeRete, PASSWORD_WIFI);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);            // le schedine C3 con antenna piccola funzionano meglio così

  server.on("/", HTTP_GET, paginaApp);
  server.on("/api/stato", HTTP_GET, apiStato);
  server.on("/api/programmi", HTTP_GET, apiElenco);
  server.on("/api/programmi", HTTP_POST, fineCaricamento, caricamento);
  server.on("/api/programma", HTTP_GET, apiTesto);
  server.on("/api/programma", HTTP_DELETE, apiElimina);
  server.on("/api/seleziona", HTTP_POST, apiSeleziona);
  server.on("/api/avvia", HTTP_POST, apiAvvia);
  server.on("/api/pausa", HTTP_POST, apiPausa);
  server.on("/api/riprendi", HTTP_POST, apiRiprendi);
  server.on("/api/stop", HTTP_POST, apiStop);
  server.onNotFound([] {
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });
  server.begin();
}

// Da chiamare a ogni giro: comandi del tablet e controllo della connessione.
void aggiornaRete() {
  server.handleClient();
  if (esec.stato == IN_ESECUZIONE && ipComando != IPAddress() && millis() - ultimoContatto > SCOLLEGATO_MS)
    esec.fermaDopoRiga = true;
}
