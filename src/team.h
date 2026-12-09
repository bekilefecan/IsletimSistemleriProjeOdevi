#ifndef TEAM_H
#define TEAM_H
#include "config.h"
typedef struct Team Team;

/* Ortak modül sözleşmesi. open tamponları ve izleyiciyi hazırlar.
   Başarısız olursa kendi kısmi ayırmalarını temizleyip NULL döner. */
Team *team_open(const Config *cfg);
/* Her çağrı ayrı bir pthread içinde çalışır. cfg, kapanışa kadar geçerlidir. */
void team_work(Team *team, const Worker *worker);
/* stop, tampon/kilit ve zamanlama bekleyişlerinden çıkılmasını sağlar.
   İşçi bir kilidi beklerken stop aynı kilidi süresiz beklememelidir. */
void team_stop(Team *team);
/* İşçiler döndükten sonra izleyiciyi bitirir, ölçümleri kapatır ve belleği bırakır. */
void team_close(Team *team);
#endif
