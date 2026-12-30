#ifndef FRACTAL_ESCAPE_TIME_H
#define FRACTAL_ESCAPE_TIME_H

/* Points iterated together, so the compiler can use SIMD instructions. */
#define ESCAPE_BATCH_SIZE 16

typedef struct escape_batch {
    /* Input: starting point and constant of z = z^2 + c. */
    double z_re[ESCAPE_BATCH_SIZE], z_im[ESCAPE_BATCH_SIZE];
    double c_re[ESCAPE_BATCH_SIZE], c_im[ESCAPE_BATCH_SIZE];

    /* Output: iterations done and last |z|^2. A point escaped if and only if
     * its magnitude_squared is not below the escape radius. */
    double iterations[ESCAPE_BATCH_SIZE];
    double magnitude_squared[ESCAPE_BATCH_SIZE];
} escape_batch;

void escape_time_mandelbrot(escape_batch *batch, double iteration_limit,
                            double escape_radius_squared);
void escape_time_julia(escape_batch *batch, double iteration_limit,
                       double escape_radius_squared);

#endif
