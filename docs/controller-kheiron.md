# Controller di Kheiron: specifica v0

Bozza dell'11/11/2026. È il contratto tra le tre parti del sistema:

- **Editor**: il software dove si programmano i movimenti. Esporta il file `.orb`.
- **Firmware dell'ESP32**: controlla il file, lo salva e lo esegue.
- **Web app per il tablet**: gestisce i programmi. Carica, elimina, sceglie, avvia, mette in pausa, ferma e mostra la riga in esecuzione. Dal tablet non si programmano movimenti.

Il modello è il controller industriale: il programma si prepara a parte e si carica già pronto.

---

## 1. Principi

1. **Il file contiene solo posizioni dei giunti.** Cinematica, percorsi lineari e controllo delle collisioni li fa l'editor. Un percorso lineare arriva al firmware già scomposto in tanti `PTP` vicini. Il firmware non calcola cinematica.
2. **Il firmware non si fida del file.** Ricontrolla tutto con i limiti salvati nella propria memoria.
3. **Il programma si esegue dalla memoria dell'ESP32.** Il tablet invia il file intero prima dell'avvio. Durante il movimento passano solo comandi e stato.
4. **L'emergenza è il fungo cablato sull'ESP32.** Lo STOP del tablet viaggia via Wi-Fi e non è un arresto di emergenza.
5. **Il formato non dipende da Kheiron.** Numero di giunti, limiti e pinza sono nella configurazione del robot, non nel linguaggio.

---

## 2. Il file `.orb`

### Regole generali

- È testo UTF-8 con un'istruzione per riga. La riga 1 è la prima del file. Il tablet mostra lo stesso numero.
- Tutto quello che segue `;` è un commento. Le righe vuote e i commenti contano nella numerazione ma non si eseguono.
- Le parole chiave sono in maiuscolo. Le parti di una riga sono separate da uno o più spazi.
- Il separatore decimale è sempre il punto (`1.5`, mai `1,5`).
- Dimensione massima: 256 KB, 10.000 righe.

### Unità

| Grandezza | Unità |
|---|---|
| Giunti | gradi |
| Pinza | mm di apertura |
| Tempo | secondi |
| Velocità | % della velocità massima del giunto (1–100) |

### Intestazione (obbligatoria, nelle prime righe)

```
ORB 1                  ; versione del formato
ROBOT kheiron-6        ; modello: il firmware rifiuta file di un altro robot
```

### Istruzioni

| Istruzione | Significato |
|---|---|
| `SPEED v` | velocità predefinita per i movimenti che seguono, in % (1–100). Se il programma non la dice: 50. |
| `PTP j1 j2 j3 j4 j5 j6` | movimento ai giunti indicati, in gradi. Tutti i giunti partono e arrivano insieme. |
| `PTP j1 … j6 Vv` | come sopra, con la velocità `v` % solo per questo movimento |
| `GRIP a` | pinza all'apertura `a` mm (Kheiron: da 0 a 20, come il cursore di Motion). Aspetta che arrivi, oppure che si fermi perché stringe un oggetto. |
| `WAIT t` | attende `t` secondi (0.1–600) |
| `OUT n ON` / `OUT n OFF` | uscita digitale `n` (1–4) |
| `WAIT IN n ON` / `WAIT IN n OFF` | attende che l'ingresso `n` (1–4) abbia quel valore |
| `WAIT IN n ON T t` | come sopra, ma con un limite di `t` secondi. Se scade: errore E41. |
| `LOOP k` … `ENDLOOP` | ripete il blocco `k` volte (1–10.000). Si possono annidare fino a 4 livelli. |
| `HOME` | movimento alla posa di home salvata nel robot |
| `END` | fine del programma, obbligatoria come ultima istruzione |

Il numero di valori di `PTP` deve coincidere con il numero di giunti del robot dichiarato in `ROBOT`.

### Esempio

