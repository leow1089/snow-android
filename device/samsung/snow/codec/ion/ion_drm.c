/*
 * libion_exynos for snow. The ChromeOS 3.8 kernel has no ION, so the codecs
 * get their buffers as dma-bufs from the Exynos DRM driver instead.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <drm/drm.h>
#include <ion.h>

struct exynos_gem_create {
    uint64_t size;
    unsigned int flags;
    unsigned int handle;
};
#define EXYNOS_BO_NONCONTIG (1 << 0)
#define EXYNOS_BO_WC (1 << 2)
#define IOCTL_EXYNOS_GEM_CREATE \
    DRM_IOWR(DRM_COMMAND_BASE + 0x00, struct exynos_gem_create)

ion_client ion_client_create(void)
{
    return open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
}

void ion_client_destroy(ion_client client)
{
    close(client);
}

ion_buffer ion_alloc(ion_client client, size_t len, size_t align,
                     unsigned int heap_mask, unsigned int flags)
{
    struct exynos_gem_create create;
    struct drm_prime_handle prime;
    struct drm_gem_close gem_close;
    int fd = -1;

    (void)align; (void)heap_mask; (void)flags;
    memset(&create, 0, sizeof(create));
    create.size = len;
    create.flags = EXYNOS_BO_NONCONTIG | EXYNOS_BO_WC;
    if (ioctl(client, IOCTL_EXYNOS_GEM_CREATE, &create))
        return -errno;

    memset(&prime, 0, sizeof(prime));
    prime.handle = create.handle;
    prime.flags = O_CLOEXEC | O_RDWR;
    if (!ioctl(client, DRM_IOCTL_PRIME_HANDLE_TO_FD, &prime))
        fd = prime.fd;

    /* the dma-buf fd keeps the memory alive */
    memset(&gem_close, 0, sizeof(gem_close));
    gem_close.handle = create.handle;
    ioctl(client, DRM_IOCTL_GEM_CLOSE, &gem_close);
    return fd;
}

void ion_free(ion_buffer buffer)
{
    close(buffer);
}

void *ion_map(ion_buffer buffer, size_t len, off_t offset)
{
    return mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, buffer, offset);
}

int ion_unmap(void *addr, size_t len)
{
    return munmap(addr, len);
}

/* write-combined memory needs no cache maintenance */
int ion_sync(ion_client client, ion_buffer buffer)
{
    (void)client; (void)buffer;
    return 0;
}

int ion_incRef(int fd, int share_fd, unsigned long **handle)
{
    (void)fd;
    int dup_fd = dup(share_fd);
    if (dup_fd < 0)
        return -errno;
    *handle = (unsigned long *)(intptr_t)(dup_fd + 1);
    return 0;
}

int ion_decRef(int fd, unsigned long *handle)
{
    (void)fd;
    if (handle)
        close((int)(intptr_t)handle - 1);
    return 0;
}
