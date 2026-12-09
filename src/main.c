#include "config.h"
#include <stdio.h>
#include <string.h>

#ifdef TEAM_READY
int run(const Config *cfg);
#endif

int main(int argc, char **argv) {
    int check = argc == 3 && strcmp(argv[1], "--kontrol") == 0;
    if (!check && argc != 2) {
        fprintf(stderr, "Kullanım: %s [--kontrol] DOSYA\n", argv[0]);
        return 2;
    }
    Config cfg;
    if (!config_read(argv[argc-1], &cfg)) return 1;
    int rc = 0;
    if (check) {
        printf("Çalışma süresi: %u sn | İş parçacığı: %zu\n", cfg.duration_s, cfg.count);
        for (int b = 0; b < 2; b++)
            if (cfg.capacity[b]) printf("%c[%u]\n", 'A'+b, cfg.capacity[b]);
        for (size_t i = 0; i < cfg.count; i++) {
            const Worker *w = &cfg.workers[i];
            if (w->input >= 0) printf("%c>", 'A'+w->input);
            printf("%c%u", w->role, w->id);
            if (w->output >= 0) printf(">%c", 'A'+w->output);
            printf("  %u ms\n", w->period_ms);
        }
    } else {
#ifdef TEAM_READY
        rc = run(&cfg);
#else
        fprintf(stderr, "İşçi ve izleme modülleri henüz bağlanmadı. Yapılandırmayı --kontrol ile inceleyin.\n");
        rc = 2;
#endif
    }
    config_free(&cfg);
    return rc;
}
