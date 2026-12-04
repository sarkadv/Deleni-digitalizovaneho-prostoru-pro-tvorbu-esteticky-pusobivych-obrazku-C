/*
 * Test mode of the GUI (stylize --test-driver), used by the GUI tests (tests/ui/drivers.py, CAppDriver).
 *
 * While the Tk event loop runs, requests are read from stdin and replies written to stdout; nothing
 * else is written to stdout. All text is UTF-8.
 *
 *   request:  "<n>\n" followed by n bytes: a Tcl script
 *   reply:    "ok <n>\n" followed by n bytes: the script's result
 *             "error <n>\n" followed by n bytes: the error message
 *
 * The script is evaluated at global level in the GUI's interpreter, inside the event loop (like a Tk
 * event handler). End of input closes the program.
 */
#ifndef STYLIZE_GUI_TEST_DRIVER_H
#define STYLIZE_GUI_TEST_DRIVER_H

#include <tcl.h>

/* Starts serving requests from stdin in the interpreter's event loop. Returns TCL_OK or TCL_ERROR. */
int test_driver_start(Tcl_Interp *interp);

#endif
