// Lettura e controllo dei programmi .orb.
// Specifica: Orbinel/docs/controller-kheiron.md
//
// Solo C++ standard: lo stesso codice gira sull'ESP32 e nei test sul computer
// (firmware/kheiron_test).
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace orb {

const int VERSIONE = 1;
const int MAX_GIUNTI = 8;
const int MAX_RIGA = 200;            // caratteri per riga
const int MAX_RIGHE = 10000;
const long MAX_BYTE = 256L * 1024;
const int MAX_LOOP = 4;              // LOOP uno dentro l'altro
const int MAX_ERRORI = 20;           // errori conservati; oltre si contano soltanto

struct Robot {
  const char *modello;
  int giunti;
  float min[MAX_GIUNTI];
  float max[MAX_GIUNTI];
  float pinzaMin, pinzaMax;          // mm
  int ingressi, uscite;              // quanti IN e OUT ha il robot (0 = nessuno)
};

enum Tipo { NIENTE, ORB, ROBOT, SPEED, PTP, GRIP, WAIT, OUT, WAIT_IN, LOOP, ENDLOOP, HOME, END };

struct Istruzione {
  Tipo tipo;
  float v[MAX_GIUNTI];               // PTP: giunti in gradi; GRIP: v[0] in mm
  int n;                             // valori in v
  float velocita;                    // SPEED; V di PTP (0 = quella predefinita)
  int numero;                        // ORB: versione; OUT e WAIT IN: numero; LOOP: ripetizioni
  bool acceso;                       // OUT, WAIT IN
  float tempo;                       // WAIT; WAIT IN: limite in secondi (0 = nessuno)
};

struct Errore {
  char codice[4];
  int riga;                          // 0 = riguarda tutto il file
  char messaggio[120];
};

inline void segnala(Errore &e, const char *codice, int riga, const char *formato, ...) {
  strncpy(e.codice, codice, sizeof(e.codice) - 1);
  e.codice[sizeof(e.codice) - 1] = 0;
  e.riga = riga;
  va_list a;
  va_start(a, formato);
  vsnprintf(e.messaggio, sizeof(e.messaggio), formato, a);
  va_end(a);
}

// Numero decimale con il punto. Niente virgole, esponenti, esadecimali o infiniti.
inline bool numero(const char *s, float &x) {
  if (!*s) return false;
  for (const char *p = s; *p; p++)
    if (!strchr("+-.0123456789", *p)) return false;
  char *fine;
  double d = strtod(s, &fine);
  if (*fine || !isfinite(d)) return false;
  x = (float)d;
  return true;
}

inline bool intero(const char *s, int &x) {
  if (!*s || strlen(s) > 7) return false;
  for (const char *p = s; *p; p++)
    if (*p < '0' || *p > '9') return false;
  x = atoi(s);
  return true;
}

// Divide in parole separate da spazi o tabulazioni. Ritorna quante sono (max+1 se sono di più).
inline int dividi(char *s, char *parti[], int max) {
  int n = 0;
  char *p = s;
  while (*p) {
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) break;
    if (n == max) return max + 1;
    parti[n++] = p;
    while (*p && *p != ' ' && *p != '\t') p++;
    if (*p) *p++ = 0;
  }
  return n;
}

