#ifndef EVENTS_H
#define EVENTS_H
#include "buffer.h"
#include "config.h"
#include <stdatomic.h>
#include <stdbool.h>
#include <time.h>

/* Melih ile Fatih'in modülleri arasındaki ortak arayüz.
   Melih'in kodu olayları bildirir. Fatih bu başlığı ekleyip aşağıdaki monitor_*
   işlevlerini kendi .c dosyasında yazar. Melih'in dosyalarında değişiklik gerekmez. */

typedef enum {
    EVENT_PRODUCED,      /* Öğe tampona yazıldı. worker->role 'C' ise bu bir aktarımdır. */
    EVENT_CONSUMED,      /* Öğe tampondan çıkarıldı. */
    EVENT_LOCK_ACQUIRED, /* Tampon kilidi alındı. */
    EVENT_LOCK_RELEASED, /* Tampon kilidi bırakılmak üzere. */
    EVENT_WAIT_BEGIN,    /* İşçi bloke olmak üzere. Nedeni reason alanındadır. */
    EVENT_WAIT_END       /* Bekleme bitti. */
} EventType;

typedef enum {
    WAIT_NONE,     /* Olay bir bekleme olayı değil. */
    WAIT_LOCK,     /* Kilit başka bir işçide. */
    WAIT_NOT_FULL, /* Tampon dolu, boş yer bekleniyor. */
    WAIT_NOT_EMPTY /* Tampon boş, öğe bekleniyor. */
} WaitReason;

/* WAIT_NOT_FULL ve WAIT_NOT_EMPTY beklemesi sürerken işçi O TAMPONUN kilidini
   tutmaz, pthread_cond_wait kilidi bırakır. WAIT_BEGIN ile WAIT_END arasında
   ayrıca LOCK_RELEASED / LOCK_ACQUIRED bildirilmez. WAIT_END geldiğinde kilit
   yeniden bu işçidedir. İşçinin tuttuğu diğer tampon kilidi ise bırakılmaz. */
typedef struct {
    EventType type;
    struct timespec time; /* CLOCK_MONOTONIC, olayın gerçekleştiği an */
    const Worker *worker; /* Olayı oluşturan işçi */
    int buffer;           /* A = 0, B = 1 */
    WaitReason reason;    /* Yalnız WAIT_BEGIN ve WAIT_END için */
    bool stopped;         /* WAIT_END: bekleme program durdurulduğu için bitti */
    int value;            /* Yalnız PRODUCED ve CONSUMED için */
    unsigned count;       /* İşlemden sonraki öğe sayısı, yalnız PRODUCED ve CONSUMED */
    unsigned capacity;    /* Tampon kapasitesi */
} Event;

/* weak: işlev henüz yazılmadıysa bağlayıcı hata vermez, adresi NULL olur.
   team_open bu durumu denetler ve izlemenin bağlı olmadığını açıkça yazar. */
#define TEAM_HOOK __attribute__((weak))

/* İşçiler başlamadan önce bir kez çağrılır. Başarıda 1, hatada 0 döner. */
TEAM_HOOK int monitor_open(const Config *cfg);
/* Her olayda, olayı oluşturan iş parçacığında çağrılır. Aynı anda birden çok
   işçiden çağrılabilir. Çoğu olayda tampon kilidi tutulduğu için kısa sürmeli ve
   buffer_* işlevlerini çağırmamalıdır. Event yalnız çağrı süresince geçerlidir. */
TEAM_HOOK void monitor_event(const Event *event);
/* Deney süresi dolduğunda, işçiler henüz dönmeden çağrılır. Beklememelidir. */
TEAM_HOOK void monitor_stop(void);
/* Bütün işçiler döndükten sonra bir kez çağrılır. Özet burada yazılabilir. */
TEAM_HOOK void monitor_close(void);

/* Deney 3 kancası, isteğe bağlıdır. Fatih yapay kilitlenmeyi burada kurar.
   İşçiyi üstlenirse stop gelene kadar çalışıp true döner. Normal deneylerde
   hemen false dönmelidir. O zaman işçi olağan üretici/tüketici yolunu izler.
   buffers[0] = A, buffers[1] = B. Tanımsız tamponun kapasitesi 0'dır. */
TEAM_HOOK bool deadlock_work(const Worker *worker, Buffer buffers[2], atomic_bool *stop);
#endif
