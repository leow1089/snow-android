/*
 * Bluetooth "vendor library" for snow: the controller is driven by the
 * kernel (btmrvl), so hand the Android stack a Linux HCI user channel.
 *
 * The stack reads a byte stream (H4), but the HCI socket works in whole
 * packets, so a thread passes packets through a socket pair in between.
 */
#define LOG_TAG "bt_vendor_snow"

#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cutils/log.h>

#include "bt_vendor_lib.h"

#define SNOW_AF_BLUETOOTH 31
#define SNOW_BTPROTO_HCI 1
#define SNOW_HCI_CHANNEL_USER 1
#define SNOW_HCIDEVDOWN _IOW('H', 202, int)

struct snow_sockaddr_hci {
    unsigned short family;
    unsigned short dev;
    unsigned short channel;
};

static const bt_vendor_callbacks_t *callbacks;
static int hci_fd = -1, proxy_fd = -1, stack_fd = -1;
static pthread_t thread;
static int thread_running;

static int write_all(int fd, const uint8_t *p, size_t n)
{
    while (n) {
        ssize_t w = write(fd, p, n);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return -1;
        p += w;
        n -= w;
    }
    return 0;
}

/* Length of the H4 packet at p, or 0 if more bytes are needed. */
static size_t packet_length(const uint8_t *p, size_t have)
{
    switch (p[0]) {
    case 1: /* command */
    case 3: /* SCO */
        return have < 4 ? 0 : 4 + (size_t)p[3];
    case 2: /* ACL */
        return have < 5 ? 0 : 5 + (size_t)p[3] + ((size_t)p[4] << 8);
    default:
        return (size_t)-1;
    }
}

static void *proxy(void *arg)
{
    static uint8_t in[4096], out[70000];
    size_t have = 0;
    struct pollfd p[2] = { { hci_fd, POLLIN, 0 }, { proxy_fd, POLLIN, 0 } };

    (void)arg;
    for (;;) {
        if (poll(p, 2, -1) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (p[0].revents) {
            ssize_t n = read(hci_fd, in, sizeof(in));
            if (n <= 0 || write_all(proxy_fd, in, n))
                break;
        }
        if (p[1].revents) {
            ssize_t n = read(proxy_fd, out + have, sizeof(out) - have);
            if (n <= 0)
                break;
            have += n;
            while (have) {
                size_t len = packet_length(out, have);
                if (len == (size_t)-1) {
                    ALOGE("bad packet type %u from the stack", out[0]);
                    have = 0;
                    break;
                }
                if (!len || len > have)
                    break;
                if (write(hci_fd, out, len) != (ssize_t)len)
                    ALOGE("HCI write: %s", strerror(errno));
                have -= len;
                memmove(out, out + len, have);
            }
        }
    }
    ALOGI("proxy ends");
    return NULL;
}

static int open_hci(void)
{
    struct snow_sockaddr_hci addr = { SNOW_AF_BLUETOOTH, 0, SNOW_HCI_CHANNEL_USER };
    int attempt;

    for (attempt = 0; attempt < 20; attempt++) {
        int fd = socket(SNOW_AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, SNOW_BTPROTO_HCI);
        if (fd < 0) {
            ALOGE("HCI socket: %s", strerror(errno));
            return -1;
        }
        /* the user channel needs the interface to be down */
        if (ioctl(fd, SNOW_HCIDEVDOWN, 0) && errno != EALREADY)
            ALOGW("HCIDEVDOWN: %s", strerror(errno));
        if (!bind(fd, (struct sockaddr *)&addr, sizeof(addr)))
            return fd;
        ALOGW("bind HCI user channel: %s", strerror(errno));
        close(fd);
        usleep(200000);
    }
    return -1;
}

static void close_all(void)
{
    if (thread_running) {
        shutdown(proxy_fd, SHUT_RDWR);
        pthread_join(thread, NULL);
        thread_running = 0;
    }
    if (stack_fd >= 0)
        close(stack_fd);
    if (proxy_fd >= 0)
        close(proxy_fd);
    if (hci_fd >= 0)
        close(hci_fd);
    stack_fd = proxy_fd = hci_fd = -1;
}

static int snow_init(const bt_vendor_callbacks_t *cb, unsigned char *bdaddr)
{
    (void)bdaddr;
    callbacks = cb;
    return 0;
}

static int snow_op(bt_vendor_opcode_t opcode, void *param)
{
    int i, pair[2];

    switch (opcode) {
    case BT_VND_OP_FW_CFG:
        callbacks->fwcfg_cb(BT_VND_OP_RESULT_SUCCESS);
        break;
    case BT_VND_OP_SCO_CFG:
        callbacks->scocfg_cb(BT_VND_OP_RESULT_SUCCESS);
        break;
    case BT_VND_OP_LPM_SET_MODE:
        callbacks->lpm_cb(BT_VND_OP_RESULT_SUCCESS);
        break;
    case BT_VND_OP_EPILOG:
        callbacks->epilog_cb(BT_VND_OP_RESULT_SUCCESS);
        break;
    case BT_VND_OP_USERIAL_OPEN:
        close_all();
        hci_fd = open_hci();
        if (hci_fd < 0 || socketpair(AF_UNIX, SOCK_STREAM, 0, pair)) {
            close_all();
            return -1;
        }
        stack_fd = pair[0];
        proxy_fd = pair[1];
        if (pthread_create(&thread, NULL, proxy, NULL)) {
            close_all();
            return -1;
        }
        thread_running = 1;
        for (i = 0; i < CH_MAX; i++)
            ((int *)param)[i] = stack_fd;
        return 1;
    case BT_VND_OP_USERIAL_CLOSE:
        close_all();
        break;
    default:
        break;
    }
    return 0;
}

static void snow_cleanup(void)
{
    close_all();
    callbacks = NULL;
}

const bt_vendor_interface_t BLUETOOTH_VENDOR_LIB_INTERFACE = {
    .size = sizeof(bt_vendor_interface_t),
    .init = snow_init,
    .op = snow_op,
    .cleanup = snow_cleanup,
};
