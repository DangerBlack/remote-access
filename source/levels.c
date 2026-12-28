// Settori. Coordinate in tile da 8 px; il pavimento standard è alla riga 21.
#include "game.h"
#define FILL(x, y, x2, y2, t) { OP_FILL, x, y, x2, y2, t, 0, 0 }
#define DOOR(x, y, x2, y2, g) { OP_FILL, x, y, x2, y2, T_DOOR, g, 0 }
#define START(x, y) { OP_START, x, y, 0, 0, 0, 0, 0 }
#define TURRET(x, y, g) { OP_ENTITY, x, y, 0, 0, E_TURRET, g, 0 }
#define SOFT_TURRET(x, y, g) { OP_ENTITY, x, y, 0, 0, E_TURRET, g, 1 } // senza corazza: si può schiacciare
#define JAM(x, x2, mask) { OP_JAM, x, 0, x2, 0, 0, 0, mask }
#define LASER(x, y, dir, g) { OP_ENTITY, x, y, 0, 0, E_LASER, g, dir }
#define HOT_LASER(x, y, dir, g) LASER(x, y, (dir) + 4, g) // acceso finché il gruppo è attivo
#define PLATE(x, y, w, quarters, g) { OP_ENTITY, x, y, w, 0, E_PLATE, g, quarters }
#define TERMINALS(x, y, x2, y2, g) { OP_ENTITY, x, y, x2, y2, E_TERMINALS, g, 0 }
#define RECEIVER(x, y, g) { OP_ENTITY, x, y, 0, 0, E_RECEIVER, g, 0 }
#define LIBRARY(x, y, m) { OP_ENTITY, x, y, 0, 0, E_LIBRARY, 0, m }
#define RAM(x, y) { OP_ENTITY, x, y, 0, 0, E_RAM, 0, 0 }
#define CRATE(x, y, w, h, m) { OP_CRATE, x, y, w, h, m, 0, 0 }
#define BALL(x, y, d, m) { OP_BALL, x, y, d, d, m, 0, 0 }
#define SEESAW(x, y, w, m) { OP_SEESAW, x, y, w, 6, m, 0, 0 }
#define BUTTON(x, y, w, halves, g) { OP_ENTITY, x, y, w, 0, E_BUTTON, g, halves } // solo il personaggio; halves: mezzi secondi in cui resta acceso
#define DROP_BALL(x, y, size, delay, m, g) { OP_ENTITY, x, y, size, delay, E_DISPENSER, g, m } // delay in decimi di secondo
#define DROP_CRATE(x, y, size, delay, m, g) { OP_ENTITY, x, y, size, delay, E_DISPENSER, g, (m) | 8 }
#define FAN(x, y, x2, y2, g) { OP_ENTITY, x, y, x2, y2, E_FAN, g, 0 } // gruppo 5: sempre acceso
#define WIND(x, y, x2, y2, g, dir) { OP_ENTITY, x, y, x2, y2, E_FAN, g, dir } // dir 1: verso destra, 2: verso sinistra
#define END { OP_END, 0, 0, 0, 0, 0, 0, 0 }
#define SHELL(w) FILL(0, 0, (w) - 1, 1, T_SOLID), FILL(0, 0, 0, 23, T_SOLID), FILL((w) - 1, 0, (w) - 1, 23, T_SOLID)
#define FLOOR(x, x2) FILL(x, 21, x2, 23, T_SOLID)
#define CHECK(x, y) FILL(x, 2, x, y, T_CHECKPOINT)
#define GOAL(x, y) FILL(x, (y) - 5, (x) + 2, y, T_GOAL)
enum { RIGHT, DOWN, LEFT, UP };

static const LevelItem s01[] = {
    SHELL(96), START(4, 21),
    FLOOR(1, 31), FILL(22, 11, 31, 20, T_SOLID), CHECK(27, 10),            // parete troppo alta per un salto
    FILL(32, 22, 55, 23, T_HAZARD), FILL(42, 2, 45, 21, T_READONLY),       // fossa con colonna protetta
    FILL(56, 13, 61, 23, T_SOLID), CHECK(58, 12), FLOOR(62, 94), FILL(66, 18, 67, 20, T_SOLID),
    TURRET(84, 15, 0), DOOR(86, 2, 87, 20, 0), GOAL(91, 20), END
};

static const LevelItem s02[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126), LIBRARY(12, 18, M_POLYMER),
    // Il pulsante apre solo finché qualcosa lo preme.
    PLATE(22, 21, 3, 1, 0), DOOR(34, 2, 35, 20, 0), CHECK(38, 20),
    // Corridoio col laser ad altezza d'uomo: serve uno scudo da spingere.
    FILL(40, 18, 41, 20, T_SOLID), FILL(48, 2, 68, 17, T_SOLID), FILL(48, 18, 68, 20, T_READONLY), FILL(76, 16, 83, 20, T_SOLID), LASER(76, 19, LEFT, 5),
    CHECK(80, 15),
    // Due pulsanti insieme, sorvegliati da una torretta.
    PLATE(90, 21, 3, 1, 1), PLATE(104, 21, 3, 1, 1), TURRET(113, 9, 2), DOOR(116, 2, 117, 20, 1), GOAL(122, 20),
    RAM(80, 5), END
};

