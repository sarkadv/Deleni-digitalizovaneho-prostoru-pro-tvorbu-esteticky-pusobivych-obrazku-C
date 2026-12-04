#include "enums.h"

#include <stddef.h>

static const char *const TESSELLATION_NAMES[] = {"VORONOI", "DELAUNAY_FAST", "DELAUNAY_BETTER_COLORS", "QUADTREE"};
static const char *const TESSELLATION_LABELS[] = {
    "Voroného diagram",
    "Delaunayho triangulace - Rychlejší",
    "Delaunayho triangulace - Lepší barvy",
    "Kvadrantový strom",
};

static const char *const DISTRIBUTION_NAMES[] = {"UNIFORM", "LAPLACE_AREA", "LAPLACE_LENGTH", "LAPLACE_GRADIENT",
                                                 "QUADTREE", "ERROR", "NORMAL_THIRDS", "MITCHELL"};
static const char *const DISTRIBUTION_LABELS[] = {
    "Rovnoměrné rozdělení",
    "Laplaceův operátor - Obsah trojúhelníku",
    "Laplaceův operátor - Délka strany",
    "Laplaceův operátor - Rozdíl barev vrcholů",
    "Kvadrantový strom",
    "Dělení oblastí podle chyby",
    "Normální rozdělení - Pravidlo třetin",
    "Mitchellův algoritmus",
};

static const char *const EFFECT_NAMES[] = {"BASIC", "GRID_ONE_COLOR", "GRID_COLORFUL", "MULTIPLE_SHAPES",
                                           "RECTANGLE_WITH_OVAL", "GRADIENTS", "PAPER"};
static const char *const EFFECT_LABELS[] = {
    "Žádný",
    "Mřížka - Jednobarevná",
    "Mřížka - Vícebarevná",
    "Různé tvary oblastí",
    "Obdélníkové oblasti s ovály",
    "Gradienty",
    "Papír",
};

int enum_count(EnumKind kind) {
    switch (kind) {
        case ENUM_TESSELLATION: return TESSELLATION_COUNT;
        case ENUM_DISTRIBUTION: return DISTRIBUTION_COUNT;
        case ENUM_EFFECT: return EFFECT_COUNT;
    }
    return 0;
}

const char *enum_name(EnumKind kind, int index) {
    if (index < 0 || index >= enum_count(kind))
        return NULL;
    switch (kind) {
        case ENUM_TESSELLATION: return TESSELLATION_NAMES[index];
        case ENUM_DISTRIBUTION: return DISTRIBUTION_NAMES[index];
        case ENUM_EFFECT: return EFFECT_NAMES[index];
    }
    return NULL;
}

const char *enum_label(EnumKind kind, int index) {
    if (index < 0 || index >= enum_count(kind))
        return NULL;
    switch (kind) {
        case ENUM_TESSELLATION: return TESSELLATION_LABELS[index];
        case ENUM_DISTRIBUTION: return DISTRIBUTION_LABELS[index];
        case ENUM_EFFECT: return EFFECT_LABELS[index];
    }
    return NULL;
}
