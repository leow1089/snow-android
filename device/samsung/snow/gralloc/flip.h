/* Show a gralloc buffer on the panel without copying it (DRM page flip).
 * Used by framebuffer.cpp, which copies instead whenever this says no. */
#include <poll.h>
#include <cutils/properties.h>
#include <string.h>
#include <time.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>

#include "hdmi.h"

#define SNOW_FLIP_BUFFERS 4

struct snow_flip {
    int drm;                 /* -1: not available */
    uint32_t crtc, connector;
    uint32_t console_fb;     /* what /dev/graphics/fb0 draws into */
    drmModeModeInfo mode;
    bool shown;              /* the CRTC shows one of our buffers */
    bool external;           /* second display without scaler: it mirrors fb0 */
    unsigned frame;
    time_t checked;          /* when the outside display was last looked for */
    snow_hdmi hdmi;
    bool scaler_broken;
    struct { uint64_t stamp; int fd; uint32_t fb; } buf[SNOW_FLIP_BUFFERS];
    int next;
};

static void flip_open(snow_flip *f)
{
    memset(f, 0, sizeof(*f));
    f->hdmi.gsc = -1;
    f->drm = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (f->drm < 0)
        return;
    drmModeRes *res = drmModeGetResources(f->drm);
    for (int i = 0; res && i < res->count_connectors && !f->crtc; i++) {
        drmModeConnector *c = drmModeGetConnector(f->drm, res->connectors[i]);
        if (!c)
            continue;
        if (c->connection == DRM_MODE_CONNECTED && c->encoder_id &&
                c->connector_type != DRM_MODE_CONNECTOR_HDMIA) {
            drmModeEncoder *e = drmModeGetEncoder(f->drm, c->encoder_id);
            drmModeCrtc *crtc = e && e->crtc_id ? drmModeGetCrtc(f->drm, e->crtc_id) : NULL;
            if (crtc && crtc->mode_valid) {
                f->crtc = crtc->crtc_id;
                f->connector = c->connector_id;
                f->console_fb = crtc->buffer_id;
                f->mode = crtc->mode;
            }
            drmModeFreeCrtc(crtc);
            drmModeFreeEncoder(e);
        }
        drmModeFreeConnector(c);
    }
    drmModeFreeResources(res);
    if (!f->crtc) {
        ALOGW("flip: no active panel found, copying instead");
        close(f->drm);
        f->drm = -1;
    }
}

/* The kernel only lights up a newly plugged display while nobody else has a
 * buffer on screen, so it is done here. With the scaler the display gets its
 * own buffers; without, the top left part of fb0 (the panel is then copied). */
static bool flip_start_external(snow_flip *f, drmModeRes *res, drmModeConnector *c)
{
    snow_hdmi *h = &f->hdmi;
    int rw = 1280, rh = 720, zw = 100, zh = 100;
    hdmi_read_config(h->config, sizeof(h->config));
    sscanf(h->config, "%dx%d %d %d", &rw, &rh, &zw, &zh);
    h->zw = zw < 50 || zw > 200 ? 100 : zw;
    h->zh = zh < 50 || zh > 200 ? 100 : zh;
    if (f->scaler_broken) { /* no larger than fb0 */
        rw = 1280;
        rh = 720;
    }
    drmModeModeInfo *mode = hdmi_pick_mode(c, rw, rh);
    drmModeEncoder *e = c->count_encoders ? drmModeGetEncoder(f->drm, c->encoders[0]) : NULL;
    h->crtc = 0;
    for (int i = 0; mode && e && i < res->count_crtcs && !h->crtc; i++)
        if ((e->possible_crtcs & (1 << i)) && res->crtcs[i] != f->crtc)
            h->crtc = res->crtcs[i];
    drmModeFreeEncoder(e);
    if (!h->crtc)
        return false;
    h->mode = *mode;
    h->connector = c->connector_id;
    h->back = 1;
    uint32_t fb = f->console_fb;
    if (!f->scaler_broken) {
        if (hdmi_buffers(f->drm, h))
            fb = h->out[0].fb;
        else
            f->scaler_broken = true;
    }
    if (drmModeSetCrtc(f->drm, h->crtc, fb, 0, 0, &h->connector, 1, &h->mode)) {
        ALOGE("hdmi: cannot set %s: %s", h->mode.name, strerror(errno));
        hdmi_stop(f->drm, h);
        return false;
    }
    h->on = true;
    ALOGI("hdmi: on, %ux%u@%u, picture %d%% x %d%%%s", h->mode.hdisplay, h->mode.vdisplay,
          h->mode.vrefresh, h->zw, h->zh, f->scaler_broken ? " (mirroring fb0)" : "");
    return true;
}

