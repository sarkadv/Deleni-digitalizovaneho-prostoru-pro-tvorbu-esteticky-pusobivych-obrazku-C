# Performance comparison: Python vs C

Measured on 2026-12-04 on an Apple M4 (macOS 27.0). Python 3.11 program vs this C program (CMake Release build,
clang); both use the same Homebrew cairo, libjpeg-turbo and libpng.

## Method

- The Python side called the same functions as the Python program's `gui/controller.py`; the C side called the
  same `st_*` functions of `libstylize` as `src/gui/controller.c`. The measurement scripts are not part of
  either repository.
- Steps timed separately:
  - **load**: open the image, apply the EXIF orientation, convert to RGB (once per image);
  - **points**: generate the initial points (once per distribution);
  - **regions**: the tessellation (once per tessellation + distribution);
  - **render** and **save**: draw with the effect and save the PNG (once per effect).
- All 86 tessellation / distribution / effect combinations the GUI offers. `pizza.jpeg` only with the Voronoi
  diagram and the quadtree (26 combinations); the full set would take the Python program about 2 hours.
- The random generators were seeded with 12345 before every step. C: median of 3 runs (the runs differed by
  less than 1 %); Python: 1 run. The runs were made strictly one after another.
- Inputs: `img_input/tulen.jpg`, `img_input/kvetiny.jpg` (also resized to 480×340 and 960×680, JPEG quality 95,
  shown as `kvetiny_480.jpg` and `kvetiny_960.jpg`), `img_input/audrey_hepburn.jpg` (grayscale),
  `img_input/pizza.jpeg`.
- Point counts of the random distributions differ slightly (different random generators). Mitchell and Laplace
  counts match; Laplace side length may differ by a few points (a different valid triangulation of cocircular
  grid points).

## Results

### Whole run per image (sum of the steps over the measured combinations)

| Image | Size | Combinations | Python | C | Speed-up |
|---|---|---:|---:|---:|---:|
| kvetiny_480.jpg | 480×340 | 86 | 240 s | 5.7 s | 42× |
| tulen.jpg | 634×408 | 86 | 287 s | 8.1 s | 35× |
| kvetiny_960.jpg | 960×680 | 86 | 563 s | 10.9 s | 52× |
| kvetiny.jpg | 1920×1361 | 86 | 1796 s | 22.4 s | 80× |
| audrey_hepburn.jpg | 1557×1960 | 86 | 1752 s | 26.6 s | 66× |
| pizza.jpeg | 4032×3024 | 26 | 1363 s | 22.2 s | 61× |

### Per step (sum over all combinations)

| Image | Step | Python | C | Speed-up |
|---|---|---:|---:|---:|
| kvetiny_480.jpg | load | 4.2 ms | 0.5 ms | 9.0× |
| kvetiny_480.jpg | points | 143 s | 172 ms | 828× |
| kvetiny_480.jpg | regions | 34.6 s | 62 ms | 556× |
| kvetiny_480.jpg | render | 59.9 s | 3.8 s | 16× |
| kvetiny_480.jpg | save | 2.8 s | 1.6 s | 1.7× |
| tulen.jpg | load | 2.6 ms | 0.8 ms | 3.1× |
| tulen.jpg | points | 154 s | 244 ms | 632× |
| tulen.jpg | regions | 46.5 s | 91 ms | 510× |
| tulen.jpg | render | 81.1 s | 4.8 s | 17× |
| tulen.jpg | save | 5.0 s | 3.0 s | 1.6× |
| kvetiny_960.jpg | load | 5.7 ms | 1.4 ms | 4.1× |
| kvetiny_960.jpg | points | 188 s | 466 ms | 404× |
| kvetiny_960.jpg | regions | 137 s | 178 ms | 771× |
| kvetiny_960.jpg | render | 229 s | 5.6 s | 41× |
| kvetiny_960.jpg | save | 8.2 s | 4.7 s | 1.7× |
| kvetiny.jpg | load | 12 ms | 5.3 ms | 2.2× |
| kvetiny.jpg | points | 308 s | 1.7 s | 182× |
| kvetiny.jpg | regions | 548 s | 548 ms | 999× |
| kvetiny.jpg | render | 918 s | 8.5 s | 108× |
| kvetiny.jpg | save | 22.0 s | 11.6 s | 1.9× |
| audrey_hepburn.jpg | load | 9.7 ms | 4.9 ms | 2.0× |
| audrey_hepburn.jpg | points | 317 s | 1.9 s | 164× |
| audrey_hepburn.jpg | regions | 527 s | 543 ms | 970× |
| audrey_hepburn.jpg | render | 882 s | 10.4 s | 85× |
| audrey_hepburn.jpg | save | 26.1 s | 13.7 s | 1.9× |
| pizza.jpeg | load | 65 ms | 33 ms | 2.0× |
| pizza.jpeg | points | 378 s | 948 ms | 398× |
| pizza.jpeg | regions | 128 s | 223 ms | 575× |
| pizza.jpeg | render | 830 s | 7.1 s | 116× |
| pizza.jpeg | save | 26.5 s | 13.8 s | 1.9× |

