/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 theghostonline
 *
 * The payload's own start code, out of the finished file, on every 14.xx firmware: start <payload.elf>
 *
 * Before main() the SDK's start code looks the firmware up in a list and finds its way in the kernel. On a
 * firmware it doesn't know the payload ends there without a word, and the launcher waits for an answer that
 * never comes (1.1.0 on 14.40 and 14.42). Here the code runs as it is, in a made-up kernel that holds
 * something only where that firmware has it. Reading anywhere else would take a console down: that fails too.
 * The places are the SDK's, the same in all of 14.xx; kstuff-ng (EchoStretch) lists the first, the list of
 * processes, for each version on its own, and has the same. A PS5_ArtSwap helper built with this SDK was seen
 * to start on a 14.42 (its issue 16). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

static int g_ok, g_all;
#define CHECK(c, ...) (g_all++, (c) ? (void)g_ok++ : (void)(printf("FAIL "), printf(__VA_ARGS__), puts("")))

enum { ALLPROC = 0x28D9EA0, FLAGS = 0x0DA4064, ROOTVNODE = 0x315B510, TEXT = 0x0CE0000, PMAP = 0x2e8 };
enum { PID = 77, PIPE_IN = 11, PIPE_OUT = 12, MASTER = 13, VICTIM = 14, HEAP = 0x8000, DATA = 0x3200000 };
static const uint64_t kData = 0xffffffffd2340000, kHeap = 0xffff9a0012340000, kPipe = 0xffff9a0055550000,
                      kDmap = 0xffffc00000000000;

/* ---- the made-up kernel ---- */

static uint8_t *g_data, g_heap[HEAP], g_pipe[32];
static uint64_t g_target;
static int g_reads, g_wrong;
static struct {
    uint64_t size;
    uint32_t magic, count, ps4, ps5;
} g_param;

static void put(uint32_t at, uint64_t v) { memcpy(g_heap + at, &v, 8); }

static void kernel(void)
{
    enum { FIRST = 0x100, OURS = 0x1000, CRED = 0x2000, SPACE = 0x2100, IOMMU = 0x2800, OTHER = 0x2900, LIBS = 0x3000,
           LIB = 0x3100, SECTION = 0x3400, SYMBOLS = 0x3800, NAMES = 0x3900 };
    memset(g_heap, 0, sizeof(g_heap));
    const uint64_t first = kHeap + FIRST, softc = kHeap + IOMMU, other = kHeap + OTHER;
    memcpy(g_data + ALLPROC, &first, 8);
    memcpy(g_data + ALLPROC - 0x1238, &softc, 8);
    memcpy(g_data + ALLPROC - 0x40, &other, 8); /* looks like it and isn't */
    put(FIRST, kHeap + OURS), put(FIRST + 0xbc, 1);
    put(OURS + 0xbc, PID), put(OURS + 0x40, kHeap + CRED), put(OURS + 0x200, kHeap + SPACE), put(OURS + 0x3e8, kHeap + LIBS);
    put(CRED + 0x30, kHeap + 0x7000);
    put(SPACE + PMAP + 0x20, kDmap + 0x1234000), put(SPACE + PMAP + 0x28, 0x1234000);
    put(IOMMU + 0x48, 0xfdd80000), put(OTHER + 0x48, 0xfdd00000);
    /* libkernel, with one function: __error */
    put(LIBS, kHeap + LIB), put(LIB + 40, 1), put(LIB + 48, 0x800000000), put(LIB + 328, kHeap + SECTION);
    put(SECTION + 40, kHeap + SYMBOLS), put(SECTION + 48, 48), put(SECTION + 56, kHeap + NAMES), put(SECTION + 64, 32);
    put(SYMBOLS + 24, 1), put(SYMBOLS + 32, 0x1230);
    memcpy(g_heap + NAMES + 1, "9BcDykPmo1I#A#B", 16);
}

