#include "rng.h"

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* Lemire's bounded integers need a 64 x 64 -> 128-bit product. ISO C has no 128-bit type; GCC and Clang
 * provide one as an extension. The exact product is needed: the values must not depend on the platform. */
#ifndef __SIZEOF_INT128__
#error "rng.c needs a compiler with a 128-bit integer type (GCC or Clang)"
#endif

/*
 * The generator's state is global on purpose: it mirrors the module-level state of Python's `random` and
 * `numpy.random`, which the Python program seeds once and draws from everywhere. Only this file uses it.
 */
static uint64_t state[4];
static bool seeded = false;
static bool has_spare = false;   /* the polar method makes normal values in pairs */
static double spare;

/* splitmix64 (Vigna): the published constants, used only to spread the seed over the state */
static uint64_t splitmix64(uint64_t *x) {
    *x += 0x9e3779b97f4a7c15ULL;
    uint64_t z = *x;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

void rng_seed(uint64_t seed) {
    uint64_t x = seed;
    for (int i = 0; i < 4; i++)
        state[i] = splitmix64(&x);
    seeded = true;
    has_spare = false;
}

static inline uint64_t rotl(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

/* A seed from the operating system (used when the program does not seed the generator itself). */
static uint64_t system_seed(void) {
    uint64_t s = 0;
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    arc4random_buf(&s, sizeof s);
#else
    /* other systems (Linux: arc4random_buf only from glibc 2.36): /dev/urandom, else the time */
    FILE *f = fopen("/dev/urandom", "rb");
    bool read = f != NULL && fread(&s, sizeof s, 1, f) == 1;
    if (f != NULL)
        fclose(f);
    if (!read)
        s = (uint64_t) time(NULL) ^ (uint64_t) clock();
#endif
    return s;
}

uint64_t rng_next(void) {
    if (!seeded)
        rng_seed(system_seed());
    uint64_t result = rotl(state[1] * 5, 7) * 9;
    uint64_t t = state[1] << 17;
    state[2] ^= state[0];
    state[3] ^= state[1];
    state[1] ^= state[2];
    state[0] ^= state[3];
    state[2] ^= t;
    state[3] = rotl(state[3], 45);
    return result;
}

double rng_random(void) {
    return (double) (rng_next() >> 11) * 0x1.0p-53;
}

uint64_t rng_below(uint64_t n) {
    assert(n > 0);
    /* Lemire's unbiased bounded integers */
    __uint128_t m = (__uint128_t) rng_next() * n;
    uint64_t low = (uint64_t) m;
    if (low < n) {
        uint64_t threshold = -n % n;
        while (low < threshold) {
            m = (__uint128_t) rng_next() * n;
            low = (uint64_t) m;
        }
    }
    return (uint64_t) (m >> 64);
}

int rng_randint(int low, int high) {
    if (high < low)
        return low;
    return low + (int) rng_below((uint64_t) ((int64_t) high - low + 1));
}

int rng_randint_excl(int low, int high) {
    if (high <= low)
        return low;
    return low + (int) rng_below((uint64_t) ((int64_t) high - low));
}

double rng_uniform(double a, double b) {
    return a + (b - a) * rng_random();
}

double rng_normal(double mean, double sd) {
    double z;
    if (has_spare) {
        has_spare = false;
        z = spare;
    } else {
        double u;
        double v;
        double s;
        do {
            u = 2.0 * rng_random() - 1.0;
            v = 2.0 * rng_random() - 1.0;
            s = u * u + v * v;
        } while (s >= 1.0 || s == 0.0);
        double f = sqrt(-2.0 * log(s) / s);
        spare = v * f;
        has_spare = true;
        z = u * f;
    }
    return mean + sd * z;
}

void rng_shuffle_ints(int *a, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = (int) rng_below((uint64_t) i + 1);
        int t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
}
