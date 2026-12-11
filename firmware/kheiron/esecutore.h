// Esecuzione dei programmi .orb salvati nella memoria della scheda.
// Il programma si legge dal file una riga alla volta: in memoria c'è solo la riga corrente
// e, per ogni LOOP aperto, il punto del file a cui tornare.
#pragma once
#include <Arduino.h>
#include <LittleFS.h>

#include "config.h"
#include "orb.h"
#include "servo.h"

enum Stato { PRONTO, IN_ESECUZIONE, IN_PAUSA, FERMO, ERRORE, EMERGENZA };

const char *nomeStato(Stato s) {
  switch (s) {
    case PRONTO: return "PRONTO";
    case IN_ESECUZIONE: return "IN_ESECUZIONE";
    case IN_PAUSA: return "IN_PAUSA";
    case FERMO: return "FERMO";
    case ERRORE: return "ERRORE";
    case EMERGENZA: return "EMERGENZA";
  }
  return "?";
}

const char *const CARTELLA = "/p";              // programmi salvati: /p/<nome>.orb
const uint8_t ID_MAX_ROBOT = 8;                  // servo da fermare: 1..8

struct SorgenteFile {
  File &f;
  int leggi() { return f.read(); }
};

class Esecutore {
 public:
  Stato stato = PRONTO;
  char programma[40] = "";                       // nome del programma scelto
  int riga = 0;                                  // riga in esecuzione (0 = nessuna)
  bool completato = false;                       // l'ultimo avvio è arrivato a END
  bool conErrore = false;
  orb::Errore errore;
  bool fermaDopoRiga = false;                    // tablet scollegato: finire la riga e fermarsi

  // ultimo stato letto dai servo, per il tablet
  float giunti[6] = {0};
  float pinza = 0;
  bool giuntiNoti = false;
  int temperaturaMax = 0;
  float tensioneMin = 0;

  struct Giro { long pos; int riga; int totale; int fatti; };
  Giro giri[orb::MAX_LOOP];
  int nGiri = 0;

  // Il programma occupa il robot: il bus è suo e i comandi dal computer vanno scartati.
  bool attivo() const {
    return stato == IN_ESECUZIONE || stato == IN_PAUSA || (stato == ERRORE && aperto_) ||
           (stato == EMERGENZA && inCorso_);
  }

  static void percorso(const char *nome, char *buf, size_t n) { snprintf(buf, n, "%s/%s", CARTELLA, nome); }

  bool seleziona(const char *nome, const char *&motivo) {
    if (attivo()) { motivo = "ferma il programma in corso prima di sceglierne un altro"; return false; }
    char p[64];
    percorso(nome, p, sizeof(p));
    if (!LittleFS.exists(p)) { motivo = "programma non trovato"; return false; }
    strncpy(programma, nome, sizeof(programma) - 1);
    programma[sizeof(programma) - 1] = 0;
    if (stato != EMERGENZA) stato = PRONTO;
    riga = 0;
    completato = false;
    conErrore = false;
    return true;
  }

  void dimentica(const char *nome) {             // programma eliminato
    if (!strcmp(programma, nome)) { programma[0] = 0; riga = 0; }
  }

  // Controlla tutto il file e, se è valido, parte. Gli errori finiscono in `v`.
  bool avvia(orb::Validatore &v, const char *&motivo) {
    if (stato == EMERGENZA) { motivo = "il fungo è premuto: rilascialo prima di avviare"; return false; }
    if (attivo()) { motivo = "c'è già un programma in corso"; return false; }
    if (!programma[0]) { motivo = "scegli prima un programma"; return false; }
    char p[64];
    percorso(programma, p, sizeof(p));
    File controllo = LittleFS.open(p, "r");
    if (!controllo) { motivo = "programma non trovato"; return false; }
    SorgenteFile s{controllo};
    orb::controlla(s, v);
    controllo.close();
    if (!v.valido()) { motivo = "il programma contiene errori"; return false; }

    f_ = LittleFS.open(p, "r");
    if (!f_) { motivo = "programma non leggibile"; return false; }
    aperto_ = true;
    riga = 0;
    nGiri = 0;
    velocita_ = SPEED_INIZIALE;
    completato = false;
    conErrore = false;
    fermaDopoRiga = false;
    cur_.tipo = orb::NIENTE;
    preparaServo();
    stato = IN_ESECUZIONE;
    azione_ = CONTINUA;
    return true;
  }

  bool pausa(const char *&motivo) {
    if (stato != IN_ESECUZIONE) { motivo = "il programma non è in esecuzione"; return false; }
    fermaTutti(ID_MAX_ROBOT);
    stato = IN_PAUSA;
    return true;
  }

