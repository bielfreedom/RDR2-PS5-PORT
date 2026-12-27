/* SPDX-License-Identifier: GPL-3.0-only
 *
 * Firmware 14.00 and later maps a 16 KiB execute-only page of the kernel's ("sigtramp_alias", at
 * 0x800000000) into every process, and reading it as data resets the console at once. ps5debug-NG 1.3.4
 * found that and keeps away from it (proc_xom_va_overlaps); nothing here has any business there either.
 */
#ifndef XOMGUARD_H
#define XOMGUARD_H
#include <stdint.h>

#define XOM_START 0x800000000ull
#define XOM_END (XOM_START + 0x4000ull)

/* would this touch it? An empty range, or one past the end of memory, counts as well */
static inline int xom_hit(uint64_t at, uint64_t len) {
    return !len || at + len < at || (at < XOM_END && at + len > XOM_START);
}
#endif
