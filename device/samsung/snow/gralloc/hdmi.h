/* The TV or projector gets its own picture: the G-Scaler (V4L2 mem2mem)
 * stretches every Android frame into a buffer of the chosen HDMI mode, so the
 * panel and Android's layout stay as they are.
 *
 * persist.sys.snow.hdmi_res  WxH of the HDMI mode (default 1280x720)
 * persist.sys.snow.hdmi_w/h  how much of the screen the picture covers, in %
 */
#include <dirent.h>
#include <linux/videodev2.h>
#include <sys/mman.h>

#define HDMI_SRC_SLOTS 4

struct snow_hdmi {
    bool on;
    uint32_t crtc, connector;
    drmModeModeInfo mode;
    char config[64];         /* the settings this was set up for */
    int gsc;                 /* -1: closed */
    bool streaming;
    int src_stride, src_h;
    struct { uint32_t handle, fb, pitch; size_t size; int fd; void *map; } out[2];
    int back;
    int zw, zh;
};

static void hdmi_read_config(char *config, size_t len)
{
    char res[PROPERTY_VALUE_MAX], w[PROPERTY_VALUE_MAX], h[PROPERTY_VALUE_MAX];
    property_get("persist.sys.snow.hdmi_res", res, "1280x720");
    property_get("persist.sys.snow.hdmi_w", w, "100");
    property_get("persist.sys.snow.hdmi_h", h, "100");
    snprintf(config, len, "%.20s %.4s %.4s", res, w, h);
}

static int hdmi_open_scaler(void)
{
    for (int i = 0; i < 64; i++) {
        char path[80], name[64] = "";
        snprintf(path, sizeof(path), "/sys/class/video4linux/video%d/name", i);
        FILE *fp = fopen(path, "r");
        if (!fp)
            continue;
        if (!fgets(name, sizeof(name), fp))
            name[0] = 0;
        fclose(fp);
        if (!strstr(name, "gsc") || !strstr(name, "m2m"))
            continue;
        snprintf(path, sizeof(path), "/dev/video%d", i);
        int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd >= 0)
            return fd;
        ALOGW("hdmi: %s: %s", path, strerror(errno));
    }
    return -1;
}

static void hdmi_stop(int drm, snow_hdmi *h)
{
    if (h->gsc >= 0)
        close(h->gsc); /* also stops streaming and lets go of the buffers */
    h->gsc = -1;
    h->streaming = false;
    if (h->on && h->crtc)
        drmModeSetCrtc(drm, h->crtc, 0, 0, 0, NULL, 0, NULL);
    for (int i = 0; i < 2; i++) {
        if (h->out[i].map)
            munmap(h->out[i].map, h->out[i].size);
        if (h->out[i].fd > 0)
            close(h->out[i].fd);
        if (h->out[i].fb)
            drmModeRmFB(drm, h->out[i].fb);
        if (h->out[i].handle) {
            struct drm_mode_destroy_dumb d = { h->out[i].handle };
            drmIoctl(drm, DRM_IOCTL_MODE_DESTROY_DUMB, &d);
        }
        memset(&h->out[i], 0, sizeof(h->out[i]));
    }
    h->on = false;
}

static bool hdmi_buffers(int drm, snow_hdmi *h)
{
    for (int i = 0; i < 2; i++) {
        struct drm_mode_create_dumb c;
        memset(&c, 0, sizeof(c));
        c.width = h->mode.hdisplay;
        c.height = h->mode.vdisplay;
        c.bpp = 32;
        if (drmIoctl(drm, DRM_IOCTL_MODE_CREATE_DUMB, &c))
            return false;
        h->out[i].handle = c.handle;
        h->out[i].pitch = c.pitch;
        h->out[i].size = c.size;
        struct drm_mode_map_dumb m = { c.handle, 0, 0 };
        if (drmIoctl(drm, DRM_IOCTL_MODE_MAP_DUMB, &m))
            return false;
        void *p = mmap(0, c.size, PROT_READ | PROT_WRITE, MAP_SHARED, drm, m.offset);
        if (p == MAP_FAILED)
            return false;
        h->out[i].map = p;
        memset(p, 0, c.size); /* the border around a zoomed out picture */
        uint32_t handles[4] = { c.handle }, pitches[4] = { c.pitch }, offsets[4] = { 0 };
        if (drmModeAddFB2(drm, c.width, c.height, DRM_FORMAT_XRGB8888,
                          handles, pitches, offsets, &h->out[i].fb, 0))
            return false;
        if (drmPrimeHandleToFD(drm, c.handle, DRM_CLOEXEC, &h->out[i].fd))
            return false;
    }
    return true;
}

/* The mode of the wanted size nearest 60 Hz, else 720p, else the first one. */
static drmModeModeInfo *hdmi_pick_mode(drmModeConnector *c, int w, int h)
{
    for (int pass = 0; pass < 2; pass++) {
        drmModeModeInfo *best = NULL;
        for (int m = 0; m < c->count_modes; m++) {
            drmModeModeInfo *x = &c->modes[m];
            if (x->hdisplay != w || x->vdisplay != h || (x->flags & DRM_MODE_FLAG_INTERLACE))
                continue;
            if (!best || abs((int)x->vrefresh - 60) < abs((int)best->vrefresh - 60))
                best = x;
        }
        if (best)
            return best;
        w = 1280;
        h = 720;
    }
    return c->count_modes ? &c->modes[0] : NULL;
}

