#include "gui_util.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "stylize.h"

static Tcl_Obj *list_from_va(Tcl_Obj *word, va_list ap) {
    Tcl_Obj *list = Tcl_NewListObj(0, NULL);
    for (Tcl_Obj *w = word; w != NULL; w = va_arg(ap, Tcl_Obj *))
        Tcl_ListObjAppendElement(NULL, list, w);
    return list;
}

int gui_call(Tcl_Interp *interp, Tcl_Obj *word, ...) {
    va_list ap;
    va_start(ap, word);
    Tcl_Obj *command = list_from_va(word, ap);
    va_end(ap);
    Tcl_IncrRefCount(command);
    int rc = Tcl_EvalObjEx(interp, command, TCL_EVAL_GLOBAL);
    Tcl_DecrRefCount(command);
    return rc;
}

Tcl_Obj *gui_list(Tcl_Obj *word, ...) {
    va_list ap;
    va_start(ap, word);
    Tcl_Obj *list = list_from_va(word, ap);
    va_end(ap);
    return list;
}

void gui_unique_name(char *buf, size_t size, const char *prefix) {
    /* Global on purpose: Tk names live in one interpreter for the whole run, like tkinter's automatic
     * widget names. Only this function uses the counter. */
    static unsigned long counter = 0;
    counter++;
    snprintf(buf, size, "%s%lu", prefix, counter);
}

int gui_enum_by_name(int kind, const char *name) {
    for (int i = 0; i < st_enum_count(kind); i++)
        if (strcmp(st_enum_name(kind, i), name) == 0)
            return i;
    return -1;
}

int gui_enum_by_label(int kind, const char *label) {
    for (int i = 0; i < st_enum_count(kind); i++)
        if (strcmp(st_enum_label(kind, i), label) == 0)
            return i;
    return -1;
}

const char *gui_native_path(const char *path, Tcl_DString *ds) {
    return Tcl_UtfToExternalDString(NULL, path, -1, ds);
}

int gui_message(Tcl_Interp *interp, const char *icon, const char *title, const char *message) {
    /* same options and order as tkinter.messagebox (_show): -icon, -type, -title, -message */
    return gui_call(interp, GUI_STR("tk_messageBox"), GUI_STR("-icon"), GUI_STR(icon), GUI_STR("-type"), GUI_STR("ok"),
                    GUI_STR("-title"), GUI_STR(title), GUI_STR("-message"), GUI_STR(message), NULL);
}
