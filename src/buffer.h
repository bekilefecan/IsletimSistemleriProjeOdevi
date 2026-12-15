#ifndef BUFFER_H
#define BUFFER_H
#include "config.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

/* Sınırlı dairesel FIFO tampon. items, head, tail ve count yalnız lock
   tutulurken okunur veya değiştirilir. */
typedef struct {
    int *items;
    unsigned capacity, count;
    unsigned head, tail;      /* Sıradaki çıkarma ve ekleme konumu */
    int index;                /* A = 0, B = 1 */
    pthread_mutex_t lock;
    pthread_cond_t not_full;  /* Üreticiler burada boş yer bekler. */
    pthread_cond_t not_empty; /* Tüketiciler burada öğe bekler. */
    atomic_bool *stop;        /* Ortak durdurma isteği */
} Buffer;

/* Başarıda 1 döner. Hatada kısmi ayırmaları temizler ve 0 döner. */
int buffer_open(Buffer *b, int index, unsigned capacity, atomic_bool *stop);
void buffer_close(Buffer *b);

/* Normal kullanım: kilitler, gerekirse bekler, işlemi yapar ve kilidi bırakır.
   false, program durdurulduğu için işlemin yapılmadığını gösterir. */
bool buffer_put(Buffer *b, const Worker *w, int value);
bool buffer_take(Buffer *b, const Worker *w, int *value);

/* Alt düzey arayüz. Deney 3 iki kilidi birlikte tutabilmek için bunu kullanır.
   buffer_lock false dönerse kilit alınmamıştır ve bırakılmamalıdır. */
bool buffer_lock(Buffer *b, const Worker *w);
void buffer_unlock(Buffer *b, const Worker *w);

/* Aşağıdakileri çağıran işçi kilidi tutuyor olmalıdır. Bekleme işlevleri false
   dönse de kilit çağırandadır ve buffer_unlock ile bırakılmalıdır. */
bool buffer_is_full(const Buffer *b);
bool buffer_is_empty(const Buffer *b);
bool buffer_wait_not_full(Buffer *b, const Worker *w);
bool buffer_wait_not_empty(Buffer *b, const Worker *w);
void buffer_put_locked(Buffer *b, const Worker *w, int value); /* Tampon dolu olmamalı */
int buffer_take_locked(Buffer *b, const Worker *w);            /* Tampon boş olmamalı */

/* stop ayarlandıktan sonra koşul bekleyenleri uyandırır. Kilit kısa sürede
   alınamazsa false döner, çağıran yeniden denemelidir. */
bool buffer_wake_all(Buffer *b);
#endif
