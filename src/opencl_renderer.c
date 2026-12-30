#include "include/opencl_renderer.h"

#include <stdio.h>

#ifndef FRACTAL_HAVE_OPENCL

bool fractal_opencl_available(char *description, size_t description_size)
{
    snprintf(description, description_size, "CPU only: built without OpenCL");
    return false;
}

bool fractal_opencl_compute(const fractal_config *config, const escape_map *map,
                            char *error, size_t error_size)
{
    (void)config;
    (void)map;
    snprintf(error, error_size, "Built without OpenCL support");
    return false;
}

void fractal_opencl_shutdown(void)
{
}

#else

#define CL_TARGET_OPENCL_VERSION 120
#include <CL/cl.h>
#include <stdlib.h>
#include <string.h>

#include "render_fractal_cl.h" /* generated from render_fractal.cl */

/* The global size is a multiple of this, so that drivers can always split it
 * into efficient work groups. */
#define WORK_SIZE_MULTIPLE 64

typedef struct opencl_device {
    cl_device_id id;
    bool uses_amd_fp64;
} opencl_device;

typedef struct opencl_state {
    opencl_device device;
    cl_context context;
    cl_command_queue queue;
    cl_program program;
    cl_kernel kernel;
} opencl_state;

/* Created by the first render and reused by the following ones. */
static opencl_state shared_state;

/* Returns a string to be released with free(), or NULL. */
static char *read_device_string(cl_device_id device, cl_device_info property)
{
    size_t size = 0;
    if (clGetDeviceInfo(device, property, 0, NULL, &size) != CL_SUCCESS || size == 0)
        return NULL;
    char *text = malloc(size);
    if (text != NULL &&
        clGetDeviceInfo(device, property, size, text, NULL) != CL_SUCCESS) {
        free(text);
        return NULL;
    }
    return text;
}

/* Extension names are separated by spaces and none of them contains another
 * fp64 name, so a plain substring search is enough. */
static bool supports_fp64(cl_device_id id, bool *uses_amd_fp64)
{
    cl_device_fp_config fp64_config = 0;
    if (clGetDeviceInfo(id, CL_DEVICE_DOUBLE_FP_CONFIG, sizeof(fp64_config),
                        &fp64_config, NULL) != CL_SUCCESS || fp64_config == 0)
        return false;

    char *extensions = read_device_string(id, CL_DEVICE_EXTENSIONS);
    if (extensions == NULL)
        return false;
    bool has_khr = strstr(extensions, "cl_khr_fp64") != NULL;
    bool has_amd = strstr(extensions, "cl_amd_fp64") != NULL;
    free(extensions);

    *uses_amd_fp64 = !has_khr;
    return has_khr || has_amd;
}

static bool find_gpu_on_platform(cl_platform_id platform, opencl_device *found)
{
    cl_uint count = 0;
    if (clGetDeviceIDs(platform, CL_DEVICE_TYPE_GPU, 0, NULL, &count) != CL_SUCCESS ||
        count == 0)
        return false;

    bool success = false;
    cl_device_id *devices = malloc(count * sizeof(*devices));
    if (devices != NULL &&
        clGetDeviceIDs(platform, CL_DEVICE_TYPE_GPU, count, devices, NULL) == CL_SUCCESS) {
        for (cl_uint i = 0; i < count && !success; ++i) {
            found->id = devices[i];
            success = supports_fp64(devices[i], &found->uses_amd_fp64);
        }
    }
    free(devices);
    return success;
}

/* Finds the first GPU with double precision support. */
static bool find_gpu(opencl_device *found)
{
    cl_uint count = 0;
    if (clGetPlatformIDs(0, NULL, &count) != CL_SUCCESS || count == 0)
        return false;

    bool success = false;
    cl_platform_id *platforms = malloc(count * sizeof(*platforms));
    if (platforms != NULL && clGetPlatformIDs(count, platforms, NULL) == CL_SUCCESS) {
        for (cl_uint i = 0; i < count && !success; ++i)
            success = find_gpu_on_platform(platforms[i], found);
    }
    free(platforms);
    return success;
}

bool fractal_opencl_available(char *description, size_t description_size)
{
    static bool searched = false;
    static bool available = false;
    static char name[128] = "CPU only: no compatible OpenCL GPU";

    if (!searched) {
        searched = true;
        opencl_device device;
        available = find_gpu(&device);
        if (available) {
            char *device_name = read_device_string(device.id, CL_DEVICE_NAME);
            snprintf(name, sizeof(name), "%s",
                     device_name != NULL ? device_name : "Unknown GPU");
            free(device_name);
        }
    }
    snprintf(description, description_size, "%s", name);
    return available;
}

static void release_state(opencl_state *state)
{
    if (state->kernel != NULL)
        clReleaseKernel(state->kernel);
    if (state->program != NULL)
        clReleaseProgram(state->program);
    if (state->queue != NULL)
        clReleaseCommandQueue(state->queue);
    if (state->context != NULL)
        clReleaseContext(state->context);
    memset(state, 0, sizeof(*state));
}