  // Riparte dalla riga interrotta, ripetendo l'istruzione fino alla sua destinazione.
  bool riprendi(const char *&motivo) {
    if (stato == EMERGENZA) { motivo = "il fungo è premuto: rilascialo prima di riprendere"; return false; }
    if (!(stato == IN_PAUSA || (stato == ERRORE && aperto_))) { motivo = "non c'è niente da riprendere"; return false; }
    conErrore = false;
    fermaDopoRiga = false;
    stato = IN_ESECUZIONE;
    esegui();
    return true;
  }

  void stop() {
    if (stato == IN_ESECUZIONE) fermaTutti(ID_MAX_ROBOT);
    chiudi();
    if (stato != EMERGENZA) stato = FERMO;
    inCorso_ = false;
    riga = 0;
    if (stato != EMERGENZA) conErrore = false;
    completato = false;
  }

  // Chiamata dal ciclo principale quando il fungo cambia (i servo li ha già fermati lui).
  void emergenza(bool premuto) {
    if (premuto) {
      inCorso_ = attivo();
      stato = EMERGENZA;
      orb::segnala(errore, "E60", riga, "fungo premuto: robot fermo");
      conErrore = true;
    } else if (stato == EMERGENZA) {
      stato = inCorso_ ? IN_PAUSA : (aperto_ ? IN_PAUSA : PRONTO);
      inCorso_ = false;
      conErrore = false;
    }
  }

  // Da chiamare a ogni giro del ciclo principale.
  void aggiorna() {
    if (stato != IN_ESECUZIONE) return;
    unsigned long ora = millis();
    switch (azione_) {
      case MOTO:
        if (ora - ultimoControllo_ >= 40) {
          ultimoControllo_ = ora;
          controllaMoto();
        }
        break;
      case ATTESA:
        if ((long)(ora - scadenza_) >= 0) completata();
        break;
      case ATTESA_IN: {
        bool valore = digitalRead(PIN_IN[cur_.numero - 1]) == HIGH;
        if (valore == cur_.acceso) {
          completata();
        } else if (cur_.tempo > 0 && (long)(ora - scadenza_) >= 0) {
          orb::segnala(errore, "E41", riga, "IN %d non è diventato %s entro %g s", cur_.numero,
                       cur_.acceso ? "ON" : "OFF", cur_.tempo);
          conErrore = true;
          stato = IN_PAUSA;
        }
        break;
      }
      case FATTA:
        completata();
        break;
      case CONTINUA:
        prossima();
        break;
    }
  }

  // A robot fermo legge giunti, temperatura e tensione per il tablet.
  void osserva() {
    float q[6];
    int tMax = 0;
    float vMin = 99;
    for (int j = 0; j < 6; j++) {
      StatoServo s;
      const ServoGiunto &sg = SERVO[j][0];
      if (!leggiServo(sg.id, s)) { giuntiNoti = false; return; }
      q[j] = (s.posizione - sg.centro) / (sg.verso * PASSI_GRADO);
      tMax = max(tMax, s.temperatura);
      vMin = min(vMin, s.tensione);
    }
    giuntiNoti = true;
    memcpy(giunti, q, sizeof(q));
    temperaturaMax = tMax;
    tensioneMin = vMin;
    StatoServo p;
    if (leggiServo(ID_PINZA, p)) pinza = (p.posizione - PINZA_CHIUSA) * PINZA_CORSA / (PINZA_APERTA - PINZA_CHIUSA);
  }

 private:
  enum Azione { CONTINUA, MOTO, ATTESA, ATTESA_IN, FATTA };

  File f_;
  bool aperto_ = false;
  bool inCorso_ = false;                         // c'era un programma quando è stato premuto il fungo
  orb::Istruzione cur_;
  float velocita_ = SPEED_INIZIALE;
  Azione azione_ = CONTINUA;
  unsigned long scadenza_ = 0, ultimoControllo_ = 0, inizioMoto_ = 0;

  // movimento in corso
  uint8_t ids_[ID_MAX_ROBOT];
  int obiettivi_[ID_MAX_ROBOT];
  int mancati_[ID_MAX_ROBOT];
  int quanti_ = 0;
  bool soloPinza_ = false;
  int ultimaPinza_ = -1, pinzaFerma_ = 0;

  void chiudi() {
    if (aperto_) f_.close();
    aperto_ = false;
    nGiri = 0;
  }

