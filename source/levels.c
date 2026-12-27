// Settori. Coordinate in tile da 8 px; il pavimento standard è alla riga 21.
#include "game.h"
#define FILL(x, y, x2, y2, t) { OP_FILL, x, y, x2, y2, t, 0, 0 }
#define DOOR(x, y, x2, y2, g) { OP_FILL, x, y, x2, y2, T_DOOR, g, 0 }
#define START(x, y) { OP_START, x, y, 0, 0, 0, 0, 0 }
#define TURRET(x, y, g) { OP_ENTITY, x, y, 0, 0, E_TURRET, g, 0 }
#define SOFT_TURRET(x, y, g) { OP_ENTITY, x, y, 0, 0, E_TURRET, g, 1 } // senza corazza: si può schiacciare
#define JAM(x, x2, mask) { OP_JAM, x, 0, x2, 0, 0, 0, mask }
#define LASER(x, y, dir, g) { OP_ENTITY, x, y, 0, 0, E_LASER, g, dir }
#define PLATE(x, y, w, quarters, g) { OP_ENTITY, x, y, w, 0, E_PLATE, g, quarters }
#define TERMINALS(x, y, x2, y2, g) { OP_ENTITY, x, y, x2, y2, E_TERMINALS, g, 0 }
#define RECEIVER(x, y, g) { OP_ENTITY, x, y, 0, 0, E_RECEIVER, g, 0 }
#define LIBRARY(x, y, m) { OP_ENTITY, x, y, 0, 0, E_LIBRARY, 0, m }
#define RAM(x, y) { OP_ENTITY, x, y, 0, 0, E_RAM, 0, 0 }
#define PIN(x, y) { OP_ENTITY, x, y, 0, 0, E_PIN, 0, 0 }
#define CRATE(x, y, w, h, m) { OP_CRATE, x, y, w, h, m, 0, 0 }
#define BALL(x, y, d, m) { OP_BALL, x, y, d, d, m, 0, 0 }
#define SEESAW(x, y, w, m) { OP_SEESAW, x, y, w, 6, m, 0, 0 }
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
    SHELL(128), START(4, 21), FLOOR(1, 126), PIN(12, 18),
    // Terminali sospesi: solo una barra col perno resta in aria.
    TERMINALS(24, 13, 30, 13, 0), DOOR(38, 2, 39, 20, 0), CHECK(43, 20),
    // La membrana ferma te, non gli oggetti: fai rotolare un peso nel tunnel.
    FILL(56, 12, 72, 16, T_SOLID), FILL(70, 17, 72, 20, T_SOLID), FILL(56, 17, 56, 20, T_FIELD), FILL(57, 17, 69, 20, T_READONLY),
    PLATE(66, 21, 4, 10, 1), DOOR(76, 2, 77, 20, 1), CHECK(81, 20),
    // Dopo il muro, un circuito verticale: la stessa barra col perno, in piedi.
    FILL(96, 10, 101, 20, T_SOLID), CHECK(99, 9), TERMINALS(112, 8, 112, 14, 2), DOOR(118, 2, 119, 20, 2), GOAL(123, 20),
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
    JAM(14, 70, 1 << M_RUBBER), FILL(18, 2, 37, 16, T_READONLY), FILL(30, 6, 37, 20, T_SOLID), CHECK(34, 5),
    // Laser dal soffitto: solo l'aerogel resta appeso lassù a fare da scudo.
    LASER(52, 1, DOWN, 5), LASER(58, 1, DOWN, 5), LASER(64, 1, DOWN, 5), CHECK(69, 20),
    // Pulsante su una mensola, sotto una griglia che ferma gli oggetti ma non te.
    FILL(80, 10, 88, 10, T_SOLID), PLATE(83, 10, 3, 12, 0), DOOR(96, 2, 97, 20, 0),
    // Ultimo pozzo: un altro ascensore, ma con un raggio che taglia la salita.
    CHECK(101, 20), JAM(98, 127, 1 << M_RUBBER), FILL(114, 8, 126, 20, T_SOLID), LASER(98, 11, RIGHT, 5), GOAL(121, 7),
    RAM(46, 4), END
};

