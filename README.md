# fraCtal

A fast Mandelbrot and Julia explorer written in C. Zoom with the mouse wheel, drag to move, save what you like as PNG.

![The fraCtal window](docs/images/gui.png)

- Renders on the **CPU** (threads and SIMD) or on the **GPU** (OpenCL, optional)
- Adds iterations and resolution as you zoom in
- Two ways to color, with ready-made palettes; colors change instantly, even in a deep zoom
- Every setting is explained: move the mouse over its **?**

## Quick start

On openSUSE Tumbleweed:

```sh
sudo zypper install gcc cmake git pkgconf-pkg-config sdl2-compat-devel
sudo zypper install opencl-headers ocl-icd-devel    # optional, for the GPU

cmake --workflow --preset default    # defined in CMakePresets.json
./build/fraCtal
```

[Nuklear](https://github.com/Immediate-Mode-UI/Nuklear) is downloaded automatically if it is not in `src/lib/nuklear` or installed in the system.

<details>
<summary>Debug build, older CMake, GPU not detected</summary>

- **Debug build:** `cmake --workflow --preset debug`, then `./build/debug/fraCtal`
- **CMake older than 3.25:** `cmake -S . -B build && cmake --build build`
- **GPU not detected:** it needs an OpenCL driver and double precision support. `clinfo -l` lists the devices that OpenCL can see.

</details>

## Controls

| Action | How |
|--------|-----|
| Zoom | mouse wheel on the image |
| Move | drag the image |
| Go back to the full view | **Reset view** |
| Apply the edited settings | **Render** (it lights up when needed) |
| Understand a setting | mouse over the **?** at its right |
| Export the image | **Save PNG**; you can keep exploring while it saves |
| Quit | <kbd>Esc</kbd> |

## Colors

In the **Colors** section choose how to color, then pick a palette or set your own colors.

![The Colors section and a help text](docs/images/help.png)

### By position

The background changes from left to right and from top to bottom. A glow lights up the filaments near the set.

| Classic | Sunset |
|:---:|:---:|
| ![Classic palette](docs/images/seahorse.png) | ![Sunset palette](docs/images/sunset.png) |
| **Aurora** | **Night** |
| ![Aurora palette](docs/images/aurora.png) | ![Night palette](docs/images/night.png) |

### By speed

The color depends on how fast a point escapes.

| Ocean | Fire |
|:---:|:---:|
| ![Ocean palette](docs/images/ocean.png) | ![Fire palette](docs/images/fire.png) |
| **Forest** | **Ink** |
| ![Forest palette](docs/images/forest.png) | ![Ink palette](docs/images/ink.png) |

> **Tip:** if the image looks flat, lower **Iterations** (150 to 900 here) and set **Escape radius squared** to 100.

## Places to visit

Type the bounds in the **View** section. The images use the Classic palette and 1500 iterations.

| | Left | Right | Bottom | Top |
|---|---|---|---|---|
| **Seahorse valley** (above, in Colors) | -0.7523 | -0.7403 | 0.106825 | 0.113575 |
| **Five-armed bulb** | -0.65 | -0.35 | -0.664375 | -0.495625 |

| Five-armed bulb | A Julia set |
|:---:|:---:|
| ![Five-armed bulb](docs/images/bulb.png) | ![Julia set](docs/images/julia.png) |

## How it works

Each pixel is a point *c* of the complex plane. Starting from *z* = 0, the program repeats:

> *z* → *z*² + *c*

If *z* stays small forever, the point belongs to the **Mandelbrot set**. If |*z*| gets larger than 2 it will never come back: the point *escapes*, and the number of steps it took decides its color. "Forever" is approximated by the **Iterations** setting.

A **Julia set** uses the same formula, but *c* is the same for the whole image and *z* starts from the pixel.

## Source code

| File | Content |
|------|---------|
| `src/mandelbrot.c` | settings, validation, PNG export |
| `src/cpu_renderer.c` | how fast each point escapes, on the CPU |
| `src/escape_time.c` | the hot loop, 16 points at a time |
| `src/opencl_renderer.c`, `src/render_fractal.cl` | the same, on the GPU |
| `src/coloring.c` | from escape speed to colors |
| `src/parallel_rows.c` | splits the work among threads |
| `src/render_task.c` | rendering in the background |
| `src/save_task.c` | saving in the background |
| `src/gui.c` | window and main loop |
| `src/gui_panel.c`, `src/gui_widgets.c` | side panel |
| `src/gui_preview.c` | image, zoom and drag |

## Gallery

Images made with earlier versions of fraCtal.

| | |
|:---:|:---:|
| ![Blue zoom](https://user-images.githubusercontent.com/4256708/77240063-f7f40700-6be1-11ea-9f38-c13ff1490270.png) | ![Aquamarine](https://user-images.githubusercontent.com/4256708/77239849-64b9d200-6bdf-11ea-98d5-e276d224ca15.png) |
| ![Blue and green](https://user-images.githubusercontent.com/4256708/77239862-8024dd00-6bdf-11ea-8ad0-5e8889790ffb.png) | ![Orange](https://user-images.githubusercontent.com/4256708/77239872-a77baa00-6bdf-11ea-9c47-882b53eb7d77.png) |

## Credits

Thanks to [BrutPitt](https://github.com/BrutPitt) for the hints on the color algorithm. fraCtal uses [SDL2](https://www.libsdl.org/), [Nuklear](https://github.com/Immediate-Mode-UI/Nuklear) and [LodePNG](https://github.com/lvandeve/lodepng), and is released under the [GPL v3](LICENSE).
