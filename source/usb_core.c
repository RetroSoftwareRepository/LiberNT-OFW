#include "usb.h"
#include "ofw.h"
#include "runtime.h"

static usb_device_t g_devs[USB_MAX_DEVICES];
static usb_hcd_t g_hcds[4];
static int g_hcd_count = 0;
static int g_dev_count = 0;
static uint8_t g_next_addr = 1;

int usb_control_transfer(usb_device_t *dev, usb_setup_packet_t *setup, void *data, uint16_t len) {
    if (!dev || !dev->hcd || !dev->hcd->ops || !dev->hcd->ops->control) return -1;
    return dev->hcd->ops->control(dev, setup, data, len);
}

int usb_set_configuration(usb_device_t *dev, uint8_t config) {
    usb_setup_packet_t s = { 0x00, USB_REQ_SET_CONFIGURATION, config, 0, 0 };
    return usb_control_transfer(dev, &s, NULL, 0);
}

int usb_set_protocol(usb_device_t *dev, uint8_t iface, uint8_t proto) {
    usb_setup_packet_t s = { 0x21, 0x0B /* SET_PROTOCOL */, proto, iface, 0 };
    return usb_control_transfer(dev, &s, NULL, 0);
}

int usb_set_idle(usb_device_t *dev, uint8_t iface, uint8_t duration) {
    usb_setup_packet_t s = { 0x21, 0x0A /* SET_IDLE */, (uint16_t)(duration << 8), iface, 0 };
    return usb_control_transfer(dev, &s, NULL, 0);
}

static int usb_get_descriptor(usb_device_t *dev, uint8_t type, uint8_t idx, void *buf, uint16_t len) {
    usb_setup_packet_t s = { 0x80, USB_REQ_GET_DESCRIPTOR, (uint16_t)((type << 8) | idx), 0, len };
    return usb_control_transfer(dev, &s, buf, len);
}

static int usb_set_address(usb_device_t *dev, uint8_t addr) {
    usb_setup_packet_t s = { 0x00, USB_REQ_SET_ADDRESS, addr, 0, 0 };
    int r = usb_control_transfer(dev, &s, NULL, 0);
    if (r == 0) dev->address = addr;
    return r;
}

static void enumerate_device(usb_hcd_t *hcd, uint8_t speed) {
    if (g_dev_count >= USB_MAX_DEVICES) return;
    usb_device_t *dev = &g_devs[g_dev_count];
    memset(dev, 0, sizeof(*dev));
    dev->hcd = hcd;
    dev->address = 0;
    dev->speed = speed;
    dev->max_packet0 = 8;
    dev->present = 1;

    usb_device_desc_t dd;
    memset(&dd, 0, sizeof(dd));
    if (usb_get_descriptor(dev, USB_DESC_DEVICE, 0, &dd, 8) != 0) {
        return;
    }
    dev->max_packet0 = dd.bMaxPacketSize0 ? dd.bMaxPacketSize0 : 8;

    uint8_t addr = g_next_addr++;
    if (usb_set_address(dev, addr) != 0) return;
    /* OF/ms delay - simple busy wait via milliseconds */
    uint32_t t = ofw_milliseconds(); while (ofw_milliseconds() - t < 5) {}

    memset(&dd, 0, sizeof(dd));
    if (usb_get_descriptor(dev, USB_DESC_DEVICE, 0, &dd, sizeof(dd)) != 0) return;
    dev->vendor = dd.idVendor;
    dev->product = dd.idProduct;
    dev->class = dd.bDeviceClass;

    uint8_t cfgbuf[256];
    memset(cfgbuf, 0, sizeof(cfgbuf));
    if (usb_get_descriptor(dev, USB_DESC_CONFIG, 0, cfgbuf, sizeof(cfgbuf)) != 0) return;
    usb_config_desc_t *cfg = (usb_config_desc_t *)cfgbuf;
    dev->config_value = cfg->bConfigurationValue;
    usb_set_configuration(dev, cfg->bConfigurationValue);

    /* Parse interfaces/endpoints */
    uint8_t *p = cfgbuf;
    uint8_t *end = cfgbuf + cfg->wTotalLength;
    usb_interface_desc_t *cur_iface = NULL;
    while (p + 2 <= end) {
        uint8_t len = p[0];
        uint8_t type = p[1];
        if (len == 0) break;
        if (type == USB_DESC_INTERFACE && len >= sizeof(usb_interface_desc_t)) {
            cur_iface = (usb_interface_desc_t *)p;
        } else if (type == USB_DESC_ENDPOINT && len >= sizeof(usb_endpoint_desc_t) && cur_iface) {
            usb_endpoint_desc_t *ep = (usb_endpoint_desc_t *)p;
            if (cur_iface->bInterfaceClass == USB_CLASS_HID) {
                usb_hid_probe(dev, cur_iface, ep);
            }
        }
        p += len;
        if (p > end) break;
    }

    g_dev_count++;
    kprintf("USB: device %04x:%04x addr=%u class=%02x\n", dev->vendor, dev->product, dev->address, dev->class);
}