static const LevelItem s03[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126), LIBRARY(12, 18, M_METAL),
    // Serve peso vero.
    PLATE(22, 21, 4, 12, 0), DOOR(32, 2, 33, 20, 0), CHECK(37, 20),
    // Circuito aperto: un ponte di metallo tra i due terminali.
    FILL(46, 18, 47, 20, T_SOLID), FILL(52, 18, 53, 20, T_SOLID), TERMINALS(46, 17, 53, 17, 1), DOOR(60, 2, 61, 20, 1), CHECK(65, 20),
    // Torretta in una nicchia: si può schiacciare con una massa in caduta.
    FILL(84, 14, 91, 20, T_SOLID), FILL(74, 2, 81, 11, T_READONLY), SOFT_TURRET(87, 13, 2), DOOR(98, 2, 99, 20, 2), CHECK(101, 20),
    PLATE(106, 21, 3, 12, 3), TERMINALS(111, 20, 116, 20, 3), DOOR(119, 2, 120, 20, 3), GOAL(123, 20),
    RAM(87, 4), END
};

static const LevelItem s04[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Terminali sospesi: la gomma resta in aria e fa da mensola a una barra di metallo.
    TERMINALS(24, 13, 30, 13, 0), DOOR(38, 2, 39, 20, 0), CHECK(43, 20),
    // La membrana ferma te, non gli oggetti: fai rotolare un peso nel tunnel.
    FILL(56, 12, 72, 16, T_SOLID), FILL(70, 17, 72, 20, T_SOLID), FILL(56, 17, 56, 20, T_FIELD), FILL(57, 17, 69, 20, T_READONLY),
    PLATE(66, 21, 4, 10, 1), DOOR(76, 2, 77, 20, 1), CHECK(81, 20),
    // Dopo il muro, contatti uno sopra l'altro: sulla mensola va qualcosa di alto, in piedi.
    FILL(96, 10, 101, 20, T_SOLID), CHECK(99, 9), TERMINALS(112, 9, 112, 13, 2), DOOR(118, 2, 119, 20, 2), GOAL(123, 20),
    RAM(64, 5), END
};

static const LevelItem s05[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126), LIBRARY(11, 18, M_ICE),
    // Il raggio deve arrivare al ricevitore, ma sul suo percorso c'è un pulsante da tenere premuto.
    FILL(17, 18, 18, 20, T_SOLID), LASER(18, 20, RIGHT, 5), PLATE(24, 21, 3, 1, 0), FILL(33, 18, 34, 20, T_SOLID), RECEIVER(33, 20, 0),
    DOOR(42, 2, 43, 20, 0), CHECK(47, 20),
    // Fossa coperta: si passa solo con un ponte.
    FILL(57, 21, 61, 23, T_HAZARD), FILL(54, 2, 65, 16, T_READONLY), FILL(56, 9, 62, 16, T_SOLID), CHECK(69, 20),
    // Lo scanner cancella le forme: il ghiaccio va compilato dall'altra parte, contro due torrette.
    FILL(78, 2, 78, 20, T_SCAN), FILL(88, 15, 93, 20, T_SOLID), TURRET(88, 14, 1), TURRET(110, 6, 1), DOOR(114, 2, 115, 20, 1), GOAL(121, 20),
    RAM(60, 6), END
};

static const LevelItem s06[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126), LIBRARY(11, 18, M_AEROGEL),
    // Pozzo protetto: si compila solo in basso e ci si fa portare su.
    JAM(14, 127, 1 << M_RUBBER), FILL(18, 2, 37, 16, T_READONLY), FILL(30, 6, 37, 20, T_SOLID), CHECK(34, 5),
    // Laser dal soffitto: solo l'aerogel resta appeso lassù a fare da scudo.
    LASER(52, 1, DOWN, 5), LASER(58, 1, DOWN, 5), LASER(64, 1, DOWN, 5), CHECK(69, 20),
    // Contatti in alto, dove non si disegna: la barra si appoggia sulla fossa e l'aerogel, da sotto, la porta su.
    FILL(78, 18, 81, 20, T_SOLID), FILL(87, 18, 90, 20, T_SOLID), FILL(80, 7, 88, 8, T_SOLID), FILL(77, 9, 91, 16, T_READONLY), TERMINALS(81, 9, 87, 9, 0), DOOR(96, 2, 97, 20, 0),
    // Ultimo pozzo: un altro ascensore, ma con un raggio che taglia la salita.
    CHECK(101, 20), FILL(114, 8, 126, 20, T_SOLID), LASER(98, 11, RIGHT, 5), GOAL(121, 7),
    RAM(46, 4), END
};

static const LevelItem s07[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Due lucchetti insieme: peso e circuito sospeso.
    PLATE(14, 21, 3, 12, 0), TERMINALS(24, 12, 30, 12, 0),
    DOOR(38, 2, 39, 20, 0), CHECK(43, 20),
    // Fossa lunga, laser dal soffitto e colonna protetta.
    FILL(50, 22, 75, 23, T_HAZARD), FILL(50, 21, 75, 21, T_EMPTY), FILL(59, 2, 60, 21, T_READONLY), LASER(62, 1, DOWN, 5), CHECK(78, 20),
    // Il ghiaccio come miccia: apre la porta ma accende il raggio dopo. Si passa quando si scioglie, e il peso deve restare.
    // La porta è lontana: da lì il ghiaccio non è più inquadrato, e non lo si può cancellare a mano.
    PLATE(81, 21, 3, 1, 1), PLATE(88, 21, 3, 12, 2), FILL(100, 2, 100, 20, T_SCAN), FILL(101, 2, 126, 20, T_READONLY), DOOR(113, 2, 114, 20, 1),
    HOT_LASER(119, 1, DOWN, 1), LASER(121, 1, DOWN, 2), GOAL(123, 20), // raggi, non porte: chi sbaglia torna al checkpoint
    RAM(94, 6), END
};

