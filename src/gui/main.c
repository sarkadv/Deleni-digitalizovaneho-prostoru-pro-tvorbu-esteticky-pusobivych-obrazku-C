/*
 * The GUI program (Python: main.py).
 *
 *   stylize                  the GUI
 *   stylize --test-driver    the GUI driven by the GUI tests over stdin/stdout (see test_driver.h)
 *
 * The program uses paths relative to the working directory (logo.png, img_input/, img_output/,
 * points_output/), so it is started in the project directory.
 */
#include <stdio.h>
#include <string.h>
#include <tcl.h>
#include <tk.h>

#include "controller.h"
#include "test_driver.h"

static int fail(Tcl_Interp *interp) {
    fprintf(stderr, "stylize: %s\n", Tcl_GetStringResult(interp));
    return 1;
}

int main(int argc, char **argv) {
    int test_driver = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--test-driver") == 0) {
            test_driver = 1;
        } else {
            fprintf(stderr, "usage: %s [--test-driver]\n", argv[0]);
            return 2;
        }
    }

    Tcl_FindExecutable(argv[0]);
    Tcl_Interp *interp = Tcl_CreateInterp();
    if (Tcl_Init(interp) != TCL_OK || Tk_Init(interp) != TCL_OK)
        return fail(interp);

    static Controller controller;
    if (controller_init(&controller, interp) != TCL_OK)
        return fail(interp);
    if (test_driver && test_driver_start(interp) != TCL_OK)
        return fail(interp);

    Tk_MainLoop();      /* until the main window is closed */

    controller_free(&controller);
    Tcl_DeleteInterp(interp);
    return 0;
}
