#ifndef LABWATCH_TX_QUEUE_H
#define LABWATCH_TX_QUEUE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Caller serializes every operation against the completion interrupt. */
typedef struct {
    uint8_t bytes[2048];
    uint16_t read_pos, write_pos, queued, active;
    bool rejected;
} LwTxQueue;
typedef bool (*LwTxStart)(const uint8_t *,uint16_t,void *);
bool lw_tx_submit(LwTxQueue *,const uint8_t *,size_t);
void lw_tx_pump(LwTxQueue *,LwTxStart,void *);
void lw_tx_complete(LwTxQueue *);
bool lw_tx_take_rejected(LwTxQueue *);
#endif
