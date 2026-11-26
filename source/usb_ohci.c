#include "usb.h"
#include "ofw.h"
#include "runtime.h"

/* Minimal OHCI (USB 1.1) host controller driver - polling, boot HID focused.
 * OHCI registers are little-endian. */

#define OHCI_REVISION        0x00
#define OHCI_CONTROL         0x04
#define OHCI_CMD_STATUS      0x08
#define OHCI_INTR_STATUS     0x0C
#define OHCI_INTR_ENABLE     0x10
#define OHCI_INTR_DISABLE    0x14
#define OHCI_HCCA            0x18
#define OHCI_PERIOD_CURRENT  0x1C
#define OHCI_CTRL_HEAD_ED    0x20
#define OHCI_CTRL_CURRENT_ED 0x24
#define OHCI_BULK_HEAD_ED    0x28
#define OHCI_BULK_CURRENT_ED 0x2C
#define OHCI_DONE_HEAD       0x30
#define OHCI_FM_INTERVAL     0x34
#define OHCI_FM_REMAINING    0x38
#define OHCI_FM_NUMBER       0x3C
#define OHCI_PERIODIC_START  0x40
#define OHCI_LS_THRESHOLD    0x44
#define OHCI_RH_DESCRIPTORA  0x48
#define OHCI_RH_STATUS       0x4C
#define OHCI_RH_PORT_STATUS  0x54

/* HcControl bits */
#define OHCI_CTRL_CBSR  (3<<0)
#define OHCI_CTRL_PLE   (1<<2)
#define OHCI_CTRL_CLE   (1<<4)
#define OHCI_CTRL_BLE   (1<<5)
#define OHCI_CTRL_HCFS  (3<<6)
#define OHCI_USB_OPER   (2<<6)
#define OHCI_USB_RESET  (0<<6)

/* HcCommandStatus */
#define OHCI_HCR        (1<<0)
#define OHCI_CLF        (1<<1)
#define OHCI_BLF        (1<<2)

/* ED/TD flags */
#define TD_CC_SHIFT  28
#define TD_CC_MASK   0xF
#define TD_EC_SHIFT  26
#define TD_T_SHIFT   24
#define TD_DI_SHIFT  21
#define TD_DP_SHIFT  19
#define TD_R         (1<<18)

#define DP_SETUP 0
#define DP_OUT   1
#define DP_IN    2

typedef struct {
    volatile uint32_t flags;
    volatile uint32_t cbp;
    volatile uint32_t next;
    volatile uint32_t be;
} __attribute__((aligned(16))) ohci_td_t;

typedef struct {
    volatile uint32_t flags;
    volatile uint32_t tailp;
    volatile uint32_t headp;
    volatile uint32_t next;
} __attribute__((aligned(16))) ohci_ed_t;

typedef struct {
    uint32_t intr_table[32];
    uint16_t frame_no;
    uint16_t pad;
    uint32_t done_head;
    uint8_t  reserved[116];
} __attribute__((aligned(256))) ohci_hcca_t;

typedef struct {
    ohci_hcca_t hcca;
    ohci_ed_t ctrl_ed;
    ohci_ed_t intr_ed;
    ohci_td_t tds[32];
    uint8_t td_used[32];
    uint8_t intr_buf[256];
    uint32_t intr_last_frame;
} ohci_priv_t;

static ohci_priv_t g_ohci[4];

static inline uint32_t rd32(usb_hcd_t *hcd, uint32_t off) {
    return mmio_read32_le((volatile uint8_t *)hcd->regs + off);
}
static inline void wr32(usb_hcd_t *hcd, uint32_t off, uint32_t v) {
    mmio_write32_le((volatile uint8_t *)hcd->regs + off, v);
}

static ohci_priv_t *P(usb_hcd_t *hcd) { return (ohci_priv_t *)hcd->priv; }

static void ohci_reset(usb_hcd_t *hcd) {
    /* Save FM interval, reset, restore */
    uint32_t fm = rd32(hcd, OHCI_FM_INTERVAL);
    wr32(hcd, OHCI_CONTROL, OHCI_USB_RESET);
    uint32_t t = ofw_milliseconds(); while (ofw_milliseconds() - t < 10) {}
    wr32(hcd, OHCI_CMD_STATUS, OHCI_HCR);
    t = ofw_milliseconds();
    while ((rd32(hcd, OHCI_CMD_STATUS) & OHCI_HCR) && ofw_milliseconds() - t < 100) {}
    wr32(hcd, OHCI_FM_INTERVAL, fm);
    wr32(hcd, OHCI_PERIODIC_START, (fm & 0x3fff) * 9 / 10);
}

