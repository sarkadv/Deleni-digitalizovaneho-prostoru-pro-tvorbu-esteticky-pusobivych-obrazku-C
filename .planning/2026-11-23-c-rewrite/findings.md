# Findings: C Rewrite

## Sources
- Python repo (reference): /Users/saridvorakova/PycharmProjects/Deleni-digitalizovaneho-prostoru-pro-tvorbu-esteticky-pusobivych-obrazku (~2900 LOC, Python 3.11 venv at .venv)
- C repo (target, empty, branch main, no commits): /Users/saridvorakova/CLionProjects/Deleni-digitalizovaneho-prostoru-pro-tvorbu-esteticky-pusobivych-obrazku-C
- Thesis PDF (108 pp), text extracted to scratchpad pdf/bp.txt. Chapter 5 (Implementace) matches code 1:1.

## Environment
- Python 3.11.18 venv: numpy 1.26.4, Pillow 10.1.0, scipy 1.11.4, shapely 2.0.7, pycairo 1.29.2. No pytest yet.
- pycairo links /opt/homebrew/opt/cairo (1.18.6) -> C on same libcairo => pixel-identical rendering possible.
- Tk: python _tkinter links /opt/homebrew/opt/tcl-tk@8 (8.6.18); headers + tk.pc/tcl.pc in $(brew --prefix tcl-tk@8)/lib/pkgconfig.
- libpng 1.6.59, jpeg-turbo 3.2.1 via pkg-config. Pillow's JPEG lib reported "6.2" (libjpeg-turbo API v62).
- CMake: /Applications/CLion.app/Contents/bin/cmake/mac/aarch64/bin/cmake (4.0.2). No system cmake.
- Sample images: audrey_hepburn.jpg is grayscale (mode L); cassie_trava.jpeg has EXIF orientation 6; big ones: les.jpg 5824x3264, pizza/cassie 4032x3024.

## Program pipeline
GUI (Tkinter Controller) -> PointGenerator(dist, x 1..w, y 1..h) -> optional write_points_to_file -> TesellationGenerator -> Visualizer (cairo ARGB32) -> PIL Image (RGBA from raw BGRA, NO un-premultiply) -> save PNG.
UI combos: Voronoi: dist {UNIFORM, NORMAL_THIRDS, ERROR, MITCHELL}, effects {BASIC, GRID_ONE_COLOR, GRID_COLORFUL, GRADIENTS, PAPER}
Delaunay fast/better: dist {UNIFORM, NORMAL_THIRDS, LAPLACE_AREA, LAPLACE_LENGTH, LAPLACE_GRADIENT, MITCHELL}, same effects as Voronoi.
Quadtree: dist auto QUADTREE (no menu), effects {BASIC, GRID_ONE_COLOR, GRID_COLORFUL, GRADIENTS, MULTIPLE_SHAPES, RECTANGLE_WITH_OVAL}.

## Determinism map (drives test design)
Exact/deterministic (can be golden-compared bit-exactly):
- convolute, create_convolution_padding, separate_color_channels
- color utils (complementary, point color, mode color, avg, most_common (Counter ties = first-insertion order, most_common == stable sort desc), rect avg/std, diff, ratio)
- geometry: is_point_in_image, find_rectangle_points (range(min,max) excludes max), centroid (int trunc), longest side (first max wins), remove_similar_points (order-preserving, dist <= r inclusive), find_points_in_polygon with limit -1 as a SET (order random)
- Quadtree tessellation (fully deterministic) ; QuadtreeDistribution
- Voronoi/Delaunay tessellation given general-position points (region sets; order may differ)
- Rendering BASIC / GRID_* / RECTANGLE_WITH_OVAL given regions (same cairo) ; Laplace convolution + top-5% selection (stable sort)
Random (property/tolerance tests only): uniform, normal thirds, Mitchell, error distribution, Delaunay FAST colors (random sampling), BETTER colors ties, MULTIPLE_SHAPES, PAPER noise, random_point_in_polygon.
Geometry-library dependent (tolerance): crop_polygon_by_bounds (shapely; vertex start/orientation + closing duplicate point), split_polygon (shapely difference with line.buffer(1)), Laplace iterative Delaunay on grid points (cocircular degeneracies -> triangulation not unique).
- Bit-exact RNG replication (numpy MT legacy + CPython set ordering + Qhull) judged impractical -> randomized parts tested by properties.