### kvetiny_480.jpg (480×340)

Point generation (once per distribution); points Python / C:

| Distribution | Points | Python | C | Speed-up |
|---|---:|---:|---:|---:|
| UNIFORM | 1644 / 1619 | 7.4 ms | 0.1 ms | 67× |
| NORMAL_THIRDS | 1517 / 1481 | 8.1 ms | 0.2 ms | 44× |
| ERROR | 4476 / 4390 | 1.9 s | 27 ms | 68× |
| MITCHELL | 1928 / 1928 | 136 s | 77 ms | 1766× |
| LAPLACE_AREA | 740 / 740 | 864 ms | 16 ms | 54× |
| LAPLACE_LENGTH | 1281 / 1277 | 1.6 s | 32 ms | 50× |
| LAPLACE_GRADIENT | 666 / 666 | 2.7 s | 20 ms | 136× |
| QUADTREE | 4 / 4 | 0.0 ms | 0.0 ms | – |

Tessellation (median over the distributions offered with it):

| Tessellation | Python | C | Speed-up |
|---|---:|---:|---:|
| VORONOI | 32 ms | 1.3 ms | 24× |
| DELAUNAY_FAST | 1.7 s | 3.4 ms | 498× |
| DELAUNAY_BETTER_COLORS | 3.5 s | 5.8 ms | 598× |
| QUADTREE | 1.4 s | 2.4 ms | 599× |

Rendering (median over the tessellation + distribution pairs offering the effect):

| Effect | Python | C | Speed-up |
|---|---:|---:|---:|
| BASIC | 18 ms | 16 ms | 1.1× |
| GRID_ONE_COLOR | 33 ms | 16 ms | 2.0× |
| GRID_COLORFUL | 18 ms | 15 ms | 1.2× |
| GRADIENTS | 3.2 s | 159 ms | 20× |
| PAPER | 63 ms | 24 ms | 2.7× |
| MULTIPLE_SHAPES | 32 ms | 12 ms | 2.7× |
| RECTANGLE_WITH_OVAL | 368 ms | 19 ms | 19× |

### tulen.jpg (634×408)

Point generation (once per distribution); points Python / C:

| Distribution | Points | Python | C | Speed-up |
|---|---:|---:|---:|---:|
| UNIFORM | 1668 / 1674 | 7.2 ms | 0.1 ms | 67× |
| NORMAL_THIRDS | 1500 / 1491 | 8.1 ms | 0.2 ms | 48× |
| ERROR | 2059 / 2039 | 1.5 s | 17 ms | 85× |
| MITCHELL | 1966 / 1966 | 146 s | 81 ms | 1793× |
| LAPLACE_AREA | 1521 / 1521 | 1.3 s | 20 ms | 65× |
| LAPLACE_LENGTH | 2222 / 2219 | 4.6 s | 115 ms | 40× |
| LAPLACE_GRADIENT | 1465 / 1465 | 1.3 s | 11 ms | 123× |
| QUADTREE | 4 / 4 | 0.0 ms | 0.0 ms | 19× |

Tessellation (median over the distributions offered with it):

| Tessellation | Python | C | Speed-up |
|---|---:|---:|---:|
| VORONOI | 32 ms | 1.3 ms | 25× |
| DELAUNAY_FAST | 2.5 s | 5.2 ms | 478× |
| DELAUNAY_BETTER_COLORS | 5.0 s | 8.8 ms | 568× |
| QUADTREE | 1.5 s | 2.4 ms | 607× |

