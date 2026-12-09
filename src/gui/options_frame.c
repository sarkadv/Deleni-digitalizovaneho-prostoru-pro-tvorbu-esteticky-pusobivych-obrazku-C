#include "options_frame.h"

#include <stdio.h>
#include <string.h>

#include "controller.h"
#include "gui_util.h"
#include "stylize.h"

#define PROMPT_TESSELLATION "Vybrat teselaci"
#define PROMPT_DISTRIBUTION "Vybrat rozdělení bodů"
#define PROMPT_EFFECT "Vybrat efekt"
#define NO_FILE_LABEL "Vybraný obrázek: X"
#define FILE_LABEL_PREFIX "Vybraný obrázek: "

/* menu items offered for each tessellation (enum member names, in menu order) */
static const char *const VORONOI_DISTRIBUTIONS[] = {"UNIFORM", "NORMAL_THIRDS", "ERROR", "MITCHELL", NULL};
static const char *const DELAUNAY_DISTRIBUTIONS[] = {"UNIFORM", "NORMAL_THIRDS", "LAPLACE_AREA", "LAPLACE_LENGTH",
                                                     "LAPLACE_GRADIENT", "MITCHELL", NULL};
static const char *const POLYGON_EFFECTS[] = {"BASIC", "GRID_ONE_COLOR", "GRID_COLORFUL", "GRADIENTS", "PAPER",
                                              NULL};
static const char *const QUADTREE_EFFECTS[] = {"BASIC", "GRID_ONE_COLOR", "GRID_COLORFUL", "GRADIENTS",
                                               "MULTIPLE_SHAPES", "RECTANGLE_WITH_OVAL", NULL};

static int is_tessellation(int tessellation, const char *name) {
    return tessellation == gui_enum_by_name(ST_ENUM_TESSELLATION, name);
}

/* Sets a global variable to a new value and creates it if needed (tkinter StringVar / IntVar). */
static int new_variable(Tcl_Interp *interp, char *name, size_t size, const char *value) {
    gui_unique_name(name, size, "::stylize::var");
    return Tcl_SetVar2(interp, name, NULL, value, TCL_GLOBAL_ONLY | TCL_LEAVE_ERR_MSG) ? TCL_OK : TCL_ERROR;
}

/* Creates an option menu like tkinter's OptionMenu: a menubutton showing the variable, and a menu whose
 * items set the variable and call callback with the chosen item's label. items = enum member names,
 * NULL = all members of the enum. */
static int create_option_menu(Tcl_Interp *interp, const char *parent, char *path, size_t size, const char *var,
                              int kind, const char *const *items, const char *callback) {
    char name[32];
    gui_unique_name(name, sizeof name, "menubutton");
    snprintf(path, size, "%s.%s", parent, name);
    char menu[160];
    snprintf(menu, sizeof menu, "%s.menu", path);

    if (gui_call(interp, GUI_STR("menubutton"), GUI_STR(path), GUI_STR("-borderwidth"), GUI_INT(2),
                 GUI_STR("-textvariable"), GUI_STR(var), GUI_STR("-indicatoron"), GUI_INT(1), GUI_STR("-relief"),
                 GUI_STR("raised"), GUI_STR("-anchor"), GUI_STR("c"), GUI_STR("-highlightthickness"), GUI_INT(2),
                 NULL) != TCL_OK)
        return TCL_ERROR;
    if (gui_call(interp, GUI_STR("menu"), GUI_STR(menu), GUI_STR("-tearoff"), GUI_INT(0), NULL) != TCL_OK)
        return TCL_ERROR;
    if (gui_call(interp, GUI_STR(path), GUI_STR("configure"), GUI_STR("-menu"), GUI_STR(menu), NULL) != TCL_OK)
        return TCL_ERROR;

    int count = items ? 0 : st_enum_count(kind);
    if (items)
        while (items[count])
            count++;
    for (int i = 0; i < count; i++) {
        int index = items ? gui_enum_by_name(kind, items[i]) : i;
        const char *label = st_enum_label(kind, index);
        Tcl_Obj *command = gui_list(GUI_STR("::stylize::menu_choose"), GUI_STR(var), GUI_STR(label), GUI_STR(callback),
                                    NULL);
        if (gui_call(interp, GUI_STR(menu), GUI_STR("add"), GUI_STR("command"), GUI_STR("-label"), GUI_STR(label),
                     GUI_STR("-command"), command, NULL) != TCL_OK)
            return TCL_ERROR;
    }
    return TCL_OK;
}

