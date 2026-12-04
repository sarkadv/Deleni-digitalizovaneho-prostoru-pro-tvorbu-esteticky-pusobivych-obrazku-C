/*
 * Window showing the generated picture (Python: gui/result_window.py, class ResultWindow).
 */
#ifndef STYLIZE_GUI_RESULT_WINDOW_H
#define STYLIZE_GUI_RESULT_WINDOW_H

#include <tcl.h>

#define RESULT_WINDOW_SIZE 725
#define CANVAS_WIDTH 650
#define CANVAS_HEIGHT 650
#define IMG_OUTPUT_FOLDER "img_output/"

struct Controller;

/* Opens a new result window as a child of parent. Returns TCL_OK or TCL_ERROR. */
int result_window_create(struct Controller *controller, const char *parent);

void result_window_register_commands(Tcl_Interp *interp, struct Controller *controller);

#endif
