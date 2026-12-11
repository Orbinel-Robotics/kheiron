# Cablaggio ed elettronica

Versione del 2026-10-08. Lunghezze dei cavi e dettagli dei connettori sono stime
fatte sul modello: vanno confermate con i componenti in mano.

## Cosa c'è di elettronico

Quasi tutto sta dentro i servo. Ogni servo contiene motore, riduttore, sensore
d'angolo e la scheda che lo comanda. All'esterno servono solo:

| Componente | Quantità | A cosa serve |
| --- | --- | --- |
| Servo Feetech STS3215 a 12 V | 8 | I giunti, il secondo servo della spalla, la pinza |
| Adattatore per servo a bus seriale | 1 | Porta alimentazione e dati al cavo dei servo |
| Schedina ESP32-C3 SuperMini | 1 | Tramite tra computer e servo; legge il fungo di arresto |
| Fungo rosso, collegato alla schedina | 1 | Arresto da fermo: i servo si fermano e tengono la posizione |
| Interruttore in linea sull'alimentazione | 1 | Toglie i 12 V ai servo |
| Alimentatore 12 V, almeno 5 A | 1 | Alimenta tutti i servo attraverso l'adattatore |
| Cavetti a 3 poli | 8 + prolunghe | Collegano ogni servo al successivo |

Non ci sono driver di potenza né schede da saldare: le due schede si comprano
pronte e si collegano con cavetti a innesto.

## Come sono collegati

I servo sono in fila sullo stesso cavo a 3 fili (alimentazione, massa, segnale).
Ogni servo ha due connettori: da uno entra il cavo, dall'altro riparte verso il
servo successivo.

```
computer --USB--> schedina ESP32 --> adattatore --> J1 --> J2 sx --> J2 dx --> J3 --> J4 --> J5 --> J6 --> pinza
                                         ^
                                   alimentatore 12 V
```

Ogni servo ha un numero identificativo. Escono tutti di fabbrica con lo stesso
numero, quindi vanno numerati uno alla volta, collegandone uno solo per volta,
prima di metterli in fila.

## Arresto di emergenza

Due comandi distinti, perché questi servo non hanno freni: senza corrente i
giunti si afflosciano e il braccio scende sotto il proprio peso. Un robot
industriale come il KUKA del laboratorio prima frena, poi inserisce i freni
meccanici; qui l'unico modo per restare fermi è restare alimentati.

**1. Fungo rosso: arresto da fermo.** È collegato a un piedino della schedina
ESP32 con due fili sottili. Premuto, la schedina ordina a tutti i servo di
fermarsi e tenere la posizione: il braccio resta dov'è. Lo fa la schedina,
quindi funziona anche se il computer è bloccato.

```
fungo (contatto NC) ----> piedino di ingresso della schedina ESP32
                    ----> massa della schedina
```

Si usa il contatto normalmente chiuso: se un filo si stacca, la schedina lo
legge come fungo premuto e ferma il braccio. Il fungo resta bloccato finché non
lo si sblocca ruotandolo.

**2. Interruttore sull'alimentazione: taglio di corrente.** Un interruttore in
linea sul cavo dei 12 V. Toglie potenza ai motori e il braccio si affloscia. Si
usa per lavorare sul braccio in sicurezza, o se l'arresto da fermo non basta.

L'arresto da fermo dipende dal programma caricato sulla schedina, che va
scritto. È più affidabile del software sul computer, ma non è un interruttore
fisico: per questo c'è anche il secondo comando.

## Le due schede

```
Mac --USB-C--> schedina ESP32 --3 fili--> adattatore --> servo
                    ^                         ^
               fungo rosso              alimentatore 12 V
```

- **Adattatore Waveshare Bus Servo Adapter (A):** porta i 12 V e i dati ai
  servo. Il ponticello va in posizione A, che è il comando da una schedina esterna.
- **Schedina ESP32-C3 SuperMini:** riceve i comandi dal Mac via USB, li gira
  all'adattatore e legge il fungo.
- **I tre fili tra le due:** massa, trasmissione e ricezione. Il produttore
  dell'adattatore indica di collegare RX con RX e TX con TX, seguendo le
  scritte sulla scheda, al contrario dell'uso comune.

La scheda unica con ESP32 integrato è stata scartata perché non ha piedini
liberi per il fungo.

