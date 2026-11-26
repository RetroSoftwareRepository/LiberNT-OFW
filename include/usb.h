#ifndef LIBERNT_OFW_USB_H
#define LIBERNT_OFW_USB_H

#include <stdint.h>
#include <stddef.h>
#include "runtime.h"

/* USB constants */
#define USB_SPEED_LOW   0
#define USB_SPEED_FULL  1

#define USB_REQ_GET_STATUS        0x00
#define USB_REQ_CLEAR_FEATURE     0x01
#define USB_REQ_SET_FEATURE       0x03
#define USB_REQ_SET_ADDRESS       0x05
#define USB_REQ_GET_DESCRIPTOR    0x06
#define USB_REQ_SET_DESCRIPTOR    0x07
#define USB_REQ_GET_CONFIGURATION 0x08
#define USB_REQ_SET_CONFIGURATION 0x09
#define USB_REQ_SET_INTERFACE     0x0B

#define USB_DESC_DEVICE        1
#define USB_DESC_CONFIG        2
#define USB_DESC_STRING        3
#define USB_DESC_INTERFACE     4
#define USB_DESC_ENDPOINT      5
#define USB_DESC_HID           0x21
#define USB_DESC_REPORT        0x22

#define USB_CLASS_HID          0x03
#define USB_HID_SUBCLASS_BOOT  0x01
#define USB_HID_PROTO_KEYBOARD 0x01
#define USB_HID_PROTO_MOUSE    0x02

#define USB_EP_DIR_IN   0x80
#define USB_EP_TYPE_CTRL 0
#define USB_EP_TYPE_INTR 3

#define USB_MAX_DEVICES 16

typedef struct {
    uint8_t bmRequestType;
    uint8_t bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} __attribute__((packed)) usb_setup_packet_t;

typedef struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint16_t bcdUSB;
    uint8_t bDeviceClass;
    uint8_t bDeviceSubClass;
    uint8_t bDeviceProtocol;
    uint8_t bMaxPacketSize0;
    uint16_t idVendor;
    uint16_t idProduct;
    uint16_t bcdDevice;
    uint8_t iManufacturer;
    uint8_t iProduct;
    uint8_t iSerialNumber;
    uint8_t bNumConfigurations;
} __attribute__((packed)) usb_device_desc_t;

typedef struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint16_t wTotalLength;
    uint8_t bNumInterfaces;
    uint8_t bConfigurationValue;
    uint8_t iConfiguration;
    uint8_t bmAttributes;
    uint8_t bMaxPower;
} __attribute__((packed)) usb_config_desc_t;

typedef struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bInterfaceNumber;
    uint8_t bAlternateSetting;
    uint8_t bNumEndpoints;
    uint8_t bInterfaceClass;
    uint8_t bInterfaceSubClass;
    uint8_t bInterfaceProtocol;
    uint8_t iInterface;
} __attribute__((packed)) usb_interface_desc_t;

typedef struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bEndpointAddress;
    uint8_t bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t bInterval;
} __attribute__((packed)) usb_endpoint_desc_t;

struct usb_device;
struct usb_hcd;

typedef int (*usb_control_fn)(struct usb_device *dev, usb_setup_packet_t *setup,
                              void *data, uint16_t len);
typedef int (*usb_intr_in_fn)(struct usb_device *dev, uint8_t ep, void *data,
                              uint16_t len, uint16_t *actual);
typedef int (*usb_set_address_fn)(struct usb_hcd *hcd, uint8_t addr);

typedef struct usb_hcd_ops {
    const char *name;
    int (*init)(struct usb_hcd *hcd);
    void (*poll)(struct usb_hcd *hcd);
    int (*control)(struct usb_device *dev, usb_setup_packet_t *setup, void *data, uint16_t len);
    int (*interrupt_in)(struct usb_device *dev, uint8_t ep, void *data, uint16_t len, uint16_t *actual);
} usb_hcd_ops_t;

typedef struct usb_hcd {
    const usb_hcd_ops_t *ops;
    volatile void *regs;
    uint32_t regs_size;
    int index;
    void *priv;
} usb_hcd_t;

typedef struct usb_device {
    usb_hcd_t *hcd;
    uint8_t address;
    uint8_t speed;
    uint8_t max_packet0;
    uint16_t vendor;
    uint16_t product;
    uint8_t class;
    uint8_t subclass;
    uint8_t protocol;
    uint8_t config_value;
    int present;
} usb_device_t;

typedef struct {
    usb_device_t *dev;
    uint8_t ep;
    uint8_t interval;
    uint16_t max_packet;
    uint8_t proto; /* keyboard/mouse */
    uint8_t last_report[8];
    uint8_t has_last;
} usb_hid_dev_t;

/* USB core */
int usb_init(void);
void usb_poll(void);
int usb_control_transfer(usb_device_t *dev, usb_setup_packet_t *setup, void *data, uint16_t len);
int usb_set_configuration(usb_device_t *dev, uint8_t config);
int usb_set_protocol(usb_device_t *dev, uint8_t iface, uint8_t proto);
int usb_set_idle(usb_device_t *dev, uint8_t iface, uint8_t duration);

/* HID */
int usb_hid_probe(usb_device_t *dev, usb_interface_desc_t *iface, usb_endpoint_desc_t *ep);
void usb_hid_poll(void);
int usb_hid_getchar(void); /* returns ASCII or -1 */
int usb_hid_read_status(void); /* ARC GetReadStatus semantics: 0 = ready */

/* OHCI */
int usb_ohci_register(volatile void *regs, uint32_t regs_size);
extern const usb_hcd_ops_t usb_ohci_ops;

#endif /* LIBERNT_OFW_USB_H */
