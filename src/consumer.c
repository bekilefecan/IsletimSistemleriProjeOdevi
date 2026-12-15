#include "consumer.h"
#include "common/utils.h"

void consumer_run(const Worker *w, Buffer *input, Buffer *output, atomic_bool *stop) {
    int value;
    /* Öğe buffer_take içinde tampondan silinir ve giriş kilidi bırakılır. */
    while (buffer_take(input, w, &value)) {
        /* Hesaplama kilit dışında beklenir, diğer işçiler tamponu kullanabilir. */
        if (!sleep_ms(w->period_ms, stop)) return;
        /* Çıkış kilidi, giriş kilidi bırakıldıktan sonra istenir. Aynı anda iki
           kilit tutulmadığı için A>C>B ve B>C>A işçileri kilitlerde birbirini
           döngüsel olarak bekleyemez. Değerin artması aktarımı logda izletir. */
        if (output && !buffer_put(output, w, value + 1)) return;
    }
}
