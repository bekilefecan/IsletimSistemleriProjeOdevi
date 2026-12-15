#include "config.h"
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef struct { char *p; } Cursor;

static void spaces(Cursor *c) {
    while (isspace((unsigned char)*c->p)) c->p++;
}
static int token(Cursor *c, char ch) {
    spaces(c);
    if (*c->p != ch) return 0;
    c->p++;
    return 1;
}
static int end(Cursor *c) {
    spaces(c);
    return *c->p == '\0';
}
/* Birimler dosyadaki haliyle tutulur. Taşan sayılar sessizce küçültülmez. */
static int number(Cursor *c, unsigned *out) {
    unsigned n = 0;
    spaces(c);
    if (!isdigit((unsigned char)*c->p)) return 0;
    while (isdigit((unsigned char)*c->p)) {
        unsigned digit = (unsigned)(*c->p++ - '0');
        if (n > (UINT_MAX - digit) / 10) return 0;
        n = n * 10 + digit;
    }
    *out = n;
    return n > 0;
}
static int buffer(Cursor *c) {
    if (token(c, 'A')) return 0;
    if (token(c, 'B')) return 1;
    return -1;
}
/* Zaman satırı bağlantıdan önce de gelebilir. İkisi aynı kayıtta birleşir. */
static Worker *worker(Config *cfg, char role, unsigned id) {
    for (size_t i = 0; i < cfg->count; i++)
        if (cfg->workers[i].role == role && cfg->workers[i].id == id)
            return &cfg->workers[i];
    if (cfg->count >= SIZE_MAX / sizeof(Worker)) return NULL;
    Worker *items = realloc(cfg->workers, (cfg->count + 1) * sizeof(*items));
    if (!items) return NULL;
    cfg->workers = items;
    Worker *w = &items[cfg->count++];
    *w = (Worker){.role=role, .id=id, .input=-1, .output=-1};
    return w;
}

static const char *parse(Config *cfg, Cursor c, size_t line) {
    unsigned n, id;
    if (end(&c)) return NULL;
    if (token(&c, 't')) {
        if (!token(&c, ':') || !number(&c, &n) || !end(&c)) return "Geçersiz çalışma süresi";
        if (cfg->duration_s) return "Çalışma süresi ikinci kez tanımlandı";
        cfg->duration_s = n;
        return NULL;
    }
    int in = buffer(&c), out = -1;
    char role;
    if (in >= 0 && token(&c, '[')) {
        if (!number(&c, &n) || !token(&c, ']') || !end(&c)) return "Geçersiz tampon boyutu";
        if (cfg->capacity[in]) return "Tampon ikinci kez tanımlandı";
        cfg->capacity[in] = n;
        return NULL;
    }
    if (in >= 0) {
        if (!token(&c, '>') || !token(&c, 'C')) return "Tampondan sonra tüketici bekleniyor";
        role = 'C';
    } else if (token(&c, 'P')) role = 'P';
    else if (token(&c, 'C')) role = 'C';
    else return "Bilinmeyen satır türü";
    if (!number(&c, &id)) return "Geçersiz iş parçacığı kimliği";
    Worker *w = worker(cfg, role, id);
    if (!w) return "Bellek ayrılamadı";
    if (in < 0 && token(&c, ':')) {
        if (!number(&c, &n) || !end(&c)) return "Geçersiz milisaniye değeri";
        if (w->period_line) return "Zamanlama ikinci kez tanımlandı";
        w->period_ms = n;
        w->period_line = line;
        return NULL;
    }
    if (in < 0 && role == 'C') return "Tüketicinin giriş tamponu eksik";
    if (token(&c, '>')) {
        out = buffer(&c);
        if (out < 0) return "Çıkış tamponu bekleniyor";
    }
    if (role == 'P' && out < 0) return "Üreticinin çıkış tamponu eksik";
    if (!end(&c)) return "Bağlantı sonunda beklenmeyen karakter";
    if (w->route_line) return "Bağlantı ikinci kez tanımlandı";
    w->input = in;
    w->output = out;
    w->route_line = line;
    return NULL;
}
void config_free(Config *cfg) {
    free(cfg->workers);
    *cfg = (Config){0};
}
int config_read(const char *path, Config *cfg) {
    *cfg = (Config){0};
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 0; }
    char *line = NULL;
    size_t cap = 0, row = 0;
    ssize_t len;
    const char *error = NULL;
    while ((len = getline(&line, &cap, f)) >= 0) {
        row++;
        if (memchr(line, 0, (size_t)len)) { error = "Metinde sıfır baytı"; break; }
        char *comment = strstr(line, "//");
        if (comment) *comment = 0;
        /* Bazı Windows düzenleyicileri UTF-8 dosyasının başına BOM ekler. */
        char *start = line;
        if (row == 1 && strncmp(line, "\xEF\xBB\xBF", 3) == 0) start += 3;
        error = parse(cfg, (Cursor){start}, row);
        if (error) break;
    }
    if (!error && !feof(f)) error = "Dosya okunamadı";
    free(line);
    fclose(f);
    if (!error && !cfg->duration_s) error = "Çalışma süresi eksik";
    if (!error && cfg->count < 3) error = "En az üç iş parçacığı gerekli";
    /* Tüm dosya okunduktan sonra başvuruları çöz: tamponlar aşağıda tanımlanabilir. */
    for (size_t i = 0; !error && i < cfg->count; i++) {
        Worker *w = &cfg->workers[i];
        row = w->route_line ? w->route_line : w->period_line;
        if (!w->route_line || !w->period_line) error = "Bağlantı veya zamanlama eksik";
        else if ((w->input >= 0 && !cfg->capacity[w->input]) ||
                 (w->output >= 0 && !cfg->capacity[w->output])) error = "Tanımsız tampon";
    }
    if (error) {
        fprintf(stderr, "%s:%zu: %s\n", path, row, error);
        config_free(cfg);
    }
    return !error;
}
