# Review against the C best practices (KIV/PC error list)

Date: 2026-12-08. Scope: all of `src/` and `include/` (about 6,000 lines), checked against
`.claude/skills/c-best-practices/SKILL.md`. Each finding is written as `P### file:line - problem`.

State at review time:
- The build has no warnings, also with `-Wpedantic -Wmissing-prototypes -Wshadow` added.
- Logic tests: 281 passed, 45 GUI tests deselected (`-m "not ui"`).
- No leaks or lost `realloc` results found. Nothing to report for P102, P207, P208, P211, P402 or P202.

## 1. Crashes and memory errors (fix first)

- [x] **P204 / P212 `src/visualizer.c:13,58`** - crashes on very wide or tall images. Cairo can't create a
  surface wider or taller than 32,767 px. The surface's status isn't checked, so
  `cairo_image_surface_get_data` returns NULL and the copy loop reads through it. Reproduced:
  `st_create_image` with a 40000×1 image ends with a segmentation fault (exit 139).
- [x] **P212 `src/distributions.c:20`** - undefined behaviour for a 0×0 image: `log(0)` is −∞ and
  `py_round(-inf)` converts it to `int`. `st_generate_points` with width 0 returned 0 points only because of
  how arm64 handles this conversion.
- [x] **P212 `src/stylize_api.c:349`** - possible buffer overflow in `st_write_points_to_file`: a negative
  `path_size` becomes a huge `size_t`, so `snprintf` can write past the end of `path`.
- [x] **P210 `src/gui/result_window.c:54` → `src/gui/image_scale.c:34`** - an image wider than about 630 × its
  height gets a scaled height of 0. Then `scale = in/0` is infinite and `(int) ceil(inf)` is undefined
  behaviour. Pillow raises an error in this case instead. Found by reading the code, not reproduced.

## 2. P212 - public `st_*` functions don't check their arguments

`src/stylize_api.c` checks no NULL pointers, sizes or enum ranges, and replaces wrong values silently:
- [x] `st_convolution_kernel` (line 99) treats any value except GAUSSIAN as LAPLACE.
- [x] `st_create_image` (line 339) treats any unknown region kind as QUADTREE, and an unknown effect gives a
  blank image.
- [x] An unknown `distribution` (`st_generate_points`) or `tessellation` (`st_generate_regions`) gives empty
  output.
- [x] A negative `n` in `st_split_polygon` aborts in `xmalloc`.
- [x] There are no `assert`s anywhere. One documented precondition needs one: `src/region.c:168-169` needs
  `r->n >= 2`, otherwise the `memmove` length is negative.

## 3. P206 / P309 - non-standard constructs and portability

- [x] `src/rng.c:34` - `arc4random_buf` exists on Linux only from glibc 2.36 on. Guard it with `#ifdef` and
  add a fallback.
- [x] `src/rng.c:54` (`__uint128_t`), `src/delaunay.c:42` (`__int128`) and `include/stylize.h:21`
  (`__attribute__`) are GCC/Clang extensions. The 128-bit types are needed for exact results, so say so in
  a comment. Guard `ST_API` with `#if defined(__GNUC__)`.
- [x] `M_PI` (`src/image_drawer.c:32`, `src/polygon_ops.c`, `src/gui/image_scale.c:14`) and `localtime_r`
  (`src/file_writer.c:9`) aren't C11. They build only because CMake defaults to `gnu11`.
- [x] `src/stylize_api.c:39-45` - `as_points` and `as_dpoints` cast `int*` to `Point*`. Add
  `_Static_assert(sizeof(Point) == 2 * sizeof(int), ...)` so the layout assumption is checked at compile time.

## 4. P201 - header prototypes without comments

- [x] `src/common.h:38-52,73-74` - `pv_*`, `dpv_*`, `ps_init` / `ps_free`.
- [x] `src/region.h:31-42` - `rv_init` / `rv_free` and all `region_draw_*`. `RegionVec.items` (line 27) isn't
  marked `/* owned */`.
