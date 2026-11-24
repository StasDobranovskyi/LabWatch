#ifndef LABWATCH_RTOS_SUPPORT_H
#define LABWATCH_RTOS_SUPPORT_H
#include <stdbool.h>
#include <stdint.h>
void lw_os_report(void);
void lw_os_tick_begin(void);
void lw_os_tick_end(void);
bool lw_os_started(void);
void lw_os_set_started(void);
void lw_os_notify_front(void);
void lw_os_bind_front(void *);
#endif