static const LevelItem s08[] = {
    SHELL(112), START(4, 21), FLOOR(1, 110), JAM(0, 111, 1 << M_RUBBER | 1 << M_AEROGEL),
    // Introduce: leva già pronta, si disegna solo il peso sul lato sinistro.
    SEESAW(20, 19, 68, M_METAL), FILL(25, 2, 33, 18, T_READONLY), FILL(29, 15, 33, 20, T_SOLID), CHECK(32, 14), FILL(34, 15, 36, 20, T_SOLID),
    // Verifica: muro più alto, un peso piccolo non basta.
    SEESAW(49, 19, 68, M_METAL), FILL(54, 2, 65, 15, T_READONLY), FILL(58, 13, 65, 20, T_SOLID), CHECK(62, 12),
    // Varia: senza gomma non ci sono mensole. La cassa va spinta sotto i contatti e fa da base.
    PLATE(76, 21, 3, 12, 0), CRATE(80, 18, 24, 24, M_POLYMER), TERMINALS(86, 15, 92, 15, 0),
    DOOR(97, 2, 98, 20, 0), CHECK(101, 20),
    GOAL(106, 20),
    RAM(62, 4), END
};

static const LevelItem s09[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Introduce: due cubi sullo stesso pulsante; il polimero da solo non pesa abbastanza.
    PLATE(18, 21, 5, 5, 0), DOOR(28, 2, 29, 20, 0), CHECK(33, 20),
    // Verifica: la corrente passa da un pezzo all'altro, i terminali sono lontani.
    TERMINALS(42, 20, 53, 20, 1), DOOR(60, 2, 61, 20, 1), CHECK(65, 20),
    // Varia: circuito in verticale, bisogna impilare.
    FILL(74, 12, 76, 12, T_SOLID), TERMINALS(75, 20, 75, 13, 2), DOOR(86, 2, 87, 20, 2), CHECK(91, 20),
    // Combina: circuito e peso con la stessa memoria.
    TERMINALS(98, 20, 104, 20, 3), PLATE(108, 21, 3, 12, 3), DOOR(117, 2, 118, 20, 3), GOAL(122, 20),
    RAM(75, 5), END
};

static const LevelItem s10[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Introduce: griglia che ferma gli oggetti; tu ci passi e ci lasci sopra il peso.
    FILL(18, 13, 30, 13, T_GRATE), PLATE(23, 13, 3, 12, 0), DOOR(36, 2, 37, 20, 0), CHECK(41, 20),
    // Verifica: raggi dal pavimento e zona protetta: la copertura va lasciata cadere dall'alto.
    FILL(47, 14, 60, 20, T_READONLY), JAM(44, 62, 1 << M_RUBBER),
    LASER(50, 21, UP, 5), LASER(54, 21, UP, 5), LASER(58, 21, UP, 5), CHECK(63, 20),
    // Varia: lo scanner cancella ciò che porti, il pulsante è oltre: va compilato di là, sotto tiro.
    FILL(72, 2, 72, 20, T_SCAN), PLATE(80, 21, 3, 12, 1), TURRET(96, 8, 2), DOOR(90, 2, 91, 20, 1), CHECK(94, 20),
    DOOR(108, 2, 109, 20, 2), CHECK(112, 20), LASER(116, 1, DOWN, 5), GOAL(122, 20),
    RAM(56, 4), END
};

static const LevelItem s11[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Quattro pulsanti pesanti insieme: con cubi grandi la memoria non basta, vanno fatti piccoli.
    PLATE(14, 21, 3, 12, 0), PLATE(20, 21, 3, 12, 0), PLATE(26, 21, 3, 12, 0), PLATE(32, 21, 3, 12, 0),
    DOOR(42, 2, 43, 20, 0), CHECK(47, 20),
    // Circuito lungo e peso: conviene un pezzo solo che faccia entrambe le cose.
    TERMINALS(56, 20, 62, 20, 1), PLATE(58, 21, 3, 12, 1), PLATE(66, 21, 3, 12, 1), TURRET(78, 5, 5), DOOR(74, 2, 75, 20, 1), CHECK(80, 20),
    // Fossa larga: la memoria serve sia per passare sia per tenere aperto.
    PLATE(84, 21, 3, 12, 2), FILL(90, 22, 105, 23, T_HAZARD), FILL(90, 21, 105, 21, T_EMPTY), DOOR(112, 2, 113, 20, 2), GOAL(120, 20),
    RAM(97, 4), END
};

static const LevelItem s12[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Il ghiaccio tiene il pulsante senza fermare il raggio, ma si scioglie: poi si corre.
    FILL(14, 18, 15, 20, T_SOLID), LASER(15, 20, RIGHT, 5), PLATE(19, 21, 3, 1, 0), PLATE(26, 21, 3, 1, 0), FILL(33, 18, 34, 20, T_SOLID), RECEIVER(33, 20, 0),
    DOOR(44, 2, 45, 20, 0), CHECK(49, 20), FILL(54, 22, 61, 23, T_HAZARD), FILL(54, 21, 61, 21, T_EMPTY), CHECK(71, 20),
    // Due torrette in fila dietro un raggio dal soffitto.
    LASER(80, 1, DOWN, 5), CHECK(82, 20), TURRET(104, 14, 1), TURRET(112, 6, 1), DOOR(114, 2, 115, 20, 1), GOAL(121, 20),
    RAM(83, 5), END
};

