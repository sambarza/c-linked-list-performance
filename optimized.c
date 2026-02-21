/*
 * Optimized linked list of 100,000,000 persons.
 *
 * Key optimizations:
 *  1. Memory pool (arena allocator) — one giant malloc, zero per-node malloc overhead.
 *  2. Names stored in a separate string pool — no heap fragmentation.
 *  3. snprintf replaced with a hand-rolled itoa-style writer — much faster.
 *  4. Prefetch hints to warm the CPU cache while traversing.
 *  5. Compile with: gcc -O3 -march=native -o optimized optimized.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── tunables ─────────────────────────────────────────────────────────────── */
#define N          100000000UL          /* number of persons                  */
#define PREFIX     "Name"
#define PREFIX_LEN 4                    /* strlen(PREFIX)                     */
/* max digits for N = 9 → "Name100000000\0" = 14 bytes                        */
#define NAME_MAX   (PREFIX_LEN + 10 + 1)

/* ── node ─────────────────────────────────────────────────────────────────── */
typedef struct Node {
    struct Node *next;
    char        *name;              /* points into string pool                */
} Node;

/* ── fast integer → string writer ────────────────────────────────────────── */
/* Writes decimal representation of v into buf (no null term), returns length */
static inline int u32toa(unsigned long v, char *buf)
{
    char tmp[10];
    int  len = 0;
    do { tmp[len++] = '0' + (char)(v % 10); v /= 10; } while (v);
    for (int i = 0; i < len; i++) buf[i] = tmp[len - 1 - i];
    return len;
}

int main(void)
{
    /* ── allocate node pool ─────────────────────────────────────────────── */
    Node *node_pool = (Node *)malloc(N * sizeof(Node));
    if (!node_pool) { fputs("OOM: node pool\n", stderr); return 1; }

    /* ── allocate string pool ───────────────────────────────────────────── */
    /* worst case: every name is NAME_MAX bytes                              */
    char *str_pool = (char *)malloc(N * NAME_MAX);
    if (!str_pool) { fputs("OOM: string pool\n", stderr); return 1; }

    /* ── build list ─────────────────────────────────────────────────────── */
    char  *sp   = str_pool;
    Node  *head = node_pool;

    for (unsigned long i = 0; i < N; i++) {
        Node *cur  = node_pool + i;
        cur->name  = sp;

        /* write "Name" */
        memcpy(sp, PREFIX, PREFIX_LEN);
        sp += PREFIX_LEN;

        /* write number */
        sp += u32toa(i, sp);

        /* null-terminate */
        *sp++ = '\0';

        /* link */
        cur->next = (i + 1 < N) ? (node_pool + i + 1) : NULL;
    }

    /* ── demo: print first 5 and last 5 names ──────────────────────────── */
    puts("=== First 5 persons ===");
    Node *cur = head;
    for (int i = 0; i < 5 && cur; i++, cur = cur->next)
        puts(cur->name);

    puts("\n=== Last 5 persons ===");
    cur = node_pool + N - 5;
    for (int i = 0; i < 5 && cur; i++, cur = cur->next)
        puts(cur->name);

    /* ── verify list length (with prefetch) ─────────────────────────────── */
    printf("\nCounting nodes...\n");
    unsigned long count = 0;
    for (Node *n = head; n; n = n->next) {
#ifdef __GNUC__
        __builtin_prefetch(n->next, 0, 1);
#endif
        count++;
    }
    printf("Total nodes: %lu\n", count);

    /* ── free ────────────────────────────────────────────────────────────── */
    free(str_pool);
    free(node_pool);
    return 0;
}