Da verificare con le schede in mano: che l'adattatore accetti i 3,3 V della
schedina sui fili di comando (il produttore cita le ESP32 tra gli usi previsti,
ma non lo scrive), e quanti connettori per i servo ha.

Da sapere:

- Quanto in fretta si affloscia il braccio senza corrente non è noto. Il
  riduttore dei servo oppone resistenza anche da spento; va misurato con il
  servo di prova. Se scende troppo in fretta, una molla di bilanciamento su
  spalla e gomito è il rimedio previsto.

## Senza computer: alimentazione dell'ESP32

Aggiunta l'11 novembre 2026, per comandare Kheiron dal tablet (firmware
`firmware/kheiron`). Il 12 V va ai servo attraverso l'adattatore; la schedina
ESP32 invece si alimenta dalla sua USB. Senza il Mac i 5 V vanno presi altrove.

**Per le prove:** un caricatore USB-C qualsiasi, o un power bank, nella presa
della schedina. Consumo con il Wi-Fi acceso: circa 0,1 A, con picchi fino a
0,3 A.

**Nel robot finito:** un riduttore da 12 a 5 V nella base, così basta la spina
dei 12 V.

```
alimentatore 12 V --+--> adattatore --> servo
                    |
                    +--> riduttore 12 → 5,3 V --> diodo 1N5819 --> piedino 5V della schedina
                                    massa ------------------------> piedino G della schedina
```

- Il riduttore si prende dopo l'interruttore in linea: spegnendo l'interruttore
  si spegne anche la schedina.
- Prima di collegarlo alla schedina, regolare il riduttore a 5,3 V con il
  tester. Il diodo toglie circa 0,3 V e alla schedina arrivano circa 5 V.
- **Il diodo serve.** Su queste schedine il piedino 5V è collegato direttamente
  alla USB. Senza il diodo, collegando il robot anche al Mac per Motion, il
  riduttore e la USB del Mac si troverebbero sullo stesso filo. La riga bianca
  sul corpo del diodo va verso la schedina.
- Da verificare con la schedina in mano: se ha già un diodo tra la USB e il
  piedino 5V. Se ce l'ha, quello aggiunto resta comunque utile e non dà
  problemi.

## Dove passano i cavi

| Tratto | Percorso | Lunghezza stimata |
| --- | --- | --- |
| Adattatore → J1 | Dentro il vano della base | 10 cm |
| J1 → J2 sx | Esce dalla fessura sul retro della base, sale all'esterno con un'ansa ed entra nella finestra sul retro della torretta | 20 cm |
| J2 sx → J2 dx | Nel vano tra i due servo della spalla | 5 cm |
| J2 dx → J3 | Dal vano sale nel foro del ponte, corre dentro la colonna cava del braccio ed esce dalla finestra sul fianco, vicino al gomito | 20 cm |
| J3 → J4 | Sul fianco del gomito, dietro la piastra rialzata dell'avambraccio | 12 cm |
| J4 → J5 | Lungo l'avambraccio dietro la piastra rialzata, fermato con una fascetta, poi un'ansa attorno al rollio | 15 cm |
| J5 → J6 | Sul fianco del polso, dietro la piastra rialzata | 10 cm |
| J6 → pinza | Prolunga fissata al polso con una fascetta, poi lo spinotto della pinza | 10 + 15 cm |

Tre giunti ruotano attorno al cavo e richiedono un'ansa libera: la base (J1) e
i due rollii (J4 e J6). L'ansa va dimensionata sul braccio montato, portando il
giunto ai due estremi della corsa. Nel software conviene limitare questi giunti
a circa ±150° per non tirare il cavo.

## Cosa c'è nel modello per i cavi

- Fessura sul retro della base, per USB, alimentazione e cavo verso la torretta.
- Finestra sul retro della torretta, che dà nel vano tra i due servo della spalla.
- Foro nel ponte del braccio e colonna cava.
- Finestra sul fianco del braccio, sotto il gomito, dal lato dei connettori.
- Due fori per fascetta sulla piastra rialzata dell'avambraccio e su quella del polso.
- Piastre delle forcelle rialzate di 11 mm sul lato dei connettori: il cavo ci passa dietro.

Il tratto esterno dalla base alla torretta resta a vista: l'asse della base è
occupato dal servo e il cavo non può passarci dentro.

