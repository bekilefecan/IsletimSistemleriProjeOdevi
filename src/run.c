#include "team.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    pthread_mutex_t lock;
    int ready;
} StartGate;

typedef struct {
    Team *team;
    const Worker *worker;
    pthread_t thread;
    StartGate *gate;
} Task;

static void *entry(void *arg) {
    Task *task = arg;
    /* İlk oluşturulan işçi, son işçi hazır olmadan üretime başlayamaz. */
    pthread_mutex_lock(&task->gate->lock);
    int ready = task->gate->ready;
    pthread_mutex_unlock(&task->gate->lock);
    if (ready) team_work(task->team, task->worker);
    return NULL;
}

int run(const Config *cfg) {
    Task *tasks = calloc(cfg->count, sizeof(*tasks));
    if (!tasks) { perror("calloc"); return 1; }
    Team *team = team_open(cfg);
    if (!team) { free(tasks); return 1; }
    StartGate gate = {PTHREAD_MUTEX_INITIALIZER, 0};
    pthread_mutex_lock(&gate.lock);
    size_t started = 0;
    for (; started < cfg->count; started++) {
        tasks[started].team = team;
        tasks[started].worker = &cfg->workers[started];
        tasks[started].gate = &gate;
        int rc = pthread_create(&tasks[started].thread, NULL, entry, &tasks[started]);
        if (rc) { fprintf(stderr, "pthread_create: %s\n", strerror(rc)); break; }
    }
    /* Kurulum yarıda kalırsa işçiler eksik bir deney yürütmeden döner. */
    gate.ready = started == cfg->count;
    pthread_mutex_unlock(&gate.lock);
    if (gate.ready) {
        /* Deney süresi saniyedir. Sinyal uykuyu keserse kalan süreyi tamamla. */
        unsigned left = cfg->duration_s;
        while (left) left = sleep(left);
    }
    /* Kısmi başlatma durumunda yalnız oluşturulmuş iş parçacıklarını bekle. */
    team_stop(team);
    for (size_t i = 0; i < started; i++) {
        int rc = pthread_join(tasks[i].thread, NULL);
        if (rc) { fprintf(stderr, "pthread_join: %s\n", strerror(rc)); exit(EXIT_FAILURE); }
    }
    pthread_mutex_destroy(&gate.lock);
    team_close(team);
    free(tasks);
    return started == cfg->count ? 0 : 1;
}
