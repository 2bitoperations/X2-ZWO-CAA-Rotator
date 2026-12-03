/*
 * hidraw_linux.c — Linux HID backend for the ZWO CAA plugin.
 *
 * Implements the subset of the hidapi API that caarotator.cpp uses
 * (hid_enumerate / hid_free_enumeration / hid_open_path / hid_close /
 * hid_send_feature_report / hid_get_feature_report) directly on top of
 * /dev/hidrawN ioctls and sysfs.
 *
 * Why not hidapi's own Linux backends: the hidraw backend needs libudev and
 * the libusb backend needs libusb, both shared libraries the user would have
 * to install. This file needs nothing but the kernel and libc, so the plugin
 * has no runtime dependencies on Linux. macOS and Windows use the vendored
 * hidapi sources in third_party/hidapi, which only need system frameworks/DLLs.
 *
 * Enumeration walks /sys/class/hidraw/hidrawN/device/uevent and matches the
 * HID_ID=<bus>:<vid>:<pid> line, so it doesn't need udev either.
 */

#include "hidapi.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/hidraw.h>
#include <linux/input.h>   /* BUS_USB */

struct hid_device_ {
    int fd;
};

int HID_API_EXPORT hid_init(void) { return 0; }
int HID_API_EXPORT hid_exit(void) { return 0; }

/* Parse "HID_ID=0003:000003C3:00001F20" out of a uevent file. */
static int read_hid_id(const char* uevent_path,
                       unsigned* bus, unsigned* vid, unsigned* pid)
{
    FILE* f = fopen(uevent_path, "r");
    if (!f)
        return -1;

    char line[256];
    int found = -1;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "HID_ID=", 7) == 0 &&
            sscanf(line + 7, "%x:%x:%x", bus, vid, pid) == 3) {
            found = 0;
            break;
        }
    }
    fclose(f);
    return found;
}

struct hid_device_info HID_API_EXPORT* hid_enumerate(unsigned short vendor_id,
                                                     unsigned short product_id)
{
    DIR* dir = opendir("/sys/class/hidraw");
    if (!dir)
        return NULL;

    struct hid_device_info* head = NULL;
    struct hid_device_info* tail = NULL;

    struct dirent* de;
    while ((de = readdir(dir)) != NULL) {
        if (strncmp(de->d_name, "hidraw", 6) != 0)
            continue;

        char uevent[300];
        snprintf(uevent, sizeof(uevent),
                 "/sys/class/hidraw/%s/device/uevent", de->d_name);

        unsigned bus = 0, vid = 0, pid = 0;
        if (read_hid_id(uevent, &bus, &vid, &pid) != 0)
            continue;
        if (vendor_id  && vid != vendor_id)
            continue;
        if (product_id && pid != product_id)
            continue;

        struct hid_device_info* info =
            (struct hid_device_info*)calloc(1, sizeof(*info));
        if (!info)
            break;

        char devpath[300];
        snprintf(devpath, sizeof(devpath), "/dev/%s", de->d_name);
        info->path             = strdup(devpath);
        info->vendor_id        = (unsigned short)vid;
        info->product_id       = (unsigned short)pid;
        info->interface_number = -1;
        info->bus_type         = (bus == BUS_USB) ? HID_API_BUS_USB
                                                  : HID_API_BUS_UNKNOWN;

        if (!info->path) {
            free(info);
            break;
        }

        if (tail)
            tail->next = info;
        else
            head = info;
        tail = info;
    }

    closedir(dir);
    return head;
}

void HID_API_EXPORT hid_free_enumeration(struct hid_device_info* devs)
{
    while (devs) {
        struct hid_device_info* next = devs->next;
        free(devs->path);
        free(devs->serial_number);
        free(devs->manufacturer_string);
        free(devs->product_string);
        free(devs);
        devs = next;
    }
}

hid_device* HID_API_EXPORT hid_open_path(const char* path)
{
    if (!path || !path[0])
        return NULL;

    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return NULL;

    hid_device* dev = (hid_device*)calloc(1, sizeof(*dev));
    if (!dev) {
        close(fd);
        return NULL;
    }
    dev->fd = fd;
    return dev;
}

void HID_API_EXPORT hid_close(hid_device* dev)
{
    if (!dev)
        return;
    close(dev->fd);
    free(dev);
}

int HID_API_EXPORT hid_send_feature_report(hid_device* dev,
                                           const unsigned char* data,
                                           size_t length)
{
    if (!dev)
        return -1;
    int rc;
    do {
        rc = ioctl(dev->fd, HIDIOCSFEATURE(length), data);
    } while (rc < 0 && errno == EINTR);
    return rc;
}

int HID_API_EXPORT hid_get_feature_report(hid_device* dev,
                                          unsigned char* data,
                                          size_t length)
{
    if (!dev)
        return -1;
    int rc;
    do {
        rc = ioctl(dev->fd, HIDIOCGFEATURE(length), data);
    } while (rc < 0 && errno == EINTR);
    return rc;
}
