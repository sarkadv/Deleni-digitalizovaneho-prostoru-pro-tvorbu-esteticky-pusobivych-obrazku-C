/*
 * Small helpers for building the Tk GUI from C.
 *
 * Widgets are created and configured by calling Tk commands with Tcl_EvalObjEx on word lists, so that
 * texts and file paths never need quoting. All strings passed in and out are UTF-8.
 */
#ifndef STYLIZE_GUI_UTIL_H
#define STYLIZE_GUI_UTIL_H

#include <stddef.h>
#include <tcl.h>

/* A new Tcl word (Tcl_Obj with reference count 0) from a C string (UTF-8) / an int. */
#define GUI_STR(s) Tcl_NewStringObj((s), -1)
#define GUI_INT(i) Tcl_NewIntObj(i)

/* Calls one Tcl command at global level; the words end with NULL. Returns TCL_OK or TCL_ERROR
 * (message in the interpreter's result). The words are consumed. */
int gui_call(Tcl_Interp *interp, Tcl_Obj *word, ...);

/* A Tcl list of the given words (ending with NULL), e.g. for a -command option. */
Tcl_Obj *gui_list(Tcl_Obj *word, ...);

/* Writes a new, unique name "<prefix><n>" to buf (widget, image and variable names).
 * n comes from one counter for the whole program (hidden global state, see gui_util.c), so names stay
 * unique across all prefixes and across controller_reset. */
void gui_unique_name(char *buf, size_t size, const char *prefix);

/* Index of the enum member with this name (st_enum_name), -1 if there is none. */
int gui_enum_by_name(int kind, const char *name);

/* Index of the enum member with this GUI label (st_enum_label), -1 if there is none. */
int gui_enum_by_label(int kind, const char *label);

/* Converts a file path from a Tcl string to the system encoding; the result lives in ds
 * (free it with Tcl_DStringFree). */
const char *gui_native_path(const char *path, Tcl_DString *ds);

/* Shows a message box like tkinter's messagebox.showerror / showinfo (icon "error" / "info"). */
int gui_message(Tcl_Interp *interp, const char *icon, const char *title, const char *message);

#endif