Rendering (median over the tessellation + distribution pairs offering the effect):

| Effect | Python | C | Speed-up |
|---|---:|---:|---:|
| BASIC | 22 ms | 18 ms | 1.2× |
| GRID_ONE_COLOR | 44 ms | 20 ms | 2.2× |
| GRID_COLORFUL | 22 ms | 18 ms | 1.2× |
| GRADIENTS | 5.0 s | 201 ms | 25× |
| PAPER | 93 ms | 32 ms | 2.9× |
| MULTIPLE_SHAPES | 8.1 ms | 2.9 ms | 2.8× |
| RECTANGLE_WITH_OVAL | 585 ms | 7.0 ms | 84× |

### kvetiny_960.jpg (960×680)

Point generation (once per distribution); points Python / C:

| Distribution | Points | Python | C | Speed-up |
|---|---:|---:|---:|---:|
| UNIFORM | 1746 / 1741 | 6.6 ms | 0.1 ms | 60× |
| NORMAL_THIRDS | 1578 / 1560 | 7.4 ms | 0.2 ms | 40× |
| ERROR | 4961 / 5058 | 5.8 s | 59 ms | 99× |
| MITCHELL | 2042 / 2042 | 162 s | 90 ms | 1802× |
| LAPLACE_AREA | 959 / 959 | 3.4 s | 56 ms | 61× |
| LAPLACE_LENGTH | 1473 / 1478 | 9.7 s | 214 ms | 45× |
| LAPLACE_GRADIENT | 882 / 882 | 6.9 s | 46 ms | 149× |
| QUADTREE | 4 / 4 | 0.0 ms | 0.0 ms | 18× |

Tessellation (median over the distributions offered with it):

| Tessellation | Python | C | Speed-up |
|---|---:|---:|---:|
| VORONOI | 33 ms | 1.4 ms | 23× |
| DELAUNAY_FAST | 6.8 s | 9.8 ms | 699× |
| DELAUNAY_BETTER_COLORS | 13.6 s | 17 ms | 811× |
| QUADTREE | 5.6 s | 9.1 ms | 617× |

Rendering (median over the tessellation + distribution pairs offering the effect):

| Effect | Python | C | Speed-up |
|---|---:|---:|---:|
| BASIC | 26 ms | 23 ms | 1.1× |
| GRID_ONE_COLOR | 81 ms | 28 ms | 2.9× |
| GRID_COLORFUL | 29 ms | 26 ms | 1.1× |
| GRADIENTS | 12.1 s | 213 ms | 57× |
| PAPER | 211 ms | 56 ms | 3.8× |
| MULTIPLE_SHAPES | 36 ms | 15 ms | 2.3× |
| RECTANGLE_WITH_OVAL | 1.3 s | 27 ms | 47× |

### kvetiny.jpg (1920×1361)

Point generation (once per distribution); points Python / C:

| Distribution | Points | Python | C | Speed-up |
|---|---:|---:|---:|---:|
| UNIFORM | 1773 / 1766 | 6.8 ms | 0.1 ms | 58× |
| NORMAL_THIRDS | 1577 / 1589 | 7.6 ms | 0.2 ms | 41× |
| ERROR | 5260 / 5206 | 22.4 s | 139 ms | 161× |
| MITCHELL | 2156 / 2156 | 191 s | 99 ms | 1923× |
| LAPLACE_AREA | 1199 / 1199 | 16.7 s | 292 ms | 57× |
| LAPLACE_LENGTH | 1656 / 1658 | 46.2 s | 1.0 s | 45× |
| LAPLACE_GRADIENT | 1124 / 1124 | 31.2 s | 130 ms | 240× |
| QUADTREE | 4 / 4 | 0.0 ms | 0.0 ms | 24× |

Tessellation (median over the distributions offered with it):

| Tessellation | Python | C | Speed-up |
|---|---:|---:|---:|
| VORONOI | 34 ms | 1.5 ms | 22× |
| DELAUNAY_FAST | 28.0 s | 30 ms | 942× |
| DELAUNAY_BETTER_COLORS | 55.5 s | 52 ms | 1062× |
| QUADTREE | 22.3 s | 37 ms | 606× |

Rendering (median over the tessellation + distribution pairs offering the effect):

