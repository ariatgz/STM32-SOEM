/*
 * ecat_master.h - small application layer on top of SOEM for bare-metal use
 * Part of soem_stm32 (MIT).
 *
 * Typical use:
 *     ecat_master_init();                 // once, after the 1 MHz timer runs
 *     loop at a fixed rate:
 *         ecat_master_step();             // one PDO exchange
 *         uint8_t *out = ecat_master_outputs(1, NULL);  out[0] ^= 1;
 */
#ifndef ECAT_MASTER_H
#define ECAT_MASTER_H

#include <stdint.h>
#include <stdbool.h>

typedef enum
{
    ECAT_OK = 0,
    ECAT_ERR_NIC,          /* Ethernet link or MAC start failed */
    ECAT_ERR_NO_SLAVES,    /* no slave answered (check slave power and cabling) */
    ECAT_ERR_SAFEOP,       /* at least one slave did not reach SAFE-OP */
    ECAT_ERR_OP            /* at least one slave did not reach OPERATIONAL */
} ecat_result_t;

typedef struct
{
    int           slave_count;   /* slaves found by ec_config_init() */
    int           expected_wkc;  /* working counter when every slave answers */
    int           last_wkc;      /* working counter of the last cycle */
    uint32_t      cycle_count;   /* ecat_master_step() calls */
    uint32_t      wkc_errors;    /* cycles with last_wkc < expected_wkc */
    bool          operational;   /* all slaves in OP */
    ecat_result_t last_result;   /* result of the last init / recover */
    int           last_soem_rc;  /* raw SOEM return code behind last_result */
} ecat_status_t;

/* Bring the bus to OPERATIONAL. Blocks for a few seconds. */
bool                 ecat_master_init(void);

/* One cyclic exchange: send outputs, receive inputs, update WKC stats. */
void                 ecat_master_step(void);

/* Try to bring lost or faulted slaves back to OP. Blocking; call from the
 * background loop when wkc_errors grows, not from the cyclic step. */
bool                 ecat_master_recover(void);

const ecat_status_t *ecat_master_get_status(void);
const char          *ecat_master_result_str(ecat_result_t r);

/* Process-data access. slave is 1-based (SOEM numbering). NULL if unmapped. */
uint8_t             *ecat_master_outputs(uint16_t slave, uint32_t *bytes);
const uint8_t       *ecat_master_inputs(uint16_t slave, uint32_t *bytes);

/* Print one line per slave (name, vendor, product, IO sizes) through SOEM_STM32_LOG. */
void                 ecat_master_print_slaves(void);

#endif
