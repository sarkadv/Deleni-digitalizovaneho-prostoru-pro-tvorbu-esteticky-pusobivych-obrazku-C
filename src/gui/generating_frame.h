/*
 * Frame showing the progress of the generation (Python: gui/generating_frame.py, class GeneratingFrame).
 */
#ifndef STYLIZE_GUI_GENERATING_FRAME_H
#define STYLIZE_GUI_GENERATING_FRAME_H

#include <tcl.h>

struct Controller;

/* Tk names of the frame's widgets and images (the frame owns no C memory). */
typedef struct GeneratingFrame {
    struct Controller *controller;  /* not owned */
    char path[96];                  /* the frame widget */
    char logo[64];                  /* photo image of the logo */
    char points_label[128];         /* label about the generated points */
    char image_label[128];          /* label "picture generated" (packed when the picture is ready) */
    char continue_button[128];      /* button opening the result window */
} GeneratingFrame;

/* Creates the frame (not placed) as a child of parent. Returns TCL_OK or TCL_ERROR. */
int generating_frame_create(GeneratingFrame *f, struct Controller *controller, const char *parent);

/* Registers the frame's Tcl command ::stylize::show_result_window (once per interpreter). */
void generating_frame_register_commands(Tcl_Interp *interp, struct Controller *controller);

/* Shows that the points were saved to filepath (UTF-8) (GeneratingFrame.set_points_file). TCL_OK / TCL_ERROR. */
int generating_frame_set_points_file(GeneratingFrame *f, const char *filepath);

/* Shows that the points were generated (not saved). Returns TCL_OK or TCL_ERROR. */
int generating_frame_set_points_generated(GeneratingFrame *f);

/* Shows that the picture was generated. Returns TCL_OK or TCL_ERROR. */
int generating_frame_set_image_generated(GeneratingFrame *f);

/* Shows the button that opens the result window. Returns TCL_OK or TCL_ERROR. */
int generating_frame_show_continue_button(GeneratingFrame *f);

#endif
