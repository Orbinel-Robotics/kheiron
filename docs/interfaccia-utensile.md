# Interfaccia utensile

Come è fatto l'attacco in fondo al polso e cosa deve avere un utensile nuovo per
montarsi. Vale per la versione del 2026-10-08; le quote vengono dallo script
`fusion/GiuntoSpalla/GiuntoSpalla.py` (costanti `SOCKET`, `CUP_R`, `KEY_Z`, `PIN_X`).

## Come funziona

La flangia del braccio è una tazza. Ogni utensile ha un codolo cilindrico che
entra nella tazza per 6 mm. Un piano sul codolo lo fa entrare in un solo verso.
Due viti M3 nella parete della tazza, una per lato, entrano con la punta in due
fori del codolo e lo bloccano.

Per cambiare utensile: allentare le due viti di qualche giro, sfilare, infilare
il nuovo, riserrare. Se l'utensile ha un servo, staccare lo spinotto dalla prolunga
fissata al polso.

```
     vista di fronte                   vista di lato (sezione)

        piano                          flangia        utensile
      ___________                    ____________
     /           \                  |      ______|________
    |             |    vite  --->   |=====|  codolo       |
    |      o      |                 |     |______         |  --> asse X
    |             |    vite  --->   |=====|      |________|
     \           /                  |____________|
      \_________/                    <- 6 mm ->
                                     profondità della tazza
```

## Quote del codolo (lato utensile)

| Quota | Valore |
| --- | --- |
| Diametro del codolo | 27,7 mm (la tazza è 28,0) |
| Lunghezza del codolo | 5,8 mm (la tazza è profonda 6,0) |
| Piano di orientamento | a 10,85 mm dall'asse, sul lato alto (+Z a braccio in posa di riposo) |
| Fori per le viti di blocco | 2, diametro 3,3 mm, profondi almeno 4,5 mm dalla superficie del codolo |
| Posizione dei fori | radiali, sull'asse orizzontale (±Y), a 3,5 mm dalla faccia di fondo della tazza |
| Spallamento | subito dopo il codolo l'utensile deve essere più largo di 28 mm, oppure appoggia sul fondo |

L'asse del codolo è l'asse di rotazione dell'ultimo giunto (J6).

## Ingombri da rispettare

- Attorno alla tazza, per i primi 7 mm dopo la sua faccia, lasciare libero lo
  spazio ai lati (±Y) oltre il raggio di 18 mm: lì stanno le teste delle due viti
  e ci deve passare la chiave.
- Dietro la faccia della tazza l'utensile non deve sporgere: lì ruota rispetto
  al carter del servo J6.
- Peso: il gomito è il giunto più tirato del braccio (margine 1,16 con la pinza
  attuale e 100 g in presa). La pinza con il suo servo pesa circa 100 g stimati.
  Un utensile più pesante o più lungo riduce il carico utile.

## Per chi ha un servo o dell'elettronica

Il bus dei servo arriva al polso con una prolunga a 3 poli. L'utensile si collega
lì; un utensile passivo, come il portapenna, non collega niente.

## Utensili esistenti

| Utensile | Pezzi | Note |
| --- | --- | --- |
| Pinza parallela | palmo, coperchio, pignone, dito sx, dito dx | Apertura 0–40 mm, piano di presa circa 15 mm sopra l'asse |
| Portapenna | guida, cursore | A gravità: funziona con l'utensile rivolto in basso |

## Da verificare sul pezzo reale

- Il gioco di 0,15 mm tra codolo e tazza dipende dalla stampante: può servire ritoccarlo.
- Le viti lavorano di punta in fori stampati: con un utensile pesante conviene
  controllare che non prendano gioco.
- Nessuna di queste quote è stata provata con pezzi stampati.