static int pack_menu(Tcl_Interp *interp, const char *path) {
    return gui_call(interp, GUI_STR("pack"), GUI_STR(path), GUI_STR("-pady"), GUI_INT(10), GUI_STR("-fill"),
                    GUI_STR("x"), GUI_STR("-expand"), GUI_INT(1), NULL);
}

static int pack_forget(Tcl_Interp *interp, const char *path) {
    return gui_call(interp, GUI_STR("pack"), GUI_STR("forget"), GUI_STR(path), NULL);
}

int options_frame_create(OptionsFrame *f, Controller *controller, const char *parent) {
    Tcl_Interp *interp = controller->interp;
    char name[32];
    f->controller = controller;
    gui_unique_name(name, sizeof name, "optionsframe");
    snprintf(f->path, sizeof f->path, "%s.%s", parent, name);
    if (gui_call(interp, GUI_STR("frame"), GUI_STR(f->path), NULL) != TCL_OK)
        return TCL_ERROR;

    /* logo */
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

    /* choosing the picture */
    char file_button[128];
    snprintf(file_button, sizeof file_button, "%s.file_button", f->path);
    if (gui_call(interp, GUI_STR("button"), GUI_STR(file_button), GUI_STR("-text"), GUI_STR("Vybrat obrázek"),
                 GUI_STR("-command"), GUI_STR("::stylize::pick_file"), NULL) != TCL_OK
        || gui_call(interp, GUI_STR("pack"), GUI_STR(file_button), GUI_STR("-pady"),
                    gui_list(GUI_INT(10), GUI_INT(0), NULL), GUI_STR("-fill"), GUI_STR("x"), GUI_STR("-expand"),
                    GUI_INT(1), NULL) != TCL_OK)
        return TCL_ERROR;

    snprintf(f->file_label, sizeof f->file_label, "%s.file_label", f->path);
    if (gui_call(interp, GUI_STR("label"), GUI_STR(f->file_label), GUI_STR("-text"), GUI_STR(NO_FILE_LABEL),
                 NULL) != TCL_OK
        || gui_call(interp, GUI_STR("pack"), GUI_STR(f->file_label), GUI_STR("-pady"),
                    gui_list(GUI_INT(0), GUI_INT(10), NULL), NULL) != TCL_OK)
        return TCL_ERROR;

    /* writing the points to a file */
    if (new_variable(interp, f->points_output_var, sizeof f->points_output_var, "0") != TCL_OK)
        return TCL_ERROR;
    char points_button[128];
    snprintf(points_button, sizeof points_button, "%s.points_output", f->path);
    if (gui_call(interp, GUI_STR("checkbutton"), GUI_STR(points_button), GUI_STR("-text"),
                 GUI_STR("Zapsat vygenerované body do souboru"), GUI_STR("-variable"), GUI_STR(f->points_output_var),
                 GUI_STR("-onvalue"), GUI_INT(1), GUI_STR("-offvalue"), GUI_INT(0), GUI_STR("-command"),
                 GUI_STR("::stylize::points_output_changed"), NULL) != TCL_OK
        || gui_call(interp, GUI_STR("pack"), GUI_STR(points_button), GUI_STR("-pady"), GUI_INT(10), NULL) != TCL_OK)
        return TCL_ERROR;

    /* tessellation menu */
    if (new_variable(interp, f->tessellation_var, sizeof f->tessellation_var, PROMPT_TESSELLATION) != TCL_OK
        || create_option_menu(interp, f->path, f->tessellation_menu, sizeof f->tessellation_menu, f->tessellation_var,
                              ST_ENUM_TESSELLATION, NULL, "::stylize::set_tessellation") != TCL_OK
        || pack_menu(interp, f->tessellation_menu) != TCL_OK)
        return TCL_ERROR;

    /* distribution and effect menus with all members, shown only after a tessellation is chosen */
    if (new_variable(interp, f->distribution_var, sizeof f->distribution_var, PROMPT_DISTRIBUTION) != TCL_OK
        || create_option_menu(interp, f->path, f->distribution_menu, sizeof f->distribution_menu, f->distribution_var,
                              ST_ENUM_DISTRIBUTION, NULL, "::stylize::set_distribution") != TCL_OK)
        return TCL_ERROR;
    if (new_variable(interp, f->effect_var, sizeof f->effect_var, PROMPT_EFFECT) != TCL_OK
        || create_option_menu(interp, f->path, f->effect_menu, sizeof f->effect_menu, f->effect_var, ST_ENUM_EFFECT,
                              NULL, "::stylize::set_effect") != TCL_OK)
        return TCL_ERROR;

    snprintf(f->continue_button, sizeof f->continue_button, "%s.continue_button", f->path);
    return gui_call(interp, GUI_STR("button"), GUI_STR(f->continue_button), GUI_STR("-text"), GUI_STR("> Generovat"),
                    GUI_STR("-command"), GUI_STR("::stylize::generate"), NULL);
}

