#include "tx_queue.h"
#include <string.h>
#define TX_CAPACITY 2048u
bool lw_tx_submit(LwTxQueue *q,const uint8_t *data,size_t length) {
    if(!data || length>TX_CAPACITY-q->queued) {q->rejected=true;return false;}
    size_t first=TX_CAPACITY-q->write_pos;
    if(first>length)first=length;
    memcpy(q->bytes+q->write_pos,data,first);
    memcpy(q->bytes,data+first,length-first);
    q->write_pos=(uint16_t)((q->write_pos+length)%TX_CAPACITY);
    q->queued+=(uint16_t)length;
    return true;
}
void lw_tx_pump(LwTxQueue *q,LwTxStart start,void *ctx) {
    if(q->active || !q->queued)return;
    uint16_t amount=(uint16_t)(TX_CAPACITY-q->read_pos);
    if(amount>q->queued)amount=q->queued;
    /* The queued memory stays owned until the HAL completion callback. */
    if(start(q->bytes+q->read_pos,amount,ctx))q->active=amount;
}
void lw_tx_complete(LwTxQueue *q) {
    if(!q->active)return;
    q->read_pos=(uint16_t)((q->read_pos+q->active)%TX_CAPACITY);
    q->queued-=q->active;q->active=0;
}
bool lw_tx_take_rejected(LwTxQueue *q) {
    bool value=q->rejected;q->rejected=false;return value;
}