static int ohci_init(usb_hcd_t *hcd) {
    if (hcd->index >= 4) return -1;
    ohci_priv_t *p = &g_ohci[hcd->index];
    memset(p, 0, sizeof(*p));
    hcd->priv = p;

    ohci_reset(hcd);

    /* Set up control ED (empty) */
    p->ctrl_ed.flags = 0;
    p->ctrl_ed.tailp = 0;
    p->ctrl_ed.headp = 0;
    p->ctrl_ed.next = 0;

    /* Set up interrupt ED for periodic polling */
    p->intr_ed.flags = 0;
    p->intr_ed.tailp = 0;
    p->intr_ed.headp = 0;
    p->intr_ed.next = 0;
    for (int i = 0; i < 32; i++) p->hcca.intr_table[i] = (uint32_t)(uintptr_t)&p->intr_ed;

    wr32(hcd, OHCI_HCCA, (uint32_t)(uintptr_t)&p->hcca);
    wr32(hcd, OHCI_CTRL_HEAD_ED, (uint32_t)(uintptr_t)&p->ctrl_ed);
    wr32(hcd, OHCI_BULK_HEAD_ED, 0);
    wr32(hcd, OHCI_CTRL_CURRENT_ED, 0);
    wr32(hcd, OHCI_BULK_CURRENT_ED, 0);
    wr32(hcd, OHCI_INTR_STATUS, 0xFFFFFFFF);
    wr32(hcd, OHCI_INTR_ENABLE, 0x80000000 | 0x2 | 0x4 | 0x8 | 0x40); /* MIE,WDH,RHSC,UE,RD */

    uint32_t ctrl = rd32(hcd, OHCI_CONTROL);
    ctrl &= ~(OHCI_CTRL_HCFS | OHCI_CTRL_CBSR);
    ctrl |= OHCI_USB_OPER | OHCI_CTRL_CLE | OHCI_CTRL_PLE | (0<<0);
    wr32(hcd, OHCI_CONTROL, ctrl);

    /* Power on root hub ports */
    wr32(hcd, OHCI_RH_STATUS, 0x00010000); /* SetGlobalPower */
    uint32_t t = ofw_milliseconds(); while (ofw_milliseconds() - t < 100) {}

    kprintf("OHCI: initialized, revision %x\n", rd32(hcd, OHCI_REVISION) & 0xff);
    return 0;
}

static ohci_td_t *alloc_td(ohci_priv_t *p) {
    for (int i = 0; i < 32; i++) {
        if (!p->td_used[i]) { p->td_used[i] = 1; memset((void *)&p->tds[i], 0, sizeof(ohci_td_t)); return &p->tds[i]; }
    }
    return NULL;
}
static void free_td(ohci_priv_t *p, ohci_td_t *td) {
    int idx = (int)(td - p->tds);
    if (idx >= 0 && idx < 32) p->td_used[idx] = 0;
}

static int wait_td(usb_hcd_t *hcd, ohci_td_t *td, int timeout_ms) {
    uint32_t t = ofw_milliseconds();
    while (ofw_milliseconds() - t < (uint32_t)timeout_ms) {
        uint32_t cc = (td->flags >> TD_CC_SHIFT) & TD_CC_MASK;
        if (cc != 0xF) return cc == 0 ? 0 : -1;
        usb_poll();
    }
    return -1;
}

static int ohci_control(usb_device_t *dev, usb_setup_packet_t *setup, void *data, uint16_t len) {
    usb_hcd_t *hcd = dev->hcd;
    ohci_priv_t *p = P(hcd);
    if (!p) return -1;

    ohci_td_t *setup_td = alloc_td(p);
    ohci_td_t *data_td = NULL;
    ohci_td_t *status_td = alloc_td(p);
    if (!setup_td || !status_td) { if(setup_td) free_td(p,setup_td); if(status_td) free_td(p,status_td); return -1; }

    uint8_t setup_buf[8] __attribute__((aligned(16)));
    memcpy(setup_buf, setup, 8);

    setup_td->flags = (DP_SETUP << TD_DP_SHIFT) | (14 << TD_DI_SHIFT) /* no intr */ | (0xF << TD_CC_SHIFT);
    setup_td->cbp = (uint32_t)(uintptr_t)setup_buf;
    setup_td->be = (uint32_t)(uintptr_t)(setup_buf + 7);

    ohci_td_t *prev = setup_td;
    if (len > 0 && data) {
        data_td = alloc_td(p);
        if (!data_td) { free_td(p,setup_td); free_td(p,status_td); return -1; }
        int dir_in = (setup->bmRequestType & 0x80) != 0;
        data_td->flags = ((dir_in ? DP_IN : DP_OUT) << TD_DP_SHIFT) | (14 << TD_DI_SHIFT) | (1 << 18) | (0xF << TD_CC_SHIFT);
        data_td->cbp = (uint32_t)(uintptr_t)data;
        data_td->be = (uint32_t)(uintptr_t)((uint8_t *)data + len - 1);
        prev->next = (uint32_t)(uintptr_t)data_td;
        prev = data_td;
    }

    int status_in = (len == 0) || ((setup->bmRequestType & 0x80) == 0);
    status_td->flags = ((status_in ? DP_IN : DP_OUT) << TD_DP_SHIFT) | (0 << TD_DI_SHIFT) /* intr on completion? no */ | (0xF << TD_CC_SHIFT);
    status_td->cbp = 0;
    status_td->be = 0;
    prev->next = (uint32_t)(uintptr_t)status_td;
    status_td->next = 0;

    /* Program ED */
    uint32_t maxpkt = dev->max_packet0 ? dev->max_packet0 : 8;
    p->ctrl_ed.flags = (dev->address & 0x7f) | ((0 & 0xf) << 7) | ((maxpkt & 0x7ff) << 16);
    p->ctrl_ed.tailp = (uint32_t)(uintptr_t)status_td + sizeof(ohci_td_t); /* fake tail after status */
    p->ctrl_ed.headp = (uint32_t)(uintptr_t)setup_td;
    p->ctrl_ed.next = 0;
    wr32(hcd, OHCI_CTRL_HEAD_ED, (uint32_t)(uintptr_t)&p->ctrl_ed);
    wr32(hcd, OHCI_CMD_STATUS, rd32(hcd, OHCI_CMD_STATUS) | OHCI_CLF);
    wr32(hcd, OHCI_CONTROL, rd32(hcd, OHCI_CONTROL) | OHCI_CTRL_CLE);

    int r = wait_td(hcd, status_td, 500);

    /* Disable control list and clear ED */
    p->ctrl_ed.headp = p->ctrl_ed.tailp;
    wr32(hcd, OHCI_CMD_STATUS, rd32(hcd, OHCI_CMD_STATUS) & ~OHCI_CLF);

    free_td(p, setup_td);
    if (data_td) free_td(p, data_td);
    free_td(p, status_td);
    return r;
}

