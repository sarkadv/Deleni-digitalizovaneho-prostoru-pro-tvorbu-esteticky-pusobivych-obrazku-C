/*
 * The library's single random generator (the Python program uses `random` and `numpy.random`;
 * both are replaced by this one). xoshiro256** seeded through splitmix64.
 * Without rng_seed() the generator is seeded from the operating system on first use.
 */
#ifndef STYLIZE_RNG_H
#define STYLIZE_RNG_H

#include <stdint.h>

/* Seeds the generator (random.seed); also drops a pending spare value of rng_normal. */
void rng_seed(uint64_t seed);

/* Next raw 64-bit output of xoshiro256**. */
uint64_t rng_next(void);

/* Uniform double in [0, 1) (random.random()). */
double rng_random(void);

/* Uniform integer in [0, n) for n > 0. */
uint64_t rng_below(uint64_t n);

/* Uniform integer in [low, high], both inclusive (random.randint). */
int rng_randint(int low, int high);

/* Uniform integer in [low, high), high exclusive (scipy.stats.randint(low, high).rvs()).
 * Returns low if the range is empty. */
int rng_randint_excl(int low, int high);

/* random.uniform(a, b) = a + (b - a) * random() */
double rng_uniform(double a, double b);

/* Normal distribution N(mean, sd) (numpy.random.normal). */
double rng_normal(double mean, double sd);

/* Fisher-Yates shuffle of an int array (random.shuffle). */
void rng_shuffle_ints(int *a, int n);

#endif