- [x] `src/rng.h:11,13`, `src/color_utils.h:9,11,27,29,31`, `src/geometry_utils.h:24,42`.
- [x] `src/delaunay.h:29-30` - `voronoi_build` / `voronoi_free` need a note on who owns the memory.
- [x] GUI headers: `src/gui/generating_frame.h:20-26`, `src/gui/options_frame.h:35-38`,
  `src/gui/result_window.h:19`, `src/gui/controller.h:48-55`.
- [x] `include/stylize.h` - many functions don't say how large the `out` buffer must be (e.g.
  `st_get_point_color` needs 3 doubles, `st_color_int_to_float` needs `n`).

## 5. P304 - cryptic shortcuts

- [x] Nested `?:` - `src/stylize_api.c:307,339`, `src/delaunay.c:47,58,190,480`,
  `src/distributions.c:148,153`, `src/image_io.c:165`.
- [x] `++` / `--` inside larger expressions - `src/color_utils.c:45` (`if (++counts[k] > best)`),
  `src/color_utils.c:164` (`buf[k++] = ... ? tmp[b++] : tmp[a++]`), `src/gui/gui_util.c:37` (`++counter`
  inside the `snprintf` call).
- [x] The `arr[len++] = x` pattern is used throughout the code. Decision (user): not accepted. Replaced
  everywhere with the assignment and the increment as separate statements.

## 6. P203 - functions too long

- [x] `src/polygon_ops.c:185` `overlay` - about 190 lines with four separate steps: segments, edges, rings,
  shells.
- [x] `src/color_utils.c:87` `find_points_most_common_colors` (about 100 lines).
- [x] `src/distributions.c:477` `error_distribution` (about 95).
- [x] `src/delaunay.c:421` `voronoi_build` (about 90), `src/delaunay.c:252` `build_mesh` (about 85).
- [x] `src/distributions.c:305` `laplace_distribution` (about 80).

## 7. Smaller items

- [x] **P306 `src/color_utils.c:148`** - misleading comment: it says the stored `index` makes the sort
  stable, but `index` is never read. The merge sort is stable without it, so drop the field.
- [x] **P306 `src/distributions.c:69`** - the non-owning `PointVec` view needs a comment saying it must never
  be grown or freed.
- [x] **P307 `src/polygon_ops.c:63`** - `add_split` takes a `segs` parameter it never uses (`(void) segs`).
- [x] **P303 / P307** - unclear names: `int L` (`src/tessellations.c:16`, `src/distributions.c:487`); `P`, `B`,
  `R`, `V` (`src/polygon_ops.c:165,185`); the macros `W` / `WI` (`src/gui/gui_util.h:14-15`).
- [x] **P401** - several statements on one line: `src/polygon_ops.c:87-91,118-121,257-258,294-295,461-472`,
  `src/geometry_utils.c:13-16`, `src/delaunay.c:263-266`, `src/distributions.c:121-122,426-427`.
- [x] **P301** - unnamed constants:
  - from the Python program: `src/region.c:153-164` (`randint(1, 100)` and the 25/50/75 thresholds,
    `quadtree_region.py`), `src/image_drawer.c:76` (`0.05`, `0.1`, `image_drawer.py`);
  - not from the Python program: `src/region.c:146` (`5 / 6`), `src/distributions.c:20` (`1.05`), the `* 4`
    far-point factor (`src/tessellations.c:16`, `src/distributions.c:487`), `src/gui/result_window.c:38`
    (`- 20`), `src/polygon_ops.c:222` (`1e-9`), `src/delaunay.c:221,256,273`;
  - `src/distributions.c:325` repeats the Laplace kernel by hand instead of using
    `LAPLACE_CONVOLUTION_MATRIX`.
- [x] **P213 `src/gui/gui_util.c:36`** - the static name counter is hidden global state and isn't documented.
- [x] **P403 `src/gui/controller.c:174`** - English error message ("cannot write the points to the file") in an
  otherwise Czech GUI. The English "Success" / "Error" dialog titles are fine: they match
  `gui/result_window.py`.
