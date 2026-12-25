/*
 * nicdrv.c - SOEM NIC driver for STM32F7 bare metal, on top of eth_raw.
 *
 * Buffer convention (same as every SOEM port): txbuf[idx] holds a complete
 * Ethernet frame; rxbuf[idx] holds the received frame WITHOUT the 14-byte
 * Ethernet header, so that rxbuf[idx][EC_HEADERSIZE] is the first data byte
 * and rxbuf[idx][elength] is the low byte of the working counter.
 */
#include "nicdrv.h"
#include "eth_raw.h"
#include "osal.h"
#include "oshw.h"
#include <string.h>

const uint16 priMAC[3] = { 0x0101, 0x0101, 0x0101 };
const uint16 secMAC[3] = { 0x0404, 0x0404, 0x0404 };

int ecx_setupnic(ecx_portt *port, const char *ifname, int secondary)
{
    (void)ifname;
    (void)secondary;   /* single port only: no redundancy on this target */

    port->sockhandle        = -1;
    port->lastidx           = 0;
    port->redstate          = 0;
    port->redport           = NULL;
    port->stack.sock        = &(port->sockhandle);
    port->stack.txbuf       = &(port->txbuf);
    port->stack.txbuflength = &(port->txbuflength);
    port->stack.tempbuf     = &(port->tempinbuf);
    port->stack.rxbuf       = &(port->rxbuf);
    port->stack.rxbufstat   = &(port->rxbufstat);
    port->stack.rxsa        = &(port->rxsa);

    for (int i = 0; i < EC_MAXBUF; i++)
    {
        ec_setupheader(&(port->txbuf[i]));
        port->rxbufstat[i] = EC_BUF_EMPTY;
    }
    ec_setupheader(&(port->txbuf2));

    return eth_raw_init() ? 1 : 0;
}

int ecx_closenic(ecx_portt *port)
{
    (void)port;
    return 1;
}

void ec_setupheader(void *p)
{
    ec_etherheadert *bp = (ec_etherheadert *)p;
    bp->da0 = oshw_htons(0xFFFF);
    bp->da1 = oshw_htons(0xFFFF);
    bp->da2 = oshw_htons(0xFFFF);
    bp->sa0 = oshw_htons(priMAC[0]);
    bp->sa1 = oshw_htons(priMAC[1]);
    bp->sa2 = oshw_htons(priMAC[2]);
    bp->etype = oshw_htons(ETH_P_ECAT);
}

uint8 ecx_getindex(ecx_portt *port)
{
    uint8 idx = (uint8)(port->lastidx + 1);
    if (idx >= EC_MAXBUF) idx = 0;

    /* find the next free buffer, like SOEM does */
    uint8 cnt = 0;
    while ((port->rxbufstat[idx] != EC_BUF_EMPTY) && (cnt < EC_MAXBUF))
    {
        idx++;
        cnt++;
        if (idx >= EC_MAXBUF) idx = 0;
    }
    port->rxbufstat[idx] = EC_BUF_ALLOC;
    port->lastidx = idx;
    return idx;
}

void ecx_setbufstat(ecx_portt *port, uint8 idx, int bufstat)
{
    port->rxbufstat[idx] = bufstat;
}

int ecx_outframe(ecx_portt *port, uint8 idx, int stacknumber)
{
    (void)stacknumber;
    int len = port->txbuflength[idx];
    port->rxbufstat[idx] = EC_BUF_TX;
    int rval = eth_raw_send((const uint8_t *)(port->txbuf[idx]), (uint16_t)len);
    if (rval <= 0)
    {
        port->rxbufstat[idx] = EC_BUF_EMPTY;
    }
    return rval;
}

int ecx_outframe_red(ecx_portt *port, uint8 idx)
{
    return ecx_outframe(port, idx, 0);
}

/* Working counter of the last datagram in a header-stripped frame */
static int wkc_of(const uint8 *rxbuf, uint16 framelen)
{
    uint16 l = etohs(((const ec_comt *)rxbuf)->elength) & 0x0fff;
    if ((uint32)l + EC_WKCSIZE > framelen)
    {
        return EC_OTHERFRAME;   /* malformed: length field beyond frame */
    }
    return (int)(rxbuf[l] | ((uint16)rxbuf[l + 1] << 8));
}