```
ORB 1
ROBOT kheiron-6

SPEED 50
HOME
GRIP 20
LOOP 3
  PTP 30 -20 40 0 30 0
  PTP 30 -35 45 0 30 0 V20     ; discesa lenta
  GRIP 12
  WAIT 0.5
  PTP 30 -20 40 0 30 0
  PTP -30 -20 40 0 30 0
  GRIP 20
ENDLOOP
HOME
END
```

---

## 3. Configurazione del robot (nella memoria dell'ESP32)

È salvata nel firmware e non arriva mai dal file `.orb`. Si modifica solo dal computer, non dal tablet.

- Modello (`kheiron-6`) e numero di giunti.
- Per ogni giunto: limite minimo e massimo in gradi, velocità massima in °/s, ID dei servo, verso e offset. J2 usa due servo: ID 2, più ID 3 invertito.
- Pinza: apertura minima e massima in mm, conversione da mm a posizione del servo.
- Pose di home e di parcheggio.
- Ingressi e uscite: pin dell'ESP32 per `IN 1–4` e `OUT 1–4`.

---

## 4. Controlli

### Al caricamento e di nuovo prima di ogni avvio

Il firmware legge tutto il file. Se trova anche un solo errore non lo accetta e restituisce l'elenco degli errori con il numero di riga. Controlla:

- sintassi, versione `ORB` e modello `ROBOT`;
- ogni valore di `PTP` contro i limiti del suo giunto, ogni `GRIP` contro i limiti della pinza, velocità tra 1 e 100;
- che ogni `LOOP` abbia il suo `ENDLOOP`, la profondità massima e la presenza di `END`;
- dimensione e numero di righe.

### Durante l'esecuzione

- Risposta dei servo, temperatura, tensione e sovraccarico.
- Fungo e connessione del tablet.

---

## 5. Errori

