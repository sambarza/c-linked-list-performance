/*
 * Ultra-optimized linked list of 100,000,000 persons — Apple M1 edition.
 *
 * Compile:
 *   clang -O3 -mcpu=apple-m1 -o optimized_m1 optimized_m1.c
 *
 * Optimizations over v1:
 *  1.  Single allocation  — node pool and string pool share ONE mmap-backed
 *      region (avoids malloc overhead and allows huge-page alignment).
 *  2.  Embedded name      — name stored INSIDE the node struct (eliminates
 *      the 8-byte pointer + cache miss to a separate string pool).
 *      NAME_MAX=15 bytes → struct is 24 bytes → fits 2-per-cache-line.
 *      Wait: 8 (next) + 15 (name) + 1 (len) = 24 → pad to 24. Perfect.
 *  3.  Stored name length — avoids strlen on every access.
 *  4.  Two-digit lookup table — converts pairs of digits at once, halving
 *      the division count in the number writer.
 *  5.  ARM64 PRFM prefetch — uses the native AArch64 prefetch instruction
 *      (PLDL1KEEP) for better distance tuning than __builtin_prefetch.
 *  6.  madvise(MADV_SEQUENTIAL) — tells the kernel to read-ahead pages
 *      during traversal; critical for M1's unified memory architecture.
 *  7.  Compiler hints: __builtin_expect, restrict, always_inline.
 *  8.  Prefetch distance tuned to M1 L1/L2 latency (~16 nodes ahead).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>   /* mmap, madvise */

/* ── tunables ─────────────────────────────────────────────────────────────── */
#define N              100000000UL
#define PREFIX         "Name"
#define PREFIX_LEN     4
/* "Name" + up to 9 digits + '\0' = 14 bytes → round struct to 24 for align  */
#define NAME_BUF       15               /* bytes reserved for the name string */
#define PREFETCH_DIST  16               /* nodes to look ahead during count   */

/* ── node: 24 bytes, 2 fit per 64-byte cache line ────────────────────────── */
typedef struct Node {
    struct Node *next;          /*  8 bytes */
    uint8_t      namelen;       /*  1 byte  */
    char         name[NAME_BUF];/* 15 bytes */
} __attribute__((packed)) Node; /* total = 24 bytes */
_Static_assert(sizeof(Node) == 24, "Node must be 24 bytes");

/* ── two-digit ASCII lookup table (00..99) ───────────────────────────────── */
static const char DD[200] = {
    '0','0','0','1','0','2','0','3','0','4','0','5','0','6','0','7','0','8','0','9',
    '1','0','1','1','1','2','1','3','1','4','1','5','1','6','1','7','1','8','1','9',
    '2','0','2','1','2','2','2','3','2','4','2','5','2','6','2','7','2','8','2','9',
    '3','0','3','1','3','2','3','3','3','4','3','5','3','6','3','7','3','8','3','9',
    '4','0','4','1','4','2','4','3','4','4','4','5','4','6','4','7','4','8','4','9',
    '5','0','5','1','5','2','5','3','5','4','5','5','5','6','5','7','5','8','5','9',
    '6','0','6','1','6','2','6','3','6','4','6','5','6','6','6','7','6','8','6','9',
    '7','0','7','1','7','2','7','3','7','4','7','5','7','6','7','7','7','8','7','9',
    '8','0','8','1','8','2','8','3','8','4','8','5','8','6','8','7','8','8','8','9',
    '9','0','9','1','9','2','9','3','9','4','9','5','9','6','9','7','9','8','9','9',
};

/*
 * Write decimal of v into buf using the DD table (pairs of digits).
 * Returns number of digits written (no null terminator).
 */
__attribute__((always_inline))
static inline int fast_u32toa(uint32_t v, char * restrict buf)
{
    char tmp[10];
    char *p = tmp + 10;

    /* consume pairs */
    while (v >= 100) {
        uint32_t q = v / 100;
        uint32_t r = v - q * 100;
        v = q;
        p -= 2;
        p[0] = DD[r * 2];
        p[1] = DD[r * 2 + 1];
    }
    /* remaining 1 or 2 digits */
    if (v >= 10) {
        p -= 2;
        p[0] = DD[v * 2];
        p[1] = DD[v * 2 + 1];
    } else {
        *--p = '0' + (char)v;
    }

    int len = (int)((tmp + 10) - p);
    memcpy(buf, p, (size_t)len);
    return len;
}

/* ── ARM64 prefetch helper ───────────────────────────────────────────────── */
#if defined(__aarch64__)
#  define PREFETCH(ptr) __asm__ volatile("prfm pldl1keep, [%0]" :: "r"(ptr))
#else
#  define PREFETCH(ptr) __builtin_prefetch((ptr), 0, 1)
#endif

int main(void)
{
    /* ── single mmap allocation (page-aligned, huge-page friendly) ──────── */
    size_t pool_bytes = N * sizeof(Node);
    Node *pool = (Node *)mmap(NULL, pool_bytes,
                              PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (__builtin_expect(pool == MAP_FAILED, 0)) {
        perror("mmap"); return 1;
    }

    /* Tell the OS we'll access this memory sequentially (read-ahead pages) */
    madvise(pool, pool_bytes, MADV_SEQUENTIAL);

    /* ── build the list ──────────────────────────────────────────────────── */
    /* Pre-bake the "Name" prefix once and reuse via memcpy */
    const uint32_t prefix_word = *(const uint32_t *)PREFIX; /* 'N','a','m','e' */

    for (uint32_t i = 0; i < (uint32_t)N; i++) {
        Node * restrict cur = pool + i;

        /* Write prefix as a single 4-byte store */
        *(uint32_t *)cur->name = prefix_word;

        /* Write number after prefix */
        int digits = fast_u32toa(i, cur->name + PREFIX_LEN);

        /* Store length and null-terminate */
        cur->namelen          = (uint8_t)(PREFIX_LEN + digits);
        cur->name[cur->namelen] = '\0';

        /* Link — last node gets NULL */
        cur->next = (i + 1 < (uint32_t)N) ? (pool + i + 1) : NULL;
    }

    /* ── print first 5 and last 5 ───────────────────────────────────────── */
    puts("=== First 5 persons ===");
    for (int i = 0; i < 5; i++)
        puts(pool[i].name);

    puts("\n=== Last 5 persons ===");
    for (uint32_t i = (uint32_t)N - 5; i < (uint32_t)N; i++)
        puts(pool[i].name);

    /* ── traversal with prefetch ─────────────────────────────────────────── */
    printf("\nCounting nodes...\n");
    unsigned long count = 0;
    Node *n = pool;
    /* Prefetch-primed loop: issue loads PREFETCH_DIST nodes ahead */
    for (; n; n = n->next) {
        if (__builtin_expect(n->next != NULL, 1))
            PREFETCH(n->next + PREFETCH_DIST);
        count++;
    }
    printf("Total nodes: %lu\n", count);

    /* ── release ─────────────────────────────────────────────────────────── */
    munmap(pool, pool_bytes);
    return 0;
}