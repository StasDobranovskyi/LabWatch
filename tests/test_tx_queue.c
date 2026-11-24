#include "tx_queue.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t output[10000];static size_t used;static const uint8_t *pending;static size_t count;static bool busy;
static bool start(const uint8_t *p,uint16_t n,void *arg){(void)arg;if(busy)return false;assert(!pending);pending=p;count=n;return true;}
static void complete(LwTxQueue *q){assert(pending);memcpy(output+used,pending,count);used+=count;pending=NULL;count=0;lw_tx_complete(q);lw_tx_pump(q,start,NULL);}
int main(void){
 LwTxQueue q={0};uint8_t a[1700],b[400],c[1000];memset(a,'A',sizeof a);memset(b,'B',sizeof b);memset(c,'C',sizeof c);
 busy=true;assert(lw_tx_submit(&q,a,sizeof a));lw_tx_pump(&q,start,NULL);assert(!pending&&q.queued==1700);
 assert(!lw_tx_submit(&q,b,sizeof b));assert(lw_tx_take_rejected(&q));assert(!lw_tx_take_rejected(&q));
 busy=false;lw_tx_pump(&q,start,NULL);assert(count==1700);complete(&q);assert(used==1700&&q.queued==0);
 assert(lw_tx_submit(&q,b,sizeof b));lw_tx_pump(&q,start,NULL);assert(count==348);assert(lw_tx_submit(&q,c,sizeof c));
 while(pending){complete(&q);}
 assert(used==3100&&!q.queued);assert(!memcmp(output,a,1700));assert(!memcmp(output+1700,b,400));assert(!memcmp(output+2100,c,1000));
 lw_tx_complete(&q);assert(q.queued==0);puts("TX queue: atomic rejection, busy retry, buffer lifetime, wrap and byte order passed");
}