Ogni errore ha un codice, la riga a cui si riferisce (se ce n'è una) e un messaggio leggibile. Per esempio: *"Riga 12: J3 = 140°, fuori dal limite (−120…+120)"*.

| Codice | Causa | Effetto |
|---|---|---|
| E10 | istruzione sconosciuta o scritta male | il file non viene accettato |
| E11 | numero di valori sbagliato | il file non viene accettato |
| E12 | versione `ORB` non supportata | il file non viene accettato |
| E13 | `LOOP`/`ENDLOOP` non bilanciati o troppo annidati, `END` mancante | il file non viene accettato |
| E14 | file troppo grande | il file non viene accettato |
| E20 | giunto fuori limite | il file non viene accettato |
| E21 | pinza fuori limite | il file non viene accettato |
| E22 | velocità o tempo fuori intervallo | il file non viene accettato |
| E30 | file per un robot diverso (`ROBOT`) | il file non viene accettato |
| E41 | `WAIT IN` scaduto | pausa, si può riprendere |
| E50 | un servo non risponde | fermo in coppia |
| E51 | servo surriscaldato | fermo in coppia |
| E52 | servo in sovraccarico | fermo in coppia |
| E53 | tensione di alimentazione fuori intervallo | fermo in coppia |
| E60 | fungo premuto | emergenza: fermo in coppia, comandi scartati |
| E61 | tablet scollegato durante l'esecuzione | finisce la riga in corso, poi fermo in coppia |

---

## 6. Esecuzione

### Stati

| Stato | Significato |
|---|---|
| `PRONTO` | programma scelto, robot fermo |
| `IN_ESECUZIONE` | sta eseguendo, il tablet vede la riga |
| `IN_PAUSA` | fermo in coppia a metà programma, si può riprendere |
| `FERMO` | fermato con STOP: la prossima partenza riparte dalla riga 1 |
| `ERRORE` | fermo in coppia per E41–E61, con il codice visibile |
| `EMERGENZA` | fungo premuto |

### Comandi

- **Avvia**: ricontrolla il file, poi parte dalla prima istruzione.
- **Pausa**: il robot si ferma subito e tiene la posizione.
- **Riprendi**: ripete il movimento della riga interrotta fino alla sua destinazione, poi continua.
- **Stop**: il robot si ferma subito e tiene la posizione. Il programma torna alla riga 1.
- **Sblocco dopo l'emergenza**: rilasciato il fungo, il robot resta fermo finché qualcuno non preme Riprendi o Avvia sul tablet. Non riparte mai da solo.

### Movimento `PTP`

Il firmware calcola per ogni giunto la velocità con cui arrivare insieme agli altri. Il giunto con la corsa più lunga va alla velocità impostata, gli altri più piano. Il movimento è finito quando tutti i servo sono arrivati entro la tolleranza.

---

## 7. Collegamento tra tablet ed ESP32

### Rete

- L'ESP32 crea una rete Wi-Fi propria: nome `Kheiron-XXXX`, con le ultime cifre dell'indirizzo della scheda. Password WPA2 scritta sull'etichetta del robot.
- Indirizzo del robot: `192.168.4.1`.
- La web app la serve l'ESP32 all'indirizzo `http://192.168.4.1/`.

### Comandi (HTTP, risposte in JSON)

| Metodo e percorso | Cosa fa |
|---|---|
| `GET /` | la web app |
| `GET /api/stato` | stato in tempo reale (sotto) |
| `GET /api/programmi` | elenco dei programmi salvati (nome, byte) e spazio libero |
| `POST /api/programmi` | carica un file `.orb` (modulo multipart, campo `file`). Lo controlla; se ci sono errori lo rifiuta con 422 e l'elenco. |
| `GET /api/programma?nome=…` | testo del programma, per mostrarlo con la riga evidenziata |
| `DELETE /api/programma?nome=…` | elimina un programma, non mentre è in uso |
| `POST /api/seleziona?nome=…` | sceglie il programma da eseguire |
| `POST /api/avvia` | ricontrolla il file e parte (422 con gli errori se non è valido) |
| `POST /api/pausa`, `/api/riprendi`, `/api/stop` | |

Un comando rifiutato risponde 409 con `{"motivo": "..."}`.

Nomi dei programmi: lettere, cifre, `-`, `_`, `.`, al massimo 35 caratteri, estensione `.orb`. Gli spazi diventano trattini.

### Stato in tempo reale

La web app chiede `GET /api/stato` circa 3 volte al secondo:

```json
{
  "robot": "kheiron-6",
  "rete": "Kheiron-A1B2",
  "stato": "IN_ESECUZIONE",
  "programma": "presa-cubi.orb",
  "riga": 12,
  "completato": false,
  "loop": [2, 3],
  "giunti": [30.0, -35.0, 45.0, 0.0, 30.0, 0.0],
  "pinza": 12.0,
  "temperatura": 34,
  "tensione": 12.3,
  "fungo": false,
  "computer": false,
  "comando": true,
  "errore": null
}
```

- `loop`: giro attuale e totale del LOOP più interno.
- `computer`: Motion sta usando il robot via USB.
- `comando`: questo tablet può avviare e caricare.
- `errore`, quando presente: `{"codice": "E20", "riga": 12, "messaggio": "..."}`.

### Un solo tablet al comando

Il primo tablet che carica, sceglie o avvia ha il comando. Gli altri vedono lo stato ma non possono avviare, riprendere, caricare o eliminare. **Pausa e Stop li può dare qualsiasi tablet**: fermare il robot deve essere sempre possibile. Il comando si libera dopo 10 secondi senza contatti, a programma fermo. Se il tablet al comando non si fa sentire per più di 2 secondi durante l'esecuzione, il robot finisce la riga e si ferma (E61).

### Convivenza con Motion (USB)

Il robot si comanda sia da Motion, sul sito, sia dal tablet, con lo stesso firmware:

- Il firmware fa da ponte tra Motion e i servo, come il vecchio `ponte_esp32`, e manda lo stesso pacchetto di stato all'ID 253. Motion non va modificato.
- **Un programma non parte** se negli ultimi 3 secondi Motion ha mandato comandi. Il tablet lo dice.
- **Mentre un programma è attivo**, in esecuzione, in pausa o fermo per un errore, i comandi da Motion vengono scartati.
- Il fungo ferma tutto in entrambi i casi.

---

## 8. Web app per il tablet

- Si apre da `http://192.168.4.1/` e si aggiunge alla schermata Home (Condividi › Aggiungi alla schermata Home), così si apre a schermo intero come un'app. Funziona su iPad e Android senza store e senza account sviluppatore.
- I programmi stanno nell'app File del tablet. Arrivano dall'editor via AirDrop, iCloud o Drive. La web app li sceglie da lì e li carica sul robot.
- Schermate:
  - **Programmi**: elenco sul robot, Carica, Elimina, Scegli.
  - **Esecuzione**: testo del programma con la riga corrente evidenziata, Avvia, Pausa, Riprendi, Stop, stato, errori.
  - **Robot**: giunti e pinza in tempo reale, fungo, temperatura e tensione dei servo.
- Gli aggiornamenti della web app arrivano con il firmware dell'ESP32.

---

## 9. Editor

È **Orbinel Studio**, un'app per Mac in `Orbinel/studio/`. Come si usa e dove stanno i file è scritto nel suo README. I principi:

- È separato da Motion, che resta lo strumento semplice per le scuole.
- Programmazione dei movimenti, simulazione, cinematica, controllo dei limiti e delle collisioni ed esportazione del file `.orb` già pronto.
- Ogni robot è un **file di definizione**: geometria, giunti, limiti, pinza e postprocessore. Non è scritto nel codice dell'editor, così in futuro si aggiungono altri robot e postprocessori verso altri linguaggi senza riscriverlo.

---

## 10. Dove sta il codice

Nella cartella `firmware/` di questo repository:

| Cartella o file | Cosa contiene |
|---|---|
| `kheiron/kheiron.ino` | il firmware: ponte per Motion, fungo, ciclo principale |
| `kheiron/orb.h` | lettura e controllo dei file `.orb`, in C++ standard, lo stesso codice sulla scheda e sul computer |
| `kheiron/config.h` | limiti, servo, pinza, pose e Wi-Fi: gli stessi valori di Motion |
| `kheiron/esecutore.h` | esecuzione dei programmi |
| `kheiron/servo.h` | bus dei servo Feetech |
| `kheiron/rete.h` | Wi-Fi e comandi per il tablet |
| `kheiron/webapp/index.html` | la web app. Dopo ogni modifica: `python3 -I webapp/genera.py`, che rigenera `webapp.h` |
| `kheiron_test/test_orb.cpp` | prove del lettore `.orb` sul computer. Con dei file come argomento li controlla. |
| `kheiron_test/finto_robot.py` | robot simulato per provare la web app senza scheda |

Il vecchio `ponte_esp32` resta com'è finché il nuovo firmware non è provato sul robot.

## 11. Da decidere

- Quali pin dell'ESP32 usare per `IN 1–4` e `OUT 1–4`, e se servono già nella prima versione. Per ora il robot non ne ha: `OUT` e `WAIT IN` danno errore E22.
- Accelerazione dei servo: un valore fisso nella configurazione (oggi 20, come in Motion), oppure un'istruzione `ACC` nel file.
- La password del Wi-Fi: oggi è uguale per tutti i robot (`config.h`). Prima di consegnarne uno va resa diversa per ogni robot e scritta sull'etichetta.
- `HOME` muove tutti i giunti insieme. Motion invece va in home un gruppo alla volta: spalla, poi gomito, poi polso, poi base. Da decidere se serve anche qui.
