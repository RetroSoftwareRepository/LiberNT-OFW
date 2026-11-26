#include "arc.h"
#include "arc_device.h"
#include "ofw.h"
#include "usb.h"
#include "runtime.h"

static ofw_ihandle_t s_in;
static ofw_ihandle_t s_out;

/* Simple line buffer for OF console fallback */
static char s_linebuf[256];
static int s_line_len = 0;
static int s_line_pos = 0;

void arc_console_init(void) {
    s_in = ofw_stdin();
    s_out = ofw_stdout();
}

static int ofw_try_getchar(void) {
    if (!s_in) return -1;
    unsigned char ch;
    int r = ofw_read(s_in, &ch, 1);
    if (r == 1) return ch;
    return -1;
}

int arc_console_getchar(void) {
    /* Prefer USB HID keyboard if present */
    int ch = usb_hid_getchar();
    if (ch >= 0) return ch;
    return ofw_try_getchar();
}

int arc_console_status(void) {
    if (usb_hid_read_status() == 0) return 1;
    /* OF read is blocking-ish; we can try a non-blocking read by polling.
     * Many OF implementations return 0 when no char. */
    unsigned char ch;
    int r = ofw_read(s_in, &ch, 1);
    if (r == 1) {
        /* push back into line buffer */
        if (s_line_len < (int)sizeof(s_linebuf) - 1) {
            s_linebuf[s_line_len++] = (char)ch;
        }
        return 1;
    }
    return s_line_len > s_line_pos;
}

ARC_STATUS arc_console_read(uint32_t fileId, void *buf, uint32_t len, uint32_t *count) {
    (void)fileId;
    if (!buf || !count) return ArcBadArguments;
    uint8_t *out = buf;
    uint32_t n = 0;

    /* Drain pushed-back chars first */
    while (n < len && s_line_pos < s_line_len) {
        out[n++] = (uint8_t)s_linebuf[s_line_pos++];
        if (s_line_pos >= s_line_len) { s_line_pos = s_line_len = 0; }
    }

    while (n < len) {
        int ch = arc_console_getchar();
        if (ch < 0) {
            usb_poll();
            /* if we already got some chars, return them; else keep polling */
            if (n > 0) break;
            continue;
        }
        /* Normalize CR/LF */
        if (ch == '\r') ch = '\n';
        out[n++] = (uint8_t)ch;
        /* For console reads, NT often expects line-oriented behavior; return on newline */
        if (ch == '\n') break;
    }
    *count = n;
    return ArcSuccess;
}

ARC_STATUS arc_console_write(uint32_t fileId, const void *buf, uint32_t len, uint32_t *count) {
    (void)fileId;
    if (!buf || !count) return ArcBadArguments;
    const uint8_t *p = buf;
    for (uint32_t i = 0; i < len; i++) {
        char c = (char)p[i];
        if (c == '\n') {
            char cr = '\r';
            if (s_out) ofw_write(s_out, &cr, 1);
        }
        if (s_out) ofw_write(s_out, &c, 1);
    }
    *count = len;
    return ArcSuccess;
}