static bool hdmi_set_format(int fd, uint32_t type, int width, int height,
                            int left, int top, int w, int h)
{
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = type;
    fmt.fmt.pix_mp.width = width;
    fmt.fmt.pix_mp.height = height;
    fmt.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_RGB32;
    fmt.fmt.pix_mp.field = V4L2_FIELD_NONE;
    fmt.fmt.pix_mp.num_planes = 1;
    if (ioctl(fd, VIDIOC_S_FMT, &fmt) || (int)fmt.fmt.pix_mp.width != width ||
            (int)fmt.fmt.pix_mp.height != height) {
        ALOGE("hdmi: scaler refuses %dx%d: %s", width, height, strerror(errno));
        return false;
    }
    struct v4l2_crop crop;
    memset(&crop, 0, sizeof(crop));
    crop.type = type;
    crop.c.left = left;
    crop.c.top = top;
    crop.c.width = w;
    crop.c.height = h;
    if (ioctl(fd, VIDIOC_S_CROP, &crop)) {
        ALOGE("hdmi: scaler crop %d,%d %dx%d: %s", left, top, w, h, strerror(errno));
        return false;
    }
    return true;
}

static bool hdmi_start_scaler(snow_hdmi *h, int src_w, int src_h, int stride)
{
    h->gsc = hdmi_open_scaler();
    if (h->gsc < 0) {
        ALOGE("hdmi: no scaler device");
        return false;
    }
    /* below 100% the picture gets smaller; above, its edges are cut off */
    int w = (h->mode.hdisplay * (h->zw < 100 ? h->zw : 100) / 100) & ~1;
    int ht = (h->mode.vdisplay * (h->zh < 100 ? h->zh : 100) / 100) & ~1;
    int cw = h->zw > 100 ? (src_w * 100 / h->zw) & ~1 : src_w;
    int ch = h->zh > 100 ? (src_h * 100 / h->zh) & ~1 : src_h;
    if (!hdmi_set_format(h->gsc, V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, stride, src_h,
                         (src_w - cw) / 2, (src_h - ch) / 2, cw, ch) ||
            !hdmi_set_format(h->gsc, V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE,
                             h->out[0].pitch / 4, h->mode.vdisplay,
                             (h->mode.hdisplay - w) / 2, (h->mode.vdisplay - ht) / 2, w, ht))
        return false;
    for (int i = 0; i < 2; i++) {
        struct v4l2_requestbuffers req;
        memset(&req, 0, sizeof(req));
        req.count = i ? 2 : HDMI_SRC_SLOTS;
        req.type = i ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE : V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        req.memory = V4L2_MEMORY_DMABUF;
        int type = req.type;
        if (ioctl(h->gsc, VIDIOC_REQBUFS, &req) || ioctl(h->gsc, VIDIOC_STREAMON, &type)) {
            ALOGE("hdmi: scaler buffers: %s", strerror(errno));
            return false;
        }
    }
    h->src_stride = stride;
    h->src_h = src_h;
    h->streaming = true;
    return true;
}

/* Scale one frame (dma-buf src_fd, source buffer slot) into out[back]. */
static bool hdmi_scale(snow_hdmi *h, int slot, int src_fd, size_t src_size,
                       int src_w, int src_h, int stride)
{
    if (!h->streaming && !hdmi_start_scaler(h, src_w, src_h, stride))
        return false;
    if (stride != h->src_stride || src_h != h->src_h)
        return false;

    struct v4l2_buffer in, out;
    struct v4l2_plane ip, op;
    memset(&in, 0, sizeof(in));
    memset(&ip, 0, sizeof(ip));
    in.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    in.memory = V4L2_MEMORY_DMABUF;
    in.index = slot;
    in.length = 1;
    in.m.planes = &ip;
    ip.m.fd = src_fd;
    ip.length = src_size;
    ip.bytesused = (size_t)stride * 4 * src_h;
    out = in;
    memset(&op, 0, sizeof(op));
    out.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    out.index = h->back;
    out.m.planes = &op;
    op.m.fd = h->out[h->back].fd;
    op.length = h->out[h->back].size;

    if (ioctl(h->gsc, VIDIOC_QBUF, &out) || ioctl(h->gsc, VIDIOC_QBUF, &in)) {
        ALOGE("hdmi: scaler queue: %s", strerror(errno));
        return false;
    }
    struct pollfd p = { h->gsc, POLLIN, 0 };
    if (poll(&p, 1, 200) <= 0 || !(p.revents & POLLIN)) {
        ALOGE("hdmi: scaler did not finish");
        return false;
    }
    struct v4l2_buffer done = out;
    if (ioctl(h->gsc, VIDIOC_DQBUF, &done))
        return false;
    bool ok = !(done.flags & V4L2_BUF_FLAG_ERROR);
    done = in;
    if (ioctl(h->gsc, VIDIOC_DQBUF, &done))
        return false;
    return ok;
}
