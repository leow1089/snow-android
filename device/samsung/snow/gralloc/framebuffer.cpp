/*
 * Framebuffer HAL for first bring-up: copy each finished frame to /dev/graphics/fb0.
 * Slow (a full copy per frame) but depends on nothing beyond fbdev.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <linux/fb.h>

#include <cutils/log.h>
#include <hardware/gralloc.h>
#include <hardware/hardware.h>

#include "gralloc_priv.h"

#include "flip.h"

struct snow_fb {
    framebuffer_device_t device;
    int fd;
    uint8_t *mem;
    size_t len;
    unsigned int line_length;
    snow_flip flip;
    unsigned posts;
    int64_t post_ns;
};

static int fb_copy(snow_fb *fb, private_handle_t const *hnd)
{
    void *src = mmap(0, hnd->size, PROT_READ, MAP_SHARED, hnd->fd, 0);
    if (src == MAP_FAILED) {
        ALOGE("post: mmap failed: %s", strerror(errno));
        return -errno;
    }
    size_t from = hnd->stride * 4;
    size_t row = from < fb->line_length ? from : fb->line_length;
    for (uint32_t y = 0; y < fb->device.height && (int)y < hnd->height; y++)
        memcpy(fb->mem + y * fb->line_length, (uint8_t *)src + y * from, row);
    munmap(src, hnd->size);
    return 0;
}

static int fb_post(framebuffer_device_t *dev, buffer_handle_t buffer)
{
    snow_fb *fb = reinterpret_cast<snow_fb *>(dev);
    if (private_handle_t::validate(buffer) < 0)
        return -EINVAL;
    private_handle_t const *hnd = static_cast<private_handle_t const *>(buffer);
    struct timespec a, b;
    int err = 0;

    clock_gettime(CLOCK_MONOTONIC, &a);
    bool flipped = flip_show(&fb->flip, hnd);
    if (!flipped)
        err = fb_copy(fb, hnd);
    clock_gettime(CLOCK_MONOTONIC, &b);

    fb->post_ns += (b.tv_sec - a.tv_sec) * 1000000000LL + (b.tv_nsec - a.tv_nsec);
    if (++fb->posts == 300) {
        ALOGI("post: %s, %.1f ms per frame", flipped ? "page flip" : "copy",
              fb->post_ns / 300 / 1e6);
        fb->posts = 0;
        fb->post_ns = 0;
    }
    return err;
}

static int fb_close(hw_device_t *dev)
{
    snow_fb *fb = reinterpret_cast<snow_fb *>(dev);
    munmap(fb->mem, fb->len);
    close(fb->fd);
    free(fb);
    return 0;
}

int fb_device_open(const hw_module_t *module, const char *name, hw_device_t **device)
{
    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;

    if (strcmp(name, GRALLOC_HARDWARE_FB0))
        return -EINVAL;

    int fd = open("/dev/graphics/fb0", O_RDWR | O_CLOEXEC);
    if (fd < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &fix) || ioctl(fd, FBIOGET_VSCREENINFO, &var)) {
        ALOGE("cannot use /dev/graphics/fb0: %s", strerror(errno));
        if (fd >= 0)
            close(fd);
        return -ENODEV;
    }
    if (var.bits_per_pixel != 32) {
        var.bits_per_pixel = 32;
        if (ioctl(fd, FBIOPUT_VSCREENINFO, &var) || ioctl(fd, FBIOGET_FSCREENINFO, &fix)) {
            ALOGE("cannot set 32 bpp: %s", strerror(errno));
            close(fd);
            return -ENODEV;
        }
    }
    ioctl(fd, FBIOBLANK, FB_BLANK_UNBLANK);

    size_t len = fix.line_length * var.yres;
    void *mem = mmap(0, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mem == MAP_FAILED) {
        ALOGE("cannot map framebuffer: %s", strerror(errno));
        close(fd);
        return -ENODEV;
    }


    snow_fb *fb = static_cast<snow_fb *>(calloc(1, sizeof(*fb)));
    fb->fd = fd;
    flip_open(&fb->flip);
    fb->mem = static_cast<uint8_t *>(mem);
    fb->len = len;
    fb->line_length = fix.line_length;

    fb->device.common.tag = HARDWARE_DEVICE_TAG;
    fb->device.common.module = const_cast<hw_module_t *>(module);
    fb->device.common.close = fb_close;
    fb->device.post = fb_post;
    const_cast<uint32_t &>(fb->device.width) = var.xres;
    const_cast<uint32_t &>(fb->device.height) = var.yres;
    const_cast<int &>(fb->device.stride) = fix.line_length / 4;
    const_cast<int &>(fb->device.format) = HAL_PIXEL_FORMAT_BGRA_8888;
    const_cast<float &>(fb->device.xdpi) = 135;
    const_cast<float &>(fb->device.ydpi) = 135;
    const_cast<float &>(fb->device.fps) = 60;
    const_cast<int &>(fb->device.minSwapInterval) = 1;
    const_cast<int &>(fb->device.maxSwapInterval) = 1;
    *device = &fb->device.common;
    ALOGI("framebuffer %ux%u, line %u bytes", var.xres, var.yres, fix.line_length);
    return 0;
}
