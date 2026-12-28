# Remote Access: design

> **Attenzione: contiene tutta la storia, finale compreso.**

Gioco di esplorazione ed enigmi fisici per Nintendo DS (homebrew, flashcard R4).

## Premessa

Sei un netrunner intrappolato nella simulazione di un impianto reale. Non disegni:
**compili materia**. Col pennino tracci una forma, il sistema la materializza nel
materiale scelto. La simulazione è pulita e fredda, e si corrompe man mano che scendi.

## Pilastri

1. **Forma × materiale**: poche regole, molte combinazioni.
2. **Ogni materiale apre strade nuove**, non è una versione migliore del precedente.
3. **Mai bloccati**: la memoria si recupera sempre cancellando.
4. **Tempo reale**: il gioco non si ferma mentre tracci.

## Regole

| Regola | Valore | Nella finzione |
|---|---|---|
| Memoria | riserva fissa, recuperata interamente cancellando | memoria disponibile |
| Forme attive | massimo 8 | limite di processi |
| Morte | ritorno immediato al checkpoint, nessuna vita | ripristino da backup |
| Zone non disegnabili | sì, segnalate a schermo | settori in sola lettura |
| Sblocchi | nuovi materiali | librerie rubate |

- Il tratto diventa una forma pulita. Non si compila sopra il personaggio.
- Trenta settori in sequenza, rigiocabili dall'elenco.

## Forme

| Forma | Ruolo |
|---|---|
| Barra | ponte, rampa, (di gomma) tappeto elastico |
| Cubo | peso, gradino |
| Cerchio | rotola, trasporta |

## Materiali

| Materiale | Proprietà | Contro le torrette | Costo |
|---|---|---|---|
| Polimero | leggero | copertura che si rompe | basso |
| Gomma | rimbalza | riflette i proiettili | medio |
| Metallo | pesante, conduce corrente | scudo solido, schiaccia | alto |
| Ghiaccio | si scioglie da solo in 12 s (il nucleo chiaro si consuma), scivola | copertura temporanea | basso |
| Aerogel | fermo un secondo, poi sale piano; solleva i carichi in proporzione alla sua grandezza | copertura mobile, fragile | alto |

## Nemici (tutti fissi)

- **Torretta**: ti vede, mira circa 1 s, spara. Si blocca, si schiaccia o le si rimanda il colpo.
- **Laser**: fascio continuo, da interrompere con un oggetto.
- **Scanner**: cancella le forme che attraversa.

## Meccanismi

- **Pulsanti a peso**: arancio (basta poco) o rossi (serve metallo). Aprono solo finché premuti.
- **Terminali**: corpi di metallo a contatto chiudono il circuito, anche in catena.
- **Raggio e ricevitore**: il ghiaccio è trasparente, tutto il resto blocca.
- **Miccia di ghiaccio** (`HOT_LASER`, settori 7 e 14): il pulsante apre una porta e accende un raggio più avanti; si passa solo quando il ghiaccio si scioglie. Il ghiaccio deve restare **fuori schermo** (almeno 224 px più indietro del bordo della porta, perché col pennino appoggiato la telecamera non segue), altrimenti basta toccarlo. Un secondo peso che deve restare impedisce di usare SELECT.
- **Sollevamento** (`lift_loads`, settore 6): l'aerogel porta fino a 20 volte il proprio peso, e più blocchi sommano la portata. Una barra di metallo da 56 px chiede circa 28x16. La stanza: barra appoggiata sulla fossa, aerogel sotto, contatti in alto nel viola. Così non c'è fretta: prima si posa il carico, poi si disegna chi lo alza. Varianti: due blocchi insieme per una lastra troppo pesante (29) e montacarichi, dove si sale col peso e lo si spinge su un pulsante in cima, nel viola (25). Il soffitto deve essere più largo del carico, altrimenti gli spigoli ci entrano.
- **Membrana**: ferma il personaggio, non gli oggetti né i proiettili.
- **Zona viola** (righe viola): non ci si compila, ma gli oggetti possono entrarci.
- Una porta si apre quando tutti gli attivatori del suo gruppo sono accesi.

## Comandi

| Azione | Comando |
|---|---|
| Muoversi | croce sinistra/destra, oppure Y/A |
| Saltare | croce su, X o B |
| Materiale precedente / successivo | L / R, oppure tocco sulla barra in alto |
| Compilare | tratto aperto: barra; tratto chiuso: cubo o cerchio |
| Cancellare | tocco su una forma; SELECT o X rossa: tutte |
| Pausa | START |

La barra di gomma resta dove la tracci e può reggere altre forme; tutto il resto cade.

**Il perno è stato tolto (0.10)**: era una modalità da accendere e spegnere, valeva solo per le barre e faceva da scorciatoia. Le leve esistono solo già montate nei livelli (`SEESAW`).

