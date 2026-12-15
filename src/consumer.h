#ifndef CONSUMER_H
#define CONSUMER_H
#include "buffer.h"

/* Durdurma isteği gelene kadar input'tan öğe alır ve period_ms boyunca işler.
   output NULL değilse işlenen öğeyi ona aktarır. */
void consumer_run(const Worker *w, Buffer *input, Buffer *output, atomic_bool *stop);
#endif
