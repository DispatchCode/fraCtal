/* Embedded in the executable by cmake/EmbedText.cmake. */

#ifdef USE_AMD_FP64
#pragma OPENCL EXTENSION cl_amd_fp64 : enable
#else
#pragma OPENCL EXTENSION cl_khr_fp64 : enable
#endif

/* Must match kernel_params in opencl_renderer.c. */
typedef struct {
    double x_min, x_max, y_min, y_max;
    double julia_re, julia_im;
    double escape_radius_squared;
    double red_left, red_right, blue_top, blue_bottom;
    double green_from_iteration, green_intensity, green_minimum;
    uint width, height, iteration_limit;
    uint is_julia, color_by_position, fade_near_set;
    uchar4 outer, edge, inside;
    uint padding;
} kernel_params;

/* The main cardioid and the period-2 disk never escape: no need to iterate. */
bool in_mandelbrot_main_body(double re, double im)
{
    double im2 = im * im;
    double from_cusp = re - 0.25;
    double q = from_cusp * from_cusp + im2;
    return q * (q + from_cusp) < 0.25 * im2 ||
           (re + 1.0) * (re + 1.0) + im2 < 0.0625;
}

/* Fractional iteration count, which removes the visible color bands. */
double smooth_iterations(uint iterations, double magnitude_squared)
{
    if (!isfinite(magnitude_squared) || magnitude_squared <= 1.0)
        return (double)iterations;
    double log_magnitude = 0.5 * log(magnitude_squared);
    double correction = log(log_magnitude / log(2.0)) / log(2.0);
    return isfinite(correction) ? iterations + 1.0 - correction : (double)iterations;
}

uchar4 color_by_iterations(const kernel_params *p, uint iterations, double magnitude_squared)
{
    if (magnitude_squared < p->escape_radius_squared)
        return p->inside;
    double amount = smooth_iterations(iterations, magnitude_squared) / p->iteration_limit;
    double4 outer = convert_double4(p->outer);
    double4 edge = convert_double4(p->edge);
    return convert_uchar4_sat_rtz(outer + (edge - outer) * clamp(amount, 0.0, 1.0));
}

/* Same curve as green_channel in cpu_renderer.c. */
double green_channel(const kernel_params *p, double iterations, double limit)
{
    double first = fmax(p->green_from_iteration, 1.0);
    if (iterations <= first)
        return 0.0;
    double progress = iterations < limit ? log(iterations / first) / log(limit / first) : 1.0;
    double peak = 4.0 * progress * (1.0 - progress);
    return p->green_intensity * peak + p->green_minimum * progress;
}

uchar4 color_by_position(const kernel_params *p, uint x, uint y,
                         uint iterations, double magnitude_squared)
{
    double limit = p->iteration_limit;
    bool escaped = magnitude_squared >= p->escape_radius_squared;
    double smoothed = escaped ? smooth_iterations(iterations, magnitude_squared) : limit;
    double red = p->red_left + (p->red_right - p->red_left) * x / p->width;
    double blue = p->blue_top + (p->blue_bottom - p->blue_top) * y / p->height;
    double green = green_channel(p, smoothed, limit);

    double fade = 1.0;
    if (p->fade_near_set) {
        double fraction = iterations / limit;
        fade = 1.0 - fraction * fraction;
    }
    return convert_uchar4_sat_rtz((double4)(red * fade, green, blue * fade, 255.0));
}

__kernel void render_fractal(__global uchar4 *pixels, const kernel_params p)
{
    /* The host rounds the global size up: ignore the extra work items. */
    size_t index = get_global_id(0);
    if (index >= (size_t)p.width * p.height)
        return;

    uint x = (uint)(index % p.width);
    uint y = (uint)(index / p.width);
    double point_re = p.x_min + (p.x_max - p.x_min) * x / max(p.width - 1, 1u);
    double point_im = p.y_max - (p.y_max - p.y_min) * y / max(p.height - 1, 1u);

    double z_re = p.is_julia ? point_re : 0.0;
    double z_im = p.is_julia ? point_im : 0.0;
    double c_re = p.is_julia ? p.julia_re : point_re;
    double c_im = p.is_julia ? p.julia_im : point_im;

    uint iterations = 0;
    double magnitude_squared = 0.0;
    if (!p.is_julia && p.escape_radius_squared >= 4.0 &&
        in_mandelbrot_main_body(c_re, c_im))
        iterations = p.iteration_limit;

    double re2 = z_re * z_re;
    double im2 = z_im * z_im;
    while (iterations < p.iteration_limit && magnitude_squared < p.escape_radius_squared) {
        z_im = 2.0 * z_re * z_im + c_im;
        z_re = re2 - im2 + c_re;
        re2 = z_re * z_re;
        im2 = z_im * z_im;
        magnitude_squared = re2 + im2;
        ++iterations;
    }

    uchar4 color = p.color_by_position
                       ? color_by_position(&p, x, y, iterations, magnitude_squared)
                       : color_by_iterations(&p, iterations, magnitude_squared);
    color.w = 255;
    pixels[index] = color;
}