static void ohci_scan_ports(usb_hcd_t *hcd);

int usb_init(void) {
    g_hcd_count = 0;
    g_dev_count = 0;
    g_next_addr = 1;

    /* Find OHCI controllers via OF device tree. Look for compatible "ohci". */
    /* Simple approach: scan common PCI paths. */
    ofw_phandle_t dev = ofw_finddevice("/");
    (void)dev;
    /* Probe via OF: iterate children of /pci and look for class-code 0x0c0310 */
    /* For simplicity, try to find by name/compatible */
    const char *paths[] = { "/pci/usb", "/pci@f2000000/usb@1b", "/pci@f0000000/usb", "/ht@0,f2000000/pci@1/usb@1b", NULL };
    for (int i = 0; paths[i]; i++) {
        ofw_phandle_t ph = ofw_finddevice(paths[i]);
        if (!ph) continue;
        char compat[64] = {0};
        ofw_getprop(ph, "compatible", compat, sizeof(compat) - 1);
        /* Accept if ohci-like or just try */
        uint32_t reg[4] = {0};
        if (ofw_getprop(ph, "assigned-addresses", reg, sizeof(reg)) <= 0) {
            ofw_getprop(ph, "reg", reg, sizeof(reg));
        }
        /* Try to map - on OF client, MMIO may already be mapped */
        volatile void *regs = (volatile void *)(uintptr_t)reg[2];
        if (!regs) regs = (volatile void *)(uintptr_t)reg[0];
        if (regs) {
            usb_ohci_register(regs, 0x1000);
        }
    }

    /* Fallback: ask OF to locate any "usb" device */
    if (g_hcd_count == 0) {
        ofw_phandle_t ph = ofw_finddevice("/pci");
        (void)ph;
        kprintf("USB: no OHCI controllers found via fixed paths; USB input unavailable\n");
    }

    for (int i = 0; i < g_hcd_count; i++) {
        if (g_hcds[i].ops && g_hcds[i].ops->init) g_hcds[i].ops->init(&g_hcds[i]);
        ohci_scan_ports(&g_hcds[i]);
    }
    return g_hcd_count;
}

static void ohci_scan_ports(usb_hcd_t *hcd) {
    /* OHCI root hub ports: read RhPortStatus registers. Generic OHCI layout. */
    if (!hcd || !hcd->regs) return;
    volatile uint32_t *r = (volatile uint32_t *)hcd->regs;
    uint32_t rhA = mmio_read32_le((volatile void *)&r[0x12]); /* HcRhDescriptorA at 0x48 */
    int ports = rhA & 0xff;
    if (ports > 15) ports = 15;
    for (int p = 0; p < ports; p++) {
        volatile void *portreg = (volatile void *)&r[0x15 + p]; /* HcRhPortStatus[1] at 0x54 */
        uint32_t ps = mmio_read32_le(portreg);
        if (!(ps & 1)) continue; /* not connected */
        /* Reset port */
        mmio_write32_le(portreg, 0x10); /* SetPortReset */
        uint32_t t = ofw_milliseconds(); while (ofw_milliseconds() - t < 50) {}
        ps = mmio_read32_le(portreg);
        int speed = (ps & 0x200) ? USB_SPEED_LOW : USB_SPEED_FULL;
        enumerate_device(hcd, (uint8_t)speed);
    }
}

void usb_poll(void) {
    for (int i = 0; i < g_hcd_count; i++) {
        if (g_hcds[i].ops && g_hcds[i].ops->poll) g_hcds[i].ops->poll(&g_hcds[i]);
    }
    usb_hid_poll();
}

int usb_ohci_register(volatile void *regs, uint32_t regs_size) {
    if (g_hcd_count >= (int)ARRAY_SIZE(g_hcds)) return -1;
    usb_hcd_t *hcd = &g_hcds[g_hcd_count];
    memset(hcd, 0, sizeof(*hcd));
    hcd->ops = &usb_ohci_ops;
    hcd->regs = regs;
    hcd->regs_size = regs_size;
    hcd->index = g_hcd_count;
    kprintf("USB: registered OHCI at %p\n", regs);
    g_hcd_count++;
    return 0;
}
