/* İzleme modülü: olay kaydı, ölçümler, kilitlenme tespiti ve Deney 3.
   Ortam değişkenleri:
     LOG=2     bütün olaylar (varsayılan)
     LOG=1     yalnız üretim/tüketim/aktarım ve kilitlenme
     LOG=0     yalnız özet ve kilitlenme
     DENEY3=1  C1 ve C2, A ve B kilitlerini zıt sırada ister */
#include "events.h"
#include "common/utils.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REASONS 4           /* WaitReason değer sayısı */
#define HOLD_MS 100u        /* Deney 3: ikinci kilitten önceki bekleme */

typedef struct {
    unsigned long produced, consumed;
    unsigned long waits[REASONS];
    double wait_s[REASONS];
    struct timespec since;  /* Süren beklemenin başlangıcı */
    int wants;              /* Beklediği kilit (0/1), yoksa -1 */
    WaitReason waiting;     /* Şu an neden bloke; değilse WAIT_NONE */
    int waiting_on;         /* Bloke olduğu tampon */
    bool in_deadlock;
} Stats;

/* Aşağıdaki durumun tamamını mon korur. */
static pthread_mutex_t mon = PTHREAD_MUTEX_INITIALIZER;
static const Config *config;
static Stats *stats;
static int owner[2] = {-1, -1};     /* Kilidi tutan işçinin indisi */
static struct timespec t_start, t_end, t_deadlock;
static bool ended;
static unsigned long deadlocks;
static int log_level = 2;

static double seconds(struct timespec from, struct timespec to) {
    return (double)(to.tv_sec - from.tv_sec) + (double)(to.tv_nsec - from.tv_nsec) / 1e9;
}

static struct timespec now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) { perror("clock_gettime"); exit(EXIT_FAILURE); }
    return t;
}

int monitor_open(const Config *cfg) {
    stats = calloc(cfg->count, sizeof(*stats));
    if (!stats) { perror("calloc"); return 0; }
    for (size_t i = 0; i < cfg->count; i++) stats[i].wants = -1;
    config = cfg;
    const char *level = getenv("LOG");
    if (level) log_level = atoi(level);
    /* Büyük tampon: kilit altında yapılan yazmalar kısa sürsün. */
    setvbuf(stdout, NULL, _IOFBF, 1 << 20);
    t_start = now();
    return 1;
}

static void log_event(const Event *e) {
    static const char *reason[] = {"", "kilit", "dolu tampon", "boş tampon"};
    const Worker *w = e->worker;
    bool item = e->type == EVENT_PRODUCED || e->type == EVENT_CONSUMED;
    if (log_level < (item ? 1 : 2)) return;

    printf("[%10.6f] %c%-2u %c ", seconds(t_start, e->time), w->role, w->id, 'A' + e->buffer);
    switch (e->type) {
    case EVENT_PRODUCED:
    case EVENT_CONSUMED:
        printf("%s: %d (%u/%u)\n",
               e->type == EVENT_CONSUMED ? "tüketti" : w->role == 'C' ? "aktardı" : "üretti",
               e->value, e->count, e->capacity);
        break;
    case EVENT_LOCK_ACQUIRED: puts("kilidi aldı"); break;
    case EVENT_LOCK_RELEASED: puts("kilidi bırakıyor"); break;
    case EVENT_WAIT_BEGIN: printf("bekliyor: %s\n", reason[e->reason]); break;
    case EVENT_WAIT_END:
        printf("bekleme bitti: %s%s\n", reason[e->reason], e->stopped ? " (durduruldu)" : "");
        break;
    }
}

/* Bekle-ara grafiği: start'ın istediği kilidin sahibi, onun istediği kilidin
   sahibi, ... zinciri start'a dönüyorsa kilitlenme vardır. */
static bool in_cycle(int start) {
    int w = start;
    for (size_t step = 0; step < config->count; step++) {
        if (stats[w].wants < 0) return false;
        w = owner[stats[w].wants];
        if (w < 0) return false;
        if (w == start) return true;
    }
    return false;
}

/* Tespit anındaki durum: her kilidin sahibi, o kilit için yarışanlar
   (kaynak çekişmesi) ve bütün bloke işçiler. */
static void print_blocked(void) {
    static const char *why[] = {"", "kilit", "dolu tampon", "boş tampon"};
    for (int b = 0; b < 2; b++) {
        if (owner[b] < 0) continue;
        const Worker *o = &config->workers[owner[b]];
        unsigned n = 0;
        for (size_t i = 0; i < config->count; i++)
            n += stats[i].wants == b;
        printf("    %c kilidi: sahibi %c%u, bekleyen %u işçi\n", 'A' + b, o->role, o->id, n);
    }
    printf("    Bloke işçiler:");
    for (size_t i = 0; i < config->count; i++) {
        if (stats[i].waiting == WAIT_NONE) continue;
        const Worker *x = &config->workers[i];
        printf(" %c%u(%c %s)", x->role, x->id, 'A' + stats[i].waiting_on, why[stats[i].waiting]);
    }
    putchar('\n');
}

static void report_deadlock(int start, struct timespec at) {
    if (stats[start].in_deadlock) return;
    if (!deadlocks++) t_deadlock = at;
    printf("[%10.6f] *** KİLİTLENME:", seconds(t_start, at));
    int w = start;
    do {
        const Worker *x = &config->workers[w];
        int b = stats[w].wants;
        const Worker *o = &config->workers[owner[b]];
        printf(" %c%u %c kilidini bekliyor (sahibi %c%u);", x->role, x->id, 'A' + b, o->role, o->id);
        stats[w].in_deadlock = true;
        w = owner[b];
    } while (w != start);
    puts(" ***");
    print_blocked();
    fflush(stdout);
}

