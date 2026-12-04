#include "test_driver.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static Tcl_Interp *driver_interp;
static Tcl_Channel input;
static Tcl_Encoding utf8;

/* the request being read: its length (-1 = the header line is not read yet) and the bytes read so far */
static long request_length = -1;
static char *request_data;
static long request_read;

/* A request is being evaluated. A script may run a nested event loop (`update`), in which the stdin
 * handler can be called again - also without new input, as a late notification. It must not start
 * another request then; the driver sends the next request only after the reply anyway. */
static int serving;

static void write_all(const char *data, size_t length) {
    while (length > 0) {
        ssize_t written = write(STDOUT_FILENO, data, length);
        if (written < 0) {
            if (errno == EINTR)
                continue;
            Tcl_Exit(1);    /* the test driver is gone */
        }
        data += written;
        length -= (size_t) written;
    }
}

static void reply(const char *status, Tcl_Obj *text) {
    int length;
    const char *s = Tcl_GetStringFromObj(text, &length);
    Tcl_DString external;
    Tcl_UtfToExternalDString(utf8, s, length, &external);    /* Tcl's internal form -> standard UTF-8 */
    Tcl_Obj *header = Tcl_ObjPrintf("%s %d\n", status, Tcl_DStringLength(&external));
    Tcl_IncrRefCount(header);
    int header_length;
    const char *h = Tcl_GetStringFromObj(header, &header_length);
    write_all(h, (size_t) header_length);
    write_all(Tcl_DStringValue(&external), (size_t) Tcl_DStringLength(&external));
    Tcl_DecrRefCount(header);
    Tcl_DStringFree(&external);
}

/* Evaluates a complete request and writes the reply. */
static void evaluate(const char *data, long length) {
    Tcl_DString script;
    Tcl_ExternalToUtfDString(utf8, data, (int) length, &script);

    Tcl_Interp *interp = driver_interp;
    Tcl_Preserve(interp);
    serving = 1;
    int rc = Tcl_EvalEx(interp, Tcl_DStringValue(&script), Tcl_DStringLength(&script), TCL_EVAL_GLOBAL);
    serving = 0;
    Tcl_DStringFree(&script);
    Tcl_Obj *result = Tcl_GetObjResult(interp);
    Tcl_IncrRefCount(result);
    reply(rc == TCL_OK ? "ok" : "error", result);
    Tcl_DecrRefCount(result);
    Tcl_ResetResult(interp);
    Tcl_Release(interp);
}

/* End of input (or a read error) closes the program. */
static void stop_at_end_of_input(void) {
    if (Tcl_Eof(input) || !Tcl_InputBlocked(input))
        Tcl_Exit(0);
}

/* stdin is readable: reads what is available (non-blocking) and serves every complete request. */
static void serve_requests(ClientData client_data, int mask) {
    (void) client_data;
    (void) mask;
    if (serving)
        return;

    for (;;) {
        if (request_length < 0) {
            Tcl_Obj *line = Tcl_NewObj();
            Tcl_IncrRefCount(line);
            int got = Tcl_GetsObj(input, line);
            if (got < 0) {
                Tcl_DecrRefCount(line);
                stop_at_end_of_input();
                return;     /* no complete header line yet */
            }
            char *end;
            long length = strtol(Tcl_GetString(line), &end, 10);
            int valid = got > 0 && *end == '\0' && length >= 0 && length < 0x7fffffff;
            Tcl_DecrRefCount(line);
            if (!valid)
                Tcl_Exit(2);    /* not the protocol: stop rather than guess */
            request_data = malloc((size_t) length + 1);
            if (request_data == NULL)
                Tcl_Exit(3);
            request_length = length;
            request_read = 0;
        }

        if (request_read < request_length) {
            int got = Tcl_Read(input, request_data + request_read, (int) (request_length - request_read));
            if (got < 0)
                Tcl_Exit(0);
            request_read += got;
            if (request_read < request_length) {
                stop_at_end_of_input();
                return;     /* the rest has not arrived yet */
            }
        }

        char *data = request_data;
        long length = request_length;
        request_data = NULL;
        request_length = -1;
        evaluate(data, length);
        free(data);
    }
}

int test_driver_start(Tcl_Interp *interp) {
    driver_interp = interp;
    utf8 = Tcl_GetEncoding(interp, "utf-8");
    input = Tcl_GetStdChannel(TCL_STDIN);
    if (utf8 == NULL || input == NULL) {
        Tcl_SetObjResult(interp, Tcl_NewStringObj("test driver: no stdin or no utf-8 encoding", -1));
        return TCL_ERROR;
    }
    if (Tcl_SetChannelOption(interp, input, "-translation", "binary") != TCL_OK
        || Tcl_SetChannelOption(interp, input, "-blocking", "0") != TCL_OK)
        return TCL_ERROR;
    Tcl_CreateChannelHandler(input, TCL_READABLE, serve_requests, NULL);
    return TCL_OK;
}