static const LevelItem s13[] = {
    SHELL(88), START(4, 21), FLOOR(1, 86),
    // Una palla di metallo, una sponda di gomma e una fossa in mezzo. Tu passi di sopra.
    FILL(24, 9, 46, 9, T_SOLID), FILL(24, 10, 24, 20, T_FIELD), FILL(25, 10, 44, 20, T_READONLY),
    FILL(27, 21, 31, 21, T_EMPTY), FILL(27, 22, 31, 23, T_HAZARD), FILL(45, 10, 46, 20, T_SOLID), PLATE(35, 21, 10, 9, 0),
    DOOR(24, 2, 25, 8, 0), CHECK(42, 8),
    // Dall'alto si schiaccia, dal basso si riflette.
    SOFT_TURRET(56, 19, 1), DOOR(66, 2, 67, 20, 1), CHECK(71, 20),
    GOAL(82, 20),
    RAM(80, 4), END
};

static const LevelItem s14[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // La miccia di ghiaccio, con un circuito sospeso che deve reggere fino in fondo.
    PLATE(12, 21, 3, 1, 0), PLATE(19, 21, 3, 12, 1), TERMINALS(24, 12, 30, 12, 1), FILL(38, 2, 38, 20, T_SCAN), FILL(39, 2, 79, 20, T_READONLY),
    FILL(41, 22, 44, 23, T_HAZARD), FILL(41, 21, 44, 21, T_EMPTY), DOOR(48, 2, 49, 20, 0), HOT_LASER(55, 1, DOWN, 0), LASER(58, 1, DOWN, 1),
    // Poi a mani vuote, di corsa.
    BUTTON(62, 21, 3, 6, 3), FILL(70, 18, 71, 20, T_SOLID), DOOR(80, 2, 81, 20, 3), CHECK(84, 20),
    // Oltre lo scanner si arriva a mani vuote: specchio, peso e circuito con la stessa memoria.
    FILL(90, 2, 90, 20, T_SCAN), PLATE(96, 21, 3, 12, 2), TERMINALS(100, 20, 106, 20, 2), TURRET(112, 6, 2), DOOR(116, 2, 117, 20, 2), GOAL(122, 20),
    RAM(33, 5), END
};

// ---- Parte seconda: impianti. Il gioco ti passa gli oggetti, e spesso ti toglie il pennino.
#define ALL_BUT(m) (31 & ~(1 << (m)))
static const LevelItem s15[] = {
    SHELL(118), START(4, 21), FLOOR(1, 116),
    // Introduce: premi, cade una palla, la palla fa da peso. Qui non si disegna.
    BUTTON(10, 21, 3, 0, 0), DROP_BALL(24, 2, 20, 0, M_METAL, 0), FILL(16, 2, 34, 20, T_READONLY), PLATE(23, 21, 4, 12, 1), DOOR(36, 2, 37, 20, 1), CHECK(40, 20),
    // Verifica: la palla va spinta oltre una fossa. Il ponte si incastra nei gradini.
    BUTTON(44, 21, 3, 0, 2), JAM(47, 60, 1 << M_METAL), DROP_BALL(50, 2, 20, 0, M_METAL, 2), FILL(55, 21, 66, 21, T_EMPTY), FILL(56, 22, 59, 23, T_HAZARD), FILL(61, 2, 70, 21, T_READONLY), FILL(67, 21, 70, 21, T_SOLID),
    PLATE(61, 22, 5, 12, 3), DOOR(72, 2, 73, 20, 3), CHECK(76, 20),
    // Varia: la palla come arma, sotto tiro.
    BUTTON(80, 21, 3, 0, 4), FILL(84, 2, 100, 20, T_READONLY), DROP_BALL(92, 2, 20, 0, M_METAL, 4), SOFT_TURRET(92, 19, 6), DOOR(103, 2, 104, 20, 6), GOAL(111, 20),
    RAM(98, 17), END
};

static const LevelItem s16[] = {
    SHELL(116), START(4, 21), FLOOR(1, 114),
    // Introduce: la palla cade in una conca; serve una rampa che la lanci oltre la fossa.
    BUTTON(8, 21, 3, 0, 0), DROP_BALL(20, 2, 16, 0, M_METAL, 0), FILL(19, 21, 21, 21, T_EMPTY), FILL(28, 2, 43, 20, T_READONLY), FILL(28, 21, 41, 21, T_EMPTY), FILL(28, 22, 29, 23, T_HAZARD),
    PLATE(35, 22, 7, 8, 1), DOOR(46, 2, 47, 20, 1), CHECK(50, 20),
    // Verifica: niente gomma né aerogel, un muro alto. Rampa o gradino, scegli tu.
    JAM(48, 78, 1 << M_RUBBER | 1 << M_AEROGEL), FILL(66, 15, 74, 20, T_SOLID), FILL(62, 2, 74, 14, T_READONLY), CHECK(70, 14),
    // Combina: la palla rimbalza, e il pulsante è piccolo e lontano.
    BUTTON(80, 21, 3, 0, 2), DROP_BALL(90, 2, 20, 0, M_RUBBER, 2), FILL(89, 21, 91, 21, T_EMPTY), PLATE(101, 21, 2, 3, 3), FILL(94, 2, 104, 20, T_READONLY), FILL(103, 19, 104, 20, T_SOLID), DOOR(106, 2, 107, 20, 3), GOAL(111, 20),
    RAM(71, 5), END
};

static const LevelItem s17[] = {
    SHELL(124), START(4, 21), FLOOR(1, 122),
    // Stanza bianca: dallo scanner in poi il pennino non serve a niente.
    FILL(8, 2, 8, 20, T_SCAN), FILL(9, 2, 122, 20, T_READONLY),
    CRATE(14, 18, 24, 24, M_POLYMER), PLATE(26, 21, 4, 1, 0), DOOR(36, 2, 37, 20, 0), CHECK(40, 20),
    // La cassa è un gradino.
    CRATE(45, 18, 24, 24, M_POLYMER), FILL(60, 15, 66, 20, T_SOLID), FILL(67, 18, 68, 20, T_SOLID), /* gradino per tornare al pulsante */ CHECK(63, 14),
    // Il pulsante in cima dà pochi secondi.
    BUTTON(64, 15, 2, 6, 1), FILL(74, 18, 75, 20, T_SOLID), DOOR(84, 2, 85, 20, 1), CHECK(88, 20),
    // La cassa è uno scudo.
    CRATE(92, 18, 24, 24, M_POLYMER), TURRET(112, 19, 2), PLATE(104, 21, 3, 1, 3), DOOR(114, 2, 115, 20, 3), GOAL(118, 20),
    RAM(70, 12), END
};

