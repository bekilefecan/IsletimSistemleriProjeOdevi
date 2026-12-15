#include "producer.h"
#include "common/utils.h"
#include <stdlib.h>

void producer_run(const Worker *w, Buffer *output, atomic_bool *stop) {
    /* rand() ortak durum kullanır. rand_r ile her üreticinin durumu kendisindedir. */
    unsigned seed = w->id;
    do {
        int value = rand_r(&seed) % 100 + 1;
        /* Tampon doluysa bekleme buffer_put içinde, koşul değişkeninde olur. */
        if (!buffer_put(output, w, value)) return;
        /* Üretim aralığı beklenirken hiçbir kilit tutulmaz. */
    } while (sleep_ms(w->period_ms, stop));
}
