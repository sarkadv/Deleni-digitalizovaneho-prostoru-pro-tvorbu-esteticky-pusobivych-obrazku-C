/*
 * Frame for choosing the picture and the parameters (Python: gui/options_frame.py, class OptionsFrame).
 */
#ifndef STYLIZE_GUI_OPTIONS_FRAME_H
#define STYLIZE_GUI_OPTIONS_FRAME_H

#include <tcl.h>

#define IMG_INPUT_FOLDER "img_input/"
#define MAX_GUI_FILENAME_LENGTH 20

struct Controller;

typedef struct OptionsFrame {
    struct Controller *controller;
    char path[96];                  /* the frame widget */
    char logo[64];                  /* photo image of the logo */
    char file_label[128];
    char points_output_var[64];     /* 0 / 1 of the check button */
    char tessellation_var[64];
    char tessellation_menu[128];
    char distribution_var[64];
    char distribution_menu[128];
    char effect_var[64];
    char effect_menu[128];
    char continue_button[128];
} OptionsFrame;

/* Creates the frame (not placed) as a child of parent. Returns TCL_OK or TCL_ERROR. */
int options_frame_create(OptionsFrame *f, struct Controller *controller, const char *parent);

/* Registers the frame's Tcl commands (once per interpreter). */
void options_frame_register_commands(Tcl_Interp *interp, struct Controller *controller);

/* Shows the chosen file's name (basename, shortened to MAX_GUI_FILENAME_LENGTH characters), or the
 * "no file" text for an empty filepath. filepath is UTF-8. Returns TCL_OK or TCL_ERROR. */
int options_frame_configure_file_label(OptionsFrame *f, const char *filepath);

/* (Re)creates the distribution menu with the distributions offered for the tessellation (a TessellationType
 * index), nothing chosen. The quadtree gets no menu: its distribution is chosen at once. TCL_OK / TCL_ERROR. */
int options_frame_show_distribution_menu(OptionsFrame *f, int tessellation);

/* (Re)creates the effect menu with the effects offered for the tessellation, nothing chosen.
 * Returns TCL_OK or TCL_ERROR. */
int options_frame_show_effect_menu(OptionsFrame *f, int tessellation);

/* Shows the button that starts the generation. Returns TCL_OK or TCL_ERROR. */
int options_frame_show_continue_button(OptionsFrame *f);

#endif
