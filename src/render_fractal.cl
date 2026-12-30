/* Embedded in the executable by cmake/EmbedText.cmake. */

#ifdef USE_AMD_FP64
#pragma OPENCL EXTENSION cl_amd_fp64 : enable
#else
#pragma OPENCL EXTENSION cl_khr_fp64 : enable
#endif

/* The main cardioid and the period-2 disk never escape: no need to iterate. */
bool in_mandelbrot_main_body(double re, double im)
{
    double im2 = im * im;
    double from_cusp = re - 0.25;
    double q = from_cusp * from_cusp + im2;
    return q * (q + from_cusp) < 0.25 * im2 ||
           (re + 1.0) * (re + 1.0) + im2 < 0.0625;
}

/* Same function as in cpu_renderer.c. */
double smooth_iterations(uint iterations, double magnitude_squared)
{
    if (!isfinite(magnitude_squared) || magnitude_squared <= 1.0)
        return iterations;
    double correction = log2(0.5 * log2(magnitude_squared));
    return isfinite(correction) ? iterations + 1.0 - correction : iterations;
}

/* Writes the iterations needed to escape, or INFINITY inside the set. The
 * arguments must match set_arguments in opencl_renderer.c. */
__kernel void render_fractal(__global float *map,
                             double x_min, double x_max, double y_min, double y_max,
                             double julia_re, double julia_im,
                             double escape_radius_squared,
                             uint width, uint height, uint iteration_limit, uint is_julia)
{
    /* The host rounds the global size up: ignore the extra work items. */
    size_t index = get_global_id(0);
    if (index >= (size_t)width * height)
        return;

    uint x = (uint)(index % width);
    uint y = (uint)(index / width);
    double point_re = x_min + (x_max - x_min) * x / max(width - 1, 1u);
    double point_im = y_max - (y_max - y_min) * y / max(height - 1, 1u);

    double z_re = is_julia ? point_re : 0.0;
    double z_im = is_julia ? point_im : 0.0;
    double c_re = is_julia ? julia_re : point_re;
    double c_im = is_julia ? julia_im : point_im;

    uint iterations = 0;
    double magnitude_squared = 0.0;
    if (!is_julia && escape_radius_squared >= 4.0 &&
        in_mandelbrot_main_body(c_re, c_im))
        iterations = iteration_limit;

    double re2 = z_re * z_re;
    double im2 = z_im * z_im;
    while (iterations < iteration_limit && magnitude_squared < escape_radius_squared) {
        z_im = 2.0 * z_re * z_im + c_im;
        z_re = re2 - im2 + c_re;
        re2 = z_re * z_re;
        im2 = z_im * z_im;
        magnitude_squared = re2 + im2;
        ++iterations;
    }

    map[index] = magnitude_squared < escape_radius_squared
                     ? INFINITY
                     : (float)smooth_iterations(iterations, magnitude_squared);
}
