#ifndef FRACTAL_CPU_RENDERER_H
#define FRACTAL_CPU_RENDERER_H

#include <stddef.h>
#include <stdint.h>

#include "mandelbrot.h"

/* Same contract as fractal_render(); config must already be valid. */
uint8_t *fractal_cpu_render(const fractal_config *config,
                            char *error, size_t error_size);

#endif
