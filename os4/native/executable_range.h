#ifndef LD_EXECUTABLE_RANGE_H
#define LD_EXECUTABLE_RANGE_H
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

static inline bool ld_executable_maps(FILE *maps, uintptr_t address, size_t size) {
    if (!maps || !size || size > UINTPTR_MAX - address) return false;
    uintptr_t cursor = address, limit = address + size;
    char line[512];
    while (fgets(line, sizeof line, maps)) {
        unsigned long start, end;
        char permissions[8];
        if (sscanf(line, "%lx-%lx %7s", &start, &end, permissions) != 3 || end <= cursor) continue;
        if (start > cursor || permissions[0] != 'r' || permissions[2] != 'x') return false;
        cursor = end;
        if (cursor >= limit) return true;
    }
    return false;
}

struct ld_exec_vma_interval {
    uintptr_t start;
    uintptr_t end;
};

struct ld_exec_vma_cache {
    pthread_mutex_t lock;
    struct ld_exec_vma_interval *items;
    size_t count;
    size_t cap;
    int loaded;
};

static struct ld_exec_vma_cache g_ld_exec_cache = { PTHREAD_MUTEX_INITIALIZER, NULL, 0, 0, 0 };

static inline void ld_exec_reload_locked(struct ld_exec_vma_cache *c)
{
    FILE *maps = fopen("/proc/self/maps", "r");
    if (!maps) return;
    size_t n = 0;
    char line[512];
    while (fgets(line, sizeof line, maps)) {
        unsigned long start, end;
        char permissions[8];
        if (sscanf(line, "%lx-%lx %7s", &start, &end, permissions) != 3) continue;
        if (permissions[0] != 'r' || permissions[2] != 'x' || end <= start) continue;
        uintptr_t s = (uintptr_t)start;
        uintptr_t e = (uintptr_t)end;
        if (n > 0 && c->items[n - 1].end == s) {
            c->items[n - 1].end = e;
            continue;
        }
        if (n == c->cap) {
            size_t ncap = c->cap ? c->cap * 2u : 256u;
            struct ld_exec_vma_interval *tmp = (struct ld_exec_vma_interval *)realloc(
                c->items, ncap * sizeof(*tmp));
            if (!tmp) break;
            c->items = tmp;
            c->cap = ncap;
        }
        c->items[n].start = s;
        c->items[n].end = e;
        n++;
    }
    fclose(maps);
    c->count = n;
    c->loaded = 1;
}

static inline size_t ld_exec_lookup_locked(const struct ld_exec_vma_cache *c,
                                           uintptr_t address, size_t max_size)
{
    size_t lo = 0, hi = c->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        const struct ld_exec_vma_interval *it = &c->items[mid];
        if (address < it->start) {
            hi = mid;
        } else if (address >= it->end) {
            lo = mid + 1u;
        } else {
            size_t avail = (size_t)(it->end - address);
            return avail < max_size ? avail : max_size;
        }
    }
    return 0;
}

/* Return how many contiguous readable+executable bytes starting at `address`
 * are mapped (clamped to `max_size`), using a cached binary-searched snapshot
 * of /proc/self/maps that refreshes automatically on cache miss (e.g. dlopen). */
static inline size_t ld_executable_extent(uintptr_t address, size_t max_size)
{
    if (!max_size || address < 0x10000u) return 0;
    size_t lim = UINTPTR_MAX - address;
    size_t want = max_size <= lim ? max_size : lim;
    if (!want) return 0;
    struct ld_exec_vma_cache *c = &g_ld_exec_cache;
    pthread_mutex_lock(&c->lock);
    if (!c->loaded) ld_exec_reload_locked(c);
    size_t ext = ld_exec_lookup_locked(c, address, want);
    if (ext == 0) {
        ld_exec_reload_locked(c);
        ext = ld_exec_lookup_locked(c, address, want);
    }
    pthread_mutex_unlock(&c->lock);
    return ext;
}

static inline bool executable_range(uintptr_t address, size_t size)
{
    if (!size || size > UINTPTR_MAX - address) return false;
    return ld_executable_extent(address, size) >= size;
}

#endif
