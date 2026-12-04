#include "result_window.h"

#include <stdio.h>
#include <stdlib.h>
#include <tk.h>

#include "controller.h"
#include "gui_util.h"
#include "image_scale.h"
#include "stylize.h"

/* Puts RGBA pixels into a new Tk photo image (ImageTk.PhotoImage of an RGBA picture). */
static int create_photo(Tcl_Interp *interp, const char *name, const uint8_t *rgba, int width, int height) {
    if (gui_call(interp, W("image"), W("create"), W("photo"), W(name), W("-width"), WI(width), W("-height"),
                 WI(height), NULL) != TCL_OK)
        return TCL_ERROR;
    Tk_PhotoHandle photo = Tk_FindPhoto(interp, name);
    if (photo == NULL) {
        Tcl_SetObjResult(interp, Tcl_ObjPrintf("photo image \"%s\" not found", name));
        return TCL_ERROR;
    }
    Tk_PhotoImageBlock block;
    block.pixelPtr = (unsigned char *) rgba;
    block.width = width;
    block.height = height;
    block.pitch = width * 4;
    block.pixelSize = 4;
    block.offset[0] = 0;
    block.offset[1] = 1;
    block.offset[2] = 2;
    block.offset[3] = 3;
    return Tk_PhotoPutBlock(interp, photo, &block, 0, 0, width, height, TK_PHOTO_COMPOSITE_SET);
}

/* The generated picture as a photo for the canvas, scaled down if it does not fit
 * (ResultWindow.__create_canvas_image). */
static int create_canvas_image(Controller *c, const char *name, int *shown_width, int *shown_height) {
    int canvas_image_width = CANVAS_WIDTH - 20;
    int canvas_image_height = CANVAS_HEIGHT - 20;
    int w = c->generated_width, h = c->generated_height;

    if (w <= canvas_image_width && h <= canvas_image_height) {
        /* the picture fits on the canvas */
        *shown_width = w;
        *shown_height = h;
        return create_photo(c->interp, name, c->generated_image, w, h);
    }

    /* larger than the canvas -> scaled (int() truncates like in Python) */
    int width, height;
    if (w >= h) {
        double height_to_width_ratio = (double) h / w;
        width = canvas_image_width;
        height = (int) (width * height_to_width_ratio);
    } else {
        double width_to_height_ratio = (double) w / h;
        height = canvas_image_height;
        width = (int) (height * width_to_height_ratio);
    }
    uint8_t *resized = scale_rgba_lanczos(c->generated_image, w, h, width, height);
    if (resized == NULL) {
        Tcl_SetObjResult(c->interp, Tcl_NewStringObj("out of memory", -1));
        return TCL_ERROR;
    }
    int rc = create_photo(c->interp, name, resized, width, height);
    free(resized);
    *shown_width = width;
    *shown_height = height;
    return rc;
}

static int create_canvas(Controller *c, const char *window) {
    Tcl_Interp *interp = c->interp;
    char canvas[192];
    snprintf(canvas, sizeof canvas, "%s.canvas", window);
    if (gui_call(interp, W("canvas"), W(canvas), W("-width"), WI(CANVAS_WIDTH), W("-height"), WI(CANVAS_HEIGHT),
                 NULL) != TCL_OK)
        return TCL_ERROR;

    char image[64];
    gui_unique_name(image, sizeof image, "stylize_result");
    int width, height;
    if (create_canvas_image(c, image, &width, &height) != TCL_OK)
        return TCL_ERROR;

    /* the picture centred on the canvas */
    int x = (CANVAS_WIDTH - width) / 2;
    int y = (CANVAS_HEIGHT - height) / 2;
    if (gui_call(interp, W(canvas), W("create"), W("image"), WI(x), WI(y), W("-anchor"), W("nw"), W("-image"),
                 W(image), NULL) != TCL_OK)
        return TCL_ERROR;
    return gui_call(interp, W("pack"), W(canvas), W("-pady"), WI(10), NULL);
}

