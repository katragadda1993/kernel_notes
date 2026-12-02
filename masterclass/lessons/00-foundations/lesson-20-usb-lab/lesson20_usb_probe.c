// SPDX-License-Identifier: GPL-2.0
/* Compile-only USB interface-driver skeleton for Lesson 20. */
#include <linux/module.h>
#include <linux/usb.h>

struct lesson20_usb {
    struct usb_device *udev;
};

static int lesson20_probe(struct usb_interface *intf,
                          const struct usb_device_id *id)
{
    struct usb_device *udev = interface_to_usbdev(intf);
    struct lesson20_usb *priv;
    struct usb_host_interface *alt = intf->cur_altsetting;
    int i;

    (void)id;
    priv = devm_kzalloc(&intf->dev, sizeof(*priv), GFP_KERNEL);
    if (!priv)
        return -ENOMEM;

    priv->udev = usb_get_dev(udev);
    usb_set_intfdata(intf, priv);

    dev_info(&intf->dev, "Lesson 20 probe: bus=%03u dev=%03u config=%u interface=%u alt=%u endpoints=%u\n",
             udev->bus->busnum, udev->devnum,
             udev->actconfig ? udev->actconfig->desc.bConfigurationValue : 0,
             alt->desc.bInterfaceNumber, alt->desc.bAlternateSetting,
             alt->desc.bNumEndpoints);

    for (i = 0; i < alt->desc.bNumEndpoints; i++) {
        const struct usb_endpoint_descriptor *ep = &alt->endpoint[i].desc;
        dev_info(&intf->dev, "ep=%02x type=%u dir=%s maxpacket=%u interval=%u\n",
                 ep->bEndpointAddress,
                 usb_endpoint_type(ep),
                 usb_endpoint_dir_in(ep) ? "IN" : "OUT",
                 usb_endpoint_maxp(ep), ep->bInterval);
    }

    return 0;
}

static void lesson20_disconnect(struct usb_interface *intf)
{
    struct lesson20_usb *priv = usb_get_intfdata(intf);

    usb_set_intfdata(intf, NULL);
    if (priv)
        usb_put_dev(priv->udev);
    dev_info(&intf->dev, "Lesson 20 disconnect\n");
}

/* Deliberately reserved example IDs: this module must not bind real hardware. */
static const struct usb_device_id lesson20_ids[] = {
    { USB_DEVICE(0xffff, 0x0020) },
    { }
};
MODULE_DEVICE_TABLE(usb, lesson20_ids);

static struct usb_driver lesson20_driver = {
    .name = "lesson20_usb_probe",
    .probe = lesson20_probe,
    .disconnect = lesson20_disconnect,
    .id_table = lesson20_ids,
};
module_usb_driver(lesson20_driver);

MODULE_AUTHOR("Linux Kernel Masterclass");
MODULE_DESCRIPTION("Lesson 20 compile-only USB interface driver skeleton");
MODULE_LICENSE("GPL");