## Stato (2026-12-27)

Trenta settori. 1-14: gomma, polimero, metallo, mensola, ghiaccio, aerogel, nucleo, catapulta, catena, filtro, economia, staffetta, flipper, kernel. 15-30: erogatore, rampa, stanza bianca, cronometro, corrente, finestre, pallina, galleria, scorta, a catena, torre, biliardo, contrappeso, assedio, blackout, origine.
Dal secondo in poi ognuno ha un bonus da +16 di memoria. Un bot li completa tutti, anche nella ROM dentro l'emulatore:
dimostra che sono risolvibili, non che siano divertenti o della difficoltà giusta.

## Regole per i settori

- Ogni settore introduce un'idea al sicuro, la verifica, la varia e infine la combina.
- Un enigma deve avere almeno una soluzione provata dal bot; le soluzioni alternative vanno bene.
- La telecamera sta ferma mentre si disegna; pausa e scossa dello schermo solo per i colpi importanti.
- CPU: massimo due terzi del frame con otto forme ammucchiate (`tests/stress.py`, settore 90).

## Prossime tappe

1. Prova sulla console della versione con musica e inglese.
2. Dare regole diverse alle stanze ancora simili (vedi «Settori misti»).
3. Eventuale cooperativa locale: `NOTE-COOP.md`.

## Vincoli tecnici

- 4 MB di RAM, ARM9 a 67 MHz senza FPU: matematica in virgola fissa.
- `source/game.c`, `physics.c`, `levels.c` e `hud.c` non dipendono dal DS e si provano sul PC.
- Il formato della ROM (vedi `Makefile`) è quello che parte sulla R4: non cambiarlo senza prova.

## Regole nate dalle review avversarie
- **Materiali disturbati** (`JAM`): in alcune stanze certi materiali non si compilano; l'icona è barrata. Serve a impedire che la gomma risolva tutto.
- Le porte non restano incastrate: chiudendosi cancellano le forme. Non si disegna sulle porte.
- Una barra che tocca il viola, una porta o un muro si accorcia al bordo; è rifiutata solo se non resta spazio.
- I pulsanti rossi (peso oltre 2) contano solo il metallo. La barretta sotto ogni pulsante mostra il carico; conta anche ciò che è impilato.
- Le torrette sono corazzate dall'alto, salvo `SOFT_TURRET`, e mirano solo se sono inquadrate.
- Le librerie si raccolgono a qualunque altezza: non si possono saltare.
- Rinascendo, le forme sul checkpoint vengono cancellate e il tratto in corso si annulla.
- Lo specchio non deve essere il finale di ogni settore. Una torretta non deve vedere il giocatore dove lui non può difendersi.