int result_window_create(Controller *c, const char *parent) {
    Tcl_Interp *interp = c->interp;
    char name[32], window[160];
    gui_unique_name(name, sizeof name, "resultwindow");
    snprintf(window, sizeof window, "%s.%s", parent, name);

    if (gui_call(interp, W("toplevel"), W(window), NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("title"), W(window), W("Vygenerovaný obrázek"), NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("geometry"), W(window), Tcl_ObjPrintf("%dx%d", RESULT_WINDOW_SIZE,
                                                                            RESULT_WINDOW_SIZE), NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("minsize"), W(window), WI(RESULT_WINDOW_SIZE), WI(RESULT_WINDOW_SIZE),
                    NULL) != TCL_OK
        || gui_call(interp, W("wm"), W("maxsize"), W(window), WI(RESULT_WINDOW_SIZE), WI(RESULT_WINDOW_SIZE),
                    NULL) != TCL_OK)
        return TCL_ERROR;

    /* closing the window resets the GUI; only this window's widgets can be used while it is open */
    if (gui_call(interp, W("wm"), W("protocol"), W(window), W("WM_DELETE_WINDOW"), W("::stylize::close_result_window"),
                 NULL) != TCL_OK
        || gui_call(interp, W("grab"), W("set"), W(window), NULL) != TCL_OK)
        return TCL_ERROR;

    if (create_canvas(c, window) != TCL_OK)
        return TCL_ERROR;

    char save_button[192], back_button[192];
    snprintf(save_button, sizeof save_button, "%s.save_button", window);
    snprintf(back_button, sizeof back_button, "%s.back_button", window);
    if (gui_call(interp, W("button"), W(save_button), W("-text"), W("Uložit obrázek"), W("-command"),
                 W("::stylize::save_file"), NULL) != TCL_OK
        || gui_call(interp, W("pack"), W(save_button), W("-pady"), WI(10), W("-padx"), gui_list(WI(250), WI(10), NULL),
                    W("-side"), W("left"), NULL) != TCL_OK)
        return TCL_ERROR;
    if (gui_call(interp, W("button"), W(back_button), W("-text"), W("< Zpět"), W("-command"),
                 W("::stylize::close_result_window"), NULL) != TCL_OK
        || gui_call(interp, W("pack"), W(back_button), W("-pady"), WI(10), W("-padx"), gui_list(WI(10), WI(250), NULL),
                    W("-side"), W("right"), NULL) != TCL_OK)
        return TCL_ERROR;
    Tcl_ResetResult(interp);
    return TCL_OK;
}

/* Shows the dialog for saving the generated picture (ResultWindow.__save_file). */
static int save_file(Controller *c) {
    Tcl_Interp *interp = c->interp;
    Tcl_Obj *filetypes = gui_list(gui_list(W("image files"), W("*.png"), NULL), NULL);
    if (gui_call(interp, W("tk_getSaveFile"), W("-defaultextension"), W(".png"), W("-title"), W("Uložit obrázek"),
                 W("-initialdir"), W(IMG_OUTPUT_FOLDER), W("-filetypes"), filetypes, NULL) != TCL_OK)
        return TCL_ERROR;

    Tcl_Obj *filename = Tcl_GetObjResult(interp);
    Tcl_IncrRefCount(filename);
    int rc = TCL_OK;
    if (Tcl_GetCharLength(filename) > 0) {
        Tcl_DString native;
        int saved = st_save_png(gui_native_path(Tcl_GetString(filename), &native), c->generated_image,
                                c->generated_width, c->generated_height);
        Tcl_DStringFree(&native);
        if (saved == 0) {
            Tcl_Obj *message = W("Vygenerovaný obrázek uložen do souboru:\n");
            Tcl_AppendObjToObj(message, filename);
            Tcl_IncrRefCount(message);
            rc = gui_message(interp, "info", "Success", Tcl_GetString(message));
            Tcl_DecrRefCount(message);
        } else {
            rc = gui_message(interp, "error", "Error", "Nepodařilo se uložit obrázek.");
        }
    }
    Tcl_DecrRefCount(filename);
    if (rc == TCL_OK)
        Tcl_ResetResult(interp);
    return rc;
}

static int cmd_save_file(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) interp;
    (void) objc;
    (void) objv;
    return save_file((Controller *) cd);
}

/* closing the result window (button "< Zpět" or the window's close button) resets the GUI */
static int cmd_close_result_window(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void) interp;
    (void) objc;
    (void) objv;
    return controller_reset((Controller *) cd);
}

void result_window_register_commands(Tcl_Interp *interp, Controller *controller) {
    Tcl_CreateObjCommand(interp, "::stylize::save_file", cmd_save_file, controller, NULL);
    Tcl_CreateObjCommand(interp, "::stylize::close_result_window", cmd_close_result_window, controller, NULL);
}
