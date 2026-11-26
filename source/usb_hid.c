#include "usb.h"
#include "runtime.h"

#define MAX_HID 8
static usb_hid_dev_t g_hid[MAX_HID];
static int g_hid_count = 0;

/* Simple key queue */
#define KEYQ_SIZE 64
static volatile uint16_t g_keyq[KEYQ_SIZE];
static volatile int g_keyq_head = 0, g_keyq_tail = 0;

static void keyq_push(uint16_t c) {
    int next = (g_keyq_head + 1) % KEYQ_SIZE;
    if (next == g_keyq_tail) return;
    g_keyq[g_keyq_head] = c;
    g_keyq_head = next;
}

int usb_hid_getchar(void) {
    if (g_keyq_tail == g_keyq_head) return -1;
    int c = g_keyq[g_keyq_tail];
    g_keyq_tail = (g_keyq_tail + 1) % KEYQ_SIZE;
    return c;
}

int usb_hid_read_status(void) {
    usb_poll();
    return (g_keyq_tail != g_keyq_head) ? 0 : -1;
}

/* HID boot keyboard report: 8 bytes: mod, reserved, key[6] */
static const char hid_map[128] = {
    [0x04]='a',[0x05]='b',[0x06]='c',[0x07]='d',[0x08]='e',[0x09]='f',[0x0a]='g',
    [0x0b]='h',[0x0c]='i',[0x0d]='j',[0x0e]='k',[0x0f]='l',[0x10]='m',[0x11]='n',
    [0x12]='o',[0x13]='p',[0x14]='q',[0x15]='r',[0x16]='s',[0x17]='t',[0x18]='u',
    [0x19]='v',[0x1a]='w',[0x1b]='x',[0x1c]='y',[0x1d]='z',
    [0x1e]='1',[0x1f]='2',[0x20]='3',[0x21]='4',[0x22]='5',[0x23]='6',[0x24]='7',[0x25]='8',[0x26]='9',[0x27]='0',
    [0x28]='\n',[0x29]=27,[0x2a]='\b',[0x2b]='\t',[0x2c]=' ',
    [0x2d]='-',[0x2e]='=',[0x2f]='[',[0x30]=']',[0x31]='\\',[0x33]=';',[0x34]='\'',[0x35]='`',[0x36]=',',[0x37]='.',[0x38]='/'
};
static const char hid_shift[128] = {
    [0x04]='A',[0x05]='B',[0x06]='C',[0x07]='D',[0x08]='E',[0x09]='F',[0x0a]='G',
    [0x0b]='H',[0x0c]='I',[0x0d]='J',[0x0e]='K',[0x0f]='L',[0x10]='M',[0x11]='N',
    [0x12]='O',[0x13]='P',[0x14]='Q',[0x15]='R',[0x16]='S',[0x17]='T',[0x18]='U',
    [0x19]='V',[0x1a]='W',[0x1b]='X',[0x1c]='Y',[0x1d]='Z',
    [0x1e]='!',[0x1f]='@',[0x20]='#',[0x21]='$',[0x22]='%',[0x23]='^',[0x24]='&',[0x25]='*',[0x26]='(',[0x27]=')',
    [0x2d]='_',[0x2e]='+',[0x2f]='{',[0x30]='}',[0x31]='|',[0x33]=':',[0x34]='"',[0x35]='~',[0x36]='<',[0x37]='>',[0x38]='?'
};

static void kbd_handle_report(usb_hid_dev_t *hid, uint8_t *rep, uint16_t len) {
    if (len < 8) return;
    uint8_t mod = rep[0];
    int shift = (mod & 0x22) != 0; /* LSHIFT or RSHIFT */
    for (int i = 2; i < 8; i++) {
        uint8_t kc = rep[i];
        if (kc < 4 || kc >= 128) continue;
        /* Check if key was already pressed in last report */
        int was = 0;
        if (hid->has_last) {
            for (int j = 2; j < 8; j++) if (hid->last_report[j] == kc) { was = 1; break; }
        }
        if (was) continue;
        char c = shift ? hid_shift[kc] : hid_map[kc];
        if (!c) c = hid_map[kc];
        if (c) keyq_push((uint8_t)c);
    }
    memcpy(hid->last_report, rep, 8);
    hid->has_last = 1;
}

static void mouse_handle_report(usb_hid_dev_t *hid, uint8_t *rep, uint16_t len) {
    /* Mouse report is consumed; ARC console has no mouse cursor, but we
     * keep the plumbing so HID mouse devices are recognized and polled. */
    (void)hid; (void)rep; (void)len;
}

int usb_hid_probe(usb_device_t *dev, usb_interface_desc_t *iface, usb_endpoint_desc_t *ep) {
    if (g_hid_count >= MAX_HID) return -1;
    if (iface->bInterfaceClass != USB_CLASS_HID) return -1;
    if (iface->bInterfaceSubClass != USB_HID_SUBCLASS_BOOT) return -1;
    if (iface->bInterfaceProtocol != USB_HID_PROTO_KEYBOARD &&
        iface->bInterfaceProtocol != USB_HID_PROTO_MOUSE) return -1;
    if (!ep || (ep->bmAttributes & 3) != USB_EP_TYPE_INTR) return -1;
    if (!(ep->bEndpointAddress & USB_EP_DIR_IN)) return -1;

    usb_hid_dev_t *hid = &g_hid[g_hid_count++];
    memset(hid, 0, sizeof(*hid));
    hid->dev = dev;
    hid->ep = ep->bEndpointAddress;
    hid->interval = ep->bInterval ? ep->bInterval : 10;
    hid->max_packet = ep->wMaxPacketSize;
    hid->proto = iface->bInterfaceProtocol;

    /* Set boot protocol and idle */
    usb_set_protocol(dev, iface->bInterfaceNumber, 0); /* 0 = boot protocol */
    usb_set_idle(dev, iface->bInterfaceNumber, 0);

    kprintf("USB HID: %s on addr %u ep 0x%02x\n",
            hid->proto == USB_HID_PROTO_KEYBOARD ? "keyboard" : "mouse",
            dev->address, hid->ep);
    return 0;
}

void usb_hid_poll(void) {
    uint8_t rep[8];
    for (int i = 0; i < g_hid_count; i++) {
        usb_hid_dev_t *hid = &g_hid[i];
        if (!hid->dev || !hid->dev->present) continue;
        uint16_t actual = 0;
        memset(rep, 0, sizeof(rep));
        int r = hid->dev->hcd->ops->interrupt_in(hid->dev, hid->ep, rep, 8, &actual);
        if (r != 0 || actual == 0) continue;
        if (hid->proto == USB_HID_PROTO_KEYBOARD) kbd_handle_report(hid, rep, actual);
        else mouse_handle_report(hid, rep, actual);
    }
}
