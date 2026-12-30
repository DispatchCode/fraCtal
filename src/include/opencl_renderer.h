#ifndef FRACTAL_OPENCL_RENDERER_H
#define FRACTAL_OPENCL_RENDERER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mandelbrot.h"

/* Same contracts as fractal_backend_available() and fractal_render();
 * config must already be valid. */
bool fractal_opencl_available(char *description, size_t description_size);
uint8_t *fractal_opencl_render(const fractal_config *config,
                               char *error, size_t error_size);
void fractal_opencl_shutdown(void);

#endif