static int out(uint64_t from, void *to, uint64_t n)
{
    g_reads++;
    if (from >= kData && from - kData + n <= DATA)
        return memcpy(to, g_data + (from - kData), n), 0;
    if (from >= kHeap && from - kHeap + n <= HEAP)
        return memcpy(to, g_heap + (from - kHeap), n), 0;
    if (!g_wrong++)
        printf("FAIL a console would go down here: read at %llx\n", (unsigned long long)from);
    return memset(to, 0, n), 0;
}

/* The start code comes here for its system calls: ten bytes into the function the loader names. */
__attribute__((used)) long made_up_call(long a, long b, long c, long d, long e, long f, long number);
long made_up_call(long a, long b, long c, long d, long e, long f, long number)
{
    (void)f;
    switch (number) {
    case 20: return PID;
    case 73: return munmap((void *)a, (size_t)b);
    case 477: return (long)mmap(0, (size_t)b, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    case 649: return *(void **)c = &g_param, a != 2 || b != 8;
    case 105: /* the two sockets write into the pipe's head */
        if (a == MASTER)
            return memcpy(&g_target, (void *)d, 8), 0;
        if (a == VICTIM && g_target >= kPipe && g_target - kPipe + (uint64_t)e <= sizeof(g_pipe))
            return memcpy(g_pipe + (g_target - kPipe), (void *)d, (size_t)e), 0;
        break;
    case 3:
        if (a == PIPE_IN) {
            uint64_t from;
            return memcpy(&from, g_pipe + 16, 8), out(from, (void *)b, (uint64_t)c) ? -1 : c;
        }
    }
    if (!g_wrong++)
        printf("FAIL the start code asked for something else: call %ld\n", number);
    return -1;
}
__attribute__((used)) int made_up_dlsym(int lib, const char *name, void **to);
int made_up_dlsym(int lib, const char *name, void **to) { return (void)lib, (void)name, *to = 0, -1; }

extern char loader_dlsym[];
__asm__(".intel_syntax noprefix\n.text\n.p2align 4\n_loader_dlsym:\n  jmp _made_up_dlsym\n.org _loader_dlsym + 10, 0x90\n"
        "  push rbp\n  mov rbp, rsp\n  and rsp, -16\n  mov rcx, r10\n  push rax\n  push rax\n  call _made_up_call\n"
        "  mov rsp, rbp\n  pop rbp\n  ret\n.att_syntax\n");

/* ---- the payload, loaded as the console's loader does it ---- */

typedef struct {
    uint32_t type, flags;
    uint64_t offset, at, phys, size, room, align;
} segment;

static uint8_t *g_file, *g_base;
static size_t g_room;
static uint64_t u64(uint64_t at) { uint64_t v; return memcpy(&v, g_file + at, 8), v; }
static uint32_t u32(uint64_t at) { uint32_t v; return memcpy(&v, g_file + at, 4), v; }
static uint32_t u16(uint64_t at) { uint16_t v; return memcpy(&v, g_file + at, 2), v; }

static void load(void)
{
    const uint64_t heads = u64(32);
    g_room = 0;
    segment s;
    for (uint32_t i = 0; i < u16(56); i++)
        if (memcpy(&s, g_file + heads + i * 56, 56), s.type == 1 && s.at + s.room > g_room)
            g_room = s.at + s.room;
    g_base = mmap(0, g_room, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (g_base == MAP_FAILED)
        perror("mmap"), exit(1);
    uint64_t dynamic = 0, list = 0, length = 0;
    for (uint32_t i = 0; i < u16(56); i++) {
        memcpy(&s, g_file + heads + i * 56, 56);
        if (s.type == 1)
            memcpy(g_base + s.at, g_file + s.offset, s.size);
        if (s.type == 2)
            dynamic = s.offset;
    }
    for (uint64_t at = dynamic; u64(at); at += 16) {
        if (u64(at) == 7) list = u64(at + 8);
        if (u64(at) == 8) length = u64(at + 8);
    }
    for (uint64_t at = list; at < list + length; at += 24) {
        uint64_t r[3];
        memcpy(r, g_base + at, 24);
        if ((uint32_t)r[1] == 8) /* the only kind a loader sees to; the rest is the start code's own work */
            r[2] += (uint64_t)(uintptr_t)g_base, memcpy(g_base + r[0], &r[2], 8);
    }
}

static void *find(const char *name)
{
    for (uint32_t i = 0; i < u16(60); i++) {
        const uint64_t table = u64(40) + i * 64;
        if (u32(table + 4) != 2)
            continue;
        const uint64_t names = u64(u64(40) + u32(table + 40) * 64 + 24), from = u64(table + 24);
        for (uint64_t at = from; at < from + u64(table + 32); at += 24)
            if (u16(at + 6) && !strcmp((char *)g_file + names + u32(at), name))
                return g_base + u64(at + 8);
    }
    printf("FAIL no %s in the payload\n", name);
    exit(1);
}

static int start(uint32_t firmware) /* what the start code says; 0: on to main() */
{
    static int pipes[2] = {PIPE_IN, PIPE_OUT}, sockets[2] = {MASTER, VICTIM}, answer;
    struct {
        void *dlsym;
        int *pipes, *sockets;
        uint64_t pipe, data;
        int *answer;
    } args = {loader_dlsym, pipes, sockets, kPipe, kData, &answer};
    g_param.size = sizeof(g_param), g_param.ps5 = firmware;
    g_reads = g_wrong = 0, g_target = 0;
    if (g_base)
        munmap(g_base, g_room);
    load();
    const int bad = ((int (*)(void *))find("__crt_syscall_init"))(&args);
    return bad ? bad : ((int (*)(void *))find("__kernel_init"))(&args);
}

int main(int argc, char **argv)
{
    FILE *f = argc == 2 ? fopen(argv[1], "rb") : 0;
    if (!f)
        return puts("start <payload.elf>"), 1;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    rewind(f);
    if (size < 64 || !(g_file = malloc((size_t)size)) || fread(g_file, 1, (size_t)size, f) != (size_t)size)
        return puts("FAIL can't read it"), 1;
    fclose(f);
    g_data = mmap(0, DATA, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    kernel();

    static const uint32_t all[] = {0x1400, 0x1410, 0x1420, 0x1422, 0x1423, 0x1440, 0x1442};
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); i++) {
        const uint32_t v = all[i];
        const int said = start(v << 16 | 9);
        CHECK(!said && !g_wrong, "%x.%02x: the payload ends before main (%d)", v >> 8, v & 0xff, said);
        if (said)
            continue;
#define AT(name) (*(uint64_t *)find("KERNEL_ADDRESS_" name))
        CHECK(AT("ALLPROC") == kData + ALLPROC && AT("TEXT_BASE") == kData - TEXT && AT("ROOTVNODE") == kData + ROOTVNODE &&
                  AT("SECURITY_FLAGS") == kData + FLAGS,
              "%x.%02x: the kernel's places", v >> 8, v & 0xff);
        CHECK(AT("DMAP_BASE") == kDmap && AT("PRISON0") == kHeap + 0x7000 && AT("IOMMU_SOFTC") == kHeap + 0x2800,
              "%x.%02x: what is found from there", v >> 8, v & 0xff);
        CHECK(*(uint64_t *)find("KERNEL_OFFSET_VMSPACE_VM_PMAP") == PMAP, "%x.%02x: the page tables", v >> 8, v & 0xff);
    }
    /* and one nobody knows: it ends, and leaves the kernel alone */
    CHECK(start(0x99990009) && !g_reads && !g_wrong, "99.99: goes on without knowing the firmware");
    printf("%d/%d checks passed\n", g_ok, g_all);
    return g_ok != g_all;
}
