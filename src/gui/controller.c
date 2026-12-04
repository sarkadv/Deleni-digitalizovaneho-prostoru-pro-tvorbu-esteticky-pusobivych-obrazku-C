#include "controller.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_util.h"
#include "result_window.h"
#include "stylize.h"

/* Puts the frame in front of the other one in the shared grid cell (Controller.__show_frame). */
static int show_frame(Controller *c, const char *frame) {
    return gui_call(c->interp, W("raise"), W(frame), NULL);
}

static int update(Controller *c) {
    return gui_call(c->interp, W("update"), NULL);
}

/* Builds the main window with nothing chosen (Controller.__init__). */
static int build_window(Controller *c) {
    Tcl_Interp *interp = c->interp;
    if (gui_call(interp, W("wm"), W("title"), W("."), W(WINDOW_TITLE), NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("geometry"), W("."), Tcl_ObjPrintf("%dx%d", WINDOW_WIDTH, WINDOW_HEIGHT),
                    NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("minsize"), W("."), WI(WINDOW_WIDTH), WI(WINDOW_HEIGHT), NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("maxsize"), W("."), WI(WINDOW_WIDTH), WI(WINDOW_HEIGHT), NULL) != TCL_OK
        || gui_call(interp, W("focus"), W("-force"), W("."), NULL) != TCL_OK)
        return TCL_ERROR;

    c->image = NULL;
    c->image_width = c->image_height = 0;
    c->points_output = 0;
    c->tessellation = c->distribution = c->effect = -1;
    c->generated_image = NULL;
    c->generated_width = c->generated_height = 0;

    char name[32];
    gui_unique_name(name, sizeof name, "frame");
    snprintf(c->container, sizeof c->container, ".%s", name);
    if (gui_call(interp, W("frame"), W(c->container), NULL) != TCL_OK
        || gui_call(interp, W("pack"), W(c->container), NULL) != TCL_OK)
        return TCL_ERROR;

    /* both frames in the same grid cell; the raised one is shown */
    if (options_frame_create(&c->options_frame, c, c->container) != TCL_OK
        || gui_call(interp, W("grid"), W(c->options_frame.path), W("-row"), WI(0), W("-column"), WI(0), W("-sticky"),
                    W("nsew"), NULL) != TCL_OK)
        return TCL_ERROR;
    if (generating_frame_create(&c->generating_frame, c, c->container) != TCL_OK
        || gui_call(interp, W("grid"), W(c->generating_frame.path), W("-row"), WI(0), W("-column"), WI(0),
                    W("-sticky"), W("nsew"), NULL) != TCL_OK)
        return TCL_ERROR;

    /* the frame for choosing the parameters is shown first */
    if (show_frame(c, c->options_frame.path) != TCL_OK)
        return TCL_ERROR;
    Tcl_ResetResult(interp);
    return TCL_OK;
}

int controller_init(Controller *c, Tcl_Interp *interp) {
    memset(c, 0, sizeof *c);
    c->interp = interp;
    options_frame_register_commands(interp, c);
    generating_frame_register_commands(interp, c);
    result_window_register_commands(interp, c);
    return build_window(c);
}

static void free_images(Controller *c) {
    free(c->image);
    c->image = NULL;
    free(c->generated_image);
    c->generated_image = NULL;
}

void controller_free(Controller *c) {
    free_images(c);
}

int controller_set_image_file(Controller *c, const char *filepath) {
    Tcl_DString native;
    int width, height;
    uint8_t *rgb = NULL;
    int rc = st_load_image(gui_native_path(filepath, &native), &width, &height, &rgb);
    Tcl_DStringFree(&native);

    if (rc == 0) {
        /* EXIF orientation applied, converted to RGB */
        free(c->image);
        c->image = malloc((size_t) width * (size_t) height * 3);
        if (c->image == NULL) {
            st_free(rgb);
            Tcl_SetObjResult(c->interp, Tcl_NewStringObj("out of memory", -1));
            return TCL_ERROR;
        }
        memcpy(c->image, rgb, (size_t) width * (size_t) height * 3);
        st_free(rgb);
        c->image_width = width;
        c->image_height = height;
        return options_frame_configure_file_label(&c->options_frame, filepath);
    }

    Tcl_Obj *message = Tcl_ObjPrintf("Soubor %s není validní obrázek.", filepath);
    Tcl_IncrRefCount(message);
    int shown = gui_message(c->interp, "error", "Chyba", Tcl_GetString(message));
    Tcl_DecrRefCount(message);
    if (shown != TCL_OK)
        return TCL_ERROR;
    free(c->image);
    c->image = NULL;
    return options_frame_configure_file_label(&c->options_frame, "");
}