static const LevelItem s18[] = {
    SHELL(124), START(4, 21), FLOOR(1, 122),
    // Introduce: pochi secondi. Il gradino va preparato prima di premere.
    BUTTON(9, 21, 3, 7, 0), FILL(22, 15, 25, 20, T_SOLID), JAM(0, 38, 1 << M_RUBBER), DOOR(38, 2, 39, 20, 0), CHECK(42, 20),
    // Verifica: due pulsanti, uno in alto. Devono essere accesi insieme.
    BUTTON(45, 21, 3, 13, 1), FILL(58, 13, 66, 20, T_SOLID), BUTTON(60, 13, 3, 8, 1), DOOR(76, 2, 77, 20, 1), CHECK(80, 20),
    // Varia: il pulsante spegne i laser, ma una torretta non ti lascia fermo.
    BUTTON(84, 21, 3, 7, 2), FILL(91, 2, 101, 20, T_READONLY), LASER(92, 1, DOWN, 2), LASER(96, 1, DOWN, 2), LASER(100, 1, DOWN, 2), TURRET(110, 10, 3), DOOR(113, 2, 114, 20, 3), GOAL(118, 20),
    RAM(68, 4), END
};

static const LevelItem s19[] = {
    SHELL(124), START(4, 21), FLOOR(1, 122),
    // Introduce: l'aria ti porta su.
    JAM(9, 19, 31), FAN(14, 6, 18, 20, 5), FILL(20, 9, 27, 20, T_SOLID), CHECK(24, 8),
    // Verifica: l'aria parte solo se il pulsante rosso resta premuto.
    PLATE(34, 21, 3, 12, 0), FAN(44, 5, 48, 20, 0), FILL(50, 8, 57, 20, T_SOLID), JAM(28, 57, 1 << M_RUBBER | 1 << M_AEROGEL), CHECK(54, 7),
    // Varia: un raggio taglia la salita; qualcosa di leggero sale con te e lo ferma.
    JAM(58, 90, 1 << M_RUBBER | 1 << M_AEROGEL), LASER(68, 11, RIGHT, 5), FAN(74, 4, 78, 20, 5), FILL(80, 7, 88, 20, T_SOLID), CHECK(84, 6),
    // Combina: il vento laterale ti fa volare oltre la fossa.
    FILL(96, 22, 109, 23, T_HAZARD), FILL(96, 21, 109, 21, T_EMPTY), WIND(91, 4, 109, 20, 5, 1), JAM(89, 122, 31), GOAL(118, 20),
    RAM(82, 3), END
};

static const LevelItem s20[] = {
    SHELL(118), START(4, 21), FLOOR(1, 116),
    // Finestre: si disegna solo nei riquadri liberi. Introduce: il peso cade dalla finestra.
    FILL(9, 2, 32, 20, T_READONLY), FILL(19, 3, 25, 8, T_EMPTY), PLATE(20, 21, 5, 12, 0), DOOR(34, 2, 35, 20, 0), CHECK(38, 20),
    // Verifica: dalla finestra il pulsante è lontano. Serve una sponda.
    FILL(41, 2, 72, 20, T_READONLY), FILL(44, 3, 51, 15, T_EMPTY), FILL(53, 21, 59, 21, T_EMPTY), FILL(53, 22, 59, 23, T_HAZARD), PLATE(60, 21, 6, 8, 1), FILL(66, 19, 67, 20, T_SOLID), DOOR(74, 2, 75, 20, 1), CHECK(78, 20),
    // Varia: l'unico punto in cui ci si difende.
    FILL(81, 2, 115, 20, T_READONLY), FILL(86, 2, 92, 20, T_EMPTY), TURRET(102, 8, 2), DOOR(106, 2, 107, 20, 2), GOAL(111, 20),
    RAM(48, 5), END
};

static const LevelItem s21[] = {
    SHELL(112), START(4, 21), FLOOR(1, 110),
    // La palla la dà il soffitto, la sponda la metti tu.
    BUTTON(9, 21, 3, 0, 0), JAM(0, 24, ALL_BUT(M_RUBBER)), DROP_BALL(21, 2, 20, 0, M_METAL, 0),
    FILL(24, 9, 46, 9, T_SOLID), FILL(24, 10, 24, 20, T_FIELD), FILL(25, 10, 44, 20, T_READONLY),
    FILL(27, 21, 30, 21, T_EMPTY), FILL(27, 22, 30, 23, T_HAZARD), FILL(45, 10, 46, 20, T_SOLID), PLATE(34, 21, 11, 9, 1), DOOR(24, 2, 25, 8, 1), CHECK(42, 8),
    // Stessa idea al contrario: il vento porta la palla, tu devi solo lasciarla passare.
    BUTTON(50, 21, 3, 0, 2), DROP_BALL(56, 2, 20, 0, M_RUBBER, 2), WIND(54, 16, 78, 20, 5, 1), FILL(60, 21, 64, 21, T_EMPTY), FILL(60, 22, 64, 23, T_HAZARD), JAM(48, 82, 31),
    PLATE(74, 21, 5, 3, 3), FILL(79, 2, 79, 20, T_GRATE), DOOR(84, 2, 85, 20, 3), CHECK(88, 20), TURRET(100, 7, 4), DOOR(103, 2, 104, 20, 4), GOAL(107, 20),
    RAM(36, 5), END
};