// Legge una riga del programma. Ritorna false e compila `e` se la riga ha un errore.
// Una riga vuota o con il solo commento dà tipo NIENTE. Il tipo è impostato appena
// riconosciuta la parola chiave, anche se poi la riga ha un errore.
inline bool analizza(const char *testo, int riga, const Robot &r, Istruzione &is, Errore &e) {
  memset(&is, 0, sizeof(is));
  size_t lunghezza = strlen(testo);
  if (lunghezza > (size_t)MAX_RIGA) {
    segnala(e, "E14", riga, "riga troppo lunga (massimo %d caratteri)", MAX_RIGA);
    return false;
  }
  char buf[MAX_RIGA + 1];
  memcpy(buf, testo, lunghezza + 1);
  char *commento = strchr(buf, ';');
  if (commento) *commento = 0;
  for (char *p = buf; *p; p++)
    if (*p == '\r' || *p == '\n') *p = ' ';

  const int MAX_PAROLE = MAX_GIUNTI + 3;
  char *t[MAX_PAROLE];
  int n = dividi(buf, t, MAX_PAROLE);
  if (n == 0) return true;
  const char *k = t[0];

  // numero con il messaggio giusto se non lo è
  auto leggiNumero = [&](const char *s, float &x) -> bool {
    if (numero(s, x)) return true;
    if (strchr(s, ','))
      segnala(e, "E10", riga, "\"%s\" non è un numero: il separatore decimale è il punto", s);
    else
      segnala(e, "E10", riga, "\"%s\" non è un numero", s);
    return false;
  };
  auto forma = [&](int attese, const char *come) -> bool {
    if (n == attese) return true;
    segnala(e, "E11", riga, "%s si scrive \"%s\"", k, come);
    return false;
  };
  auto onOff = [&](const char *s, bool &acceso) -> bool {
    if (!strcmp(s, "ON")) { acceso = true; return true; }
    if (!strcmp(s, "OFF")) { acceso = false; return true; }
    segnala(e, "E10", riga, "dopo il numero va ON oppure OFF, non \"%s\"", s);
    return false;
  };

  if (!strcmp(k, "ORB")) {
    is.tipo = ORB;
    if (!forma(2, "ORB versione")) return false;
    if (!intero(t[1], is.numero) || is.numero != VERSIONE) {
      segnala(e, "E12", riga, "versione \"%s\" del formato non supportata: questo robot legge la %d", t[1],
              VERSIONE);
      return false;
    }
    return true;
  }

  if (!strcmp(k, "ROBOT")) {
    is.tipo = ROBOT;
    if (!forma(2, "ROBOT modello")) return false;
    if (strcmp(t[1], r.modello)) {
      segnala(e, "E30", riga, "il file è per il robot \"%.40s\", questo è \"%s\"", t[1], r.modello);
      return false;
    }
    return true;
  }

  if (!strcmp(k, "SPEED")) {
    is.tipo = SPEED;
    if (!forma(2, "SPEED percentuale")) return false;
    if (!leggiNumero(t[1], is.velocita)) return false;
    if (is.velocita < 1 || is.velocita > 100) {
      segnala(e, "E22", riga, "SPEED %g: la velocità va da 1 a 100", is.velocita);
      return false;
    }
    return true;
  }

  if (!strcmp(k, "PTP")) {
    is.tipo = PTP;
    int valori = n - 1;
    if (valori > 0 && t[n - 1][0] == 'V') {
      valori--;
      if (!leggiNumero(t[n - 1] + 1, is.velocita)) return false;
      if (is.velocita < 1 || is.velocita > 100) {
        segnala(e, "E22", riga, "V%g: la velocità va da 1 a 100", is.velocita);
        return false;
      }
    }
    if (valori != r.giunti) {
      segnala(e, "E11", riga, "PTP vuole %d valori dei giunti, qui ce ne sono %d", r.giunti, valori);
      return false;
    }
    for (int i = 0; i < valori; i++) {
      if (!leggiNumero(t[1 + i], is.v[i])) return false;
      if (is.v[i] < r.min[i] || is.v[i] > r.max[i]) {
        segnala(e, "E20", riga, "J%d = %g°, fuori dal limite (%g…%g)", i + 1, is.v[i], r.min[i], r.max[i]);
        return false;
      }
    }
    is.n = valori;
    return true;
  }

  if (!strcmp(k, "GRIP")) {
    is.tipo = GRIP;
    if (!forma(2, "GRIP apertura in mm")) return false;
    if (!leggiNumero(t[1], is.v[0])) return false;
    is.n = 1;
    if (is.v[0] < r.pinzaMin || is.v[0] > r.pinzaMax) {
      segnala(e, "E21", riga, "GRIP %g mm: la pinza va da %g a %g mm", is.v[0], r.pinzaMin, r.pinzaMax);
      return false;
    }
    return true;
  }

  if (!strcmp(k, "WAIT")) {
    if (n >= 2 && !strcmp(t[1], "IN")) {
      is.tipo = WAIT_IN;
      if (n != 4 && n != 6) {
        segnala(e, "E11", riga, "si scrive \"WAIT IN numero ON\", oppure con il limite \"WAIT IN numero ON T secondi\"");
        return false;
      }
      if (r.ingressi == 0) {
        segnala(e, "E22", riga, "questo robot non ha ingressi configurati");
        return false;
      }
      if (!intero(t[2], is.numero) || is.numero < 1 || is.numero > r.ingressi) {
        segnala(e, "E22", riga, "ingresso \"%s\": questo robot ha gli ingressi da 1 a %d", t[2], r.ingressi);
        return false;
      }
      if (!onOff(t[3], is.acceso)) return false;
      if (n == 6) {
        if (strcmp(t[4], "T")) {
          segnala(e, "E10", riga, "dopo ON/OFF va \"T secondi\", non \"%s\"", t[4]);
          return false;
        }
        if (!leggiNumero(t[5], is.tempo)) return false;
        if (is.tempo < 0.1f || is.tempo > 3600) {
          segnala(e, "E22", riga, "T %g: il limite va da 0.1 a 3600 secondi", is.tempo);
          return false;
        }
      }
      return true;
    }
    is.tipo = WAIT;
    if (!forma(2, "WAIT secondi")) return false;
    if (!leggiNumero(t[1], is.tempo)) return false;
    if (is.tempo < 0.1f || is.tempo > 600) {
      segnala(e, "E22", riga, "WAIT %g: l'attesa va da 0.1 a 600 secondi", is.tempo);
      return false;
    }
    return true;
  }

  if (!strcmp(k, "OUT")) {
    is.tipo = OUT;
    if (!forma(3, "OUT numero ON")) return false;
    if (r.uscite == 0) {
      segnala(e, "E22", riga, "questo robot non ha uscite configurate");
      return false;
    }
    if (!intero(t[1], is.numero) || is.numero < 1 || is.numero > r.uscite) {
      segnala(e, "E22", riga, "uscita \"%s\": questo robot ha le uscite da 1 a %d", t[1], r.uscite);
      return false;
    }
    return onOff(t[2], is.acceso);
  }

  if (!strcmp(k, "LOOP")) {
    is.tipo = LOOP;
    if (!forma(2, "LOOP ripetizioni")) return false;
    if (!intero(t[1], is.numero) || is.numero < 1 || is.numero > 10000) {
      segnala(e, "E22", riga, "LOOP \"%s\": le ripetizioni vanno da 1 a 10000", t[1]);
      return false;
    }
    return true;
  }

  if (!strcmp(k, "ENDLOOP")) { is.tipo = ENDLOOP; return forma(1, "ENDLOOP"); }
  if (!strcmp(k, "HOME")) { is.tipo = HOME; return forma(1, "HOME"); }
  if (!strcmp(k, "END")) { is.tipo = END; return forma(1, "END"); }

  // parola chiave in minuscolo: lo diciamo, è l'errore più probabile
  char maiuscolo[16];
  size_t l = strlen(k);
  if (l < sizeof(maiuscolo)) {
    for (size_t i = 0; i <= l; i++) maiuscolo[i] = (k[i] >= 'a' && k[i] <= 'z') ? k[i] - 32 : k[i];
    const char *note[] = {"ORB", "ROBOT", "SPEED", "PTP", "GRIP", "WAIT", "OUT", "LOOP", "ENDLOOP", "HOME", "END"};
    for (const char *x : note)
      if (!strcmp(maiuscolo, x)) {
        segnala(e, "E10", riga, "\"%s\": le istruzioni si scrivono in maiuscolo (%s)", k, x);
        return false;
      }
  }
  segnala(e, "E10", riga, "istruzione sconosciuta: \"%.40s\"", k);
  return false;
}

