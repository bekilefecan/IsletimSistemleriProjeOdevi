#include "team.h"
#include "buffer.h"
#include "consumer.h"
#include "events.h"
#include "producer.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

struct Team {
    Buffer buffers[2]; /* A = 0, B = 1. Tanımsız tamponun kapasitesi 0 kalır. */
    atomic_bool stop;
    bool monitored;
};

static void close_buffers(Team *team) {
    for (int i = 0; i < 2; i++) buffer_close(&team->buffers[i]);
}

/* Fatih'in modülünü başlatır. Hiç bağlı değilse uyarır, yarım bağlıysa hata verir. */
static int open_monitor(Team *team, const Config *cfg) {
    int found = !!monitor_open + !!monitor_event + !!monitor_stop + !!monitor_close;
    if (!found) {
        fprintf(stderr, "UYARI: İzleme modülü bağlı değil. Olay kaydı, ölçüm ve "
                        "kilitlenme tespiti yapılmayacak.\n");
        return 1;
    }
    if (found != 4) {
        fprintf(stderr, "İzleme modülü eksik: events.h içindeki dört monitor_ "
                        "işlevinden %d tanesi yazılmış.\n", found);
        return 0;
    }
    team->monitored = monitor_open(cfg);
    return team->monitored;
}

Team *team_open(const Config *cfg) {
    Team *team = calloc(1, sizeof(*team));
    if (!team) { perror("calloc"); return NULL; }
    atomic_init(&team->stop, false);
    int ok = 1;
    for (int i = 0; ok && i < 2; i++)
        if (cfg->capacity[i])
            ok = buffer_open(&team->buffers[i], i, cfg->capacity[i], &team->stop);
    if (!ok || !open_monitor(team, cfg)) {
        close_buffers(team);
        free(team);
        return NULL;
    }
    return team;
}

/* run.c her işçi için ayrı bir pthread açar, burada yalnız role göre yönlendirilir. */
void team_work(Team *team, const Worker *worker) {
    if (deadlock_work && deadlock_work(worker, team->buffers, &team->stop)) return;
    Buffer *output = worker->output >= 0 ? &team->buffers[worker->output] : NULL;
    if (worker->role == 'P') producer_run(worker, output, &team->stop);
    else consumer_run(worker, &team->buffers[worker->input], output, &team->stop);
}

void team_stop(Team *team) {
    atomic_store(&team->stop, true);
    if (team->monitored) monitor_stop();
    /* Deney 3'te bir işçi A'yı tutarken B'nin koşulunda bekliyor olabilir. A'da
       takılıp kalmamak için tamponlar dönüşümlü denenir: B uyandırılınca o işçi
       çıkar, A'yı bırakır ve sonraki turda A'ya da ulaşılır. */
    bool woken[2] = {false, false};
    while (!woken[0] || !woken[1])
        for (int i = 0; i < 2; i++)
            if (!woken[i]) woken[i] = buffer_wake_all(&team->buffers[i]);
}

void team_close(Team *team) {
    if (team->monitored) monitor_close();
    close_buffers(team);
    free(team);
}
