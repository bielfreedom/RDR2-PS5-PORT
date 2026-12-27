/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 armanate and theghostonline
 *
 * proc.h: reading the game's memory. Needs <ps5/kernel.h>, <ps5/mdbg.h> and usleep. */
#ifndef PORT_PROC_H
#define PORT_PROC_H

static int all_zero(const uint8_t *p, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++)
        if (p[i])
            return 0;
    return 1;
}

/* Every page of the range is in the game's memory map. The kernel keeps that map as a tree, and a game
 * changes it all the time: whoever walks through it from outside can take a wrong turn. So "it isn't
 * there" only counts when it is said every time. */
#define MAP_TRIES 5
#include "xomguard.h"

static int proc_mapped(uint32_t pid, uint64_t addr, uint32_t len) {
    uint64_t page;
    int i;
    for (page = addr & ~0x3fffull; page < addr + len; page += 0x4000) {
        for (i = 0; i < MAP_TRIES && kernel_get_vmem_protection((pid_t)pid, (intptr_t)page, 1) < 0; i++)
            usleep(20u << i);
        if (i == MAP_TRIES)
            return 0;
    }
    return 1;
}

/* On firmware 14.x reading memory that isn't mapped succeeds and gives zeros, so zeros only count when
 * the memory map has the place. */
static int proc_read(uint32_t pid, uint64_t addr, uint8_t *out, uint32_t len) {
    if (xom_hit(addr, len))
        return -1;
    if (mdbg_copyout((pid_t)pid, (intptr_t)addr, out, len))
        return -1;
    return all_zero(out, len) && !proc_mapped(pid, addr, len) ? -1 : 0;
}

#endif