// Controlla un programma intero, riga per riga, compreso quello che una riga da sola non
// dice: intestazione, LOOP e ENDLOOP, END, dimensione.
class Validatore {
 public:
  explicit Validatore(const Robot &r) : r_(r) {}

  Errore errori[MAX_ERRORI];
  int conservati = 0;                // errori in `errori`
  int totale = 0;                    // tutti gli errori trovati
  bool valido() const { return totale == 0; }

  // pronto per un altro file
  void azzera() {
    conservati = totale = 0;
    fase_ = profondita_ = righe_ = 0;
  }

  // da chiamare per ogni riga, in ordine; `lunga` se la riga è stata troncata
  void riga(const char *testo, int numero, bool lunga = false) {
    righe_ = numero;
    Errore e;
    if (lunga) {
      segnala(e, "E14", numero, "riga troppo lunga (massimo %d caratteri)", MAX_RIGA);
      aggiungi(e);
      return;
    }
    Istruzione is;
    bool ok = analizza(testo, numero, r_, is, e);
    if (!ok) aggiungi(e);
    if (is.tipo == NIENTE) return;

    if (fase_ == 0) {                                // prima istruzione: ORB
      if (is.tipo != ORB) {
        segnala(e, "E12", numero, "manca l'intestazione: il programma deve iniziare con \"ORB %d\"", VERSIONE);
        aggiungi(e);
        fase_ = 2;
        return;
      }
      fase_ = 1;
      return;
    }
    if (fase_ == 1) {                                // seconda: ROBOT
      fase_ = 2;
      if (is.tipo != ROBOT) {
        segnala(e, "E30", numero, "dopo ORB deve venire \"ROBOT %s\"", r_.modello);
        aggiungi(e);
      } else {
        return;
      }
    }
    if (fase_ == 3) {
      segnala(e, "E13", numero, "istruzione dopo END");
      aggiungi(e);
      return;
    }
    switch (is.tipo) {
      case ORB:
      case ROBOT:
        segnala(e, "E10", numero, "ORB e ROBOT vanno solo all'inizio del file");
        aggiungi(e);
        break;
      case LOOP:
        if (profondita_ == MAX_LOOP) {
          segnala(e, "E13", numero, "troppi LOOP uno dentro l'altro (massimo %d)", MAX_LOOP);
          aggiungi(e);
        } else {
          aperti_[profondita_++] = numero;
        }
        break;
      case ENDLOOP:
        if (profondita_ == 0) {
          segnala(e, "E13", numero, "ENDLOOP senza un LOOP aperto");
          aggiungi(e);
        } else {
          profondita_--;
        }
        break;
      case END:
        if (profondita_ > 0) {
          segnala(e, "E13", numero, "END con il LOOP della riga %d ancora aperto", aperti_[profondita_ - 1]);
          aggiungi(e);
        }
        fase_ = 3;
        break;
      default:
        break;
    }
  }