static const LevelItem s07[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Due lucchetti insieme: peso e circuito sospeso.
    PLATE(14, 21, 3, 12, 0), TERMINALS(24, 12, 30, 12, 0),
    DOOR(38, 2, 39, 20, 0), CHECK(43, 20),
    // Fossa lunga, laser dal soffitto e colonna protetta.
    FILL(50, 22, 75, 23, T_HAZARD), FILL(50, 21, 75, 21, T_EMPTY), FILL(59, 2, 60, 21, T_READONLY), LASER(62, 1, DOWN, 5), CHECK(78, 20),
    // Tunnel con membrana e torretta di guardia.
    FILL(88, 12, 101, 16, T_SOLID), FILL(99, 17, 101, 20, T_SOLID), FILL(88, 17, 88, 20, T_FIELD), FILL(89, 17, 98, 20, T_READONLY),
    PLATE(95, 21, 4, 10, 1), TURRET(110, 7, 1), DOOR(116, 2, 117, 20, 1), GOAL(122, 20),
    RAM(94, 6), END
};

static const LevelItem s08[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126), JAM(0, 66, 1 << M_RUBBER | 1 << M_AEROGEL),
    // Introduce: leva già pronta, si disegna solo il peso sul lato sinistro.
    SEESAW(20, 19, 64, M_METAL), FILL(25, 2, 33, 18, T_READONLY), FILL(29, 15, 33, 20, T_SOLID), CHECK(32, 14), FILL(34, 15, 36, 20, T_SOLID),
    // Verifica: la leva la costruisci tu, sotto la zona protetta.
    FILL(52, 2, 65, 15, T_READONLY), FILL(58, 15, 65, 20, T_SOLID), CHECK(62, 14),
    // Varia: qui la leva regge un peso, e serve tenerla giù per scoprire il pulsante.
    PLATE(76, 21, 3, 12, 0), CRATE(80, 18, 24, 24, M_POLYMER), TERMINALS(86, 12, 92, 12, 0),
    DOOR(97, 2, 98, 20, 0), CHECK(101, 20),
    // Combina: costruisci la leva e lanciati, senza aiuti.
    JAM(99, 127, 1 << M_RUBBER | 1 << M_AEROGEL), FILL(108, 2, 119, 13, T_READONLY), FILL(114, 15, 119, 20, T_SOLID), GOAL(123, 20),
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
    FILL(14, 18, 15, 20, T_SOLID), LASER(15, 19, RIGHT, 5), PLATE(19, 21, 3, 1, 0), PLATE(26, 21, 3, 1, 0), FILL(33, 18, 34, 20, T_SOLID), RECEIVER(33, 19, 0),
    FILL(41, 22, 48, 23, T_HAZARD), FILL(41, 21, 48, 21, T_EMPTY), FILL(58, 16, 61, 20, T_SOLID), DOOR(66, 2, 67, 20, 0), CHECK(71, 20),
    // Due torrette in fila dietro un raggio dal soffitto.
    LASER(80, 1, DOWN, 5), CHECK(82, 20), TURRET(104, 14, 1), TURRET(112, 6, 1), DOOR(114, 2, 115, 20, 1), GOAL(121, 20),
    RAM(83, 5), END
};

static const LevelItem s13[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Una palla di metallo, una sponda di gomma e una fossa in mezzo. Tu passi di sopra.
    FILL(24, 9, 46, 9, T_SOLID), FILL(24, 10, 24, 20, T_FIELD), FILL(25, 10, 44, 20, T_READONLY),
    FILL(27, 21, 31, 21, T_EMPTY), FILL(27, 22, 31, 23, T_HAZARD), FILL(45, 10, 46, 20, T_SOLID), PLATE(35, 21, 10, 9, 0),
    DOOR(24, 2, 25, 8, 0), CHECK(42, 8),
    // Dall'alto si schiaccia, dal basso si riflette.
    SOFT_TURRET(56, 19, 1), DOOR(66, 2, 67, 20, 1), CHECK(71, 20),
    // Stessa sponda, fossa più larga: contano altezza di caduta e angolo.
    FILL(88, 10, 88, 20, T_FIELD), FILL(88, 9, 104, 9, T_SOLID), FILL(89, 10, 102, 20, T_READONLY), FILL(91, 21, 96, 21, T_EMPTY), FILL(91, 22, 96, 23, T_HAZARD),
    FILL(103, 10, 104, 20, T_SOLID), PLATE(97, 21, 6, 9, 2), DOOR(88, 2, 89, 8, 2), CHECK(100, 8), GOAL(122, 20),
    RAM(80, 4), END
};

