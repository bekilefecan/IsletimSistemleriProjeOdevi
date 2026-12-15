#ifndef UTILS_H
#define UTILS_H
#include <stdatomic.h>
#include <stdbool.h>
#include <time.h>

/* Uyuyan veya kilit bekleyen bir işçinin durdurma isteğini denetleme aralığı.
   İşçi bu süre boyunca uyur, işlemciyi meşgul ederek beklemez. */
#define STOP_CHECK_MS 100u

/* pthread işlevleri errno kullanmaz, hata kodunu döndürür. Bozulmuş bir kilitle
   devam etmek yanlış ölçüm üreteceği için hata yazılır ve program sonlanır. */
void check_pthread(int rc, const char *operation);

/* Verilen saatte "şimdi + ms" anını döndürür (zamanlı beklemeler için). */
struct timespec deadline_after(clockid_t clock, unsigned ms);

/* ms kadar uyur. Uyku durdurma isteğiyle yarıda kalırsa false döner. */
bool sleep_ms(unsigned ms, atomic_bool *stop);
#endif