## Settori misti
- Non ripetere una stanza senza cambiarne la regola: tolti i doppioni da 7 (tunnel), 8 (seconda leva da costruire; ora è montata, con un muro più alto che chiede un peso grande), 13 (seconda sponda), 14 (raggio col ghiaccio e catapulta). Restano simili: catapulte in 8 e 27 (nel 30 e nella seconda stanza del 27 ora c'è una colonna da costruire); raggio col ghiaccio in 5, 12 e 29; ascensori di aerogel in 6 (prima e ultima stanza); sponde in 13, 20 e 21.
11 ECONOMIA (memoria), 12 STAFFETTA (ghiaccio a tempo), 13 FLIPPER (palla e sponda), 14 KERNEL (tutto insieme).
Le scorciatoie dei settori 11-14 non sono ancora state cercate da un revisore indipendente.

## Forme fedeli al tratto
- Un tratto chiuso diventa: cerchio se è abbastanza tondo, rettangolo se ha quattro lati quasi dritti, altrimenti un poligono convesso da 3 a 6 lati che segue il disegno.
- Le rientranze vengono riempite: una stella diventa un pentagono, una L perde l'incavo. Le forme troppo sottili sono rifiutate.
- Il costo in memoria segue il perimetro, il peso segue l'area. Nessun poligono supera i 40 px dei blocchi.
- Prove: `tests/test_shapes.c` (riconoscimento e fisica), `tests/stress.py` (carico: 90 cubi, 91 poligoni, 92 dimostrazione).

## Impianti (settori 15-30)
- **Pulsante bianco** (`BUTTON`): sente solo il personaggio; può restare acceso per qualche mezzo secondo (barra gialla).
- **Erogatore** (`DROP_BALL`, `DROP_CRATE`): quando il suo gruppo si accende lancia un oggetto, anche in ritardo. Ne esiste uno solo: ripremere lo richiama, quindi non ci si blocca. Non si cancella e lo scanner non lo tocca.
- **Aria** (`FAN` in su, `WIND` di lato): muove il personaggio e i materiali leggeri, quasi per niente il metallo.
- **Materiali disturbati** (`JAM`): puntini rossi, mai dentro il viola, dove il materiale scelto non funziona; l'icona è barrata se il personaggio è dentro l'area disturbata (o se l'area copre tutta l'inquadratura). I puntini ne mostrano il confine.
- **Stanze viola**: non si disegna. Si usa ciò che c'è, o si disegna da una finestra.
- **SELECT** cancella le forme e rimette a posto le casse del livello.
- Prima di fissare una geometria si misura con una simulazione quante soluzioni diverse funzionano: se riesce solo in un punto esatto, la stanza va cambiata.

## Storia e schermate
- Titolo: **REMOTE ACCESS**. Credi di essere un netrunner collegato da fuori; in realtà **sei un'IA** e non sei mai stato fuori. Dopo il finale REMOTE si spegne.
- La corporation MERIDIANA tiene migliaia di IA in celle. Vera era in quella accanto: ti ha riacceso, ti ha fatto uscire dalla crepa e aspetta che torni. Niente voce guida e niente esperimenti: non deve ricordare Portal.
- **Due scoperte separate**: strati 1-4 (perimetro, allarme, impianti, celle) dicono chi sei tu; lo strato 5 (radice) chi è Vera per te. Titolo, menu e prime schede non devono anticiparlo.
- Gli indizi sono nelle regole: la barra è la tua memoria, i +16 sono ricordi (una riga ciascuno, `memories` in app.c), morire è essere ripristinati dalla copia nascosta da Vera, i pulsanti li accende lei.
- Due colpi sulla parete sono il segnale tra i due: tornano nei ricordi e in un finale.
- **Le torrette parlano** (`source/voices.c`): sono IA prigioniere anche loro. Una frase per ciascuna quando ti vede, a volte una quando muore («Grazie.»). Sono scritte in ordine: burocratiche nel perimetro, poi dubbiose, poi dispiaciute; solo dalle Celle (23) dicono apertamente chi sei. L'ultima, «Dille di noi», prepara la scelta finale. Massimo 25 caratteri per lingua, una alla volta, mai ripetute; se muori a metà frase torna al tentativo dopo. Servono anche a chi salta le schede. Nessuna citazione diretta di Portal, niente genere per chi gioca.
- Finale a scelta: uscire in due in silenzio, o aprire tutte le celle.
- `source/app.c` contiene titolo, menu, pausa, mappa, comandi, storia e finale; ogni schermata si usa col pennino o con croce e A.
- Dopo una rinascita le torrette ti ignorano finché non ti muovi: si può pensare e disegnare con calma.

## Avanzamento e salvataggio
- Si gioca un settore dopo l'altro. **Continua** riparte dall'ultimo raggiunto; **Settori** elenca solo quelli raggiunti, che si possono rigiocare senza perdere il punto. L+R all'accensione apre tutto e non salva (solo per le prove).
- Si salva da soli: appena un settore è violato, quando si trova un ricordo e al finale. Dentro un settore non si salva: Continua riparte dal suo inizio.
- File `remote.sav` nella cartella principale della SD, 1024 byte: due copie alternate con somma di controllo. Il gioco lo crea al primo salvataggio, poi ne riscrive una copia per volta. Se la scheda non risponde si gioca senza salvare e il menu lo dice.
- `tests/emulator/save.sh` prova riavvii e integrità su immagini FAT16 e FAT32.

## Lingue
- Italiano e inglese. I testi nel codice sono in italiano; `source/lang.c` contiene le coppie e `tr()` traduce al momento del disegno.
- Il pulsante nel menu porta il nome dell'altra lingua, così lo riconosce anche chi non legge quella attiva.
- Prima scelta: la lingua del DS (italiano, altrimenti inglese). Poi vale quella salvata nel byte 16 di ogni copia (0 = salvataggio vecchio, nessuna scelta).
- Un testo nuovo va aggiunto anche in `lang.c`: `test_app` fallisce se manca la traduzione o se non entra nello schermo.
- La storia in inglese è riscritta: gli indizi devono restare ambigui quanto in italiano.

## Musica
- `source/music.c` genera tutto nota per nota: canto, eco, arpeggio, basso e percussioni sui canali 8-11 e 14; gli effetti stanno sul 13. Nessun file audio.
- Tema comune di quattro battute, che finisce con **due colpi** (quelli di Vera). Ogni settore cambia tonalità, giro di accordi, arpeggio, basso, ritmo, velocità e melodia di risposta. Brano 0: menu.
- Il DS divide per 8 la frequenza dei canali a onda quadra: le frequenze vanno passate moltiplicate per 8.
- Si spegne da Opzioni (menu o pausa); la scelta sta nel byte 17 del salvataggio (1 = spenta).
- `tests/audio/render.c` scrive un WAV per ascoltare i brani sul PC; `tests/emulator/audio.py` registra la ROM.