static void flip_check_external(snow_flip *f)
{
    bool found = false;
    char config[sizeof(f->hdmi.config)];
    hdmi_read_config(config, sizeof(config));
    drmModeRes *res = drmModeGetResources(f->drm);
    for (int i = 0; res && i < res->count_connectors; i++) {
        drmModeConnector *c = drmModeGetConnector(f->drm, res->connectors[i]);
        if (c && c->connector_id != f->connector && c->connection == DRM_MODE_CONNECTED &&
                !found) {
            found = true;
            if (f->hdmi.on && strcmp(config, f->hdmi.config))
                hdmi_stop(f->drm, &f->hdmi); /* the settings changed */
            if (!f->hdmi.on) {
                if (f->shown && f->scaler_broken) { /* mirroring needs the panel on fb0 */
                    drmModeSetCrtc(f->drm, f->crtc, f->console_fb, 0, 0, &f->connector, 1, &f->mode);
                    f->shown = false;
                }
                flip_start_external(f, res, c);
            }
        }
        drmModeFreeConnector(c);
    }
    drmModeFreeResources(res);
    if (!found && f->hdmi.on)
        hdmi_stop(f->drm, &f->hdmi);
    f->external = found && f->scaler_broken;

    /* the audio HAL sends sound to the display while this is set */
    char mode[PROPERTY_VALUE_MAX] = "", old[PROPERTY_VALUE_MAX];
    if (f->hdmi.on)
        snprintf(mode, sizeof(mode), "%ux%u", f->hdmi.mode.hdisplay, f->hdmi.mode.vdisplay);
    property_get("sys.snow.hdmi_mode", old, "");
    if (strcmp(old, mode))
        property_set("sys.snow.hdmi_mode", mode);
}

static uint32_t flip_fb_for(snow_flip *f, private_handle_t const *hnd, int *slot)
{
    struct stat st;
    if (fstat(hnd->fd, &st))
        return 0;
    for (int i = 0; i < SNOW_FLIP_BUFFERS; i++)
        if (f->buf[i].fb && f->buf[i].fd == hnd->fd && f->buf[i].stamp == (uint64_t)(uintptr_t)hnd)
            return *slot = i, f->buf[i].fb;

    uint32_t handles[4] = { 0 }, pitches[4] = { 0 }, offsets[4] = { 0 }, fb = 0;
    if (drmPrimeFDToHandle(f->drm, hnd->fd, &handles[0]))
        return 0;
    pitches[0] = hnd->stride * 4;
    if (drmModeAddFB2(f->drm, hnd->width, hnd->height, DRM_FORMAT_XRGB8888,
                      handles, pitches, offsets, &fb, 0))
        return 0;
    int i = f->next++ % SNOW_FLIP_BUFFERS;
    if (f->buf[i].fb)
        drmModeRmFB(f->drm, f->buf[i].fb);
    f->buf[i].fb = fb;
    f->buf[i].fd = hnd->fd;
    f->buf[i].stamp = (uint64_t)(uintptr_t)hnd;
    *slot = i;
    return fb;
}

static void flip_done(int, unsigned int, unsigned int, unsigned int, void *data)
{
    *(bool *)data = false;
}

/* Wait until neither flip is pending. */
static void flip_wait(snow_flip *f, bool const *a, bool const *b)
{
    drmEventContext ev;
    memset(&ev, 0, sizeof(ev));
    ev.version = DRM_EVENT_CONTEXT_VERSION;
    ev.page_flip_handler = flip_done;
    struct pollfd p = { f->drm, POLLIN, 0 };
    while ((*a || *b) && poll(&p, 1, 100) > 0)
        drmHandleEvent(f->drm, &ev);
}

/* true: the buffer is on screen. false: the caller must copy it. */
static bool flip_show(snow_flip *f, private_handle_t const *hnd)
{
    /* static: a late event must not write into a finished stack frame */
    static bool panel_pending, hdmi_pending;

    if (f->drm < 0)
        return false;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (!f->frame++ || now.tv_sec - f->checked >= 2) {
        f->checked = now.tv_sec;
        flip_check_external(f);
    }

    int slot = 0;
    uint32_t fb = 0;
    if (hnd->width >= f->mode.hdisplay && hnd->height >= f->mode.vdisplay)
        fb = flip_fb_for(f, hnd, &slot);

    snow_hdmi *h = &f->hdmi;
    if (h->on && !f->scaler_broken) {
        if (hdmi_scale(h, slot, hnd->fd, hnd->size, hnd->width, hnd->height, hnd->stride)) {
            hdmi_pending = true;
            if (drmModePageFlip(f->drm, h->crtc, h->out[h->back].fb,
                                DRM_MODE_PAGE_FLIP_EVENT, &hdmi_pending)) {
                hdmi_pending = false;
                drmModeSetCrtc(f->drm, h->crtc, h->out[h->back].fb, 0, 0, &h->connector, 1, &h->mode);
            }
            h->back ^= 1;
        } else { /* mirror fb0 instead, from the next check on */
            ALOGE("hdmi: scaling failed, mirroring instead");
            f->scaler_broken = true;
            hdmi_stop(f->drm, h);
        }
    }

    bool flipped = false;
    if (fb && !f->external) {
        panel_pending = true;
        if (f->shown && !drmModePageFlip(f->drm, f->crtc, fb, DRM_MODE_PAGE_FLIP_EVENT,
                                         &panel_pending)) {
            flipped = true;
        } else {
            panel_pending = false;
            if (!drmModeSetCrtc(f->drm, f->crtc, fb, 0, 0, &f->connector, 1, &f->mode))
                f->shown = flipped = true;
        }
    }
    flip_wait(f, &panel_pending, &hdmi_pending);
    if (flipped)
        return true;
    if (f->shown) { /* hand the panel back to fb0 before copying */
        drmModeSetCrtc(f->drm, f->crtc, f->console_fb, 0, 0, &f->connector, 1, &f->mode);
        f->shown = false;
    }
    return false;
}