static const LevelItem s22[] = {
    SHELL(124), START(4, 21), FLOOR(1, 122),
    // Introduce: controvento non si avanza. Un peso spegne la ventola... se la ventola è legata al pulsante.
    PLATE(10, 21, 3, 12, 0), WIND(20, 2, 34, 20, 5, 2), FILL(18, 2, 36, 12, T_SOLID), LASER(27, 13, DOWN, 0), DOOR(38, 2, 39, 20, 0), CHECK(42, 20),
    // Verifica: due correnti in fila, su e poi avanti.
    FAN(48, 8, 51, 20, 5), WIND(46, 3, 66, 12, 5, 1), FILL(54, 22, 62, 23, T_HAZARD), FILL(54, 21, 62, 21, T_EMPTY), JAM(43, 80, 31), CHECK(77, 20),
    // Combina: accendi la corrente a tempo e vola via.
    BUTTON(86, 21, 3, 6, 1), FAN(94, 6, 98, 20, 1), FILL(100, 9, 122, 20, T_SOLID), JAM(81, 122, 31), GOAL(117, 8),
    RAM(63, 5), END
};

static const LevelItem s23[] = {
    SHELL(118), START(4, 21), FLOOR(1, 116),
    // Lo scanner cancella ciò che compili, non ciò che ti dà l'impianto.
    BUTTON(9, 21, 3, 0, 0), DROP_BALL(15, 2, 20, 0, M_METAL, 0), FILL(24, 2, 24, 20, T_SCAN), FILL(25, 2, 38, 20, T_READONLY), PLATE(30, 21, 7, 12, 1), FILL(37, 2, 37, 20, T_GRATE), DOOR(40, 2, 41, 20, 1), CHECK(44, 20),
    // La palla si incastra sopra il raggio e lo spegne.
    JAM(44, 69, 1 << M_METAL), BUTTON(46, 21, 3, 0, 2), DROP_BALL(52, 2, 24, 0, M_METAL, 2), FILL(56, 2, 68, 20, T_READONLY), FILL(60, 21, 62, 21, T_READONLY), LASER(61, 22, UP, 5), CHECK(70, 20),
    // Dall'alto: spingila giù dal gradone, sulla torretta.
    FILL(77, 13, 86, 20, T_SOLID), FILL(77, 2, 97, 12, T_READONLY), FILL(87, 13, 97, 20, T_READONLY), BUTTON(78, 13, 2, 0, 3), DROP_BALL(82, 2, 20, 0, M_METAL, 3), SOFT_TURRET(90, 19, 4), DOOR(98, 2, 99, 20, 4), GOAL(111, 20),
    RAM(64, 6), END
};

static const LevelItem s24[] = {
    SHELL(124), START(4, 21), FLOOR(1, 122),
    // Una corsa: il primo pulsante deve essere ancora acceso quando premi il secondo.
    BUTTON(8, 21, 3, 7, 0), FILL(16, 19, 17, 20, T_SOLID), FILL(22, 21, 26, 21, T_EMPTY), FILL(22, 22, 26, 23, T_HAZARD), BUTTON(33, 21, 3, 4, 0), FILL(12, 2, 36, 20, T_READONLY), DOOR(42, 2, 43, 20, 0), CHECK(46, 20),
    // A catena: ogni pulsante accende quello che serve per il successivo.
    JAM(44, 80, 31), BUTTON(49, 21, 3, 7, 1), FAN(58, 7, 62, 20, 1), FILL(64, 9, 70, 20, T_SOLID), BUTTON(66, 9, 2, 5, 2), DOOR(80, 2, 81, 20, 2), CHECK(84, 20),
    // La torretta tiene chiusa l'uscita, il raggio si spegne solo a tempo.
    BUTTON(86, 21, 3, 7, 3), FILL(94, 19, 95, 20, T_SOLID), TURRET(104, 7, 4), LASER(100, 1, DOWN, 3), DOOR(110, 2, 111, 20, 4), GOAL(118, 20),
    LASER(75, 1, DOWN, 2), // chi arriva tardi alla porta torna al checkpoint invece di restare chiuso
    RAM(67, 4), END
};

static const LevelItem s25[] = {
    SHELL(124), START(4, 21), FLOOR(1, 12), FILL(13, 22, 98, 23, T_HAZARD),
    // Una scalata sopra il vuoto: aria, gomma, vento, aerogel.
    FAN(14, 8, 17, 20, 5), FILL(19, 10, 28, 11, T_SOLID), CHECK(23, 9),
    FILL(44, 10, 54, 11, T_SOLID), CHECK(48, 9),
    WIND(55, 3, 70, 13, 5, 1), FILL(69, 16, 87, 17, T_SOLID), JAM(55, 72, 31), CHECK(76, 15),
    JAM(73, 96, 1 << M_RUBBER), FILL(74, 2, 87, 9, T_READONLY), FILL(88, 6, 94, 23, T_SOLID), CHECK(88, 5),
    // Montacarichi: in cima serve un peso, ma lassù non si disegna. Sale con te.
    FILL(89, 2, 93, 5, T_READONLY), PLATE(90, 6, 3, 12, 1), DOOR(94, 2, 94, 5, 1),
    FLOOR(95, 122), TURRET(112, 11, 0), DOOR(114, 2, 115, 20, 0), GOAL(118, 20),
    RAM(36, 5), END
};