static const LevelItem s14[] = {
    SHELL(128), START(4, 21), FLOOR(1, 126),
    // Ghiaccio nel raggio e circuito sospeso, poi si vola oltre prima che si sciolga.
    FILL(14, 18, 15, 20, T_SOLID), LASER(15, 19, RIGHT, 5), PLATE(19, 21, 3, 1, 0), FILL(29, 18, 30, 20, T_SOLID), RECEIVER(29, 19, 0), TERMINALS(19, 4, 24, 4, 0),
    DOOR(36, 2, 37, 20, 0), CHECK(40, 20),
    // Catapulta da costruire, con una torretta che aspetta dall'altra parte.
    JAM(41, 57, 1 << M_RUBBER | 1 << M_AEROGEL), FILL(52, 2, 57, 13, T_READONLY), FILL(58, 15, 65, 20, T_SOLID), TURRET(76, 6, 1), DOOR(80, 2, 81, 20, 1), CHECK(84, 20),
    // Oltre lo scanner si arriva a mani vuote: specchio, peso e circuito con la stessa memoria.
    FILL(90, 2, 90, 20, T_SCAN), PLATE(96, 21, 3, 12, 2), TERMINALS(100, 20, 106, 20, 2), TURRET(112, 6, 2), DOOR(116, 2, 117, 20, 2), GOAL(122, 20),
    RAM(69, 4), END
};

const Level levels[] = {
    { "GOMMA", "TRACCIA UNA BARRA", "E RIMBALZACI SOPRA", 96, s01, 1, 0 },
    { "POLIMERO", "CHIUDI IL TRATTO", "UN QUADRATO O UN CERCHIO CADONO", 128, s02, 1, 0 },
    { "METALLO", "PESA E CONDUCE", "PULSANTI ROSSI: SERVE MASSA", 128, s03, 3, 0 },
    { "PERNO", "FISSA E FAI RUOTARE", "LA BARRA RESTA SOSPESA", 128, s04, 7, 0 },
    { "GHIACCIO", "IL TEMPO SCORRE", "IL GHIACCIO SI SCIOGLIE", 128, s05, 7, 1 },
    { "AEROGEL", "PIU' LEGGERO DELL'ARIA", "SALTACI SOPRA PRIMA CHE SALGA", 128, s06, 15, 1 },
    { "NUCLEO", "TUTTO INSIEME", "", 128, s07, 31, 1 },
    { "CATAPULTA", "UN PESO SU UN LATO", "TU SULL'ALTRO", 128, s08, 31, 1 },
    { "CATENA", "UN PEZZO NON BASTA", "CONTATTO DOPO CONTATTO", 128, s09, 31, 1 },
    { "FILTRO", "COSA PASSA E COSA NO", "", 128, s10, 31, 1 },
    { "ECONOMIA", "LA MEMORIA E' POCA", "PICCOLO PUO' BASTARE", 128, s11, 31, 1 },
    { "STAFFETTA", "PREPARA, POI CORRI", "IL GHIACCIO NON ASPETTA", 128, s12, 31, 1 },
    { "FLIPPER", "UNA SPONDA DI GOMMA", "MANDA LA PALLA DI LA'", 128, s13, 31, 1 },
    { "KERNEL", "TUTTO QUELLO CHE SAI", "", 128, s14, 31, 1 },
};
const int level_count = sizeof levels / sizeof *levels;
