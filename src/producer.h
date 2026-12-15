#ifndef PRODUCER_H
#define PRODUCER_H
#include "buffer.h"

/* Durdurma isteği gelene kadar her period_ms'de bir tamsayı üretip output'a ekler. */
void producer_run(const Worker *w, Buffer *output, atomic_bool *stop);
#endif
