/*
 * Frame showing the progress of the generation (Python: gui/generating_frame.py, class GeneratingFrame).
 */
#ifndef STYLIZE_GUI_GENERATING_FRAME_H
#define STYLIZE_GUI_GENERATING_FRAME_H

#include <tcl.h>

struct Controller;

typedef struct GeneratingFrame {
    struct Controller *controller;
    char path[96];
    char logo[64];
    char points_label[128];
    char image_label[128];
    char continue_button[128];
} GeneratingFrame;

int generating_frame_create(GeneratingFrame *f, struct Controller *controller, const char *parent);
void generating_frame_register_commands(Tcl_Interp *interp, struct Controller *controller);

int generating_frame_set_points_file(GeneratingFrame *f, const char *filepath);
int generating_frame_set_points_generated(GeneratingFrame *f);
int generating_frame_set_image_generated(GeneratingFrame *f);
int generating_frame_show_continue_button(GeneratingFrame *f);

#endif
