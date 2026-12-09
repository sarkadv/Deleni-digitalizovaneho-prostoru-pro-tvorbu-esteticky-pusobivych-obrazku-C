/*
 * Window showing the generated picture (Python: gui/result_window.py, class ResultWindow).
 */
#ifndef STYLIZE_GUI_RESULT_WINDOW_H
#define STYLIZE_GUI_RESULT_WINDOW_H

#include <tcl.h>

#define RESULT_WINDOW_SIZE 725
#define CANVAS_WIDTH 650
#define CANVAS_HEIGHT 650
#define CANVAS_IMAGE_MARGIN 20      /* the picture is at most CANVAS_WIDTH/HEIGHT - this on the canvas */
#define IMG_OUTPUT_FOLDER "img_output/"

struct Controller;

/* Opens a new result window as a child of parent. Returns TCL_OK or TCL_ERROR. */
int result_window_create(struct Controller *controller, const char *parent);

/* Registers the window's Tcl commands ::stylize::save_file and ::stylize::close_result_window
 * (once per interpreter); the controller is their client data. */
void result_window_register_commands(Tcl_Interp *interp, struct Controller *controller);

#endif