/* Shows the dialog for choosing the input picture. */
static int pick_file(Controller *c) {
    Tcl_Obj *filetypes = gui_list(gui_list(GUI_STR("image files"), GUI_STR("*.jpg"), NULL),
                                  gui_list(GUI_STR("image files"), GUI_STR("*.jpeg"), NULL), NULL);
    if (gui_call(c->interp, GUI_STR("tk_getOpenFile"), GUI_STR("-title"), GUI_STR("Vybrat obrázek"),
                 GUI_STR("-initialdir"), GUI_STR(IMG_INPUT_FOLDER), GUI_STR("-filetypes"), filetypes, NULL) != TCL_OK)
        return TCL_ERROR;

    Tcl_Obj *result = Tcl_GetObjResult(c->interp);
    Tcl_IncrRefCount(result);
    int rc = TCL_OK;
    if (Tcl_GetCharLength(result) > 0)      /* "" = the user chose no picture */
        rc = controller_set_image_file(c, Tcl_GetString(result));
    Tcl_DecrRefCount(result);
    if (rc == TCL_OK)
        Tcl_ResetResult(c->interp);
    return rc;
}

int options_frame_configure_file_label(OptionsFrame *f, const char *filepath) {
    Tcl_Interp *interp = f->controller->interp;
    if (filepath[0] == '\0')
        return gui_call(interp, GUI_STR(f->file_label), GUI_STR("configure"), GUI_STR("-text"), GUI_STR(NO_FILE_LABEL),
                        NULL);

    /* os.path.basename, shortened to MAX_GUI_FILENAME_LENGTH characters (not bytes) */
    const char *slash = strrchr(filepath, '/');
    const char *base = slash ? slash + 1 : filepath;
    Tcl_Obj *label = GUI_STR(FILE_LABEL_PREFIX);
    int length = Tcl_NumUtfChars(base, -1);
    if (length > MAX_GUI_FILENAME_LENGTH) {
        const char *end = Tcl_UtfAtIndex(base, MAX_GUI_FILENAME_LENGTH);
        Tcl_AppendToObj(label, base, (int) (end - base));
        Tcl_AppendToObj(label, "...", -1);
    } else {
        Tcl_AppendToObj(label, base, -1);
    }
    return gui_call(interp, GUI_STR(f->file_label), GUI_STR("configure"), GUI_STR("-text"), label, NULL);
}

int options_frame_show_distribution_menu(OptionsFrame *f, int tessellation) {
    Controller *c = f->controller;
    Tcl_Interp *interp = c->interp;
    if (new_variable(interp, f->distribution_var, sizeof f->distribution_var, PROMPT_DISTRIBUTION) != TCL_OK
        || pack_forget(interp, f->distribution_menu) != TCL_OK || pack_forget(interp, f->continue_button) != TCL_OK)
        return TCL_ERROR;

    const char *const *items = NULL;
    if (is_tessellation(tessellation, "VORONOI"))
        items = VORONOI_DISTRIBUTIONS;
    else if (is_tessellation(tessellation, "DELAUNAY_FAST") || is_tessellation(tessellation, "DELAUNAY_BETTER_COLORS"))
        items = DELAUNAY_DISTRIBUTIONS;
    else if (is_tessellation(tessellation, "QUADTREE")) {
        /* no distribution can be chosen for the quadtree */
        controller_set_distribution(c, gui_enum_by_name(ST_ENUM_DISTRIBUTION, "QUADTREE"));
        return TCL_OK;
    }
    if (items == NULL)
        return TCL_OK;
    if (create_option_menu(interp, f->path, f->distribution_menu, sizeof f->distribution_menu, f->distribution_var,
                           ST_ENUM_DISTRIBUTION, items, "::stylize::set_distribution") != TCL_OK)
        return TCL_ERROR;
    return pack_menu(interp, f->distribution_menu);
}

