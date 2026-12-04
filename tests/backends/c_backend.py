"""
Backend for the C implementation: calls the shared library libstylize (include/stylize.h of the C project)
through ctypes. Only converts data and calls the library.
"""

import ctypes as C
import os

from backends.base import Backend, RGBImage, RGBAImage, Region

_INT_P = C.POINTER(C.c_int)
_DOUBLE_P = C.POINTER(C.c_double)
_U8 = C.c_char_p          # image buffers are passed as bytes (no copy)

# st_enum_* kinds and st_regions kinds of the C library
_ENUM_TESSELLATION, _ENUM_DISTRIBUTION, _ENUM_EFFECT = 0, 1, 2
_REGION_KINDS = ["voronoi", "delaunay", "quadtree"]
_KERNEL_LAPLACE, _KERNEL_GAUSSIAN = 0, 1


class _Regions(C.Structure):
    _fields_ = [("count", C.c_int),
                ("kinds", _INT_P),
                ("vertex_counts", _INT_P),
                ("vertices", _INT_P),
                ("colors", _DOUBLE_P),
                ("generators", _INT_P)]


def _declare(lib):
    sig = {
        "st_seed": (None, [C.c_uint64]),
        "st_free": (None, [C.c_void_p]),
        "st_enum_count": (C.c_int, [C.c_int]),
        "st_enum_name": (C.c_char_p, [C.c_int, C.c_int]),
        "st_enum_label": (C.c_char_p, [C.c_int, C.c_int]),
        "st_load_image": (C.c_int, [C.c_char_p, _INT_P, _INT_P, C.POINTER(C.c_void_p)]),
        "st_save_png": (C.c_int, [C.c_char_p, _U8, C.c_int, C.c_int]),
        "st_convolute": (None, [_DOUBLE_P, C.c_int, C.c_int, _DOUBLE_P, _DOUBLE_P]),
        "st_create_convolution_padding": (None, [_DOUBLE_P, C.c_int, C.c_int, _DOUBLE_P]),
        "st_separate_color_channels": (None, [_U8, C.c_int, C.c_int, _DOUBLE_P, _DOUBLE_P, _DOUBLE_P]),
        "st_convolution_kernel": (None, [C.c_int, _DOUBLE_P]),
        "st_color_int_to_float": (None, [_INT_P, C.c_int, _DOUBLE_P]),
        "st_find_complementary_color": (None, [_DOUBLE_P, _DOUBLE_P]),
        "st_get_point_color": (None, [_U8, C.c_int, C.c_int, C.c_int, C.c_int, _DOUBLE_P]),
        "st_find_image_mode_color": (None, [_U8, C.c_int, C.c_int, _DOUBLE_P]),
        "st_find_points_average_color": (None, [_U8, C.c_int, C.c_int, _INT_P, C.c_int, _DOUBLE_P]),
        "st_find_points_most_common_colors": (C.c_int, [_U8, C.c_int, C.c_int, _INT_P, C.c_int, C.c_int,
                                                        _DOUBLE_P]),
        "st_get_rectangle_average_color": (None, [_INT_P, C.c_int, _U8, C.c_int, C.c_int, _DOUBLE_P]),
        "st_get_rectangle_color_standard_deviation": (C.c_double, [_INT_P, C.c_int, _U8, C.c_int, C.c_int,
                                                                   _DOUBLE_P]),
        "st_get_colors_difference": (C.c_double, [_DOUBLE_P, _DOUBLE_P]),
        "st_get_colors_ratio": (C.c_double, [_U8, C.c_int, C.c_int, _INT_P, C.c_int, _DOUBLE_P, _DOUBLE_P]),
        "st_is_point_in_image": (C.c_int, [C.c_int, C.c_int, C.c_int, C.c_int]),
        "st_find_rectangle_points": (None, [_INT_P, C.c_int, C.POINTER(_INT_P), _INT_P, C.POINTER(_INT_P),
                                            _INT_P]),
        "st_find_points_in_polygon": (C.c_int, [_INT_P, C.c_int, C.c_int, _U8, C.c_int, C.c_int,
                                                C.POINTER(_INT_P)]),
        "st_crop_polygon_by_bounds": (C.c_int, [_DOUBLE_P, C.c_int, _DOUBLE_P, C.c_int, C.POINTER(_DOUBLE_P)]),
        "st_polygon_area": (C.c_double, [_DOUBLE_P, C.c_int]),
        "st_random_point_in_polygon": (C.c_int, [_DOUBLE_P, C.c_int, C.c_int, C.c_int, C.c_int, _INT_P, _INT_P]),
        "st_find_polygon_centroid": (None, [_INT_P, C.c_int, _INT_P, _INT_P]),
        "st_find_polygon_longest_side": (C.c_int, [_INT_P, C.c_int]),
        "st_split_polygon": (C.c_int, [_INT_P, C.c_int, C.POINTER(_INT_P), C.POINTER(_INT_P)]),
        "st_remove_similar_points": (C.c_int, [_INT_P, C.c_int, C.c_int, C.POINTER(_INT_P)]),
        "st_euclidean_distance": (C.c_double, [C.c_int, C.c_int, C.c_int, C.c_int]),
        "st_line_center": (None, [C.c_int, C.c_int, C.c_int, C.c_int, _INT_P, _INT_P]),
        "st_generate_points": (C.c_int, [_U8, C.c_int, C.c_int, C.c_int, C.c_int, C.c_int, C.c_int, C.c_int,
                                         C.POINTER(_INT_P)]),
        "st_generate_regions": (C.POINTER(_Regions), [_INT_P, C.c_int, _U8, C.c_int, C.c_int, C.c_int]),
        "st_regions_free": (None, [C.POINTER(_Regions)]),
        "st_create_image": (None, [_U8, C.c_int, C.c_int, C.c_int, _INT_P, _INT_P, _INT_P, _DOUBLE_P, _INT_P,
                                   C.c_int, C.c_char_p]),
        "st_write_points_to_file": (C.c_int, [_INT_P, C.c_int, C.c_char_p, C.c_int]),
    }
    for name, (restype, argtypes) in sig.items():
        fn = getattr(lib, name)
        fn.restype = restype
        fn.argtypes = argtypes