static const LevelItem s26[] = {
    SHELL(112), START(4, 21), FLOOR(1, 110), JAM(1, 57, 1 << M_METAL),
    // La palla di metallo chiude il circuito cadendo in buca.
    BUTTON(9, 21, 3, 0, 0), DROP_BALL(15, 2, 24, 0, M_METAL, 0), FILL(19, 2, 34, 20, T_READONLY), FILL(25, 21, 27, 21, T_READONLY), TERMINALS(24, 21, 28, 21, 1), DOOR(36, 2, 37, 20, 1), CHECK(40, 20),
    // Colpo di sponda sulla torretta, che intanto ti vede.
    BUTTON(46, 21, 3, 0, 2), DROP_BALL(54, 2, 20, 0, M_METAL, 2), FILL(58, 2, 73, 20, T_READONLY), FILL(74, 2, 74, 20, T_GRATE), SOFT_TURRET(66, 19, 3), FILL(63, 19, 63, 20, T_SOLID), DOOR(76, 2, 77, 20, 3), CHECK(80, 20),
    // Buca doppia: la prima palla la metti tu, la seconda l'impianto.
    BUTTON(83, 21, 3, 0, 4), DROP_BALL(89, 2, 24, 0, M_METAL, 4), FILL(94, 21, 96, 22, T_EMPTY), TERMINALS(93, 22, 97, 22, 6), PLATE(100, 21, 3, 12, 6), DOOR(104, 2, 105, 20, 6), GOAL(107, 20),
    RAM(70, 6), END
};

static const LevelItem s27[] = {
    SHELL(108), START(4, 21), FLOOR(1, 106),
    // Premi e corri sulla leva: il peso arriva dopo.
    BUTTON(10, 21, 3, 0, 0), DROP_CRATE(21, 2, 24, 20, M_METAL, 0), SEESAW(20, 19, 68, M_METAL), FILL(8, 2, 33, 20, T_READONLY), FILL(29, 15, 36, 20, T_SOLID), CHECK(33, 14),
    // Qui la leva non c'è: la cassa che cade serve da gradino, se sotto trova una base.
    JAM(37, 66, 1 << M_RUBBER | 1 << M_AEROGEL), BUTTON(42, 21, 3, 0, 1), DROP_CRATE(49, 2, 24, 20, M_METAL, 1), FILL(37, 2, 56, 17, T_READONLY), FILL(57, 2, 65, 13, T_READONLY), FILL(57, 14, 65, 20, T_SOLID), CHECK(62, 13),
    // La cassa tiene il pulsante, l'aria fa il resto... ma il raggio va coperto prima.
    BUTTON(69, 21, 3, 0, 2), DROP_CRATE(76, 2, 24, 0, M_METAL, 2), PLATE(75, 21, 3, 12, 3), FAN(84, 5, 88, 20, 3), LASER(80, 12, RIGHT, 5), FILL(90, 8, 106, 20, T_SOLID), JAM(66, 106, 1 << M_RUBBER | 1 << M_AEROGEL), GOAL(101, 7),
    RAM(62, 4), END
};

static const LevelItem s28[] = {
    SHELL(116), START(4, 21), FLOOR(1, 114),
    // Un solo varco per difendersi, due torrette.
    FILL(9, 2, 40, 20, T_READONLY), FILL(13, 2, 19, 20, T_EMPTY), TURRET(31, 6, 0), TURRET(33, 15, 0), DOOR(36, 2, 37, 20, 0), CHECK(42, 20),
    // Una si riflette, l'altra si schiaccia.
    BUTTON(45, 21, 3, 0, 1), FILL(50, 2, 66, 20, T_READONLY), DROP_BALL(57, 2, 20, 0, M_METAL, 1), SOFT_TURRET(57, 19, 2), FILL(53, 18, 53, 20, T_SOLID), TURRET(62, 8, 2), DOOR(68, 2, 69, 20, 2), CHECK(73, 20),
    // Fuori di corsa.
    BUTTON(76, 21, 3, 6, 3), LASER(84, 1, DOWN, 3), LASER(88, 1, DOWN, 3), LASER(92, 1, DOWN, 3), TURRET(102, 12, 4), DOOR(105, 2, 106, 20, 4), GOAL(110, 20),
    RAM(54, 7), END
};

static const LevelItem s29[] = {
    SHELL(116), START(4, 21), FLOOR(1, 114),
    // Un materiale per stanza. Solo ghiaccio: pietre su un fiume di luce.
    JAM(0, 37, ALL_BUT(M_ICE)), FILL(14, 18, 15, 20, T_SOLID), LASER(15, 19, RIGHT, 5), PLATE(19, 21, 3, 1, 0), FILL(29, 18, 30, 20, T_SOLID), RECEIVER(29, 19, 0), DOOR(38, 2, 39, 20, 0), CHECK(42, 20),
    // Solo polimero: gradino, peso e scudo.
    JAM(40, 72, ALL_BUT(M_POLYMER)), FILL(50, 15, 55, 20, T_SOLID), FILL(46, 2, 55, 14, T_READONLY), CHECK(53, 14), PLATE(60, 21, 3, 1, 1), PLATE(68, 21, 3, 1, 1), DOOR(74, 2, 75, 20, 1), CHECK(77, 20),
    // Solo aerogel: una lastra troppo pesante per un blocco solo, poi coperture.
    JAM(76, 115, ALL_BUT(M_AEROGEL)), FILL(79, 18, 81, 20, T_SOLID), FILL(92, 18, 94, 20, T_SOLID), FILL(79, 7, 94, 8, T_SOLID), FILL(79, 9, 94, 16, T_READONLY),
    CRATE(81, 16, 96, 8, M_METAL), TERMINALS(81, 9, 92, 9, 2), DOOR(96, 2, 97, 20, 2), CHECK(99, 20), LASER(103, 1, DOWN, 5), LASER(108, 1, DOWN, 5), GOAL(112, 20),
    RAM(101, 7), END
};