## Le schede nella base

Il fondo della base è un disco che chiude il vano e porta le due schede. Si
avvita alla base con tre viti M3 × 8. Il vano ha 82 mm di diametro e circa
33,5 mm di altezza libera sopra il fondo (19 prima di alzare la spalla, vedi sotto).

Aggiornamento del 2026-10-09: con le due schede, il fondo non ha più le quattro
colonnine. È un disco piano con tre asole: l'adattatore (42 × 33 mm) sta al
centro e la schedina ESP32 (22,5 × 18 mm) davanti, legate con fascette. Le
colonnine su misura si aggiungono quando si conoscono i fori dell'adattatore.
Le prese dell'alimentatore e dell'USB vanno rivolte verso la fessura sul retro.

Aggiornamento del 2026-10-24, con le schede in mano: l'adattatore misura
42,45 × 32,9 mm, con quattro distanziali in ottone alti 6,2 mm già montati
sotto (filettati, interasse 33,3 × 24,5 mm). Il suo connettore TX/RX/GND ha i
piedini dritti verso l'alto: con i Dupont arriva a circa 29 mm dal fondo, e il
vano era alto 18,5 mm. Per questo la spalla è salita da 110 a 125 mm (d1) e la
base è più alta di 15 mm: ora sopra il fondo ci sono 33,5 mm liberi.

- Adattatore davanti, prese e presa di alimentazione rivolte verso la
  schedina, appoggiato sui suoi distanziali e fissato da sotto con quattro viti
  M2,5 × 4 a filetto metrico: la testa sta in un incavo, perché il fondo è
  solo 2 mm sopra il tavolo.
- Schedina ESP32 (spessa 0,75 mm) dietro, in piedi, di taglio. Il lato corto
  opposto alla USB entra per 1,6 mm in una fessura larga 1,1 mm, alta 10 mm,
  in una torretta del fondo: la fessura parte 3 mm sopra il bordo basso, così
  gli angoli con i piedini restano liberi. Il bordo lungo appoggia in una tasca
  profonda 1,5 mm, larga quanto serve per saldature, barretta dei piedini e
  Dupont della fila bassa; la USB-C è dritta davanti alla fessura della base e
  la spina tiene l'altro capo. Se balla, una goccia di colla a caldo.
- Lo spinotto dell'alimentatore passa di fianco alla schedina. Dal 2026-10-25 la
  fessura sul retro è larga 28 mm (prima 16) e arriva davanti alla presa
  dell'adattatore, così la spina dritta esce senza piegare, qualunque sia la
  sua lunghezza.
- I due morsetti a leva del fungo (Lexman a 3 ingressi, 20,7 × 16,6 × 12,6 mm)
  stanno dentro il vano, tutti e due dal lato dei piedini dell'ESP32, sdraiati
  uno sopra l'altro con gli ingressi verso la fessura, tra la schedina e la
  parete (x da -14 a 6,7 mm, y da -37,5 a -20,9 mm): cavo del fungo e Dupont
  restano dallo stesso lato e non si incrociano. Verificato nel modello con `fusion/VistaMorsetti/VistaMorsetti.py`;
  si fermano con un pezzetto di biadesivo.

Foto in `immagini/base_interno_*.png` e `immagini/base_fondo_*.png`, generate
da `fusion/VistaBase/VistaBase.py`.

## Ordine di lavoro consigliato

1. Sul tavolo, senza pezzi stampati: un servo, l'adattatore, la schedina e l'alimentatore.
   Collegare, far muovere il servo dal computer, leggere l'angolo.
2. Misurare sul servo: fori di fissaggio, fori delle squadrette, posizione dei
   connettori, gioco degli ingranaggi. Confrontare con il modello.
3. Stampare torretta e braccio e provare le sedi.
4. Solo dopo: ordinare gli altri sette servo, numerarli uno alla volta, stampare il resto.

## Da verificare

- Corrente: ogni servo può assorbire fino a 2,7 A in stallo. 5 A bastano per
  l'uso normale, non se più giunti forzano insieme contro un ostacolo.
- Lunghezza dei cavetti in dotazione ai servo: se sono corti servono prolunghe
  per i tratti da 20 cm.
- Libreria Python per il bus: da scegliere e provare al punto 1.
