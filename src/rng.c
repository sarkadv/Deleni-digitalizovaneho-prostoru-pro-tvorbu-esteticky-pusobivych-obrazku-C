#include "rng.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

static uint64_t state[4];
static bool seeded = false;
static bool has_spare = false;   /* the polar method makes normal values in pairs */
static double spare;

static uint64_t splitmix64(uint64_t *x) {
    uint64_t z = (*x += 0x9e3779b97f4a7c15ULL);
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

uint64_t rng_next(void) {
    if (!seeded) {
        uint64_t s;
        arc4random_buf(&s, sizeof s);
        rng_seed(s);
    }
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
        double u, v, s;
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
