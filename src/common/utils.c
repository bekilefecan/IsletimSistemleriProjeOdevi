#include "utils.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void check_pthread(int rc, const char *operation) {
    if (!rc) return;
    fprintf(stderr, "%s: %s\n", operation, strerror(rc));
    exit(EXIT_FAILURE);
}

struct timespec deadline_after(clockid_t clock, unsigned ms) {
    struct timespec t;
    if (clock_gettime(clock, &t)) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    t.tv_sec += ms / 1000;
    t.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (t.tv_nsec >= 1000000000L) {
        t.tv_sec++;
        t.tv_nsec -= 1000000000L;
    }
    return t;
}

/* sleep() yalnızca tam saniye kabul eder, yapılandırmadaki değerler ise
   milisaniyedir (10, 50, 100 ms). Aynı bekleme nanosleep() ile yapılır. */
bool sleep_ms(unsigned ms, atomic_bool *stop) {
    while (ms && !atomic_load(stop)) {
        /* Uzun uykular bölünür. Böylece durdurma isteği sürenin sonunu beklemez. */
        unsigned part = ms < STOP_CHECK_MS ? ms : STOP_CHECK_MS;
        struct timespec left = {part / 1000, (long)(part % 1000) * 1000000L};
        /* Sinyal uykuyu keserse nanosleep kalan süreyi left içine yazar. */
        while (nanosleep(&left, &left)) {
            if (errno != EINTR) {
                perror("nanosleep");
                exit(EXIT_FAILURE);
            }
        }
        ms -= part;
    }
    return !atomic_load(stop);
}