/* Interrupt IN: very simple - schedule one TD on intr ED and poll it. */
static int ohci_interrupt_in(usb_device_t *dev, uint8_t ep, void *data, uint16_t len, uint16_t *actual) {
    usb_hcd_t *hcd = dev->hcd;
    ohci_priv_t *p = P(hcd);
    if (!p || !data || len == 0) return -1;
    if (actual) *actual = 0;

    /* Reuse a single TD for polling to keep it simple. */
    static ohci_td_t intr_td[4] __attribute__((aligned(16)));
    static uint8_t intr_bufs[4][8] __attribute__((aligned(16)));
    int idx = hcd->index & 3;
    ohci_td_t *td = &intr_td[idx];
    uint8_t *buf = intr_bufs[idx];
    memset(buf, 0, 8);

    /* If TD not active, schedule it */
    uint32_t cc = (td->flags >> TD_CC_SHIFT) & TD_CC_MASK;
    if (cc == 0xF || td->cbp == 0) {
        td->flags = (DP_IN << TD_DP_SHIFT) | (14 << TD_DI_SHIFT) | (1 << 18) | (0xF << TD_CC_SHIFT);
        td->cbp = (uint32_t)(uintptr_t)buf;
        td->be = (uint32_t)(uintptr_t)(buf + (len > 8 ? 7 : len - 1));
        td->next = 0;

        uint32_t maxpkt = dev->max_packet0 ? dev->max_packet0 : 8;
        p->intr_ed.flags = (dev->address & 0x7f) | (((ep & 0xf) << 7)) | ((maxpkt & 0x7ff) << 16);
        p->intr_ed.headp = (uint32_t)(uintptr_t)td;
        p->intr_ed.tailp = (uint32_t)(uintptr_t)td + sizeof(ohci_td_t);
        p->intr_ed.next = 0;
        for (int i = 0; i < 32; i++) p->hcca.intr_table[i] = (uint32_t)(uintptr_t)&p->intr_ed;
        wr32(hcd, OHCI_CONTROL, rd32(hcd, OHCI_CONTROL) | OHCI_CTRL_PLE);
        return -1;
    }

    if (cc == 0) {
        /* Completed */
        uint16_t got = (uint16_t)(len > 8 ? 8 : len);
        memcpy(data, buf, got);
        if (actual) *actual = got;
        /* Reschedule next poll */
        td->cbp = 0;
        td->flags = (0xF << TD_CC_SHIFT);
        return 0;
    }

    /* Error - reschedule */
    td->cbp = 0;
    td->flags = (0xF << TD_CC_SHIFT);
    return -1;
}

static void ohci_poll(usb_hcd_t *hcd) {
    /* Ack interrupts */
    uint32_t st = rd32(hcd, OHCI_INTR_STATUS);
    if (st) wr32(hcd, OHCI_INTR_STATUS, st);
}

const usb_hcd_ops_t usb_ohci_ops = {
    .name = "ohci",
    .init = ohci_init,
    .poll = ohci_poll,
    .control = ohci_control,
    .interrupt_in = ohci_interrupt_in,
};
