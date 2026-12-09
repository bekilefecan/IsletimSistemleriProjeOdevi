#ifndef CONFIG_H
#define CONFIG_H
#include <stddef.h>

/* Tampon indisleri: A = 0, B = 1. Bağlantıda kullanılmayan uç = -1. */
typedef struct {
    char role;
    unsigned id, period_ms;
    int input, output;
    size_t route_line, period_line;
} Worker;

typedef struct {
    unsigned capacity[2], duration_s;
    Worker *workers;
    size_t count;
} Config;

/* Başarıda workers dizisinin sahibi çağırandır. Hatalar satır numarasıyla stderr'e gider. */
int config_read(const char *path, Config *cfg);
void config_free(Config *cfg);
#endif
