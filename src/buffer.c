#include "buffer.h"
#include "common/utils.h"
#include "events.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Ortak alanları doldurup olayı Fatih'in modülüne iletir. Modül yoksa bir şey yapmaz. */
static void notify(const Buffer *b, const Worker *w, Event e) {
    if (!monitor_event) return;
    if (clock_gettime(CLOCK_MONOTONIC, &e.time)) { perror("clock_gettime"); exit(EXIT_FAILURE); }
    e.worker = w;
    e.buffer = b->index;
    e.capacity = b->capacity;
    monitor_event(&e);
}

int buffer_open(Buffer *b, int index, unsigned capacity, atomic_bool *stop) {
    *b = (Buffer){.index=index, .stop=stop};
    b->items = calloc(capacity, sizeof(*b->items));
    if (!b->items) { perror("calloc"); return 0; }

    const char *step = "pthread_mutex_init";
    int rc = pthread_mutex_init(&b->lock, NULL);
    if (rc) goto fail_items;
    step = "pthread_cond_init";
    if ((rc = pthread_cond_init(&b->not_full, NULL))) goto fail_lock;
    if ((rc = pthread_cond_init(&b->not_empty, NULL))) goto fail_not_full;
    b->capacity = capacity; /* Sıfırdan farklı kapasite, tamponun hazır olduğunu gösterir. */
    return 1;

    /* Yalnız başarıyla oluşturulmuş kaynaklar, ters sırada bırakılır. */
fail_not_full:
    pthread_cond_destroy(&b->not_full);
fail_lock:
    pthread_mutex_destroy(&b->lock);
fail_items:
    fprintf(stderr, "%s: %s\n", step, strerror(rc));
    free(b->items);
    *b = (Buffer){0};
    return 0;
}

void buffer_close(Buffer *b) {
    if (!b->capacity) return; /* Yapılandırmada tanımlanmamış tampon */
    check_pthread(pthread_cond_destroy(&b->not_empty), "pthread_cond_destroy");
    check_pthread(pthread_cond_destroy(&b->not_full), "pthread_cond_destroy");
    check_pthread(pthread_mutex_destroy(&b->lock), "pthread_mutex_destroy");
    free(b->items);
    *b = (Buffer){0};
}

bool buffer_lock(Buffer *b, const Worker *w) {
    if (atomic_load(b->stop)) return false;

    /* Önce beklemeden denenir. Böylece yalnız gerçek çekişme bekleme sayılır. */
    int rc = pthread_mutex_trylock(&b->lock);
    if (rc == EBUSY) {
        notify(b, w, (Event){.type=EVENT_WAIT_BEGIN, .reason=WAIT_LOCK});
        /* Kilitlenmede kilit hiç açılmaz. Süresiz pthread_mutex_lock burada
           program kapanışını da durdururdu, bu yüzden bekleme zamanlıdır.
           pthread_mutex_timedlock yalnız CLOCK_REALTIME ile çalışır. */
        do {
            struct timespec until = deadline_after(CLOCK_REALTIME, STOP_CHECK_MS);
            rc = pthread_mutex_timedlock(&b->lock, &until);
        } while (rc == ETIMEDOUT && !atomic_load(b->stop));

        bool stopped = atomic_load(b->stop);
        notify(b, w, (Event){.type=EVENT_WAIT_END, .reason=WAIT_LOCK, .stopped=stopped});
        if (stopped) {
            /* Kilit tam kapanışta alındıysa yeni iş yapılmadan geri verilir. */
            if (!rc) check_pthread(pthread_mutex_unlock(&b->lock), "pthread_mutex_unlock");
            return false;
        }
    }
    check_pthread(rc, "pthread_mutex_lock");
    notify(b, w, (Event){.type=EVENT_LOCK_ACQUIRED});
    return true;
}

void buffer_unlock(Buffer *b, const Worker *w) {
    /* Kilit henüz elimizdeyken bildirilir. Sonra bildirilseydi sıradaki işçinin
       "aldı" kaydı bizim "bıraktı" kaydımızın önüne geçebilirdi. */
    notify(b, w, (Event){.type=EVENT_LOCK_RELEASED});
    check_pthread(pthread_mutex_unlock(&b->lock), "pthread_mutex_unlock");
}