static void print_build_log(const opencl_state *state)
{
    size_t size = 0;
    clGetProgramBuildInfo(state->program, state->device.id, CL_PROGRAM_BUILD_LOG,
                          0, NULL, &size);
    char *log = calloc(size + 1, 1);
    if (log != NULL &&
        clGetProgramBuildInfo(state->program, state->device.id, CL_PROGRAM_BUILD_LOG,
                              size, log, NULL) == CL_SUCCESS)
        fprintf(stderr, "OpenCL build log:\n%s\n", log);
    free(log);
}

/* On failure the caller releases what has been created so far. */
static cl_int create_state(opencl_state *state)
{
    cl_int status = CL_SUCCESS;
    if (!find_gpu(&state->device))
        return CL_DEVICE_NOT_FOUND;

    state->context = clCreateContext(NULL, 1, &state->device.id, NULL, NULL, &status);
    if (status != CL_SUCCESS)
        return status;
    state->queue = clCreateCommandQueue(state->context, state->device.id, 0, &status);
    if (status != CL_SUCCESS)
        return status;

    const char *source = render_fractal_cl;
    state->program = clCreateProgramWithSource(state->context, 1, &source, NULL, &status);
    if (status != CL_SUCCESS)
        return status;
    const char *options = state->device.uses_amd_fp64 ? "-cl-std=CL1.2 -DUSE_AMD_FP64"
                                                      : "-cl-std=CL1.2";
    status = clBuildProgram(state->program, 1, &state->device.id, options, NULL, NULL);
    if (status != CL_SUCCESS) {
        print_build_log(state);
        return status;
    }
    state->kernel = clCreateKernel(state->program, "render_fractal", &status);
    return status;
}

/* Passes every value on its own: the layout of a struct could differ between
 * the C compiler and the OpenCL one. */
static cl_int set_arguments(cl_kernel kernel, cl_mem buffer,
                            const fractal_config *config, const escape_map *map)
{
    const cl_double x_min = config->x_min, x_max = config->x_max;
    const cl_double y_min = config->y_min, y_max = config->y_max;
    const cl_double julia_re = config->julia_re, julia_im = config->julia_im;
    const cl_double escape_radius_squared = config->escape_radius_squared;
    const cl_uint width = (cl_uint)map->width;
    const cl_uint height = (cl_uint)map->height;
    const cl_uint iteration_limit = (cl_uint)map->iteration_limit;
    const cl_uint is_julia = config->kind == FRACTAL_JULIA;

    const struct {
        size_t size;
        const void *value;
    } arguments[] = {
        {sizeof(buffer), &buffer},
        {sizeof(x_min), &x_min}, {sizeof(x_max), &x_max},
        {sizeof(y_min), &y_min}, {sizeof(y_max), &y_max},
        {sizeof(julia_re), &julia_re}, {sizeof(julia_im), &julia_im},
        {sizeof(escape_radius_squared), &escape_radius_squared},
        {sizeof(width), &width}, {sizeof(height), &height},
        {sizeof(iteration_limit), &iteration_limit},
        {sizeof(is_julia), &is_julia}
    };

    cl_int status = CL_SUCCESS;
    for (cl_uint i = 0; i < sizeof(arguments) / sizeof(arguments[0]); ++i) {
        if (status == CL_SUCCESS)
            status = clSetKernelArg(kernel, i, arguments[i].size, arguments[i].value);
    }
    return status;
}

static cl_int run_kernel(const opencl_state *state, cl_mem buffer, const escape_map *map)
{
    size_t point_count = map->width * map->height;
    size_t global_size = (point_count + WORK_SIZE_MULTIPLE - 1) /
                         WORK_SIZE_MULTIPLE * WORK_SIZE_MULTIPLE;

    cl_int status = clEnqueueNDRangeKernel(state->queue, state->kernel, 1, NULL,
                                           &global_size, NULL, 0, NULL, NULL);
    /* The blocking read also waits for the kernel to finish. */
    if (status == CL_SUCCESS)
        status = clEnqueueReadBuffer(state->queue, buffer, CL_TRUE, 0,
                                     point_count * sizeof(cl_float), map->iterations,
                                     0, NULL, NULL);
    return status;
}

/* Writes which step failed, and returns true if it did not. */
static bool check(cl_int status, const char *step, char *error, size_t error_size)
{
    if (status != CL_SUCCESS)
        snprintf(error, error_size, "OpenCL %s, error %d", step, status);
    return status == CL_SUCCESS;
}

bool fractal_opencl_compute(const fractal_config *config, const escape_map *map,
                            char *error, size_t error_size)
{
    opencl_state *state = &shared_state;
    if (state->kernel == NULL &&
        !check(create_state(state), "setup", error, error_size)) {
        release_state(state);
        return false;
    }

    cl_int status = CL_SUCCESS;
    cl_mem buffer = clCreateBuffer(state->context, CL_MEM_WRITE_ONLY,
                                   map->width * map->height * sizeof(cl_float),
                                   NULL, &status);
    if (!check(status, "memory", error, error_size))
        return false;

    bool success = check(set_arguments(state->kernel, buffer, config, map),
                         "arguments", error, error_size) &&
                   check(run_kernel(state, buffer, map), "execution", error, error_size);
    clReleaseMemObject(buffer);
    return success;
}

void fractal_opencl_shutdown(void)
{
    release_state(&shared_state);
}

#endif
