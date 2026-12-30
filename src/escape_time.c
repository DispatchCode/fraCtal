#include "include/escape_time.h"

#include <stdbool.h>

#define N ESCAPE_BATCH_SIZE

/* Steps between two checks for early termination. */
#define STEPS_PER_CHECK 16

/* Compile the hot loop once per instruction set; the best one is picked when
 * the program starts, so a generic build still uses AVX2 or AVX-512. */
#ifdef FRACTAL_HAVE_TARGET_CLONES
#define SIMD_CLONES __attribute__((target_clones("avx512f", "avx2", "default")))
#else
#define SIMD_CLONES
#endif

/* The main cardioid and the period-2 disk never escape: no need to iterate. */
static bool in_mandelbrot_main_body(double re, double im)
{
    double im2 = im * im;
    double from_cusp = re - 0.25;
    double q = from_cusp * from_cusp + im2;
    bool in_cardioid = q * (q + from_cusp) < 0.25 * im2;
    bool in_period2_disk = (re + 1.0) * (re + 1.0) + im2 < 0.0625;
    return in_cardioid || in_period2_disk;
}

static bool all_settled(const double magnitude[N], double escape,
                        const bool never_escapes[N])
{
    bool settled = true;
    for (int i = 0; i < N; ++i)
        settled &= never_escapes[i] || !(magnitude[i] < escape);
    return settled;
}

/* Iterates every point until it escapes. Escaped points are frozen instead of
 * leaving the loop, so all lanes always execute the same instructions.
 *
 * An orbit that returns exactly to an earlier value is periodic and can never
 * escape: comparing z with a saved reference finds most interior points long
 * before the iteration limit, without changing the result. */
SIMD_CLONES
static void iterate(escape_batch *batch, bool never_escapes[N],
                    double iteration_limit, double escape)
{
    double z_re[N], z_im[N], c_re[N], c_im[N];
    double reference_re[N], reference_im[N];
    double iterations[N], magnitude[N];

    for (int i = 0; i < N; ++i) {
        reference_re[i] = z_re[i] = batch->z_re[i];
        reference_im[i] = z_im[i] = batch->z_im[i];
        c_re[i] = batch->c_re[i];
        c_im[i] = batch->c_im[i];
        iterations[i] = 0.0;
        magnitude[i] = 0.0;
    }

    double done = 0.0;
    double next_reference = STEPS_PER_CHECK;
    while (done < iteration_limit && !all_settled(magnitude, escape, never_escapes)) {
        double remaining = iteration_limit - done;
        int steps = remaining < STEPS_PER_CHECK ? (int)remaining : STEPS_PER_CHECK;

        for (int step = 0; step < steps; ++step) {
            for (int i = 0; i < N; ++i) {
                double next_re = z_re[i] * z_re[i] - z_im[i] * z_im[i] + c_re[i];
                double next_im = 2.0 * z_re[i] * z_im[i] + c_im[i];
                double next_magnitude = next_re * next_re + next_im * next_im;
                bool active = magnitude[i] < escape;

                z_re[i] = active ? next_re : z_re[i];
                z_im[i] = active ? next_im : z_im[i];
                magnitude[i] = active ? next_magnitude : magnitude[i];
                iterations[i] += active ? 1.0 : 0.0;
            }
        }
        done += steps;

        for (int i = 0; i < N; ++i)
            never_escapes[i] |= magnitude[i] < escape &&
                                z_re[i] == reference_re[i] && z_im[i] == reference_im[i];

        /* Renew the reference at doubling distances to catch any period. */
        if (done >= next_reference) {
            next_reference *= 2.0;
            for (int i = 0; i < N; ++i) {
                reference_re[i] = z_re[i];
                reference_im[i] = z_im[i];
            }
        }
    }

    for (int i = 0; i < N; ++i) {
        batch->iterations[i] = never_escapes[i] ? iteration_limit : iterations[i];
        batch->magnitude_squared[i] = magnitude[i];
    }
}

void escape_time_mandelbrot(escape_batch *batch, double iteration_limit,
                            double escape_radius_squared)
{
    /* Orbits of the set stay within |z| <= 2: a smaller radius would stop
     * them early, so the shortcut only holds from 2^2 upwards. */
    bool shortcut_is_valid = escape_radius_squared >= 4.0;
    bool never_escapes[N];
    for (int i = 0; i < N; ++i)
        never_escapes[i] = shortcut_is_valid &&
                           in_mandelbrot_main_body(batch->c_re[i], batch->c_im[i]);
    iterate(batch, never_escapes, iteration_limit, escape_radius_squared);
}

void escape_time_julia(escape_batch *batch, double iteration_limit,
                       double escape_radius_squared)
{
    bool never_escapes[N] = {false};
    iterate(batch, never_escapes, iteration_limit, escape_radius_squared);
}
