#ifndef TIMER_H
#define TIMER_H

#include "types.h"

#define TIMER_HZ 100

void timer_init(void);
u64  timer_ticks(void);
u64  timer_seconds(void);

#endif
