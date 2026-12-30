#ifndef FRACTAL_CPU_RENDERER_H
#define FRACTAL_CPU_RENDERER_H

#include "mandelbrot.h"

/* Fills map, already allocated, from a valid config. */
void fractal_cpu_compute(const fractal_config *config, const escape_map *map,
                         atomic_bool *cancelled);

#endif