void controller_set_points_output(Controller *c, int points_output) {
    c->points_output = points_output != 0;
}

int controller_set_tessellation(Controller *c, const char *tessellation_label) {
    c->tessellation = gui_enum_by_label(ST_ENUM_TESSELLATION, tessellation_label);

    /* the distribution and effect menus are shown again with nothing chosen -> earlier choices are dropped */
    c->distribution = -1;
    c->effect = -1;

    if (options_frame_show_distribution_menu(&c->options_frame, c->tessellation) != TCL_OK
        || options_frame_show_effect_menu(&c->options_frame, c->tessellation) != TCL_OK
        || options_frame_show_continue_button(&c->options_frame) != TCL_OK)
        return TCL_ERROR;
    Tcl_ResetResult(c->interp);
    return TCL_OK;
}

void controller_set_distribution(Controller *c, int distribution) {
    c->distribution = distribution;
}

void controller_set_effect(Controller *c, int effect) {
    c->effect = effect;
}

static int error_message(Controller *c, const char *message) {
    if (gui_message(c->interp, "error", "Chyba", message) != TCL_OK)
        return TCL_ERROR;
    Tcl_ResetResult(c->interp);
    return TCL_OK;
}

/* Generates the points, then the regions of the tessellation, and draws the picture (Controller.generate). */
int controller_generate(Controller *c) {
    if (c->image == NULL)
        return error_message(c, "Nebyl vybrán obrázek.");
    if (c->tessellation < 0)
        return error_message(c, "Nebyla vybrána teselace.");
    if (c->distribution < 0)
        return error_message(c, "Nebylo vybráno rozdělení bodů.");
    if (c->effect < 0)
        return error_message(c, "Nebyl vybrán efekt.");

    Tcl_Interp *interp = c->interp;
    if (show_frame(c, c->generating_frame.path) != TCL_OK || update(c) != TCL_OK)    /* draw the new frame */
        return TCL_ERROR;

    int w = c->image_width, h = c->image_height;
    int *points = NULL;
    int n = st_generate_points(c->image, w, h, c->distribution, 1, w, 1, h, &points);

    int rc;
    if (c->points_output) {
        char path[256];
        if (st_write_points_to_file(points, n, path, (int) sizeof path) != 0) {
            st_free(points);
            Tcl_SetObjResult(interp, Tcl_ObjPrintf("cannot write the points to the file %s", path));
            return TCL_ERROR;
        }
        Tcl_DString utf;
        Tcl_ExternalToUtfDString(NULL, path, -1, &utf);
        rc = generating_frame_set_points_file(&c->generating_frame, Tcl_DStringValue(&utf));
        Tcl_DStringFree(&utf);
    } else {
        rc = generating_frame_set_points_generated(&c->generating_frame);
    }
    if (rc != TCL_OK || update(c) != TCL_OK) {
        st_free(points);
        return TCL_ERROR;
    }

    st_regions *regions = st_generate_regions(points, n, c->image, w, h, c->tessellation);
    st_free(points);

    uint8_t *rgba = malloc((size_t) w * (size_t) h * 4);
    if (rgba == NULL) {
        st_regions_free(regions);
        Tcl_SetObjResult(interp, Tcl_NewStringObj("out of memory", -1));
        return TCL_ERROR;
    }
    st_create_image(c->image, w, h, regions->count, regions->kinds, regions->vertex_counts, regions->vertices,
                    regions->colors, regions->generators, c->effect, rgba);
    st_regions_free(regions);

    free(c->generated_image);
    c->generated_image = rgba;
    c->generated_width = w;
    c->generated_height = h;

    if (generating_frame_set_image_generated(&c->generating_frame) != TCL_OK
        || generating_frame_show_continue_button(&c->generating_frame) != TCL_OK)
        return TCL_ERROR;
    Tcl_ResetResult(interp);
    return TCL_OK;
}

/* Resets the GUI for generating a new picture (Controller.reset).
 * The Python program destroys its Tk root and creates a new one; here all widgets and images of the
 * window are destroyed and the window is built again in the same interpreter, which gives the same
 * fresh window with nothing chosen. */
int controller_reset(Controller *c) {
    Tcl_Interp *interp = c->interp;
    if (gui_call(interp, W("destroy"), W(c->container), NULL) != TCL_OK)
        return TCL_ERROR;
    if (Tcl_EvalEx(interp,
                   "foreach image [image names] {if {[string match stylize_* $image]} {image delete $image}}",
                   -1, TCL_EVAL_GLOBAL) != TCL_OK)
        return TCL_ERROR;
    free_images(c);
    return build_window(c);
}