class CBackend(Backend):
    name = "c"

    def __init__(self, lib_path: str):
        if not lib_path:
            raise ValueError("the C backend needs --c-lib=<path to libstylize>")
        self.lib = C.CDLL(os.path.abspath(lib_path))
        _declare(self.lib)
        self._enums = {kind: self._enum_members(kind)
                       for kind in (_ENUM_TESSELLATION, _ENUM_DISTRIBUTION, _ENUM_EFFECT)}

    # ---- conversions -------------------------------------------------------------------------------
    def _enum_members(self, kind):
        return [(self.lib.st_enum_name(kind, i).decode("utf-8"), self.lib.st_enum_label(kind, i).decode("utf-8"))
                for i in range(self.lib.st_enum_count(kind))]

    def _enum_index(self, kind, name):
        return [n for n, _ in self._enums[kind]].index(name)

    @staticmethod
    def _ints(points):
        flat = [int(c) for p in points for c in p]
        return (C.c_int * max(len(flat), 1))(*flat)

    @staticmethod
    def _doubles(values):
        flat = [float(c) for v in values for c in (v if isinstance(v, (tuple, list)) else (v,))]
        return (C.c_double * max(len(flat), 1))(*flat)

    @staticmethod
    def _color(c):
        return (C.c_double * 3)(*[float(v) for v in c])

    def _take_points(self, ptr, n):
        flat = ptr[:2 * n]
        self.lib.st_free(ptr)
        return [(flat[2 * i], flat[2 * i + 1]) for i in range(n)]

    @staticmethod
    def _tuple3(buf, offset=0):
        return buf[offset], buf[offset + 1], buf[offset + 2]

    @staticmethod
    def _matrix(buf, rows, cols):
        return [[buf[i * cols + j] for j in range(max(cols, 0))] for i in range(max(rows, 0))]

    # ---- program-level -----------------------------------------------------------------------------
    def seed(self, value):
        self.lib.st_seed(value & 0xFFFFFFFFFFFFFFFF)

    def tessellation_labels(self):
        return dict(self._enums[_ENUM_TESSELLATION])

    def distribution_labels(self):
        return dict(self._enums[_ENUM_DISTRIBUTION])

    def effect_labels(self):
        return dict(self._enums[_ENUM_EFFECT])

    def load_image(self, path):
        w, h, buf = C.c_int(), C.c_int(), C.c_void_p()
        res = self.lib.st_load_image(os.fsencode(path), C.byref(w), C.byref(h), C.byref(buf))
        if res != 0:
            raise OSError(f"cannot load image {path} (error {res})")
        data = C.string_at(buf, w.value * h.value * 3)
        self.lib.st_free(buf)
        return RGBImage(w.value, h.value, data)

    def save_png(self, image, path):
        if self.lib.st_save_png(os.fsencode(path), image.data, image.width, image.height) != 0:
            raise OSError(f"cannot save image {path}")

    # ---- convolution -------------------------------------------------------------------------------
    def convolute(self, matrix, kernel):
        rows, cols = len(matrix), len(matrix[0])
        out = (C.c_double * max((rows - 2) * (cols - 2), 1))()
        self.lib.st_convolute(self._doubles(matrix_rows(matrix)), rows, cols, self._doubles(matrix_rows(kernel)),
                              out)
        return self._matrix(out, rows - 2, cols - 2)

    def create_convolution_padding(self, matrix):
        rows, cols = len(matrix), len(matrix[0])
        out = (C.c_double * ((rows + 2) * (cols + 2)))()
        self.lib.st_create_convolution_padding(self._doubles(matrix_rows(matrix)), rows, cols, out)
        return self._matrix(out, rows + 2, cols + 2)

    def separate_color_channels(self, image):
        n = (image.width + 2) * (image.height + 2)
        r, g, b = (C.c_double * n)(), (C.c_double * n)(), (C.c_double * n)()
        self.lib.st_separate_color_channels(image.data, image.width, image.height, r, g, b)
        return tuple(self._matrix(ch, image.height + 2, image.width + 2) for ch in (r, g, b))

    def convolution_kernels(self):
        res = {}
        for name, which in (("LAPLACE", _KERNEL_LAPLACE), ("GAUSSIAN", _KERNEL_GAUSSIAN)):
            out = (C.c_double * 9)()
            self.lib.st_convolution_kernel(which, out)
            res[name] = self._matrix(out, 3, 3)
        return res

    # ---- colour ------------------------------------------------------------------------------------
    def color_int_to_float(self, color):
        out = (C.c_double * max(len(color), 1))()
        self.lib.st_color_int_to_float((C.c_int * max(len(color), 1))(*color), len(color), out)
        return tuple(out[:len(color)])

    def find_complementary_color(self, color):
        out = (C.c_double * 3)()
        self.lib.st_find_complementary_color(self._color(color), out)
        return self._tuple3(out)

    def get_point_color(self, image, point):
        out = (C.c_double * 3)()
        self.lib.st_get_point_color(image.data, image.width, image.height, point[0], point[1], out)
        return self._tuple3(out)

    def find_image_mode_color(self, image):
        out = (C.c_double * 3)()
        self.lib.st_find_image_mode_color(image.data, image.width, image.height, out)
        return self._tuple3(out)

    def find_points_average_color(self, image, points):
        out = (C.c_double * 3)()
        self.lib.st_find_points_average_color(image.data, image.width, image.height, self._ints(points),
                                              len(points), out)
        return self._tuple3(out)

    def find_points_most_common_colors(self, image, points, count=1):
        out = (C.c_double * (3 * max(count, 1)))()
        n = self.lib.st_find_points_most_common_colors(image.data, image.width, image.height, self._ints(points),
                                                       len(points), count, out)
        return [self._tuple3(out, 3 * i) for i in range(n)]

    def get_rectangle_average_color(self, vertices, image):
        out = (C.c_double * 3)()
        self.lib.st_get_rectangle_average_color(self._ints(vertices), len(vertices), image.data, image.width,
                                                image.height, out)
        return self._tuple3(out)

    def get_rectangle_color_standard_deviation(self, vertices, image, average_color):
        return self.lib.st_get_rectangle_color_standard_deviation(self._ints(vertices), len(vertices), image.data,
                                                                  image.width, image.height,
                                                                  self._color(average_color))

    def get_colors_difference(self, color1, color2):
        return self.lib.st_get_colors_difference(self._color(color1), self._color(color2))

    def get_colors_ratio(self, image, points, color1, color2):
        return self.lib.st_get_colors_ratio(image.data, image.width, image.height, self._ints(points), len(points),
                                            self._color(color1), self._color(color2))

    # ---- geometry ----------------------------------------------------------------------------------
    def is_point_in_image(self, image, point):
        return bool(self.lib.st_is_point_in_image(image.width, image.height, point[0], point[1]))

    def find_rectangle_points(self, vertices):
        xs, ys, nx, ny = _INT_P(), _INT_P(), C.c_int(), C.c_int()
        self.lib.st_find_rectangle_points(self._ints(vertices), len(vertices), C.byref(xs), C.byref(nx),
                                          C.byref(ys), C.byref(ny))
        res = (xs[:nx.value], ys[:ny.value])
        self.lib.st_free(xs)
        self.lib.st_free(ys)
        return res

    def find_points_in_polygon(self, vertices, limit, image):
        out = _INT_P()
        n = self.lib.st_find_points_in_polygon(self._ints(vertices), len(vertices), limit, image.data, image.width,
                                               image.height, C.byref(out))
        return self._take_points(out, n)

    def crop_polygon_by_bounds(self, bounds, vertices):
        out = _DOUBLE_P()
        n = self.lib.st_crop_polygon_by_bounds(self._doubles(bounds), len(bounds), self._doubles(vertices),
                                               len(vertices), C.byref(out))
        flat = out[:2 * n]
        self.lib.st_free(out)
        return [(flat[2 * i], flat[2 * i + 1]) for i in range(n)]

    def polygon_area(self, points):
        return self.lib.st_polygon_area(self._doubles(points), len(points))

    def random_point_in_polygon(self, vertices, excluded=None):
        x, y = C.c_int(), C.c_int()
        ex = excluded if excluded is not None else (0, 0)
        found = self.lib.st_random_point_in_polygon(self._doubles(vertices), len(vertices), excluded is not None,
                                                    ex[0], ex[1], C.byref(x), C.byref(y))
        return (x.value, y.value) if found else None

    def find_polygon_centroid(self, vertices):
        x, y = C.c_int(), C.c_int()
        self.lib.st_find_polygon_centroid(self._ints(vertices), len(vertices), C.byref(x), C.byref(y))
        return x.value, y.value

    def find_polygon_longest_side(self, vertices):
        i = self.lib.st_find_polygon_longest_side(self._ints(vertices), len(vertices))
        if i < 0:
            return None, None
        return tuple(vertices[i]), tuple(vertices[(i + 1) % len(vertices)])

    def split_polygon(self, vertices):
        coords, counts = _INT_P(), _INT_P()
        n = self.lib.st_split_polygon(self._ints(vertices), len(vertices), C.byref(coords), C.byref(counts))
        sizes = counts[:n]
        flat = coords[:2 * sum(sizes)]
        self.lib.st_free(coords)
        self.lib.st_free(counts)
        parts, pos = [], 0
        for size in sizes:
            parts.append([(flat[2 * k], flat[2 * k + 1]) for k in range(pos, pos + size)])
            pos += size
        return parts

    def remove_similar_points(self, points, min_distance):
        out = _INT_P()
        n = self.lib.st_remove_similar_points(self._ints(points), len(points), min_distance, C.byref(out))
        return self._take_points(out, n)

    def euclidean_distance(self, p, q):
        return self.lib.st_euclidean_distance(p[0], p[1], q[0], q[1])

    def line_center(self, p, q):
        x, y = C.c_int(), C.c_int()
        self.lib.st_line_center(p[0], p[1], q[0], q[1], C.byref(x), C.byref(y))
        return x.value, y.value

    # ---- pipeline parts ----------------------------------------------------------------------------
    def generate_points(self, image, distribution, x_min, x_max, y_min, y_max):
        out = _INT_P()
        n = self.lib.st_generate_points(image.data, image.width, image.height,
                                        self._enum_index(_ENUM_DISTRIBUTION, distribution),
                                        x_min, x_max, y_min, y_max, C.byref(out))
        return self._take_points(out, n)

    def generate_regions(self, points, image, tessellation):
        res = self.lib.st_generate_regions(self._ints(points), len(points), image.data, image.width, image.height,
                                           self._enum_index(_ENUM_TESSELLATION, tessellation))
        r = res.contents
        counts = r.vertex_counts[:r.count]
        flat = r.vertices[:2 * sum(counts)]
        colors = r.colors[:3 * r.count]
        generators = r.generators[:2 * r.count]
        kinds = r.kinds[:r.count]
        self.lib.st_regions_free(res)
        regions, pos = [], 0
        for i, size in enumerate(counts):
            kind = _REGION_KINDS[kinds[i]]
            vertices = [(flat[2 * k], flat[2 * k + 1]) for k in range(pos, pos + size)]
            pos += size
            generator = (generators[2 * i], generators[2 * i + 1]) if kind == "voronoi" else None
            regions.append(Region(kind, vertices, tuple(colors[3 * i:3 * i + 3]), generator))
        return regions

    def create_image(self, image, regions, effect):
        kinds = (C.c_int * max(len(regions), 1))(*[_REGION_KINDS.index(r.kind) for r in regions])
        counts = (C.c_int * max(len(regions), 1))(*[len(r.vertices) for r in regions])
        vertices = self._ints([v for r in regions for v in r.vertices])
        colors = self._doubles([r.color for r in regions])
        generators = self._ints([r.generator if r.generator is not None else (0, 0) for r in regions])
        out = C.create_string_buffer(4 * image.width * image.height)
        self.lib.st_create_image(image.data, image.width, image.height, len(regions), kinds, counts, vertices,
                                 colors, generators, self._enum_index(_ENUM_EFFECT, effect), out)
        return RGBAImage(image.width, image.height, out.raw)

    def write_points_to_file(self, points, workdir):
        path = C.create_string_buffer(4096)
        old = os.getcwd()
        os.chdir(workdir)
        try:
            if self.lib.st_write_points_to_file(self._ints(points), len(points), path, len(path)) != 0:
                raise OSError("cannot write the points file " + path.value.decode("utf-8"))
        finally:
            os.chdir(old)
        return path.value.decode("utf-8")


def matrix_rows(matrix):
    """Rows of a matrix as a flat sequence of row tuples (for CBackend._doubles)."""
    return [tuple(row) for row in matrix]