  // Accelerazione come in Motion, obiettivo = posizione attuale (niente scatti), coppia accesa.
  void preparaServo() {
    uint8_t ids[ID_MAX_ROBOT], acc[ID_MAX_ROBOT], uno[ID_MAX_ROBOT];
    for (int i = 0; i < ID_MAX_ROBOT; i++) { ids[i] = i + 1; acc[i] = ACCELERAZIONE; uno[i] = 1; }
    scriviTutti(REG_ACC, ids, acc, ID_MAX_ROBOT, 1);
    fermaTutti(ID_MAX_ROBOT);
    scriviTutti(REG_COPPIA, ids, uno, ID_MAX_ROBOT, 1);
  }

  void guasto(const orb::Errore &e) {
    fermaTutti(ID_MAX_ROBOT);
    errore = e;
    conErrore = true;
    stato = ERRORE;
  }

  void fine() {
    chiudi();
    stato = PRONTO;
    riga = 0;
    completato = true;
  }

  // Avanza fino alla prossima istruzione che fa qualcosa e la esegue.
  void prossima() {
    char buf[orb::MAX_RIGA + 2];
    bool lunga;
    long byte = 0;
    SorgenteFile s{f_};
    for (int passi = 0; passi < 200; passi++) {
      if (!orb::prossimaRiga(s, buf, sizeof(buf), lunga, byte)) { fine(); return; }
      riga++;
      orb::Istruzione is;
      orb::Errore e;
      if (!orb::analizza(buf, riga, ROBOT_KHEIRON, is, e)) { guasto(e); return; }   // il file è controllato: non dovrebbe succedere
      switch (is.tipo) {
        case orb::NIENTE:
        case orb::ORB:
        case orb::ROBOT:
          break;
        case orb::SPEED:
          velocita_ = is.velocita;
          break;
        case orb::LOOP:
          giri[nGiri++] = {(long)f_.position(), riga, is.numero, 1};
          break;
        case orb::ENDLOOP: {
          Giro &g = giri[nGiri - 1];
          if (g.fatti < g.totale) {
            g.fatti++;
            f_.seek(g.pos);
            riga = g.riga;
          } else {
            nGiri--;
          }
          break;
        }
        case orb::END:
          fine();
          return;
        default:
          cur_ = is;
          esegui();
          return;
      }
    }
    azione_ = CONTINUA;                          // tante righe senza azioni: si riprende al prossimo giro
  }

  void esegui() {
    switch (cur_.tipo) {
      case orb::PTP:
        muoviGiunti(cur_.v, cur_.velocita > 0 ? cur_.velocita : velocita_);
        break;
      case orb::HOME:
        muoviGiunti(HOME, velocita_);
        break;
      case orb::GRIP:
        muoviPinza(cur_.v[0], velocita_);
        break;
      case orb::WAIT:
        scadenza_ = millis() + (unsigned long)(cur_.tempo * 1000);
        azione_ = ATTESA;
        break;
      case orb::WAIT_IN:
        scadenza_ = millis() + (unsigned long)(cur_.tempo * 1000);
        azione_ = ATTESA_IN;
        break;
      case orb::OUT:
        digitalWrite(PIN_OUT[cur_.numero - 1], cur_.acceso ? HIGH : LOW);
        azione_ = FATTA;
        break;
      default:
        azione_ = CONTINUA;
        break;
    }
  }

  void completata() {
    if (fermaDopoRiga) {
      orb::segnala(errore, "E61", riga, "tablet scollegato: robot fermo dopo la riga %d", riga);
      conErrore = true;
      stato = ERRORE;
      azione_ = CONTINUA;                        // riprendendo si passa alla riga dopo
      cur_.tipo = orb::NIENTE;
      return;
    }
    prossima();
  }

  void iniziaMoto(float durata) {
    for (int k = 0; k < quanti_; k++) mancati_[k] = 0;
    inizioMoto_ = ultimoControllo_ = millis();
    scadenza_ = inizioMoto_ + (unsigned long)((durata * 1.5f + 2) * 1000);
    ultimaPinza_ = -1;
    pinzaFerma_ = 0;
    azione_ = MOTO;
  }

