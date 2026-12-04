/*
 * The GUI's controller (Python: gui/controller.py, class Controller).
 *
 * Holds the user's choices, switches between the two frames of the main window and runs the
 * generation with libstylize. The frames and the result window call it through Tcl commands in the
 * namespace ::stylize, registered with the controller as client data.
 */
#ifndef STYLIZE_GUI_CONTROLLER_H
#define STYLIZE_GUI_CONTROLLER_H

#include <stdint.h>
#include <tcl.h>

#include "generating_frame.h"
#include "options_frame.h"

#define WINDOW_WIDTH 350
#define WINDOW_HEIGHT 550
#define WINDOW_TITLE ""

typedef struct Controller {
    Tcl_Interp *interp;

    /* original picture (RGB), NULL = none chosen */
    uint8_t *image;
    int image_width, image_height;

    int points_output;      /* write the generated points to a file? */
    int tessellation;       /* chosen TessellationType index, -1 = none */
    int distribution;       /* chosen DistributionType index, -1 = none */
    int effect;             /* chosen EffectType index, -1 = none */

    /* generated picture (RGBA), NULL = not generated yet */
    uint8_t *generated_image;
    int generated_width, generated_height;

    char container[64];     /* frame holding both frames in one grid cell */
    OptionsFrame options_frame;
    GeneratingFrame generating_frame;
} Controller;

/* Registers the Tcl commands and builds the main window. Returns TCL_OK or TCL_ERROR. */
int controller_init(Controller *c, Tcl_Interp *interp);

/* Releases the pictures (the widgets are destroyed with the interpreter). */
void controller_free(Controller *c);

/* Python Controller methods */
int controller_set_image_file(Controller *c, const char *filepath);
void controller_set_points_output(Controller *c, int points_output);
int controller_set_tessellation(Controller *c, const char *tessellation_label);
void controller_set_distribution(Controller *c, int distribution);
void controller_set_effect(Controller *c, int effect);
int controller_generate(Controller *c);
int controller_reset(Controller *c);

#endif
