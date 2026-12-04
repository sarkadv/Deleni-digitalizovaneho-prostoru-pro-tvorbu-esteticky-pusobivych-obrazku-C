/*
 * Tessellations, point distributions and effects with their GUI labels (enums/).
 * The order is the declaration order of the Python enums.
 */
#ifndef STYLIZE_ENUMS_H
#define STYLIZE_ENUMS_H

typedef enum {
    TESSELLATION_VORONOI,
    TESSELLATION_DELAUNAY_FAST,
    TESSELLATION_DELAUNAY_BETTER_COLORS,
    TESSELLATION_QUADTREE,
    TESSELLATION_COUNT
} TessellationType;

typedef enum {
    DISTRIBUTION_UNIFORM,
    DISTRIBUTION_LAPLACE_AREA,
    DISTRIBUTION_LAPLACE_LENGTH,
    DISTRIBUTION_LAPLACE_GRADIENT,
    DISTRIBUTION_QUADTREE,
    DISTRIBUTION_ERROR,
    DISTRIBUTION_NORMAL_THIRDS,
    DISTRIBUTION_MITCHELL,
    DISTRIBUTION_COUNT
} DistributionType;

typedef enum {
    EFFECT_BASIC,
    EFFECT_GRID_ONE_COLOR,
    EFFECT_GRID_COLORFUL,
    EFFECT_MULTIPLE_SHAPES,
    EFFECT_RECTANGLE_WITH_OVAL,
    EFFECT_GRADIENTS,
    EFFECT_PAPER,
    EFFECT_COUNT
} EffectType;

typedef enum {
    ENUM_TESSELLATION,
    ENUM_DISTRIBUTION,
    ENUM_EFFECT
} EnumKind;

/* number of members, member name (e.g. "VORONOI") and GUI label (UTF-8); NULL for an invalid index */
int enum_count(EnumKind kind);
const char *enum_name(EnumKind kind, int index);
const char *enum_label(EnumKind kind, int index);

#endif
