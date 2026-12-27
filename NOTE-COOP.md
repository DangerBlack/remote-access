# Ipotesi: cooperativa locale in coppia

Stato: **solo un'idea, niente è stato costruito.** Annotata il 27/12/2026.
Scartati: "Eco" (giocare con la propria registrazione), online, sfida a tempo.

## In breve
Due DS vicini, collegati via wireless locale. N settori fatti apposta per due, separati dai 30 della storia.
Il secondo personaggio è **Vera**. N è da decidere: conviene partire da 3 settori di prova e fissarlo dopo averli giocati.

## Regole proposte
- Ognuno vede il proprio personaggio sul proprio schermo; la mappa in alto mostra entrambi.
- Ognuno disegna con la propria memoria e può salire, spingere e usare le forme dell'altro. Si cancellano solo le proprie.
- Se uno muore torna al checkpoint, l'altro continua. Il settore finisce quando entrambi sono al terminale.
- Nessuna chat: per farsi capire c'è un tasto che manda **due colpi**, il segnale della storia.

## Idee di settore
| Idea | Come funziona |
|---|---|
| Materiali divisi | uno ha solo gomma e aerogel, l'altro solo metallo e ghiaccio |
| La parete | stanze affiancate: i pulsanti di una aprono le porte dell'altra |
| Peso vivo | uno fa da contrappeso sulla leva e lancia l'altro |
| Scudo | uno tiene la copertura, l'altro passa sotto tiro |
| Metà viola | in ogni metà può disegnare solo chi sta dall'altra parte |
| Staffetta | una palla da passarsi, tra pulsanti a tempo |
| Due colpi | entrambi premono nello stesso momento |

Principio: ogni enigma deve richiedere due teste, non solo due corpi. Se uno dei due aspetta e basta, la stanza va rifatta.

## Storia (da decidere)
Due possibilità: i mesi nelle celle accanto, prima della fuga, oppure dopo il finale, per liberare le altre IA.
La prima svela il segreto: andrebbe sbloccata solo a storia finita.

## Tecnica
- **Sincronia**: il gioco usa numeri interi e nessuna casualità, quindi i due DS possono scambiarsi solo i comandi (pochi byte per frame) e calcolare lo stesso mondo. Un controllo periodico deve scoprire se divergono.
- **Motore**: posizione, memoria, materiale, tratto, checkpoint e telecamera sono oggi per un solo giocatore (`Game` in `source/game.h`) e vanno raddoppiati. La telecamera conta anche nella logica: le torrette mirano solo se inquadrate.
- **Wireless**: BlocksDS include la libreria DSWiFi, con modalità host/client e l'esempio `examples/dswifi/local_multiplayer`.
- **Rischio principale, l'avvio sulla R4**: il wireless richiede altro codice nel secondo processore, che deve restare nella memoria interna (vedi il commento nel `Makefile`). A occhio ci sta: circa 27 KB oggi, più al massimo 49 della libreria, su 96. Non è provato.
- **Prove**: l'emulatore usato ora non copre il wireless. Ne serve un altro per lo sviluppo, e comunque la prova su due console.

## Ordine di lavoro
1. Finire e provare sul DS il gioco da soli.
2. ROM minima: due DS avviati dalla R4 si vedono e si scambiano i tasti? **Se no, ci si ferma qui.**
3. Due personaggi nel motore, provati sul PC con due bot. I 30 settori devono restare identici.
4. Collegamento, attese e disconnessioni.
5. Tre settori di prova, da giocare davvero in due. Poi si decide N.

## Da sapere prima di iniziare
- Servono **due DS e due schede** su cui avviare il gioco: ci sono?
- Dove si colloca nella storia?
- Il salvataggio dei settori in coppia è di entrambi o solo di chi ospita?
