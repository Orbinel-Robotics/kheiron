// Bus dei servo Feetech STS: pacchetti, letture, scritture, arresto.
// Le funzioni di base vengono dal firmware ponte (firmware/ponte_esp32).
#pragma once
#include <Arduino.h>

const uint8_t INS_PING = 0x01, INS_READ = 0x02, INS_WRITE = 0x03, INS_REG_WRITE = 0x04,
              INS_ACTION = 0x05, INS_SYNC_WRITE = 0x83, INS_RESET = 0x06;
const uint8_t REG_COPPIA = 0x28, REG_ACC = 0x29, REG_GOAL = 0x2A, REG_POS = 0x38;
const uint8_t ID_BROADCAST = 0xFE;

HardwareSerial &bus = Serial1;

// Raccolta di un pacchetto FF FF ID LEN ... da un flusso di byte
struct Lettore {
  uint8_t buf[260];
  int n = 0;
  unsigned long ultimo = 0;

  // true quando buf contiene un pacchetto intero (lunghezza n)
  bool aggiungi(uint8_t b) {
    unsigned long ora = micros();
    if (n > 0 && ora - ultimo > 5000) n = 0;          // pezzo vecchio: si ricomincia
    ultimo = ora;
    if (n < 2) {
      if (b == 0xFF) buf[n++] = b; else n = 0;
      return false;
    }
    if (n == 2 && b == 0xFF) return false;             // FF in più prima dell'ID
    buf[n++] = b;
    if (n >= 4 && n == buf[3] + 4) return true;
    if (n >= (int)sizeof(buf)) n = 0;
    return false;
  }
};

uint8_t somma(const uint8_t *p, int n) {             // checksum su ID..ultimo parametro
  uint8_t s = 0;
  for (int i = 2; i < n - 1; i++) s += p[i];
  return ~s;
}

void svuotaBus() {
  while (bus.available()) bus.read();
}

// Aspetta un pacchetto dal servo `id` per al massimo `ms` millisecondi.
bool rispostaServo(uint8_t id, unsigned long ms, uint8_t *dati, int quanti) {
  unsigned long inizio = millis();
  Lettore l;
  while (millis() - inizio < ms) {
    if (!bus.available()) continue;
    if (l.aggiungi(bus.read()) && l.buf[2] == id && l.buf[l.n - 1] == somma(l.buf, l.n)) {
      if (l.buf[3] < quanti + 2) return false;
      for (int i = 0; i < quanti; i++) dati[i] = l.buf[5 + i];
      return true;
    }
  }
  return false;
}

void scriviBus(uint8_t id, uint8_t ins, const uint8_t *par, int np) {
  uint8_t p[128];
  if (np > (int)sizeof(p) - 6) return;
  p[0] = p[1] = 0xFF;
  p[2] = id;
  p[3] = np + 2;
  p[4] = ins;
  for (int i = 0; i < np; i++) p[5 + i] = par[i];
  p[5 + np] = 0;
  p[5 + np] = somma(p, 6 + np);
  bus.write(p, 6 + np);
  bus.flush();
}

// Scrittura sincrona dello stesso registro su più servo, `nb` byte ciascuno.
void scriviTutti(uint8_t reg, const uint8_t *ids, const uint8_t *dati, int quanti, int nb) {
  uint8_t par[120];
  int np = 2;
  par[0] = reg;
  par[1] = nb;
  for (int k = 0; k < quanti; k++) {
    if (np + 1 + nb > (int)sizeof(par)) return;
    par[np++] = ids[k];
    for (int i = 0; i < nb; i++) par[np++] = dati[k * nb + i];
  }
  svuotaBus();
  scriviBus(ID_BROADCAST, INS_SYNC_WRITE, par, np);
}

// Stato di un servo letto in un colpo solo dal registro 0x38
struct StatoServo {
  int posizione;                     // 0..4095
  int temperatura;                   // °C
  float tensione;                    // V
};

bool leggiServo(uint8_t id, StatoServo &s) {
  svuotaBus();
  uint8_t richiesta[] = {REG_POS, 8};
  scriviBus(id, INS_READ, richiesta, 2);
  uint8_t d[8];
  if (!rispostaServo(id, 5, d, 8)) return false;
  s.posizione = d[0] | (d[1] << 8);
  s.tensione = d[6] / 10.0f;
  s.temperatura = d[7];
  return true;
}

// Obiettivi: posizione in passi e velocità in passi/s per ogni servo
void muoviServo(const uint8_t *ids, const int *posizioni, const int *velocita, int quanti) {
  uint8_t dati[6 * 16];
  if (quanti > 16) return;
  for (int k = 0; k < quanti; k++) {
    int p = constrain(posizioni[k], 0, 4095);
    int v = constrain(velocita[k], 1, 3400);
    uint8_t *d = dati + 6 * k;
    d[0] = p & 255; d[1] = p >> 8;
    d[2] = 0; d[3] = 0;                                // tempo: non usato
    d[4] = v & 255; d[5] = v >> 8;
  }
  scriviTutti(REG_GOAL, ids, dati, quanti, 6);
}

// Ogni servo con ID da 1 a idMax che risponde riceve come obiettivo la posizione in cui si
// trova: si ferma e tiene la coppia. Ritorna quanti ne ha fermati.
uint8_t fermaTutti(uint8_t idMax) {
  uint8_t fermati = 0;
  for (uint8_t id = 1; id <= idMax; id++) {
    svuotaBus();
    uint8_t richiesta[] = {REG_POS, 2};
    scriviBus(id, INS_READ, richiesta, 2);
    uint8_t pos[2];
    if (!rispostaServo(id, 4, pos, 2)) continue;
    uint8_t obiettivo[] = {REG_GOAL, pos[0], pos[1]};
    scriviBus(id, INS_WRITE, obiettivo, 3);
    rispostaServo(id, 3, pos, 0);                      // conferma, se arriva
    fermati++;
  }
  svuotaBus();
  return fermati;
}