## Python quirks the C port must replicate
- Python round() = banker's rounding -> C must use rint()/nearbyint(), not round(). int() = trunc toward 0.
- Point counts: round(log((w*h*1e5)**2, 1.05))*2 (uniform, normal, Mitchell). Mitchell returns exactly that many points (capped, see below).
- scipy randint(low, high) excludes high -> x in [1, w-1], y in [1, h-1].
- find_points_average_color divides by len(points) incl. points outside image.
- GRID_ONE_COLOR border width = w/500 (float); GRID_COLORFUL = round(w/500).
- Visualizer output: RGBA built from cairo premultiplied BGRA without un-premultiply.
- ARegion.set_base_color condition always true.
- Quadtree split x_division = round((NE.x-NW.x)/2)+NW.x (banker's).
- Voronoi/Delaunay helpers mutate the input points list (extend with bounds/far points).
- Delaunay bounds corners (0,0),(w-1,h-1),(0,h-1),(w-1,0); Voronoi far points +-4*max(w,h); Voronoi crop bounds (0,0)-(w,h); Error dist crop bounds (0,0)-(w-1,h-1).

## Test architecture decision
- One pytest suite, backend-agnostic, lives in Python repo tests/ and is copied verbatim into C repo tests/.
- Backend adapter interface (tests/backends/): python backend wraps the existing modules; c backend wraps libstylize via ctypes.
- Golden fixtures generated from the Python implementation (tests/golden/), checked in, used by both backends.
- UI tests: shared Tcl driver library (tests/ui/driver.tcl) that finds widgets by class/text, stubs tk_getOpenFile / tk_getSaveFile / tk_messageBox. Python UI driven in-process via controller.tk.eval; C UI driven over a stdin Tcl REPL (test mode). Requires C GUI built on Tcl/Tk C API (same toolkit as tkinter -> same widgets).
- Python Controller.reset() destroys Tk and recreates interpreter -> Python driver must re-source driver.tcl after reset.

## Python timings (small images, tulen.jpg resized)
- 120x80: uniform 1543 pts 0.0s; normal 1441 0.0s; laplace length 1644 0.4s, area 550 0.1s, gradient 338 0.1s; error 1562 0.1s (60x40: 1153 0.1s)
- Mitchell uses Python min() over a numpy array per candidate -> ~n^3 Python-level ops (40x30 with the cap: 1131 pts in 16 s).
- Point count formula barely depends on size: 40x30 -> 1524, 120x80 -> 1696, 1000x700 -> ~2050.

## Python behaviour found while writing tests (relevant for the C port)
- Mitchell 100x80 (1680 pts) takes 81 s in Python.
- Mitchell point count is capped at the number of possible positions (x_max-x_min)*(y_max-y_min); tiny images get every position once.
- crop_polygon_by_bounds: invalid (self-intersecting) polygon is repaired (shapely make_valid); result = largest-area polygon part of the intersection (closed ring, first point repeated); [] if no part has area (disjoint or touching only). Returns input unchanged only if the bounds polygon is invalid.
- random_point_in_polygon(polygon, excluded=None): up to 1000 random draws (randint x then y over rounded bounds, strictly inside, != excluded); then exhaustive scan of the bbox lattice -> random.choice; None if no such point. ErrorDistribution marks the region final when None.
- Quadtree regions can have zero width/height for images < ~20 000 px (round(0.5) == 0).
- Seams between antialiased polygons leave alpha < 255 (Voronoi BASIC opaque fraction ~0.88 on photo).
- create_convolution_padding fills BOTH borders for a one-column matrix.
- draw_paper_texture: particle size = max(1, int(log(w*h, 100))); no noise drawn if particles_x or particles_y == 0.
- draw_oval draws nothing if a radius is 0.
- Voronoi regions are cropped to (0,0)-(w,h): right/bottom corners lie at x = w / y = h (outside the image);
  find_points_in_polygon keeps them, find_points_most_common_colors skips them (Voronoi gradients).

## GUI structure (Phase 3, read 2026-11-24)
- Root window: title "", geometry 350x550 (min=max). container Frame holds OptionsFrame and GeneratingFrame gridded in the same cell; tkraise() picks the shown one.
- OptionsFrame (pack order): logo Label (image), Button "Vybrat obrázek", Label "Vybraný obrázek: X" (basename, >20 chars cut + "..."),
  Checkbutton "Zapsat vygenerované body do souboru" (IntVar 0/1), OptionMenu "Vybrat teselaci" (4 items).
  After choosing tessellation: new OptionMenu "Vybrat rozdělení bodů" (not for quadtree; quadtree sets distribution QUADTREE),
  new OptionMenu "Vybrat efekt", Button "> Generovat" (hidden before a tessellation is chosen).
  Old OptionMenus are only pack_forget'ed (still exist) -> driver must look at shown widgets only.
- Controller.generate checks in order: image "Nebyl vybrán obrázek.", tessellation "Nebyla vybrána teselace." (unreachable through the UI:
  the button only appears after a tessellation is chosen), distribution "Nebylo vybráno rozdělení bodů.", effect "Nebyl vybrán efekt."; all showerror title "Chyba".
- Invalid image: showerror "Chyba", "Soubor <path> není validní obrázek.", image reset to None, label "Vybraný obrázek: X".
- File dialog: askopenfilename(title "Vybrat obrázek", initialdir "img_input/", filetypes jpg/jpeg); "" = cancel.
- GeneratingFrame: logo, Label "Generování obrázku...", ttk Separator, Label "Body byly vygenerovány." or
  "Vygenerované body uloženy do souboru:\n" + path (path = points_output/DD-MM-YYYY_HH-MM-SS.txt), Label "Obrázek byl vygenerován!", Button "> Zobrazit".
- ResultWindow: Toplevel (child of GeneratingFrame) title "Vygenerovaný obrázek", 725x725, grab_set, Canvas 650x650 with one image item
  anchored nw at (int((650-w)/2), int((650-h)/2)); image unscaled if w,h <= 630, else scaled with LANCZOS so the longer side = 630
  (other side int(...)). Buttons "Uložit obrázek" and "< Zpět". WM_DELETE_WINDOW and "< Zpět" -> Controller.reset().
- Save: asksaveasfilename(defaultextension ".png", title "Uložit obrázek", initialdir "img_output/", filetypes png); on success
  showinfo "Success", "Vygenerovaný obrázek uložen do souboru:\n" + path; IOError -> showerror "Error", "Nepodařilo se uložit obrázek.".
- Controller.reset(): destroy() + __init__() -> new Tk interpreter (driver.tcl must be sourced again; Tcl-side message log lost).
- tkinter callbacks swallow exceptions (report_callback_exception prints to stderr) -> Python UI driver captures stderr to detect crashes.
- tkinter dialogs call the Tcl commands tk_getOpenFile / tk_getSaveFile / tk_messageBox by name -> replacing the Tcl procs works.
- `winfo children` lists siblings in stacking order (lowest first) -> raised frame = later sibling covering the same area.

## GUI test driver (Phase 3 result)
- tests/ui/driver.tcl (namespace ::uidriver): widgets/windows/find/click/choose/menu_items/close_window/canvas_images/image_pixel,
  answer open|save|message, log, clear_log; replaces ::tk_getOpenFile ::tk_getSaveFile ::tk_messageBox with procs.
  "shown" = toplevel state normal + every ancestor managed + not covered by a later managed sibling; actions refuse widgets outside `grab current`.
- tests/ui/drivers.py: UIDriver base (needs only eval), PythonAppDriver (in-process, re-sources driver.tcl when ::uidriver is missing,
  stderr capture -> AppError on callback traceback), CAppDriver (subprocess `<app> --test-driver`).
- C test-mode protocol (Phase 5 must implement): request "<n>\n"+n bytes UTF-8 Tcl script; reply "ok <n>\n"+bytes or "error <n>\n"+bytes;
  evaluate with uplevel #0 inside the event loop (fileevent on stdin); EOF -> exit; nothing else on stdout. n = byte length.
  Verified with a wish8.6 stand-in; reference server in Tcl:
    fconfigure stdin -translation binary -blocking 1; fconfigure stdout -translation binary
    proc reply {s t} {set d [encoding convertto utf-8 $t]; puts -nonewline stdout "$s [string length $d]\n$d"; flush stdout}
    proc request {} {if {[gets stdin n] < 0} exit; set sc [encoding convertfrom utf-8 [read stdin $n]]
                     if {[catch {uplevel #0 $sc} r]} {reply error $r} else {reply ok $r}}
    fileevent stdin readable request
- C GUI must match: window titles ("" main, "Vygenerovaný obrázek"), sizes 350x550 / 725x725, canvas 650x650, widget classes
  (Button, Label, Checkbutton, Menubutton option menus, Canvas), pack order, texts, grab on the result window, dialog options
  (-title, -initialdir img_input/ | img_output/, -filetypes, -defaultextension .png), message -icon/-type/-title/-message,
  scaling with int() truncation, logo label (image, no text) above the controls.
- Large-image generation in the GUI is slow in Python (quadtree on 1024x768 photo ~6.5 s) -> UI-18 uses two-tone JPEGs.

## Python GUI bug found (Phase 3) - FIXED 2026-11-24 with user approval (C GUI must reset both choices on tessellation change; UI-24)
- Changing the tessellation resets the distribution/effect menus to their prompts but Controller keeps the previously chosen
  distribution and effect. Generovat then runs without the "not chosen" error, with a combination the GUI does not offer:
  quadtree -> Voronoi (no distribution chosen) generates Voronoi with the QUADTREE distribution; Voronoi+Papír -> quadtree
  generates quadtree with the PAPER effect. Fix candidate: set_tessellation resets __distribution/__effect to None before
  show_distribution_menu (which sets QUADTREE for the quadtree).
- "Nebyla vybrána teselace." is unreachable from the UI (Generovat hidden until a tessellation is chosen) - not a bug.

## Phase 4 design (2026-11-24)
- Sample JPEGs: all 3-component except audrey (1 comp, L -> replicate to RGB); no CMYK. EXIF orientation 6 only in cassie.
  Pillow 10.1 jpeg = libjpeg-turbo (API 6.2), defaults (ISLOW, fancy upsampling) -> C uses Homebrew jpeg-turbo with defaults.
- Golden Delaunay/Voronoi points are in general position (make_golden.py checks exact incircle) -> any correct Delaunay matches.
- All Delaunay/Voronoi inputs in the program are integers -> exact orient/incircle with __int128 (coords up to ~+-1e5).
- crop_polygon_by_bounds / split_polygon: one planar-arrangement engine: node all segments, keep atomic edges whose two
  sides classify differently (inside = even-odd(P) && in R  /  even-odd(P) && !in capsule), trace rings (face on left,
  tightest turn), shells + holes, largest-area part. Emulates GEOS make_valid (even-odd, spikes vanish) + overlay.
- split_polygon capsule = GEOS buffer(1) of a segment: round caps, 16 segments per quadrant.
- Counter.most_common ties = first insertion; Mitchell argmax first max; set() orders -> C keeps first-occurrence order.
- Mitchell nearest-distance via uniform grid; compare integer squared distances.
- RNG: one global generator (xoshiro256** seeded by splitmix64), ints in [lo,hi), doubles [0,1), normal (polar).

## Phase 4 results (2026-11-24)
- Logic suite on C: 278 passed, 2 failed (4.8 s; Python ~4 min). ASan+UBSan build (build-asan/) runs the whole suite clean.
  ASan with ctypes on macOS: run the framework binary .../Python.framework/Versions/3.11/Resources/Python.app/Contents/MacOS/Python
  with DYLD_INSERT_LIBRARIES=$(clang -print-file-name=libclang_rt.asan_osx_dynamic.dylib) (bin/python3.11 re-execs and loses it).
- Delaunay walk must not use the program RNG (made Laplace seed-dependent) -> private xorshift in the mesh.
- FAIL TE-12 [blocks]: golden triangle [(36,37),(32,40),(27,38)] has a 7:7 colour tie; Python's Counter picks the colour of the
  first vertex in Qhull's internal simplex order (all simplices CCW, first vertex arbitrary: min/mid/max index all occur).
  make_golden.py only checked seed independence, not this. blocks_large has 0 ties. -> asked user.
- FAIL RE-10 test_multiple_shapes: seed 5 in C gives transparent share 0.106 (< 0.15). 40 seeds: Python mean 0.258 (0.164-0.349),
  C mean 0.254 (0.106-0.328); single-region shape frequencies identical. Band too tight for one draw (12 big regions = 75 % area).
  -> asked user.
- Python draw_gradients crash path (no original vertex in a split part -> None.get_x()) not reachable: 0 of 58,567 regions of
  real photos. C falls back to the base colour there.
- Stress: all GUI combos on tulen/kvetiny/les (5824x3264) run; les: Laplace-length 9 s, error 1 s, gradients 1.5 s.

## Phase 5 results (2026-12-04)
- C GUI: src/gui/ (main, controller, options_frame, generating_frame, result_window, test_driver, image_scale, gui_util).
  Tkinter equivalents: OptionMenu = menubutton (-borderwidth 2 -indicatoron 1 -relief raised -anchor c -highlightthickness 2)
  + menu -tearoff 0 of command items that set the variable then call the callback (_setit); messagebox = tk_messageBox
  -icon -type ok -title -message; file dialogs with the same options. Photos: Tk_PhotoPutBlock RGBA, TK_PHOTO_COMPOSITE_SET.
- Pillow resize(LANCZOS) of RGBA = premultiply (MULDIV255) -> 2 passes with 22-bit fixed-point weights -> unpremultiply
  (255*c/a for 0<a<255); C port bit-exact on 5 sizes.
- Test-mode pitfall: Tcl channel handler on blocking stdin + `update` inside a request -> nested handler call from a late
  readable notification blocks in read (hang ~1 in 40 GUI-suite runs). Non-blocking stdin + re-entry guard fixes it (25x45 runs clean).
- Results: GUI tests C 45 passed (~11 s); full suite C 326 passed (16 s); full suite Python 326 passed (4:32).

## Phase 6 results (2026-12-04)
- Performance (Apple M4, all 86 GUI combos, C median of 3): C 35-80x faster per whole run. Biggest gains: Mitchell points
  (~1900x), Delaunay/quadtree tessellation (500-1100x), GRADIENTS (20-270x), RECTANGLE_WITH_OVAL (20-160x).
  Simple effects (BASIC, GRID_COLORFUL) equal (same cairo). C time on large images dominated by PNG saving (~0.14 s per 2.6 MP).
- Laplace-length point counts may differ by a few points (1281/1277) - different valid triangulation of cocircular grid points (DI-13).
