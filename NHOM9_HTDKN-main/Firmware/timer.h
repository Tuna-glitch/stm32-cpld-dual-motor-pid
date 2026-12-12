#ifndef _TIMER_H
#define _TIMER_H

#include <stdint.h>

#define CONTROL_LOOP_PERIOD_MS 10U

void TIMER1_Init(void);
uint32_t Timer_GetTickMs(void);

#endif