int options_frame_show_effect_menu(OptionsFrame *f, int tessellation) {
    Tcl_Interp *interp = f->controller->interp;
    if (new_variable(interp, f->effect_var, sizeof f->effect_var, PROMPT_EFFECT) != TCL_OK
        || pack_forget(interp, f->effect_menu) != TCL_OK || pack_forget(interp, f->continue_button) != TCL_OK)
        return TCL_ERROR;

    const char *const *items = NULL;
    if (is_tessellation(tessellation, "VORONOI") || is_tessellation(tessellation, "DELAUNAY_FAST")
        || is_tessellation(tessellation, "DELAUNAY_BETTER_COLORS"))
        items = POLYGON_EFFECTS;
    else if (is_tessellation(tessellation, "QUADTREE"))
        items = QUADTREE_EFFECTS;
    if (items == NULL)
        return TCL_OK;
    if (create_option_menu(interp, f->path, f->effect_menu, sizeof f->effect_menu, f->effect_var, ST_ENUM_EFFECT,
                           items, "::stylize::set_effect") != TCL_OK)
        return TCL_ERROR;
    return pack_menu(interp, f->effect_menu);
}

int options_frame_show_continue_button(OptionsFrame *f) {
    return pack_menu(f->controller->interp, f->continue_button);
}

/* ---- Tcl commands ---------------------------------------------------------------------------------------- */

static int cmd_pick_file(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) interp;
    (void) objc;
    (void) objv;
    return pick_file((Controller *) cd);
}

static int cmd_points_output_changed(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) objc;
    (void) objv;
    Controller *c = cd;
    Tcl_Obj *value = Tcl_GetVar2Ex(interp, c->options_frame.points_output_var, NULL,
                                   TCL_GLOBAL_ONLY | TCL_LEAVE_ERR_MSG);
    int points_output;
    if (value == NULL || Tcl_GetIntFromObj(interp, value, &points_output) != TCL_OK)
        return TCL_ERROR;
    controller_set_points_output(c, points_output);
    return TCL_OK;
}

/* menu_choose var value callback: a menu item of an option menu was chosen (tkinter's _setit) */
static int cmd_menu_choose(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) cd;
    if (objc != 4) {
        Tcl_WrongNumArgs(interp, 1, objv, "variable value callback");
        return TCL_ERROR;
    }
    if (Tcl_ObjSetVar2(interp, objv[1], NULL, objv[2], TCL_GLOBAL_ONLY | TCL_LEAVE_ERR_MSG) == NULL)
        return TCL_ERROR;
    return gui_call(interp, objv[3], objv[2], NULL);
}

static int one_label(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int kind, int *index) {
    if (objc != 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "label");
        return TCL_ERROR;
    }
    *index = gui_enum_by_label(kind, Tcl_GetString(objv[1]));
    if (*index < 0) {
        Tcl_SetObjResult(interp, Tcl_ObjPrintf("unknown item \"%s\"", Tcl_GetString(objv[1])));
        return TCL_ERROR;
    }
    return TCL_OK;
}

static int cmd_set_tessellation(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    int index;
    if (one_label(interp, objc, objv, ST_ENUM_TESSELLATION, &index) != TCL_OK)
        return TCL_ERROR;
    return controller_set_tessellation((Controller *) cd, Tcl_GetString(objv[1]));
}

static int cmd_set_distribution(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    int index;
    if (one_label(interp, objc, objv, ST_ENUM_DISTRIBUTION, &index) != TCL_OK)
        return TCL_ERROR;
    controller_set_distribution((Controller *) cd, index);
    return TCL_OK;
}

static int cmd_set_effect(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    int index;
    if (one_label(interp, objc, objv, ST_ENUM_EFFECT, &index) != TCL_OK)
        return TCL_ERROR;
    controller_set_effect((Controller *) cd, index);
    return TCL_OK;
}

static int cmd_generate(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) interp;
    (void) objc;
    (void) objv;
    return controller_generate((Controller *) cd);
}

void options_frame_register_commands(Tcl_Interp *interp, Controller *controller) {
    Tcl_CreateObjCommand(interp, "::stylize::pick_file", cmd_pick_file, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::points_output_changed", cmd_points_output_changed, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::menu_choose", cmd_menu_choose, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::set_tessellation", cmd_set_tessellation, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::set_distribution", cmd_set_distribution, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::set_effect", cmd_set_effect, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::generate", cmd_generate, controller, NULL);
}