/* Receive one frame, return WKC if it is the one with index idx,
 * EC_NOFRAME if nothing arrived, EC_OTHERFRAME otherwise. */
static int ecx_inframe(ecx_portt *port, uint8 idx, int stacknumber)
{
    (void)stacknumber;

    /* did an earlier call already receive our frame while waiting for another index? */
    if ((idx < EC_MAXBUF) && (port->rxbufstat[idx] == EC_BUF_RCVD))
    {
        port->rxbufstat[idx] = EC_BUF_COMPLETE;
        return wkc_of(port->rxbuf[idx], (uint16)sizeof(ec_bufT));
    }

    uint16 len = eth_raw_recv(port->tempinbuf, sizeof(ec_bufT));
    if (len == 0)
    {
        return EC_NOFRAME;
    }
    if (len < ETH_HEADERSIZE + EC_HEADERSIZE + EC_WKCSIZE)
    {
        return EC_OTHERFRAME;
    }

    ec_etherheadert *ehp = (ec_etherheadert *)port->tempinbuf;
    if (ehp->etype != oshw_htons(ETH_P_ECAT))
    {
        return EC_OTHERFRAME;
    }

    ec_comt *ecp   = (ec_comt *)&(port->tempinbuf[ETH_HEADERSIZE]);
    uint8    idxf  = ecp->index;
    uint16   plen  = (uint16)(len - ETH_HEADERSIZE);

    if (idxf == idx)
    {
        memcpy(port->rxbuf[idx], &(port->tempinbuf[ETH_HEADERSIZE]), plen);
        port->rxsa[idx]      = oshw_ntohs(ehp->sa1);
        port->rxbufstat[idx] = EC_BUF_COMPLETE;
        return wkc_of(port->rxbuf[idx], plen);
    }

    /* not ours: park it if someone is waiting for that index */
    if ((idxf < EC_MAXBUF) && (port->rxbufstat[idxf] == EC_BUF_TX))
    {
        memcpy(port->rxbuf[idxf], &(port->tempinbuf[ETH_HEADERSIZE]), plen);
        port->rxsa[idxf]      = oshw_ntohs(ehp->sa1);
        port->rxbufstat[idxf] = EC_BUF_RCVD;
    }
    return EC_OTHERFRAME;
}

int ecx_waitinframe(ecx_portt *port, uint8 idx, int timeout)
{
    osal_timert timer;
    osal_timer_start(&timer, (uint32)timeout);

    int wkc;
    do
    {
        wkc = ecx_inframe(port, idx, 0);
    } while ((wkc <= EC_NOFRAME) && !osal_timer_is_expired(&timer));

    return wkc;
}

int ecx_srconfirm(ecx_portt *port, uint8 idx, int timeout)
{
    int wkc = EC_NOFRAME;
    if (ecx_outframe(port, idx, 0) > 0)
    {
        wkc = ecx_waitinframe(port, idx, timeout);
    }
    return wkc;
}

#ifdef EC_VER1
int  ec_setupnic(const char *ifname, int secondary) { return ecx_setupnic(&ecx_port, ifname, secondary); }
int  ec_closenic(void)                               { return ecx_closenic(&ecx_port); }
void ec_setbufstat(int idx, int bufstat)             { ecx_setbufstat(&ecx_port, (uint8)idx, bufstat); }
int  ec_getindex(void)                               { return ecx_getindex(&ecx_port); }
int  ec_outframe(int idx, int stacknumber)           { return ecx_outframe(&ecx_port, (uint8)idx, stacknumber); }
int  ec_outframe_red(int idx)                        { return ecx_outframe_red(&ecx_port, (uint8)idx); }
int  ec_waitinframe(int idx, int timeout)            { return ecx_waitinframe(&ecx_port, (uint8)idx, timeout); }
int  ec_srconfirm(int idx, int timeout)              { return ecx_srconfirm(&ecx_port, (uint8)idx, timeout); }
#endif
