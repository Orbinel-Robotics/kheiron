# Kheiron: dati per la simulazione multibody

Dati ricavati il 27/11/2026 dal CAD in Fusion (`cad/braccio.f3d`, versione del 25/11/2026 con gli inserti).
Il robot non è ancora stampato: ogni valore dice da dove viene e quanto ci si può fidare.

File in questa cartella:

- `kheiron.urdf`: modello completo (membri, giunti, masse, inerzie, limiti, mesh da `../stl/`).
- `dati/multibody.json`: tutti i valori, con le tre stime di massa (minima, nominale, massima).
- `dati/inerzie.json`, `dati/sezioni.json`: dati grezzi da Fusion.
- `genera.py`: rifà tutti i conti.

**Convenzioni.** Unità SI nell'URDF; mm, g e kg·mm² nelle tabelle sotto. Assi del modello: z verso l'alto,
x in avanti lungo l'avambraccio, origine al centro della base sul piano del tavolo. La posa zero è
la posa di riposo: braccio verticale, avambraccio orizzontale lungo x. Il tensore d'inerzia di ogni
membro è calcolato attorno al suo baricentro, con assi paralleli a quelli del modello in posa zero.

---

## 1. Sicuro: da progetto o misurato

| Dato | Valore | Origine |
| --- | --- | --- |
| Spalla sopra il piano (d1) | 125 mm | CAD |
| Braccio, spalla → gomito (a2) | 130 mm | CAD |
| Gomito → centro del polso (d4) | 130 mm | CAD |
| Flangia utensile | tra x = 196 e 208 mm, sull'asse di J6 (z = 255 mm) | CAD |
| Punto di presa in posa zero | (287, 0, 275) mm | CAD |
| Assi dei giunti | J1 z · J2 y · J3 y · J4 x · J5 y · J6 x, polso sferico | CAD |
| Limiti dei giunti | J1 ±150° · J2 ±100° · J3 −120/+45° · J4 ±170° · J5 ±95° · J6 ±170° | software del pannello (scelta nostra) |
| Pinza | pignone m 1,5, 16 denti, raggio primitivo 12 mm; corsa 20 mm per dito, dita accoppiate | CAD |
| Volumi e geometria dei pezzi | in `dati/inerzie.json` | CAD, esatti |
| Dimensioni del servo | coincidono con il modello STEP del costruttore | misurate con il calibro |
| Risoluzione del sensore di posizione | 4096 passi/giro (0,088°), sull'albero di uscita | letta dai servo |
| Alimentazione | 12,3–12,5 V sotto carico | misurata il 25/11/2026 |
| Servo per giunto | uno per giunto; due in parallelo sulla spalla (J2), comandati a versi opposti | progetto |

Le quote del pezzo stampato possono differire da quelle del CAD di qualche decimo di millimetro.

## 2. Calcolato: stima buona, da confermare pesando i pezzi

### Servo Feetech STS3215, 12 V (dati di catalogo)

| Dato | Valore |
| --- | --- |
| Coppia di blocco | 30 kg·cm = 2,94 N·m (J2: 5,88 N·m con due servo) |
| Velocità a vuoto | 0,222 s/60° = 4,7 rad/s |
| Massa | 55 g |

Sono i dati dichiarati dal costruttore, non le nostre misure. La coppia nominale continua non è
dichiarata: nel progetto abbiamo usato 10 kg·cm (0,98 N·m), un terzo di quella di blocco.

### Masse e baricentri dei membri

Sono calcolate così:

- volume esatto dal CAD × densità del PETG (1,27 g/cm³) × frazione piena;
- frazione piena nominale 0,75: le pareti da 3 mm escono piene con 4 perimetri, le parti massicce hanno il 25–30 % di riempimento;
- l'intervallo tra parentesi va da 0,55 a pezzi pieni;
- ogni servo vale 55 g, distribuiti in modo uniforme nel suo volume.

| Membro | Mosso da | Corpi | Massa (g) | Baricentro x, y, z (mm) |
| --- | --- | --- | --- | --- |
| base | fisso | base, fondo, servo J1 | 421 (323–543) | 1,2 · −0,1 · 44,5 |
| torretta | J1 | torretta, 2 servo J2 | 220 (191–257) | 0,0 · 0,0 · 104,5 |
| braccio | J2 | braccio, servo J3 | 156 (129–189) | −1,3 · 0,0 · 203,0 |
| avambraccio | J3 | avambraccio, servo J4 | 130 (110–155) | 50,0 · −1,8 · 267,8 |
| polso A | J4 | polso A, servo J5 | 82 (75–91) | 115,0 · 0,0 · 255,0 |
| polso B | J5 | polso B, servo J6 | 128 (108–152) | 171,3 · −1,8 · 268,1 |
| utensile | J6 | flangia, pinza (palmo, coperchio, pignone, servo) | 112 (96–130) | 232,1 · 0,1 · 260,5 |
| dito sinistro | pinza | | 7 (5–9) | 278,8 · 13,1 · 273,5 |
| dito destro | pinza | | 8 (6–11) | 268,1 · −13,6 · 275,4 |

Parti in movimento: **842 g** nominali (720–995 g).

### Tensori d'inerzia attorno al baricentro (kg·mm², stima nominale)

