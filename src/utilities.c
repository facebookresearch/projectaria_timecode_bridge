/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "utilities.h"

uint32_t sst_convert_to_frac_secs(uint64_t ns)
{
    if (ns > 999999999) {
        return 0xFFFFFFFF;
    }
    uint64_t tmp1 = ns << 32;
    tmp1 += 500000000llu;
    tmp1 /= 1000000000llu;
    return tmp1;
}

uint64_t sst_convert_to_ns(uint32_t frac)
{
    return 1000000000 * ((frac - 500000000) >> 32);
}
