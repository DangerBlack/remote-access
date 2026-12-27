// Testi nelle due lingue. Nel codice restano in italiano: tr() li traduce quando si disegnano.
#ifndef LANG_H
#define LANG_H
enum { LANG_IT, LANG_EN, LANGUAGES };
extern int language;
extern const char *tr_missing; // ultimo testo senza traduzione, per i test
const char *tr(const char *italian);
#endif
