/*
 * osal.h - SOEM OS abstraction layer, bare-metal STM32 flavour
 * Part of soem_stm32 (MIT). API as required by SOEM 1.4.
 */
#ifndef _osal_
#define _osal_

#ifdef __cplusplus
extern "C" {
#endif

#include "osal_defs.h"
#include <stdint.h>
#include <stddef.h>

#ifndef TRUE
#define TRUE  1
#endif
#ifndef FALSE
#define FALSE 0
#endif

typedef uint8_t   boolean;
typedef int8_t    int8;
typedef int16_t   int16;
typedef int32_t   int32;
typedef uint8_t   uint8;
typedef uint16_t  uint16;
typedef uint32_t  uint32;
typedef int64_t   int64;
typedef uint64_t  uint64;
typedef float     float32;
typedef double    float64;

typedef struct
{
    uint32 sec;   /* seconds since the microsecond timer started */
    uint32 usec;  /* microseconds within the second */
} ec_timet;

/* Timers are wrap-safe: they compare elapsed microseconds, not absolute time. */
typedef struct osal_timer
{
    uint32 start_us;
    uint32 timeout_us;
} osal_timert;

void     osal_timer_start(osal_timert *self, uint32 timeout_us);
boolean  osal_timer_is_expired(osal_timert *self);
int      osal_usleep(uint32 usec);
ec_timet osal_current_time(void);
void     osal_time_diff(ec_timet *start, ec_timet *end, ec_timet *diff);
int      osal_thread_create(void *thandle, int stacksize, void *func, void *param);
int      osal_thread_create_rt(void *thandle, int stacksize, void *func, void *param);
void    *osal_malloc(size_t size);
void     osal_free(void *ptr);

#ifdef __cplusplus
}
#endif

#endif
