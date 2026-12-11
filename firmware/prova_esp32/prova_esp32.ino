// Prova della schedina ESP32-C3 SuperMini e del fungo di arresto.
// Il fungo usa il contatto NC (morsetti 1 e 2): un capo su GPIO4, l'altro su GND.
//   fungo rilasciato -> contatto chiuso -> GPIO4 a 0 -> "OK"
//   fungo premuto o filo staccato -> GPIO4 a 1 (pull-up) -> "ARRESTO"
// Il LED blu della scheda (GPIO8, acceso a livello basso) lampeggia lento se OK, veloce se ARRESTO.

const int PIN_ARRESTO = 4;
const int PIN_LED = 8;

bool arrestoPrec = false;
bool primaLettura = true;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_ARRESTO, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
}

void loop() {
  bool arresto = digitalRead(PIN_ARRESTO) == HIGH;

  // Stampa a ogni cambio e comunque una volta al secondo, così chi apre la porta dopo lo vede.
  static unsigned long ultimaStampa = 0;
  if (primaLettura || arresto != arrestoPrec || millis() - ultimaStampa >= 1000) {
    Serial.println(arresto ? "ARRESTO" : "OK");
    arrestoPrec = arresto;
    primaLettura = false;
    ultimaStampa = millis();
  }

  unsigned long periodo = arresto ? 150 : 1000;
  digitalWrite(PIN_LED, (millis() / periodo) % 2 ? HIGH : LOW);
  delay(10);
}
