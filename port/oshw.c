#include "oshw.h"

uint16 oshw_htons(uint16 host)    { return __builtin_bswap16(host); }
uint16 oshw_ntohs(uint16 network) { return __builtin_bswap16(network); }

ec_adaptert *oshw_find_adapters(void) { return NULL; }
void         oshw_free_adapters(ec_adaptert *adapter) { (void)adapter; }
