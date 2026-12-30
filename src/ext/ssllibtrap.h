#ifndef SSLLIBTRAP_H
#define SSLLIBTRAP_H
#include <stdint.h>
#include "syslibs.h"
void palmos_ssllibtrap(uint16_t trap);
void ssllibtrap_cleanup(void *owner);
#endif
