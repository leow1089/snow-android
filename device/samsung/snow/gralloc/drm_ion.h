/*
 * The exynos5 gralloc allocates through ION, which the ChromeOS 3.8 kernel
 * does not have. These stand-ins get the same kind of dma-buf fd from the
 * Exynos DRM driver, so the buffer handle layout the Mali blob expects stays.
 */
#ifndef SNOW_DRM_ION_H
#define SNOW_DRM_ION_H

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <drm/drm.h>

#define ION_FLAG_CACHED 1
#define ION_FLAG_CACHED_NEEDS_SYNC 2

struct snow_exynos_gem_create {
    uint64_t size;
    unsigned int flags;
    unsigned int handle;
};
#define SNOW_EXYNOS_BO_NONCONTIG (1 << 0)
#define SNOW_EXYNOS_BO_WC (1 << 2)
#define SNOW_IOCTL_EXYNOS_GEM_CREATE \
    DRM_IOWR(DRM_COMMAND_BASE + 0x00, struct snow_exynos_gem_create)

static inline int ion_open(void)
{
    int fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    if (fd < 0)
        fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    return fd;
}

static inline int ion_alloc_fd(int drm, size_t len, size_t, unsigned int,
                               unsigned int, int *fd)
{
    struct snow_exynos_gem_create create;
    struct drm_prime_handle prime;
    struct drm_gem_close gem_close;
    int err = 0;

    memset(&create, 0, sizeof(create));
    create.size = len;
    create.flags = SNOW_EXYNOS_BO_NONCONTIG | SNOW_EXYNOS_BO_WC;
    if (ioctl(drm, SNOW_IOCTL_EXYNOS_GEM_CREATE, &create))
        return -errno;

    memset(&prime, 0, sizeof(prime));
    prime.handle = create.handle;
    prime.flags = O_CLOEXEC | O_RDWR;
    if (ioctl(drm, DRM_IOCTL_PRIME_HANDLE_TO_FD, &prime))
        err = -errno;
    else
        *fd = prime.fd;

    /* the dma-buf fd keeps the memory alive */
    memset(&gem_close, 0, sizeof(gem_close));
    gem_close.handle = create.handle;
    ioctl(drm, DRM_IOCTL_GEM_CLOSE, &gem_close);
    return err;
}

/* A dma-buf fd needs no import step, and write-combined memory needs no sync. */
static inline int ion_import(int, int, int *handle) { *handle = 0; return 0; }
static inline int ion_free(int, int) { return 0; }
static inline int ion_sync_fd(int, int) { return 0; }

#endif