| Effect | Python | C | Speed-up |
|---|---:|---:|---:|
| BASIC | 42 ms | 37 ms | 1.1× |
| GRID_ONE_COLOR | 249 ms | 50 ms | 5.0× |
| GRID_COLORFUL | 51 ms | 45 ms | 1.1× |
| GRADIENTS | 48.4 s | 286 ms | 169× |
| PAPER | 374 ms | 95 ms | 3.9× |
| MULTIPLE_SHAPES | 53 ms | 22 ms | 2.4× |
| RECTANGLE_WITH_OVAL | 4.8 s | 50 ms | 97× |

### audrey_hepburn.jpg (1557×1960)

Point generation (once per distribution); points Python / C:

| Distribution | Points | Python | C | Speed-up |
|---|---:|---:|---:|---:|
| UNIFORM | 1737 / 1720 | 6.9 ms | 0.1 ms | 60× |
| NORMAL_THIRDS | 1546 / 1525 | 7.7 ms | 0.2 ms | 43× |
| ERROR | 3429 / 3448 | 20.5 s | 121 ms | 169× |
| MITCHELL | 2168 / 2168 | 194 s | 100 ms | 1938× |
| LAPLACE_AREA | 1830 / 1830 | 19.1 s | 330 ms | 58× |
| LAPLACE_LENGTH | 2398 / 2398 | 60.4 s | 1.2 s | 49× |
| LAPLACE_GRADIENT | 1747 / 1747 | 22.6 s | 146 ms | 155× |
| QUADTREE | 4 / 4 | 0.0 ms | 0.0 ms | 26× |

Tessellation (median over the distributions offered with it):

| Tessellation | Python | C | Speed-up |
|---|---:|---:|---:|
| VORONOI | 34 ms | 1.5 ms | 22× |
| DELAUNAY_FAST | 28.2 s | 30 ms | 934× |
| DELAUNAY_BETTER_COLORS | 56.7 s | 52 ms | 1087× |
| QUADTREE | 24.1 s | 39 ms | 620× |

Rendering (median over the tessellation + distribution pairs offering the effect):

| Effect | Python | C | Speed-up |
|---|---:|---:|---:|
| BASIC | 47 ms | 41 ms | 1.1× |
| GRID_ONE_COLOR | 309 ms | 54 ms | 5.7× |
| GRID_COLORFUL | 57 ms | 50 ms | 1.1× |
| GRADIENTS | 52.2 s | 397 ms | 131× |
| PAPER | 438 ms | 110 ms | 4.0× |
| MULTIPLE_SHAPES | 30 ms | 16 ms | 1.8× |
| RECTANGLE_WITH_OVAL | 7.1 s | 45 ms | 157× |

### pizza.jpeg (4032×3024)

Point generation (once per distribution); points Python / C:

| Distribution | Points | Python | C | Speed-up |
|---|---:|---:|---:|---:|
| UNIFORM | 1820 / 1788 | 7.4 ms | 0.1 ms | 61× |
| NORMAL_THIRDS | 1614 / 1617 | 8.2 ms | 0.2 ms | 45× |
| ERROR | 9847 / 9677 | 152 s | 836 ms | 182× |
| MITCHELL | 2282 / 2282 | 226 s | 112 ms | 2023× |
| QUADTREE | 4 / 4 | 0.0 ms | 0.0 ms | 20× |

Tessellation (median over the distributions offered with it):

| Tessellation | Python | C | Speed-up |
|---|---:|---:|---:|
| VORONOI | 42 ms | 1.6 ms | 27× |
| QUADTREE | 128 s | 213 ms | 602× |

Rendering (median over the tessellation + distribution pairs offering the effect):

| Effect | Python | C | Speed-up |
|---|---:|---:|---:|
| BASIC | 67 ms | 55 ms | 1.2× |
| GRID_ONE_COLOR | 1.1 s | 83 ms | 14× |
| GRID_COLORFUL | 82 ms | 72 ms | 1.1× |
| GRADIENTS | 179 s | 657 ms | 273× |
| PAPER | 1.6 s | 338 ms | 4.8× |
| MULTIPLE_SHAPES | 135 ms | 78 ms | 1.7× |
| RECTANGLE_WITH_OVAL | 26.9 s | 326 ms | 83× |