void monitor_event(const Event *e) {
    check_pthread(pthread_mutex_lock(&mon), "pthread_mutex_lock");
    int w = (int)(e->worker - config->workers);
    Stats *s = &stats[w];
    bool counted = !ended || seconds(e->time, t_end) >= 0; /* Ölçüm süresi içinde mi */
    log_event(e);

    switch (e->type) {
    case EVENT_PRODUCED: if (counted) s->produced++; break;
    case EVENT_CONSUMED: if (counted) s->consumed++; break;
    case EVENT_LOCK_ACQUIRED: owner[e->buffer] = w; break;
    case EVENT_LOCK_RELEASED: owner[e->buffer] = -1; break;
    case EVENT_WAIT_BEGIN:
        s->since = e->time;
        s->waiting = e->reason;
        s->waiting_on = e->buffer;
        if (counted) s->waits[e->reason]++;
        if (e->reason == WAIT_LOCK) {
            s->wants = e->buffer;
            if (in_cycle(w)) report_deadlock(w, e->time);
        } else {
            owner[e->buffer] = -1;  /* pthread_cond_wait kilidi bırakır */
        }
        break;
    case EVENT_WAIT_END: {
        /* Süre dolduktan sonraki bekleme ölçüme katılmaz. */
        double d = seconds(s->since, counted ? e->time : t_end);
        if (d > 0) s->wait_s[e->reason] += d;
        s->waiting = WAIT_NONE;
        if (e->reason == WAIT_LOCK) { s->wants = -1; s->in_deadlock = false; }
        else owner[e->buffer] = w;
        break;
    }
    }
    check_pthread(pthread_mutex_unlock(&mon), "pthread_mutex_unlock");
}

void monitor_stop(void) {
    check_pthread(pthread_mutex_lock(&mon), "pthread_mutex_lock");
    t_end = now();
    ended = true;
    check_pthread(pthread_mutex_unlock(&mon), "pthread_mutex_unlock");
}

void monitor_close(void) {
    double duration = seconds(t_start, t_end);
    unsigned long produced = 0, moved = 0, consumed = 0, waits[REASONS] = {0};
    double wait_s[REASONS] = {0};

    printf("\n===== ÖZET =====\nÖlçüm süresi: %.3f sn\n\n", duration);
    printf("İşçi   Üretim/aktarım  Tüketim |  Kilit bekl.(sn)  Dolu bekl.(sn)  Boş bekl.(sn) | Bloke (sn)     %%\n");
    for (size_t i = 0; i < config->count; i++) {
        const Worker *w = &config->workers[i];
        const Stats *s = &stats[i];
        double blocked = s->wait_s[WAIT_LOCK] + s->wait_s[WAIT_NOT_FULL] + s->wait_s[WAIT_NOT_EMPTY];
        printf("%c%-4u  %14lu  %7lu |  %16.3f  %14.3f  %13.3f | %10.3f  %5.1f\n",
               w->role, w->id, s->produced, s->consumed, s->wait_s[WAIT_LOCK],
               s->wait_s[WAIT_NOT_FULL], s->wait_s[WAIT_NOT_EMPTY], blocked,
               100 * blocked / duration);
        if (w->role == 'P') produced += s->produced;
        else moved += s->produced;
        consumed += s->consumed;
        for (int r = 1; r < REASONS; r++) { waits[r] += s->waits[r]; wait_s[r] += s->wait_s[r]; }
    }

    printf("\nÜretilen: %lu | Aktarılan: %lu | Tüketilen: %lu\n", produced, moved, consumed);
    printf("Verim: %.2f tüketim/sn, %.2f üretim/sn\n", (double)consumed / duration,
           (double)produced / duration);

    static const char *name[] = {"", "Kilit", "Dolu tampon", "Boş tampon"};
    unsigned long n = 0;
    double total = 0;
    for (int r = 1; r < REASONS; r++) {
        printf("%s beklemesi: %lu kez, ortalama %.3f ms\n", name[r], waits[r],
               waits[r] ? 1000 * wait_s[r] / (double)waits[r] : 0.0);
        n += waits[r];
        total += wait_s[r];
    }
    printf("Genel ortalama bekleme: %.3f ms\n", n ? 1000 * total / (double)n : 0.0);
    printf("Kilitlenme: %lu kez (%.2f / dakika)\n", deadlocks, 60 * (double)deadlocks / duration);
    if (deadlocks)
        printf("İlk kilitlenme: %.3f. sn, süre sonuna kadar %.3f sn\n",
               seconds(t_start, t_deadlock), seconds(t_deadlock, t_end));
    fflush(stdout);
    free(stats);
    stats = NULL;
}

/* Deney 3: C1 kilitleri A, B sırasıyla; C2 ise B, A sırasıyla ister. */
bool deadlock_work(const Worker *worker, Buffer buffers[2], atomic_bool *stop) {
    const char *on = getenv("DENEY3");
    if (!on || strcmp(on, "1") != 0) return false;
    if (worker->role != 'C' || worker->id > 2) return false;
    if (!buffers[0].capacity || !buffers[1].capacity) return false;

    Buffer *first = &buffers[worker->id == 1 ? 0 : 1];
    Buffer *second = &buffers[worker->id == 1 ? 1 : 0];
    while (buffer_lock(first, worker)) {
        /* Diğer işçi kendi ilk kilidini alabilsin diye beklenir. */
        if (sleep_ms(HOLD_MS, stop) && buffer_lock(second, worker)) {
            buffer_unlock(second, worker);
        }
        buffer_unlock(first, worker);
        if (!sleep_ms(worker->period_ms, stop)) break;
    }
    return true;
}
