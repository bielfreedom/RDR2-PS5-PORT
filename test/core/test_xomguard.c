/* SPDX-License-Identifier: GPL-3.0-only
 * src/xomguard.h: which addresses are kept away from. */
#include <stdio.h>
#include "../../src/xomguard.h"

int main(void)
{
    static const struct {
        uint64_t at, len;
        int hit;
    } T[] = {
        {XOM_START, 1, 1},           {XOM_END - 1, 1, 1},         {XOM_END, 1, 0},
        {XOM_START - 1, 1, 0},       {XOM_START - 1, 2, 1},       {XOM_START - 0x10000, 0x20000, 1},
        {XOM_START + 0x1000, 256, 1}, {XOM_START - 0x4000, 0x4000, 0}, {XOM_START - 0x4000, 0x4001, 1},
        {0x5853027, 5, 0},           {0x880000000ull, 8, 0},      {0x200100000ull, 64, 0},
        {5, 0, 1},                   {~0ull, 2, 1}, /* empty, and past the end of memory */
    };
    const int n = (int)(sizeof(T) / sizeof(T[0]));
    int i, ok = 0;
    for (i = 0; i < n; i++)
        if (xom_hit(T[i].at, T[i].len) == T[i].hit)
            ok++;
        else
            printf("FAIL: %llx + %llx\n", (unsigned long long)T[i].at, (unsigned long long)T[i].len);
    printf("%d/%d checks passed\n", ok, n);
    return ok != n;
}
