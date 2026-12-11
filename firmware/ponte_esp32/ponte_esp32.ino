// Ponte USB <-> bus dei servo Feetech STS, con il fungo di arresto gestito qui.
//
// Il computer parla il protocollo Feetech (pacchetti FF FF ID LEN ...) come se fosse collegato
// direttamente all'adattatore: la schedina inoltra i pacchetti interi nei due sensi.
// In più risponde all'ID 253 (0xFD), riservato al ponte, e manda il proprio stato:
//   FF FF FD 05 00 <arresto 0/1> <versione> <servo fermati> CHK
// ogni 500 ms e a ogni cambio del fungo.
//
// Fungo premuto (o filo staccato): la schedina legge la posizione di ogni servo e gliela
// riassegna come obiettivo, così si fermano dove sono e tengono la coppia. Finché il fungo
// resta premuto i comandi di scrittura del computer vengono scartati; le letture passano.
//
// Collegamenti: GPIO21 (TX) -> RX dell'adattatore, GPIO20 (RX) <- TX dell'adattatore, GND - GND.
// Fungo, contatto NC: GPIO4 e GND. Ponticelli dell'adattatore su A.

const int PIN_RX = 20;
const int PIN_TX = 21;
const int PIN_ARRESTO = 4;
const int PIN_LED = 8;            // LED blu, acceso a livello basso
const long BAUD_BUS = 1000000;    // velocità di fabbrica dei servo STS

const uint8_t ID_PONTE = 0xFD;
const uint8_t VERSIONE = 1;
const uint8_t ID_MAX = 20;        // servo da fermare: 1..ID_MAX, quelli che non rispondono si saltano

const uint8_t INS_PING = 0x01, INS_READ = 0x02, INS_WRITE = 0x03, INS_REG_WRITE = 0x04,
              INS_ACTION = 0x05, INS_SYNC_WRITE = 0x83, INS_RESET = 0x06;
const uint8_t REG_GOAL = 0x2A, REG_POS = 0x38;

HardwareSerial &bus = Serial1;

// --- Raccolta di un pacchetto da un flusso di byte ---
struct Lettore {
  uint8_t buf[260];
  int n = 0;
  unsigned long ultimo = 0;

  // ritorna true quando buf contiene un pacchetto intero (lunghezza n)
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

Lettore daComputer, daBus;
bool arresto = false;
uint8_t fermati = 0;
unsigned long ultimoStato = 0;

uint8_t somma(const uint8_t *p, int n) {     // checksum su ID..ultimo parametro
  uint8_t s = 0;
  for (int i = 2; i < n - 1; i++) s += p[i];
  return ~s;
}

void mandaStato() {
  uint8_t p[] = {0xFF, 0xFF, ID_PONTE, 5, 0, (uint8_t)arresto, VERSIONE, fermati, 0};
  p[8] = somma(p, sizeof(p));
  Serial.write(p, sizeof(p));
  ultimoStato = millis();
}

void svuotaBus() {
  while (bus.available()) bus.read();
  daBus.n = 0;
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
  uint8_t p[16];
  p[0] = p[1] = 0xFF; p[2] = id; p[3] = np + 2; p[4] = ins;
  for (int i = 0; i < np; i++) p[5 + i] = par[i];
  p[5 + np] = 0;
  p[5 + np] = somma(p, 6 + np);
  bus.write(p, 6 + np);
  bus.flush();
}

// Ogni servo che risponde riceve come obiettivo la posizione in cui si trova.
void fermaTutti() {
  fermati = 0;
  for (uint8_t id = 1; id <= ID_MAX; id++) {
    svuotaBus();
    uint8_t richiesta[] = {REG_POS, 2};
    scriviBus(id, INS_READ, richiesta, 2);
    uint8_t pos[2];
    if (!rispostaServo(id, 4, pos, 2)) continue;
    uint8_t obiettivo[] = {REG_GOAL, pos[0], pos[1]};
    scriviBus(id, INS_WRITE, obiettivo, 3);
    rispostaServo(id, 3, pos, 0);                    // conferma, se arriva
    fermati++;
  }
  svuotaBus();
}

void setup() {
  Serial.begin(115200);                              // USB: la velocità qui non conta
  bus.begin(BAUD_BUS, SERIAL_8N1, PIN_RX, PIN_TX);
  pinMode(PIN_ARRESTO, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  arresto = digitalRead(PIN_ARRESTO) == HIGH;
}

void loop() {
  // fungo, con un piccolo filtro contro i rimbalzi del contatto
  static unsigned long cambio = 0;
  bool letto = digitalRead(PIN_ARRESTO) == HIGH;
  if (letto != arresto) {
    if (cambio == 0) cambio = millis();
    if (millis() - cambio > 15) {
      arresto = letto;
      cambio = 0;
      if (arresto) fermaTutti();
      mandaStato();
    }
  } else {
    cambio = 0;
  }

  // computer -> bus
  while (Serial.available()) {
    if (!daComputer.aggiungi(Serial.read())) continue;
    uint8_t *p = daComputer.buf;
    int n = daComputer.n;
    daComputer.n = 0;
    if (p[n - 1] != somma(p, n)) continue;
    if (p[2] == ID_PONTE) { mandaStato(); continue; }
    uint8_t ins = p[4];
    bool scrive = ins == INS_WRITE || ins == INS_REG_WRITE || ins == INS_ACTION ||
                  ins == INS_SYNC_WRITE || ins == INS_RESET;
    if (arresto && scrive) continue;
    bus.write(p, n);
  }

  // bus -> computer, solo pacchetti interi così lo stato del ponte non li spezza
  while (bus.available()) {
    if (daBus.aggiungi(bus.read())) {
      Serial.write(daBus.buf, daBus.n);
      daBus.n = 0;
    }
  }

  if (millis() - ultimoStato > 500) mandaStato();

  // LED: lento se tutto bene, veloce con il fungo premuto
  unsigned long periodo = arresto ? 150 : 1000;
  digitalWrite(PIN_LED, (millis() / periodo) % 2 ? HIGH : LOW);
}
