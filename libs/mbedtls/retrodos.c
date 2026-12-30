// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// retrodos.c: what Mbed TLS needs from the system

#include <netname.h>
#include <time.h>
#include "bdos.h"
#include "mbedtls/platform.h"
#include "mbedtls/platform_time.h"
#include "mbedtls/platform_util.h"

// Real random numbers. Without them there must not be any encryption
int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags,
                                 size_t *estimate_bits, unsigned char *output,
                                 size_t output_size)
{
    if (flags != PSA_DRIVER_GET_ENTROPY_FLAGS_NONE) return PSA_ERROR_NOT_SUPPORTED;
    if (bdos_call2(0x116, (uint64_t)output, output_size) != 0)
        return PSA_ERROR_INSUFFICIENT_ENTROPY;
    *estimate_bits = 8 * output_size;
    return 0;
}

mbedtls_ms_time_t mbedtls_ms_time(void)
{
    return net_micros() / 1000;
}

struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *t, struct tm *to)
{
    *to = *gmtime(t);
    return to;
}
