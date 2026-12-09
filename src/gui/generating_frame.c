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
    if (gui_call(interp, GUI_STR("frame"), GUI_STR(f->path), NULL) != TCL_OK)
        return TCL_ERROR;

    gui_unique_name(f->logo, sizeof f->logo, "stylize_logo");
    if (gui_call(interp, GUI_STR("image"), GUI_STR("create"), GUI_STR("photo"), GUI_STR(f->logo), GUI_STR("-file"),
                 GUI_STR("logo.png"), NULL) != TCL_OK)
        return TCL_ERROR;
    char logo_label[128];
    snprintf(logo_label, sizeof logo_label, "%s.logo", f->path);
    if (gui_call(interp, GUI_STR("label"), GUI_STR(logo_label), GUI_STR("-padx"), GUI_INT(15), GUI_STR("-pady"),
                 GUI_INT(15), GUI_STR("-image"), GUI_STR(f->logo), NULL) != TCL_OK
        || gui_call(interp, GUI_STR("pack"), GUI_STR(logo_label), GUI_STR("-pady"), GUI_INT(10), NULL) != TCL_OK)
        return TCL_ERROR;

    char progress_label[128];
    snprintf(progress_label, sizeof progress_label, "%s.progress_label", f->path);
    if (gui_call(interp, GUI_STR("label"), GUI_STR(progress_label), GUI_STR("-text"), GUI_STR("Generování obrázku..."),
                 NULL) != TCL_OK
        || gui_call(interp, GUI_STR("pack"), GUI_STR(progress_label), GUI_STR("-pady"), GUI_INT(10), NULL) != TCL_OK)
        return TCL_ERROR;

    char separator[128];
    snprintf(separator, sizeof separator, "%s.separator", f->path);
    if (gui_call(interp, GUI_STR("ttk::separator"), GUI_STR(separator), GUI_STR("-orient"), GUI_STR("horizontal"),
                 NULL) != TCL_OK
        || gui_call(interp, GUI_STR("pack"), GUI_STR(separator), GUI_STR("-pady"), GUI_INT(10), GUI_STR("-fill"),
                    GUI_STR("x"), NULL) != TCL_OK)
        return TCL_ERROR;

    /* the points label is created when the points are ready; these two are shown later */
    f->points_label[0] = '\0';
    snprintf(f->image_label, sizeof f->image_label, "%s.image_label", f->path);
    if (gui_call(interp, GUI_STR("label"), GUI_STR(f->image_label), GUI_STR("-text"),
                 GUI_STR("Obrázek byl vygenerován!"), NULL) != TCL_OK)
        return TCL_ERROR;

    snprintf(f->continue_button, sizeof f->continue_button, "%s.continue_button", f->path);
    return gui_call(interp, GUI_STR("button"), GUI_STR(f->continue_button), GUI_STR("-text"), GUI_STR("> Zobrazit"),
                    GUI_STR("-command"), GUI_STR("::stylize::show_result_window"), NULL);
}

static int new_points_label(GeneratingFrame *f, Tcl_Obj *text) {
    Tcl_Interp *interp = f->controller->interp;
    char name[32];
    gui_unique_name(name, sizeof name, "points_label");
    snprintf(f->points_label, sizeof f->points_label, "%s.%s", f->path, name);
    if (gui_call(interp, GUI_STR("label"), GUI_STR(f->points_label), GUI_STR("-text"), text, NULL) != TCL_OK)
        return TCL_ERROR;
    return gui_call(interp, GUI_STR("pack"), GUI_STR(f->points_label), GUI_STR("-pady"), GUI_INT(10), NULL);
}

int generating_frame_set_points_file(GeneratingFrame *f, const char *filepath) {
    Tcl_Obj *text = GUI_STR("Vygenerované body uloženy do souboru:\n");
    Tcl_AppendToObj(text, filepath, -1);
    return new_points_label(f, text);
}

int generating_frame_set_points_generated(GeneratingFrame *f) {
    return new_points_label(f, GUI_STR("Body byly vygenerovány."));
}

int generating_frame_set_image_generated(GeneratingFrame *f) {
    return gui_call(f->controller->interp, GUI_STR("pack"), GUI_STR(f->image_label), GUI_STR("-pady"), GUI_INT(10),
                    NULL);
}

int generating_frame_show_continue_button(GeneratingFrame *f) {
    return gui_call(f->controller->interp, GUI_STR("pack"), GUI_STR(f->continue_button), GUI_STR("-pady"), GUI_INT(10),
                    NULL);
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
