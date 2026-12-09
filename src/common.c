#include "common.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VEC_INITIAL_CAPACITY 16      /* first allocation of a PointVec / DPointVec */
#define SET_MIN_CAPACITY 16          /* smallest hash table of a PointSet (a power of two) */

void *xmalloc(size_t size) {
    void *p = malloc(size ? size : 1);
    if (!p) {
        fprintf(stderr, "stylize: out of memory\n");
        abort();
    }
    return p;
}

void *xcalloc(size_t count, size_t size) {
    void *p = calloc(count ? count : 1, size ? size : 1);
    if (!p) {
        fprintf(stderr, "stylize: out of memory\n");
        abort();
    }
    return p;
}

void *xrealloc(void *ptr, size_t size) {
    void *p = realloc(ptr, size ? size : 1);
    if (!p) {
        fprintf(stderr, "stylize: out of memory\n");
        abort();
    }
    return p;
}

void pv_init(PointVec *v) {
    v->data = NULL;
    v->len = 0;
    v->cap = 0;
}

void pv_free(PointVec *v) {
    free(v->data);
    pv_init(v);
}

void pv_reserve(PointVec *v, size_t cap) {
    if (cap > v->cap) {
        v->cap = cap;
        v->data = xrealloc(v->data, v->cap * sizeof(Point));
    }
}

void pv_push(PointVec *v, Point p) {
    if (v->len == v->cap)
        pv_reserve(v, v->cap ? v->cap * 2 : VEC_INITIAL_CAPACITY);
    v->data[v->len] = p;
    v->len++;
}

void pv_append(PointVec *v, const Point *pts, size_t n) {
    pv_reserve(v, v->len + n);
    if (n)
        memcpy(v->data + v->len, pts, n * sizeof(Point));
    v->len += n;
}

void dpv_init(DPointVec *v) {
    v->data = NULL;
    v->len = 0;
    v->cap = 0;
}

void dpv_free(DPointVec *v) {
    free(v->data);
    dpv_init(v);
}

void dpv_push(DPointVec *v, DPoint p) {
    if (v->len == v->cap) {
        v->cap = v->cap ? v->cap * 2 : VEC_INITIAL_CAPACITY;
        v->data = xrealloc(v->data, v->cap * sizeof(DPoint));
    }
    v->data[v->len] = p;
    v->len++;
}

int py_round(double v) {
    /* rint() uses the current rounding mode, which is round-half-to-even by default */
    return (int) rint(v);
}

/* ---- point set ---------------------------------------------------------------------------------- */

static uint64_t pack(Point p) {
    return (uint64_t) (uint32_t) p.x << 32 | (uint32_t) p.y;
}

static size_t hash64(uint64_t k) {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33;
    return (size_t) k;
}

void ps_init(PointSet *s, size_t expected) {
    size_t cap = SET_MIN_CAPACITY;
    while (cap < expected * 2)
        cap *= 2;
    s->cap = cap;
    s->len = 0;
    s->keys = xmalloc(cap * sizeof(uint64_t));
    s->used = xcalloc(cap, 1);
}

void ps_free(PointSet *s) {
    free(s->keys);
    free(s->used);
    s->keys = NULL;
    s->used = NULL;
    s->cap = 0;
    s->len = 0;
}

static bool ps_insert_key(uint64_t *keys, uint8_t *used, size_t cap, uint64_t key) {
    size_t i = hash64(key) & (cap - 1);
    while (used[i]) {
        if (keys[i] == key)
            return false;
        i = (i + 1) & (cap - 1);
    }
    used[i] = 1;
    keys[i] = key;
    return true;
}

bool ps_contains(const PointSet *s, Point p) {
    uint64_t key = pack(p);
    size_t i = hash64(key) & (s->cap - 1);
    while (s->used[i]) {
        if (s->keys[i] == key)
            return true;
        i = (i + 1) & (s->cap - 1);
    }
    return false;
}

bool ps_add(PointSet *s, Point p) {
    if ((s->len + 1) * 2 > s->cap) {
        size_t ncap = s->cap * 2;
        uint64_t *nk = xmalloc(ncap * sizeof(uint64_t));
        uint8_t *nu = xcalloc(ncap, 1);
        for (size_t i = 0; i < s->cap; i++)
            if (s->used[i])
                ps_insert_key(nk, nu, ncap, s->keys[i]);
        free(s->keys);
        free(s->used);
        s->keys = nk;
        s->used = nu;
        s->cap = ncap;
    }
    if (ps_insert_key(s->keys, s->used, s->cap, pack(p))) {
        s->len++;
        return true;
    }
    return false;
}

void pv_unique(PointVec *v) {
    PointSet seen;
    ps_init(&seen, v->len);
    size_t out = 0;
    for (size_t i = 0; i < v->len; i++)
        if (ps_add(&seen, v->data[i])) {
            v->data[out] = v->data[i];
            out++;
        }
    v->len = out;
    ps_free(&seen);
}
