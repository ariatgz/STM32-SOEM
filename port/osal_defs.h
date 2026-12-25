/*
 * osal_defs.h - SOEM OS abstraction definitions for bare-metal STM32
 * Part of soem_stm32 (MIT). SOEM core is GPLv2 with exception, see LICENSE-SOEM.
 */
#ifndef _osal_defs_
#define _osal_defs_

#include <stdint.h>
#include "soem_stm32_conf.h"

#define PACKED_BEGIN
#define PACKED            __attribute__((__packed__))
#define PACKED_END

#define OSAL_THREAD_HANDLE  void *
#define OSAL_THREAD_FUNC    void
#define OSAL_THREAD_FUNC_RT void

/* No RTOS: mutexes are placeholders, SOEM is driven from one context. */
typedef uint8_t mtx_t;

/* SOEM internal trace */
#if defined(SOEM_STM32_EC_DEBUG) && defined(SOEM_STM32_LOG)
#define EC_PRINT(...) SOEM_STM32_LOG(__VA_ARGS__)
#else
#define EC_PRINT(...) do { } while (0)
#endif

#endif
