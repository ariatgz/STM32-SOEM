/*
 * osal.c - SOEM OS abstraction layer for bare-metal STM32
 * Part of soem_stm32 (MIT).
 *
 * Time base: a free-running 32-bit hardware timer at 1 MHz, named by
 * SOEM_STM32_US_TIMER in soem_stm32_conf.h. The application starts it.
 */
#include "osal.h"
#include "soem_stm32_conf.h"
#include <stdlib.h>

#define USECS_PER_SEC 1000000U

static inline uint32 now_us(void)
{
    return __HAL_TIM_GET_COUNTER(&SOEM_STM32_US_TIMER);
}

/* Extends the 32-bit microsecond counter to 64 bits in software. Correct as
 * long as this is called at least once every 71 minutes, which SOEM does
 * whenever it sends a frame. Not reentrant: call SOEM from one context. */
ec_timet osal_current_time(void)
{
    static uint32 last = 0;
    static uint32 high = 0;
    uint32 now = now_us();
    if (now < last)
    {
        high++;
    }
    last = now;

    uint64 us = ((uint64)high << 32) | now;
    ec_timet t;
    t.sec  = (uint32)(us / USECS_PER_SEC);
    t.usec = (uint32)(us % USECS_PER_SEC);
    return t;
}

void osal_time_diff(ec_timet *start, ec_timet *end, ec_timet *diff)
{
    if (end->usec < start->usec)
    {
        diff->sec  = end->sec - start->sec - 1;
        diff->usec = end->usec + USECS_PER_SEC - start->usec;
    }
    else
    {
        diff->sec  = end->sec - start->sec;
        diff->usec = end->usec - start->usec;
    }
}

void osal_timer_start(osal_timert *self, uint32 timeout_us)
{
    self->start_us   = now_us();
    self->timeout_us = timeout_us;
}

boolean osal_timer_is_expired(osal_timert *self)
{
    return (uint32)(now_us() - self->start_us) >= self->timeout_us;
}

int osal_usleep(uint32 usec)
{
    uint32 start = now_us();
    while ((uint32)(now_us() - start) < usec)
    {
        /* busy wait */
    }
    return 0;
}

void *osal_malloc(size_t size) { return malloc(size); }
void  osal_free(void *ptr)     { free(ptr); }

/* No threads on bare metal. SOEM only needs these for the optional parallel
 * mapping path (EC_MAX_MAPT > 1), which is disabled. */
int osal_thread_create(void *thandle, int stacksize, void *func, void *param)
{
    (void)thandle; (void)stacksize; (void)func; (void)param;
    return 0;
}

int osal_thread_create_rt(void *thandle, int stacksize, void *func, void *param)
{
    return osal_thread_create(thandle, stacksize, func, param);
}