bool buffer_is_full(const Buffer *b) { return b->count == b->capacity; }
bool buffer_is_empty(const Buffer *b) { return b->count == 0; }

/* Dolu ve boş beklemesinin ortak gövdesi: blocked doğru olduğu sürece bekler. */
static bool wait_while(Buffer *b, const Worker *w, pthread_cond_t *cond,
                       bool (*blocked)(const Buffer *), WaitReason reason) {
    if (!blocked(b)) return true;
    notify(b, w, (Event){.type=EVENT_WAIT_BEGIN, .reason=reason});
    /* if yerine while: uyanma nedensiz olabilir veya boş yeri/öğeyi bu işçi
       kilidi yeniden alana kadar başkası kapmış olabilir. Koşul her seferinde
       kilit altında yeniden denetlenir. */
    while (blocked(b) && !atomic_load(b->stop))
        check_pthread(pthread_cond_wait(cond, &b->lock), "pthread_cond_wait");
    bool stopped = atomic_load(b->stop);
    notify(b, w, (Event){.type=EVENT_WAIT_END, .reason=reason, .stopped=stopped});
    return !stopped;
}

bool buffer_wait_not_full(Buffer *b, const Worker *w) {
    return wait_while(b, w, &b->not_full, buffer_is_full, WAIT_NOT_FULL);
}

bool buffer_wait_not_empty(Buffer *b, const Worker *w) {
    return wait_while(b, w, &b->not_empty, buffer_is_empty, WAIT_NOT_EMPTY);
}

void buffer_put_locked(Buffer *b, const Worker *w, int value) {
    b->items[b->tail] = value;
    b->tail = (b->tail + 1) % b->capacity;
    b->count++;
    notify(b, w, (Event){.type=EVENT_PRODUCED, .value=value, .count=b->count});
    /* Bir öğe yalnız bir tüketiciye yeter, tek işçiyi uyandırmak yeterlidir. */
    check_pthread(pthread_cond_signal(&b->not_empty), "pthread_cond_signal");
}

int buffer_take_locked(Buffer *b, const Worker *w) {
    int value = b->items[b->head];
    b->head = (b->head + 1) % b->capacity;
    b->count--;
    notify(b, w, (Event){.type=EVENT_CONSUMED, .value=value, .count=b->count});
    check_pthread(pthread_cond_signal(&b->not_full), "pthread_cond_signal");
    return value;
}

bool buffer_put(Buffer *b, const Worker *w, int value) {
    if (!buffer_lock(b, w)) return false;
    bool ready = buffer_wait_not_full(b, w);
    if (ready) buffer_put_locked(b, w, value);
    buffer_unlock(b, w);
    return ready;
}

bool buffer_take(Buffer *b, const Worker *w, int *value) {
    if (!buffer_lock(b, w)) return false;
    bool ready = buffer_wait_not_empty(b, w);
    if (ready) *value = buffer_take_locked(b, w);
    buffer_unlock(b, w);
    return ready;
}

bool buffer_wake_all(Buffer *b) {
    if (!b->capacity) return true;
    /* Kilit alınmadan uyarılsaydı, stop'u denetlemiş ama henüz uykuya dalmamış bir
       işçi uyarıyı kaçırabilirdi. Kilitlenmiş bir işçi kilidi tutuyor olabileceği
       için bekleme burada da süresiz değildir. */
    struct timespec until = deadline_after(CLOCK_REALTIME, STOP_CHECK_MS);
    int rc = pthread_mutex_timedlock(&b->lock, &until);
    if (rc == ETIMEDOUT) return false;
    check_pthread(rc, "pthread_mutex_timedlock");
    check_pthread(pthread_cond_broadcast(&b->not_full), "pthread_cond_broadcast");
    check_pthread(pthread_cond_broadcast(&b->not_empty), "pthread_cond_broadcast");
    check_pthread(pthread_mutex_unlock(&b->lock), "pthread_mutex_unlock");
    return true;
}