  // Tutti i giunti partono e arrivano insieme: quello con la corsa più lunga va alla velocità
  // impostata, gli altri più piano.
  void muoviGiunti(const float *q, float percento) {
    float attuale[6];
    for (int j = 0; j < 6; j++) {
      StatoServo s;
      const ServoGiunto &sg = SERVO[j][0];
      if (!leggiServo(sg.id, s)) {
        orb::Errore e;
        orb::segnala(e, "E50", riga, "il servo %d (J%d) non risponde", sg.id, j + 1);
        guasto(e);
        return;
      }
      attuale[j] = (s.posizione - sg.centro) / (sg.verso * PASSI_GRADO);
    }
    float corsa = 0;
    for (int j = 0; j < 6; j++) corsa = max(corsa, fabsf(q[j] - attuale[j]));
    float durata = max(0.15f, corsa / (VELOCITA_MAX * percento / 100));

    int velocita[ID_MAX_ROBOT];
    quanti_ = 0;
    for (int j = 0; j < 6; j++) {
      int v = max(20, (int)(fabsf(q[j] - attuale[j]) / durata * PASSI_GRADO));
      for (int k = 0; k < SERVO_PER_GIUNTO[j]; k++) {
        const ServoGiunto &sg = SERVO[j][k];
        ids_[quanti_] = sg.id;
        obiettivi_[quanti_] = lroundf(sg.centro + sg.verso * q[j] * PASSI_GRADO);
        velocita[quanti_] = v;
        quanti_++;
      }
    }
    soloPinza_ = false;
    muoviServo(ids_, obiettivi_, velocita, quanti_);
    iniziaMoto(durata);
  }

  void muoviPinza(float mm, float percento) {
    StatoServo s;
    if (!leggiServo(ID_PINZA, s)) {
      orb::Errore e;
      orb::segnala(e, "E50", riga, "il servo %d (pinza) non risponde", ID_PINZA);
      guasto(e);
      return;
    }
    int obiettivo = lroundf(PINZA_CHIUSA + (PINZA_APERTA - PINZA_CHIUSA) * mm / PINZA_CORSA);
    int velocita = max(50, (int)(PINZA_VELOCITA_MAX * percento / 100));
    ids_[0] = ID_PINZA;
    obiettivi_[0] = obiettivo;
    quanti_ = 1;
    soloPinza_ = true;
    muoviServo(ids_, obiettivi_, &velocita, 1);
    iniziaMoto((float)abs(obiettivo - s.posizione) / velocita);
  }

  void controllaMoto() {
    bool arrivati = true;
    int tMax = 0;
    float vMin = 99;
    for (int k = 0; k < quanti_; k++) {
      StatoServo s;
      if (!leggiServo(ids_[k], s)) {
        if (++mancati_[k] >= 3) {
          orb::Errore e;
          orb::segnala(e, "E50", riga, "il servo %d non risponde", ids_[k]);
          guasto(e);
          return;
        }
        arrivati = false;
        continue;
      }
      mancati_[k] = 0;
      if (s.temperatura > TEMPERATURA_MAX) {
        orb::Errore e;
        orb::segnala(e, "E51", riga, "il servo %d è a %d °C (massimo %d)", ids_[k], s.temperatura, TEMPERATURA_MAX);
        guasto(e);
        return;
      }
      if (s.tensione < TENSIONE_MIN || s.tensione > TENSIONE_MAX) {
        orb::Errore e;
        orb::segnala(e, "E53", riga, "tensione %.1f V sul servo %d (va da %.1f a %.1f V)", s.tensione, ids_[k],
                     TENSIONE_MIN, TENSIONE_MAX);
        guasto(e);
        return;
      }
      tMax = max(tMax, s.temperatura);
      vMin = min(vMin, s.tensione);
      if (abs(s.posizione - obiettivi_[k]) > TOLLERANZA_PASSI) arrivati = false;

      if (soloPinza_) {
        pinza = (s.posizione - PINZA_CHIUSA) * PINZA_CORSA / (PINZA_APERTA - PINZA_CHIUSA);
        // la pinza che stringe un oggetto non arriva all'obiettivo: se è ferma, la presa è fatta
        if (ultimaPinza_ >= 0 && abs(s.posizione - ultimaPinza_) < 5) pinzaFerma_++; else pinzaFerma_ = 0;
        ultimaPinza_ = s.posizione;
        if (millis() - inizioMoto_ > 200 && pinzaFerma_ >= 3) arrivati = true;
      } else {
        for (int j = 0; j < 6; j++)
          if (SERVO[j][0].id == ids_[k]) giunti[j] = (s.posizione - SERVO[j][0].centro) / (SERVO[j][0].verso * PASSI_GRADO);
      }
    }
    giuntiNoti = true;
    temperaturaMax = tMax;
    tensioneMin = vMin;
    if (arrivati) { completata(); return; }
    if ((long)(millis() - scadenza_) >= 0) {
      orb::Errore e;
      orb::segnala(e, "E52", riga, "il robot non raggiunge la posizione: un giunto è bloccato o troppo carico");
      guasto(e);
    }
  }
};
