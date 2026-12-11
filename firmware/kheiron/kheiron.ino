// Controller di Kheiron (ESP32-C3).
// Specifica: Orbinel/docs/controller-kheiron.md
//
// Due modi di comandare lo stesso robot:
//  - dal computer con Orbinel Motion (USB): la scheda fa da ponte verso i servo, come il
//    firmware ponte_esp32, con lo stesso pacchetto di stato all'ID 253;
//  - dal tablet (Wi-Fi "Kheiron-XXXX", http://192.168.4.1): programmi .orb salvati nella
//    scheda ed eseguiti da lei.
// Mentre un programma è attivo i comandi dal computer vengono scartati; un programma non
// parte se il computer sta usando il robot. Il fungo ferma tutto in entrambi i casi.
//
// Collegamenti: GPIO21 (TX) -> RX dell'adattatore, GPIO20 (RX) <- TX dell'adattatore, GND - GND.
// Fungo, contatto NC: GPIO4 e GND. Ponticelli dell'adattatore su A.
// Sulla USB non si stampa niente: passa solo il protocollo dei servo.

#include <LittleFS.h>

#include "config.h"
#include "esecutore.h"
#include "orb.h"
#include "rete.h"
#include "servo.h"

const uint8_t ID_PONTE = 0xFD;
const uint8_t VERSIONE = 2;                      // 1 = ponte_esp32, 2 = questo firmware
const uint8_t ID_MAX_PONTE = 20;                 // servo da fermare col fungo: 1..20

Esecutore esec;
Lettore daComputer, daBus;
bool arresto = false;
uint8_t fermati = 0;
unsigned long ultimoStato = 0, ultimaOsservazione = 0;
unsigned long ultimoUsb = 0;

void mandaStato() {
  uint8_t p[] = {0xFF, 0xFF, ID_PONTE, 5, 0, (uint8_t)arresto, VERSIONE, fermati, 0};
  p[8] = somma(p, sizeof(p));
  Serial.write(p, sizeof(p));
  ultimoStato = millis();
}

void controllaFungo() {
  static unsigned long cambio = 0;
  bool letto = digitalRead(PIN_ARRESTO) == HIGH;  // NC: aperto (o filo staccato) = premuto
  if (letto == arresto) { cambio = 0; return; }
  if (cambio == 0) cambio = millis();
  if (millis() - cambio <= 15) return;            // filtro contro i rimbalzi del contatto
  arresto = letto;
  cambio = 0;
  if (arresto) fermati = fermaTutti(ID_MAX_PONTE);
  esec.emergenza(arresto);
  mandaStato();
}

// Computer <-> servo, come il firmware ponte.
void ponte() {
  bool occupato = esec.attivo();
  while (Serial.available()) {
    if (!daComputer.aggiungi(Serial.read())) continue;
    uint8_t *p = daComputer.buf;
    int n = daComputer.n;
    daComputer.n = 0;
    if (p[n - 1] != somma(p, n)) continue;
    ultimoUsb = millis();
    if (!ultimoUsb) ultimoUsb = 1;
    if (p[2] == ID_PONTE) { mandaStato(); continue; }
    if (occupato) continue;                       // il bus è del programma
    uint8_t ins = p[4];
    bool scrive = ins == INS_WRITE || ins == INS_REG_WRITE || ins == INS_ACTION ||
                  ins == INS_SYNC_WRITE || ins == INS_RESET;
    if (arresto && scrive) continue;
    bus.write(p, n);
  }
  if (occupato) return;
  while (bus.available()) {                       // solo pacchetti interi, così lo stato non li spezza
    if (daBus.aggiungi(bus.read())) {
      Serial.write(daBus.buf, daBus.n);
      daBus.n = 0;
    }
  }
}

void setup() {
  Serial.begin(115200);                           // USB: la velocità qui non conta
  bus.begin(BAUD_BUS, SERIAL_8N1, PIN_RX, PIN_TX);
  pinMode(PIN_ARRESTO, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  for (int i = 0; i < 4; i++) {
    if (PIN_IN[i] >= 0) pinMode(PIN_IN[i], INPUT_PULLUP);
    if (PIN_OUT[i] >= 0) { pinMode(PIN_OUT[i], OUTPUT); digitalWrite(PIN_OUT[i], LOW); }
  }
  arresto = digitalRead(PIN_ARRESTO) == HIGH;
  if (arresto) esec.emergenza(true);

  LittleFS.begin(true);                           // la prima volta formatta la memoria
  if (!LittleFS.exists(CARTELLA)) LittleFS.mkdir(CARTELLA);

  avviaRete();
}

void loop() {
  controllaFungo();
  ponte();
  esec.aggiorna();
  aggiornaRete();

  // a robot fermo e computer scollegato, la scheda legge i servo per mostrarli sul tablet
  unsigned long ora = millis();
  if (!esec.attivo() && !arresto && !computerCollegato() && ora - ultimaOsservazione > 500) {
    ultimaOsservazione = ora;
    esec.osserva();
  }

  if (ora - ultimoStato > 500) mandaStato();

  // LED: lento se tutto bene, acceso fisso durante un programma, veloce con il fungo premuto
  if (arresto) digitalWrite(PIN_LED, (ora / 150) % 2 ? HIGH : LOW);
  else if (esec.stato == IN_ESECUZIONE) digitalWrite(PIN_LED, LOW);
  else digitalWrite(PIN_LED, (ora / 1000) % 2 ? HIGH : LOW);
}