static const LevelItem s30[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Rampa, palla e buca: la luce si spegne da sola.
    BUTTON(8, 21, 3, 0, 0), DROP_BALL(18, 2, 24, 0, M_METAL, 0), FILL(17, 21, 19, 22, T_EMPTY), FILL(26, 2, 38, 20, T_READONLY), FILL(31, 21, 33, 21, T_READONLY), LASER(32, 22, UP, 5), TERMINALS(30, 21, 34, 21, 1), DOOR(39, 2, 40, 20, 1), CHECK(43, 20),
    // Colonna tua, cassa dell'impianto, torretta oltre il muro.
    JAM(41, 60, 1 << M_RUBBER | 1 << M_AEROGEL), BUTTON(45, 21, 3, 0, 2), DROP_CRATE(52, 2, 24, 20, M_METAL, 2), FILL(44, 2, 59, 17, T_READONLY), FILL(60, 14, 67, 20, T_SOLID), CHECK(62, 13), TURRET(82, 4, 3), DOOR(84, 2, 85, 20, 3), CHECK(88, 20),
    // A tempo: l'aria, il raggio, il vento. Poi il nucleo.
    BUTTON(90, 21, 3, 7, 4), FAN(97, 7, 101, 20, 4), LASER(94, 12, RIGHT, 4), WIND(97, 3, 116, 10, 4, 1), FILL(103, 22, 113, 23, T_HAZARD), FILL(103, 21, 113, 21, T_EMPTY), JAM(86, 127, 31), GOAL(121, 20),
    RAM(64, 5), END
};

const Level levels[] = {
    { "GOMMA", "TRACCIA UNA BARRA", "E RIMBALZACI SOPRA", 96, s01, 1 },
    { "POLIMERO", "CHIUDI IL TRATTO", "OGNI FORMA CHIUSA CADE", 128, s02, 1 },
    { "METALLO", "PESA E CONDUCE", "PULSANTI ROSSI: SERVE MASSA", 128, s03, 3 },
    { "MENSOLA", "LA GOMMA STA SOSPESA", "E REGGE CIO' CHE CI APPOGGI", 128, s04, 7 },
    { "GHIACCIO", "IL TEMPO SCORRE", "IL GHIACCIO SI SCIOGLIE", 128, s05, 7 },
    { "AEROGEL", "LEGGERO MA FORTE", "PIU' E' GRANDE, PIU' SOLLEVA", 128, s06, 15 },
    { "NUCLEO", "TUTTO INSIEME", "CIO' CHE SI SCIOGLIE LASCIA ANDARE", 128, s07, 31 },
    { "CATAPULTA", "UN PESO SU UN LATO", "TU SULL'ALTRO", 112, s08, 31 },
    { "CATENA", "UN PEZZO NON BASTA", "CONTATTO DOPO CONTATTO", 128, s09, 31 },
    { "FILTRO", "COSA PASSA E COSA NO", "", 128, s10, 31 },
    { "ECONOMIA", "LA MEMORIA E' POCA", "PICCOLO PUO' BASTARE", 128, s11, 31 },
    { "STAFFETTA", "PREPARA, POI CORRI", "IL GHIACCIO NON ASPETTA", 128, s12, 31 },
    { "FLIPPER", "UNA SPONDA DI GOMMA", "MANDA LA PALLA DI LA'", 88, s13, 31 },
    { "KERNEL", "TUTTO QUELLO CHE SAI", "", 128, s14, 31 },
    { "EROGATORE", "PREMI IL PULSANTE", "RIPREMI PER RICHIAMARE LA PALLA", 118, s15, 31 },
    { "RAMPA", "DISEGNA UN TRIANGOLO", "E FALLA ROTOLARE", 116, s16, 31 },
    { "STANZA BIANCA", "QUI NON SI DISEGNA", "USA QUELLO CHE TROVI", 124, s17, 31 },
    { "CRONOMETRO", "PRIMA PREPARA", "LA BARRA GIALLA E' IL TEMPO", 124, s18, 31 },
    { "CORRENTE", "L'ARIA SOLLEVA", "MA NON IL METALLO", 124, s19, 31 },
    { "FINESTRE", "SI DISEGNA SOLO", "FUORI DAL VIOLA", 118, s20, 31 },
    { "PALLINA", "METTI LA SPONDA", "POI PREMI", 112, s21, 31 },
    { "GALLERIA", "IL VENTO TI PORTA", "O TI FERMA", 124, s22, 31 },
    { "SCORTA", "ACCOMPAGNA LA PALLA", "LO SCANNER NON LA CANCELLA", 118, s23, 31 },
    { "A CATENA", "NON FERMARTI", "OGNI PULSANTE ACCENDE IL PROSSIMO", 124, s24, 31 },
    { "TORRE", "NON GUARDARE GIU'", "", 124, s25, 31 },
    { "BILIARDO", "IN BUCA", "LA PALLA CONDUCE", 112, s26, 31 },
    { "CONTRAPPESO", "CORRI SULLA LEVA", "IL PESO ARRIVA POCO DOPO", 108, s27, 31 },
    { "ASSEDIO", "SCEGLI DOVE FERMARTI", "", 116, s28, 31 },
    { "BLACKOUT", "UN SOLO MATERIALE", "DIVERSO IN OGNI STANZA", 116, s29, 31 },
    { "ORIGINE", "L'ULTIMO SETTORE", "", 128, s30, 31 },
};
const int level_count = sizeof levels / sizeof *levels;
