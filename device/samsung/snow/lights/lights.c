/* Screen backlight for snow: writes /sys/class/backlight/<first>/brightness. */
#define LOG_TAG "lights_snow"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <cutils/log.h>
#include <hardware/lights.h>

#define BASE "/sys/class/backlight"

static int find_backlight(char *dir, size_t len)
{
    DIR *d = opendir(BASE);
    struct dirent *e;
    int err = -ENODEV;

    if (!d)
        return -errno;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.')
            continue;
        snprintf(dir, len, BASE "/%s", e->d_name);
        err = 0;
        break;
    }
    closedir(d);
    return err;
}

static int read_int(const char *path)
{
    char buf[16] = { 0 };
    int fd = open(path, O_RDONLY);
    int n;

    if (fd < 0)
        return -errno;
    n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    return n > 0 ? atoi(buf) : -EIO;
}

static int set_backlight(struct light_device_t *dev, struct light_state_t const *state)
{
    char dir[128], path[160], buf[16];
    int color = state->color & 0x00ffffff;
    int level = (77 * ((color >> 16) & 0xff) + 150 * ((color >> 8) & 0xff) +
                 29 * (color & 0xff)) >> 8;
    int max, value, fd, err;

    (void)dev;
    err = find_backlight(dir, sizeof(dir));
    if (err)
        return err;
    snprintf(path, sizeof(path), "%s/max_brightness", dir);
    max = read_int(path);
    if (max <= 0)
        return -EIO;
    value = (level * max + 254) / 255;

    snprintf(path, sizeof(path), "%s/brightness", dir);
    fd = open(path, O_WRONLY);
    if (fd < 0) {
        ALOGE("open %s: %s", path, strerror(errno));
        return -errno;
    }
    snprintf(buf, sizeof(buf), "%d\n", value);
    err = write(fd, buf, strlen(buf)) < 0 ? -errno : 0;
    close(fd);
    return err;
}

static int close_light(hw_device_t *dev)
{
    free(dev);
    return 0;
}

static int open_light(const struct hw_module_t *module, const char *name,
                      struct hw_device_t **device)
{
    struct light_device_t *dev;

    if (strcmp(name, LIGHT_ID_BACKLIGHT))
        return -EINVAL;
    dev = calloc(1, sizeof(*dev));
    if (!dev)
        return -ENOMEM;
    dev->common.tag = HARDWARE_DEVICE_TAG;
    dev->common.version = 0;
    dev->common.module = (struct hw_module_t *)module;
    dev->common.close = close_light;
    dev->set_light = set_backlight;
    *device = &dev->common;
    return 0;
}

static struct hw_module_methods_t methods = { .open = open_light };

struct hw_module_t HAL_MODULE_INFO_SYM = {
    .tag = HARDWARE_MODULE_TAG,
    .version_major = 1,
    .version_minor = 0,
    .id = LIGHTS_HARDWARE_MODULE_ID,
    .name = "snow lights",
    .author = "snow port",
    .methods = &methods,
};