| Membro | Ixx | Iyy | Izz | Ixy | Ixz | Iyz |
| --- | --- | --- | --- | --- | --- | --- |
| base | 540,4 | 527,9 | 599,4 | −1,8 | 7,2 | −1,6 |
| torretta | 199,3 | 121,1 | 195,3 | 0,0 | −0,1 | 0,0 |
| braccio | 422,7 | 366,7 | 100,2 | −0,1 | 1,8 | −0,3 |
| avambraccio | 66,0 | 90,6 | 94,1 | −2,2 | −12,6 | −2,8 |
| polso A | 15,3 | 28,9 | 29,4 | −0,1 | 0,0 | 0,0 |
| polso B | 63,6 | 74,3 | 76,6 | −1,8 | −9,7 | −2,8 |
| utensile | 40,6 | 53,8 | 53,0 | −0,1 | −6,9 | −0,2 |
| dito sinistro | 0,7 | 1,7 | 1,8 | −0,4 | 0,3 | 0,1 |
| dito destro | 0,9 | 5,8 | 5,8 | 0,8 | 1,0 | −0,1 |

I prodotti d'inerzia sono gli elementi del tensore (convenzione URDF). Il segno è verificato: il
tensore ricalcolato ridà i momenti principali di Fusion, con errore nullo. Le inerzie scalano con la
massa: valgono circa −25 % e +30 % agli estremi dell'intervallo. Nei servo la massa non è uniforme:
motore e ingranaggi stanno verso l'asse. Il loro contributo è quindi un po' sovrastimato.

### Coppie statiche di gravità, caso peggiore, con 100 g in presa

| Giunto | Posa | Coppia (N·m) | Disponibile (N·m) |
| --- | --- | --- | --- |
| J2 spalla | braccio e avambraccio in linea, orizzontali | 1,79 (1,60–2,03) | 5,88 di blocco, 1,96 nominale |
| J3 gomito | avambraccio orizzontale | 0,95 (0,85–1,06) | 2,94 di blocco, 0,98 nominale |
| J5 polso | utensile orizzontale | 0,34 (0,31–0,37) | 2,94 di blocco, 0,98 nominale |

Il gomito con il braccio teso è il giunto più al limite. Era già noto dal progetto.

### Pinza

Forza teorica per dito alla coppia di blocco: **123 N** (2,94 N·m / 12 mm / 2). Al netto
dell'attrito tra pignone e cremagliere sarà meno. Nell'uso il limite lo mette la coppia massima
impostata nel servo.

## 3. Stima grezza: cedevolezza dei pezzi in plastica

La rigidezza a flessione dei tratti più deboli si calcola come k = E·I/L. Il momento d'inerzia
d'area I viene dalle sezioni del CAD. Con pareti da 3 mm le sezioni escono piene, quindi I è
affidabile. Il dato incerto è il modulo E del PETG stampato, preso tra 1,4 e 2,0 GPa: dipende dalla
direzione degli strati e dalla stampa.

| Tratto | I (mm⁴) | L (mm) | k (N·m/rad) |
| --- | --- | --- | --- |
| braccio, colonna | 80 840 | 90 | 1260–1800 |
| avambraccio, due guance | 15 390 | 25 | 860–1230 |
| polso B, due guance | 15 160 | 12 | 1770–2530 |

Con il braccio teso e 100 g in presa, la plastica si flette in tutto di circa 0,15°, cioè circa 1 mm
alla presa. Mi aspetto che la cedevolezza dei servo sia molto più grande, quindi quella della
plastica in simulazione si può probabilmente trascurare. Va confermato misurando.

## 4. Non calcolabile: da misurare

| Dato | Perché non si calcola | Come si misura | Quando |
| --- | --- | --- | --- |
| Rigidezza dei giunti (cedevolezza) | dipende dal controllo interno del servo e dagli ingranaggi | coppia nota (peso su leva) → angolo letto dal servo | subito, servo al banco |
| Gioco dei giunti | non dichiarato | stessa prova: carico in un verso e nell'altro, salto attorno a coppia zero | subito, servo al banco |
| Attrito dei giunti (secco e viscoso) | non dichiarato | servo a velocità costante senza carico, a più velocità; carico riportato dal servo | subito, servo al banco |
| Inerzia del rotore riportata all'uscita | non dichiarata; con rapporto circa 1:345 può pesare quanto un membro | risposta a un gradino di posizione, servo scarico | subito, servo al banco |
| Rapporto tra carico letto e coppia vera | il servo dà un valore in ‰, non in N·m | pesi noti su leva nota | subito, servo al banco |
| Masse vere | dipendono da slicer e stampa | bilancia da cucina, pezzo per pezzo, e un servo | a pezzi stampati |
| Attrito pignone-cremagliere della pinza | dipende da stampa e grasso | forza di presa con un dinamometro o una bilancia | a pinza montata |
| Contatti: attrito dita-oggetto, rigidezza delle dita | dipendono da materiali e oggetto | prova di scivolamento su piano inclinato | a pinza montata |
| Cedevolezza dei pezzi stampati | E del PETG stampato | spostamento della presa con il braccio teso e un peso noto | a robot montato |

Quando avremo le misure, si aggiornano `genera.py` (masse e parametri dei servo) e i valori
`damping` e `friction` nell'URDF, oggi a zero.