  // da chiamare alla fine del file
  void fine(long byte) {
    Errore e;
    if (byte > MAX_BYTE) {
      segnala(e, "E14", 0, "file troppo grande: più di %ld KB", MAX_BYTE / 1024);
      aggiungi(e);
      return;
    }
    if (righe_ > MAX_RIGHE) {
      segnala(e, "E14", 0, "file troppo lungo: %d righe, il massimo è %d", righe_, MAX_RIGHE);
      aggiungi(e);
    }
    if (fase_ == 0) {
      segnala(e, "E12", 0, "il file è vuoto o non ha l'intestazione \"ORB %d\"", VERSIONE);
      aggiungi(e);
      return;
    }
    if (fase_ == 3) return;
    for (int i = profondita_ - 1; i >= 0; i--) {
      segnala(e, "E13", aperti_[i], "LOOP senza ENDLOOP");
      aggiungi(e);
    }
    segnala(e, "E13", 0, "manca END alla fine del programma");
    aggiungi(e);
  }

 private:
  void aggiungi(const Errore &e) {
    if (conservati < MAX_ERRORI) errori[conservati++] = e;
    totale++;
  }
  const Robot &r_;
  int fase_ = 0;                     // 0 aspetta ORB, 1 aspetta ROBOT, 2 corpo, 3 dopo END
  int profondita_ = 0;
  int aperti_[MAX_LOOP];
  int righe_ = 0;
};

// Legge la prossima riga da una sorgente che ha `int leggi()` (-1 a fine file).
// Ritorna false a fine file. Una riga oltre n-1 caratteri viene troncata e `lunga` diventa true.
// `byte` conta i byte letti, a capo compreso.
template <class S>
bool prossimaRiga(S &s, char *buf, int n, bool &lunga, long &byte) {
  int i = 0;
  lunga = false;
  int c = s.leggi();
  if (c < 0) return false;
  while (c >= 0 && c != '\n') {
    byte++;
    if (i < n - 1) buf[i++] = (char)c; else lunga = true;
    c = s.leggi();
  }
  if (c == '\n') byte++;
  buf[i] = 0;
  return true;
}

// Controlla tutto il programma letto da `s`.
template <class S>
void controlla(S &s, Validatore &v) {
  char buf[MAX_RIGA + 2];
  bool lunga;
  long byte = 0;
  int numero = 0;
  while (prossimaRiga(s, buf, sizeof(buf), lunga, byte)) {
    numero++;
    if (byte > MAX_BYTE) break;                      // inutile leggere oltre
    v.riga(buf, numero, lunga);
  }
  v.fine(byte);
}

}  // namespace orb
