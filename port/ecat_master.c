/*
 * ecat_master.c - small application layer on top of SOEM for bare-metal use
 * Part of soem_stm32 (MIT).
 */
#include "ecat_master.h"
#include "ethercat.h"
#include "soem_stm32_conf.h"

#ifndef SOEM_STM32_LOG
#define SOEM_STM32_LOG(...) do { } while (0)
#endif
#ifndef SOEM_STM32_IOMAP_SIZE
#define SOEM_STM32_IOMAP_SIZE 4096U
#endif
#ifndef EC_TIMEOUTMON
#define EC_TIMEOUTMON 500   /* us, same value SOEM's samples use for recovery */
#endif

static uint8_t       io_map[SOEM_STM32_IOMAP_SIZE];
static ecat_status_t status;

static bool fail(ecat_result_t r, int rc)
{
    status.last_result  = r;
    status.last_soem_rc = rc;
    status.operational  = false;
    SOEM_STM32_LOG("[ECAT] %s (SOEM rc %d)\r\n", ecat_master_result_str(r), rc);
    return false;
}

const char *ecat_master_result_str(ecat_result_t r)
{
    switch (r)
    {
        case ECAT_OK:             return "OK";
        case ECAT_ERR_NIC:        return "Ethernet init failed";
        case ECAT_ERR_NO_SLAVES:  return "no slaves answered";
        case ECAT_ERR_SAFEOP:     return "slaves did not reach SAFE-OP";
        case ECAT_ERR_OP:         return "slaves did not reach OPERATIONAL";
        default:                  return "unknown";
    }
}

void ecat_master_print_slaves(void)
{
    for (int i = 1; i <= ec_slavecount; i++)
    {
        SOEM_STM32_LOG("  %2d: %-20s man 0x%08lX id 0x%08lX  out %lu B in %lu B\r\n",
                       i, ec_slave[i].name,
                       (unsigned long)ec_slave[i].eep_man, (unsigned long)ec_slave[i].eep_id,
                       (unsigned long)ec_slave[i].Obytes, (unsigned long)ec_slave[i].Ibytes);
    }
}

bool ecat_master_init(void)
{
    status.operational = false;

    if (ec_init("eth0") <= 0)                  /* name is ignored on this port */
    {
        return fail(ECAT_ERR_NIC, 0);
    }

    int rc = ec_config_init(FALSE);
    if (rc <= 0)
    {
        return fail(ECAT_ERR_NO_SLAVES, rc);   /* -1 = no frame returned at all */
    }
    status.slave_count = rc;
    SOEM_STM32_LOG("[ECAT] %d slave(s):\r\n", rc);
    ecat_master_print_slaves();

    ec_config_map(io_map);
    ec_configdc();

    if (ec_statecheck(0, EC_STATE_SAFE_OP, EC_TIMEOUTSTATE * 4) != EC_STATE_SAFE_OP)
    {
        return fail(ECAT_ERR_SAFEOP, ec_slave[0].state);
    }

    status.expected_wkc = (ec_group[0].outputsWKC * 2) + ec_group[0].inputsWKC;
    SOEM_STM32_LOG("[ECAT] IO mapped, expected WKC %d\r\n", status.expected_wkc);

    /* Slaves need valid process data before they accept OP */
    ec_slave[0].state = EC_STATE_OPERATIONAL;
    ec_send_processdata();
    ec_receive_processdata(EC_TIMEOUTRET);
    ec_writestate(0);

    for (int tries = 0; tries < 40 && ec_slave[0].state != EC_STATE_OPERATIONAL; tries++)
    {
        ec_send_processdata();
        ec_receive_processdata(EC_TIMEOUTRET);
        ec_statecheck(0, EC_STATE_OPERATIONAL, 50000);
    }

    if (ec_slave[0].state != EC_STATE_OPERATIONAL)
    {
        return fail(ECAT_ERR_OP, ec_slave[0].state);
    }

    status.last_result  = ECAT_OK;
    status.last_soem_rc = 0;
    status.operational  = true;
    SOEM_STM32_LOG("[ECAT] all slaves OPERATIONAL\r\n");
    return true;
}

void ecat_master_step(void)
{
    if (!status.operational)
    {
        return;
    }
    ec_send_processdata();
    status.last_wkc = ec_receive_processdata(EC_TIMEOUTRET);
    status.cycle_count++;
    if (status.last_wkc < status.expected_wkc)
    {
        status.wkc_errors++;
    }
}

/* Adapted from SOEM's simple_test ecatcheck(): the standard recovery dance. */
bool ecat_master_recover(void)
{
    if (status.slave_count <= 0)
    {
        return false;
    }

    ec_group[0].docheckstate = FALSE;
    ec_readstate();

    bool all_op = true;
    for (uint16 s = 1; s <= ec_slavecount; s++)
    {
        if (ec_slave[s].state == EC_STATE_OPERATIONAL)
        {
            continue;
        }
        all_op = false;

        if (ec_slave[s].state == (EC_STATE_SAFE_OP + EC_STATE_ERROR))
        {
            ec_slave[s].state = EC_STATE_SAFE_OP + EC_STATE_ACK;   /* acknowledge error */
            ec_writestate(s);
        }
        else if (ec_slave[s].state == EC_STATE_SAFE_OP)
        {
            ec_slave[s].state = EC_STATE_OPERATIONAL;
            ec_writestate(s);
        }
        else if (ec_slave[s].state > EC_STATE_NONE)
        {
            if (ec_reconfig_slave(s, EC_TIMEOUTMON))
            {
                ec_slave[s].islost = FALSE;
            }
        }
        else if (!ec_slave[s].islost)
        {
            ec_statecheck(s, EC_STATE_OPERATIONAL, EC_TIMEOUTRET);
            if (ec_slave[s].state == EC_STATE_NONE)
            {
                ec_slave[s].islost = TRUE;
                SOEM_STM32_LOG("[ECAT] slave %d lost\r\n", s);
            }
        }

        if (ec_slave[s].islost)
        {
            if (ec_slave[s].state == EC_STATE_NONE)
            {
                if (ec_recover_slave(s, EC_TIMEOUTMON))
                {
                    ec_slave[s].islost = FALSE;
                    SOEM_STM32_LOG("[ECAT] slave %d recovered\r\n", s);
                }
            }
            else
            {
                ec_slave[s].islost = FALSE;
                SOEM_STM32_LOG("[ECAT] slave %d found\r\n", s);
            }
        }
    }

    status.operational = all_op;
    status.last_result = all_op ? ECAT_OK : ECAT_ERR_OP;
    return all_op;
}

const ecat_status_t *ecat_master_get_status(void)
{
    return &status;
}

uint8_t *ecat_master_outputs(uint16_t slave, uint32_t *bytes)
{
    if ((slave == 0U) || (slave > (uint16_t)ec_slavecount))
    {
        if (bytes) *bytes = 0;
        return NULL;
    }
    if (bytes) *bytes = ec_slave[slave].Obytes;
    return ec_slave[slave].outputs;
}

const uint8_t *ecat_master_inputs(uint16_t slave, uint32_t *bytes)
{
    if ((slave == 0U) || (slave > (uint16_t)ec_slavecount))
    {
        if (bytes) *bytes = 0;
        return NULL;
    }
    if (bytes) *bytes = ec_slave[slave].Ibytes;
    return ec_slave[slave].inputs;
}
