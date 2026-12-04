#include "generating_frame.h"

#include <stdio.h>

#include "controller.h"
#include "gui_util.h"
#include "result_window.h"

int generating_frame_create(GeneratingFrame *f, Controller *controller, const char *parent) {
    Tcl_Interp *interp = controller->interp;
    char name[32];
    f->controller = controller;
    gui_unique_name(name, sizeof name, "generatingframe");
    snprintf(f->path, sizeof f->path, "%s.%s", parent, name);
    if (gui_call(interp, W("frame"), W(f->path), NULL) != TCL_OK)
        return TCL_ERROR;

    gui_unique_name(f->logo, sizeof f->logo, "stylize_logo");
    if (gui_call(interp, W("image"), W("create"), W("photo"), W(f->logo), W("-file"), W("logo.png"), NULL) != TCL_OK)
        return TCL_ERROR;
    char logo_label[128];
    snprintf(logo_label, sizeof logo_label, "%s.logo", f->path);
    if (gui_call(interp, W("label"), W(logo_label), W("-padx"), WI(15), W("-pady"), WI(15), W("-image"), W(f->logo),
                 NULL) != TCL_OK
        || gui_call(interp, W("pack"), W(logo_label), W("-pady"), WI(10), NULL) != TCL_OK)
        return TCL_ERROR;

    char progress_label[128];
    snprintf(progress_label, sizeof progress_label, "%s.progress_label", f->path);
    if (gui_call(interp, W("label"), W(progress_label), W("-text"), W("Generování obrázku..."), NULL) != TCL_OK
        || gui_call(interp, W("pack"), W(progress_label), W("-pady"), WI(10), NULL) != TCL_OK)
        return TCL_ERROR;

    char separator[128];
    snprintf(separator, sizeof separator, "%s.separator", f->path);
    if (gui_call(interp, W("ttk::separator"), W(separator), W("-orient"), W("horizontal"), NULL) != TCL_OK
        || gui_call(interp, W("pack"), W(separator), W("-pady"), WI(10), W("-fill"), W("x"), NULL) != TCL_OK)
        return TCL_ERROR;

    /* the points label is created when the points are ready; these two are shown later */
    f->points_label[0] = '\0';
    snprintf(f->image_label, sizeof f->image_label, "%s.image_label", f->path);
    if (gui_call(interp, W("label"), W(f->image_label), W("-text"), W("Obrázek byl vygenerován!"), NULL) != TCL_OK)
        return TCL_ERROR;

    snprintf(f->continue_button, sizeof f->continue_button, "%s.continue_button", f->path);
    return gui_call(interp, W("button"), W(f->continue_button), W("-text"), W("> Zobrazit"), W("-command"),
                    W("::stylize::show_result_window"), NULL);
}

static int new_points_label(GeneratingFrame *f, Tcl_Obj *text) {
    Tcl_Interp *interp = f->controller->interp;
    char name[32];
    gui_unique_name(name, sizeof name, "points_label");
    snprintf(f->points_label, sizeof f->points_label, "%s.%s", f->path, name);
    if (gui_call(interp, W("label"), W(f->points_label), W("-text"), text, NULL) != TCL_OK)
        return TCL_ERROR;
    return gui_call(interp, W("pack"), W(f->points_label), W("-pady"), WI(10), NULL);
}

int generating_frame_set_points_file(GeneratingFrame *f, const char *filepath) {
    Tcl_Obj *text = W("Vygenerované body uloženy do souboru:\n");
    Tcl_AppendToObj(text, filepath, -1);
    return new_points_label(f, text);
}

int generating_frame_set_points_generated(GeneratingFrame *f) {
    return new_points_label(f, W("Body byly vygenerovány."));
}

int generating_frame_set_image_generated(GeneratingFrame *f) {
    return gui_call(f->controller->interp, W("pack"), W(f->image_label), W("-pady"), WI(10), NULL);
}

int generating_frame_show_continue_button(GeneratingFrame *f) {
    return gui_call(f->controller->interp, W("pack"), W(f->continue_button), W("-pady"), WI(10), NULL);
}

static int cmd_show_result_window(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) interp;
    (void) objc;
    (void) objv;
    Controller *c = cd;
    return result_window_create(c, c->generating_frame.path);
}

void generating_frame_register_commands(Tcl_Interp *interp, Controller *controller) {
    Tcl_CreateObjCommand(interp, "::stylize::show_result_window", cmd_show_result_window, controller, NULL);
}
