/*
 * Camera HAL (version 1.0) for the Chromebook's built-in USB (UVC) webcam.
 * The webcam delivers YUYV, at most 640x480; 1280x720 is its middle 16:9 part
 * scaled up. Frames are converted here for the preview window,
 * the preview callbacks, video recording and JPEG stills.
 */
#define LOG_TAG "camera.snow"

#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <unistd.h>

#include <cutils/log.h>
#include <hardware/camera.h>
#include <hardware/gralloc.h>
#include <utils/Timers.h>

extern "C" {
#include <jpeglib.h>
}

#define ALIGN16(x) (((x) + 15) & ~15)

enum { NUM_CAPTURE = 4, NUM_CALLBACK = 4, NUM_VIDEO = 8 };

struct Camera {
    camera_device_t device;

    int fd;
    int width, height, fps;
    int jpegQuality;
    void *map[NUM_CAPTURE];
    size_t mapLength[NUM_CAPTURE];
    bool streaming;
    uint8_t *scaled; /* the 1280x720 picture */

    pthread_mutex_t lock;
    pthread_mutex_t windowLock;
    pthread_t thread;
    bool threadRunning;
    volatile bool stop;
    bool takePicture;
    volatile bool previewing; /* a still ends the preview */

    preview_stream_ops_t *window;
    bool windowConfigured;
    const gralloc_module_t *gralloc;

    camera_notify_callback notify;
    camera_data_callback data;
    camera_data_timestamp_callback dataTimestamp;
    camera_request_memory requestMemory;
    void *user;
    int32_t messages;

    bool previewNv21; /* else YV12 */
    camera_memory_t *callbackMemory;
    size_t callbackSize;
    int callbackNext;

    bool recording;
    camera_memory_t *videoMemory;
    size_t videoSize;
    bool videoBusy[NUM_VIDEO];

    char *parameters;
};

static Camera *toCamera(camera_device_t *dev) {
    return reinterpret_cast<Camera *>(dev);
}

/* The webcam's node number is not fixed: the G-Scalers and the video codec
 * also register /dev/video* nodes. */
static int openWebcam() {
    for (int i = 0; i < 32; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/video%d", i);
        int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        struct v4l2_capability cap;
        memset(&cap, 0, sizeof(cap));
        if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0 &&
            !strcmp((const char *)cap.driver, "uvcvideo") &&
            (cap.capabilities & V4L2_CAP_VIDEO_CAPTURE)) {
            struct v4l2_fmtdesc desc;
            memset(&desc, 0, sizeof(desc));
            desc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            if (ioctl(fd, VIDIOC_ENUM_FMT, &desc) == 0) return fd;
        }
        close(fd);
    }
    ALOGE("no webcam found");
    return -1;
}

/* The middle 640x360 of a 640x480 YUYV picture, twice as large. */
static void scaleTo720(const uint8_t *src, uint8_t *dst) {
    const int inLine = 640 * 2, outLine = 1280 * 2;
    for (int row = 0; row < 360; row++) {
        const uint8_t *s = src + (60 + row) * inLine;
        uint8_t *d = dst + row * 2 * outLine;
        for (int x = 0; x < 640; x += 2, s += 4, d += 8) {
            int next = (x < 638) ? s[4] : s[2];
            d[0] = s[0]; d[1] = s[1]; d[2] = (s[0] + s[2] + 1) / 2; d[3] = s[3];
            d[4] = s[2]; d[5] = s[1]; d[6] = (s[2] + next + 1) / 2; d[7] = s[3];
        }
    }
    /* the lines in between */
    for (int row = 1; row < 720; row += 2) {
        uint8_t *d = dst + row * outLine;
        const uint8_t *above = d - outLine;
        const uint8_t *below = (row < 719) ? d + outLine : above;
        for (int i = 0; i < outLine; i++) d[i] = (above[i] + below[i] + 1) / 2;
    }
}

static void stopStream(Camera *c) {
    if (c->streaming) {
        int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        ioctl(c->fd, VIDIOC_STREAMOFF, &type);
        c->streaming = false;
    }
    for (int i = 0; i < NUM_CAPTURE; i++) {
        if (c->map[i]) munmap(c->map[i], c->mapLength[i]);
        c->map[i] = NULL;
    }
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    ioctl(c->fd, VIDIOC_REQBUFS, &req);
}

static int startStream(Camera *c) {
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    /* what the webcam is asked for */
    int width = c->width > 640 ? 640 : c->width;
    int height = c->width > 640 ? 480 : c->height;
    fmt.fmt.pix.width = width;
    fmt.fmt.pix.height = height;
    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;
    if (ioctl(c->fd, VIDIOC_S_FMT, &fmt) < 0 ||
        (int)fmt.fmt.pix.width != width || (int)fmt.fmt.pix.height != height) {
        ALOGE("webcam refused %dx%d: %s", width, height, strerror(errno));
        return -EINVAL;
    }
    if (c->width > 640) {
        if (!c->scaled) c->scaled = (uint8_t *)malloc(1280 * 720 * 2);
        if (!c->scaled) return -ENOMEM;
    }

    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = NUM_CAPTURE;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(c->fd, VIDIOC_REQBUFS, &req) < 0 || req.count < 2) return -EIO;

    for (unsigned i = 0; i < req.count && i < NUM_CAPTURE; i++) {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.index = i;
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        if (ioctl(c->fd, VIDIOC_QUERYBUF, &buf) < 0) return -EIO;
        void *p = mmap(NULL, buf.length, PROT_READ, MAP_SHARED, c->fd, buf.m.offset);
        if (p == MAP_FAILED) return -ENOMEM;
        c->map[i] = p;
        c->mapLength[i] = buf.length;
        if (ioctl(c->fd, VIDIOC_QBUF, &buf) < 0) return -EIO;
    }

    int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(c->fd, VIDIOC_STREAMON, &type) < 0) {
        ALOGE("STREAMON: %s", strerror(errno));
        return -EIO;
    }
    c->streaming = true;
    return 0;
}

/* Planar 4:2:0. u and v point at the two chroma planes of the destination. */
static void yuyvToPlanar(const uint8_t *src, int w, int h, uint8_t *y, int yStride,
                         uint8_t *u, uint8_t *v, int cStride) {
    for (int row = 0; row < h; row += 2) {
        const uint8_t *s0 = src + row * w * 2;
        const uint8_t *s1 = s0 + w * 2;
        uint8_t *y0 = y + row * yStride;
        uint8_t *y1 = y0 + yStride;
        uint8_t *up = u + (row / 2) * cStride;
        uint8_t *vp = v + (row / 2) * cStride;
        for (int x = 0; x < w; x += 2) {
            *y0++ = s0[0];
            *y0++ = s0[2];
            *y1++ = s1[0];
            *y1++ = s1[2];
            *up++ = s0[1];
            *vp++ = s0[3];
            s0 += 4;
            s1 += 4;
        }
    }
}

static void yuyvToNv21(const uint8_t *src, int w, int h, uint8_t *dst) {
    uint8_t *y = dst;
    uint8_t *vu = dst + w * h;
    for (int row = 0; row < h; row++) {
        const uint8_t *s = src + row * w * 2;
        for (int x = 0; x < w; x += 2) {
            *y++ = s[0];
            *y++ = s[2];
            if (!(row & 1)) {
                *vu++ = s[3];
                *vu++ = s[1];
            }
            s += 4;
        }
    }
}

/* Android's YV12: 16-byte aligned strides, V before U. */
static size_t yv12Size(int w, int h) {
    return ALIGN16(w) * h + ALIGN16(ALIGN16(w) / 2) * h;
}

static void yuyvToYv12(const uint8_t *src, int w, int h, uint8_t *dst, int yStride,
                       int bufferHeight) {
    int cStride = ALIGN16(yStride / 2);
    uint8_t *v = dst + yStride * bufferHeight;
    uint8_t *u = v + cStride * (bufferHeight / 2);
    yuyvToPlanar(src, w, h, dst, yStride, u, v, cStride);
}

static void showPreview(Camera *c, const uint8_t *frame) {
    preview_stream_ops_t *win = c->window;
    if (!win) return;
    if (!c->windowConfigured) {
        int undequeued = 2;
        win->get_min_undequeued_buffer_count(win, &undequeued);
        if (win->set_usage(win, GRALLOC_USAGE_SW_WRITE_OFTEN) ||
            win->set_buffers_geometry(win, c->width, c->height, HAL_PIXEL_FORMAT_YV12) ||
            win->set_buffer_count(win, undequeued + 3)) {
            ALOGE("cannot configure the preview window");
            return;
        }
        c->windowConfigured = true;
    }

    buffer_handle_t *buffer = NULL;
    int stride = 0;
    if (win->dequeue_buffer(win, &buffer, &stride) || !buffer) return;
    void *vaddr = NULL;
    if (c->gralloc->lock(c->gralloc, *buffer, GRALLOC_USAGE_SW_WRITE_OFTEN,
                         0, 0, c->width, c->height, &vaddr) || !vaddr) {
        win->cancel_buffer(win, buffer);
        return;
    }
    yuyvToYv12(frame, c->width, c->height, (uint8_t *)vaddr, stride, c->height);
    c->gralloc->unlock(c->gralloc, *buffer);
    win->set_timestamp(win, systemTime(SYSTEM_TIME_MONOTONIC));
    win->enqueue_buffer(win, buffer);
}

static void sendPreviewFrame(Camera *c, const uint8_t *frame) {
    if (!(c->messages & CAMERA_MSG_PREVIEW_FRAME) || !c->data) return;
    size_t size = c->previewNv21 ? c->width * c->height * 3 / 2
                                 : yv12Size(c->width, c->height);
    if (!c->callbackMemory || c->callbackSize != size) {
        if (c->callbackMemory) c->callbackMemory->release(c->callbackMemory);
        c->callbackMemory = c->requestMemory(-1, size, NUM_CALLBACK, c->user);
        c->callbackSize = size;
        if (!c->callbackMemory) return;
    }
    int index = c->callbackNext;
    c->callbackNext = (index + 1) % NUM_CALLBACK;
    uint8_t *dst = (uint8_t *)c->callbackMemory->data + index * size;
    if (c->previewNv21)
        yuyvToNv21(frame, c->width, c->height, dst);
    else
        yuyvToYv12(frame, c->width, c->height, dst, ALIGN16(c->width), c->height);
    c->data(CAMERA_MSG_PREVIEW_FRAME, c->callbackMemory, index, NULL, c->user);
}

/* Recording frames are I420, as announced by video-frame-format=yuv420p. */
static void sendVideoFrame(Camera *c, const uint8_t *frame) {
    size_t size = c->width * c->height * 3 / 2;
    pthread_mutex_lock(&c->lock);
    int index = -1;
    if (c->recording && (c->messages & CAMERA_MSG_VIDEO_FRAME)) {
        if (!c->videoMemory || c->videoSize != size) {
            if (c->videoMemory) c->videoMemory->release(c->videoMemory);
            c->videoMemory = c->requestMemory(-1, size, NUM_VIDEO, c->user);
            c->videoSize = size;
            memset(c->videoBusy, 0, sizeof(c->videoBusy));
        }
        for (int i = 0; c->videoMemory && i < NUM_VIDEO; i++) {
            if (!c->videoBusy[i]) {
                c->videoBusy[i] = true;
                index = i;
                break;
            }
        }
    }
    pthread_mutex_unlock(&c->lock);
    if (index < 0) return;

    uint8_t *y = (uint8_t *)c->videoMemory->data + index * size;
    uint8_t *u = y + c->width * c->height;
    uint8_t *v = u + c->width * c->height / 4;
    yuyvToPlanar(frame, c->width, c->height, y, c->width, u, v, c->width / 2);
    c->dataTimestamp(systemTime(SYSTEM_TIME_MONOTONIC), CAMERA_MSG_VIDEO_FRAME,
                     c->videoMemory, index, c->user);
}

static void sendPicture(Camera *c, const uint8_t *frame) {
    struct jpeg_compress_struct cinfo;
    struct jpeg_error_mgr jerr;
    unsigned char *out = NULL;
    unsigned long outSize = 0;
    uint8_t *row = (uint8_t *)malloc(c->width * 3);
    if (!row) return;

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_compress(&cinfo);
    jpeg_mem_dest(&cinfo, &out, &outSize);
    cinfo.image_width = c->width;
    cinfo.image_height = c->height;
    cinfo.input_components = 3;
    cinfo.in_color_space = JCS_YCbCr;
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, c->jpegQuality, TRUE);
    jpeg_start_compress(&cinfo, TRUE);
    while (cinfo.next_scanline < cinfo.image_height) {
        const uint8_t *s = frame + cinfo.next_scanline * c->width * 2;
        for (int x = 0; x < c->width; x += 2, s += 4) {
            uint8_t *d = row + x * 3;
            d[0] = s[0]; d[1] = s[1]; d[2] = s[3];
            d[3] = s[2]; d[4] = s[1]; d[5] = s[3];
        }
        JSAMPROW rows[1] = { row };
        jpeg_write_scanlines(&cinfo, rows, 1);
    }
    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
    free(row);

    if ((c->messages & CAMERA_MSG_SHUTTER) && c->notify)
        c->notify(CAMERA_MSG_SHUTTER, 0, 0, c->user);
    if ((c->messages & CAMERA_MSG_RAW_IMAGE_NOTIFY) && c->notify)
        c->notify(CAMERA_MSG_RAW_IMAGE_NOTIFY, 0, 0, c->user);
    if ((c->messages & CAMERA_MSG_COMPRESSED_IMAGE) && c->data) {
        camera_memory_t *mem = c->requestMemory(-1, outSize, 1, c->user);
        if (mem) {
            memcpy(mem->data, out, outSize);
            c->data(CAMERA_MSG_COMPRESSED_IMAGE, mem, 0, NULL, c->user);
            mem->release(mem);
        }
    }
    free(out);
}

/*
 * The frame loop. CameraService holds its own lock while it calls stop_preview
 * or stop_recording (which wait for this thread), but it disables the message
 * first, so a callback waiting for that lock is dropped.
 */
static void *frameThread(void *arg) {
    Camera *c = (Camera *)arg;
    while (!c->stop) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(c->fd, &fds);
        struct timeval timeout = { 0, 200000 };
        if (select(c->fd + 1, &fds, NULL, NULL, &timeout) <= 0) continue;

        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        if (ioctl(c->fd, VIDIOC_DQBUF, &buf) < 0) {
            if (errno == EAGAIN) continue;
            ALOGE("DQBUF: %s", strerror(errno));
            if (c->notify && (c->messages & CAMERA_MSG_ERROR))
                c->notify(CAMERA_MSG_ERROR, CAMERA_ERROR_UNKNOWN, 0, c->user);
            break;
        }
        const uint8_t *frame = (const uint8_t *)c->map[buf.index];
        unsigned needed = c->width > 640 ? 640 * 480 * 2 : c->width * c->height * 2;
        bool complete = buf.bytesused >= needed;
        if (complete && c->width > 640) {
            scaleTo720(frame, c->scaled);
            frame = c->scaled;
        }
        if (complete) {
            pthread_mutex_lock(&c->windowLock);
            showPreview(c, frame);
            pthread_mutex_unlock(&c->windowLock);
            sendPreviewFrame(c, frame);
            sendVideoFrame(c, frame);
            if (c->takePicture) {
                c->takePicture = false;
                /* before the callbacks: the app may restart the preview in them */
                c->previewing = false;
                sendPicture(c, frame);
                break;
            }
        }
        ioctl(c->fd, VIDIOC_QBUF, &buf);
    }
    return NULL;
}

static void stopThread(Camera *c) {
    if (c->threadRunning) {
        c->stop = true;
        pthread_join(c->thread, NULL);
        c->threadRunning = false;
    }
    c->previewing = false;
    stopStream(c);
}

static int startThread(Camera *c) {
    int ret = startStream(c);
    if (ret) {
        stopStream(c);
        return ret;
    }
    c->stop = false;
    if (pthread_create(&c->thread, NULL, frameThread, c)) {
        stopStream(c);
        return -ENOMEM;
    }
    c->threadRunning = true;
    c->previewing = true;
    return 0;
}

static int setPreviewWindow(camera_device_t *dev, preview_stream_ops_t *window) {
    Camera *c = toCamera(dev);
    pthread_mutex_lock(&c->windowLock);
    c->window = window;
    c->windowConfigured = false;
    pthread_mutex_unlock(&c->windowLock);
    return 0;
}

static void setCallbacks(camera_device_t *dev, camera_notify_callback notify,
                         camera_data_callback data,
                         camera_data_timestamp_callback dataTimestamp,
                         camera_request_memory requestMemory, void *user) {
    Camera *c = toCamera(dev);
    c->notify = notify;
    c->data = data;
    c->dataTimestamp = dataTimestamp;
    c->requestMemory = requestMemory;
    c->user = user;
}

static void enableMsgType(camera_device_t *dev, int32_t type) {
    toCamera(dev)->messages |= type;
}

static void disableMsgType(camera_device_t *dev, int32_t type) {
    toCamera(dev)->messages &= ~type;
}

static int msgTypeEnabled(camera_device_t *dev, int32_t type) {
    return (toCamera(dev)->messages & type) == type;
}

static void applyParameters(Camera *c);

static int startPreview(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    if (c->threadRunning) stopThread(c);
    applyParameters(c);
    c->windowConfigured = false;
    c->takePicture = false;
    return startThread(c);
}

static void stopPreview(camera_device_t *dev) {
    stopThread(toCamera(dev));
}

static int previewEnabled(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    return c->previewing;
}

static int storeMetaData(camera_device_t *, int enable) {
    return enable ? -EINVAL : 0;
}

static int startRecording(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    pthread_mutex_lock(&c->lock);
    memset(c->videoBusy, 0, sizeof(c->videoBusy));
    c->recording = true;
    pthread_mutex_unlock(&c->lock);
    return c->threadRunning ? 0 : startThread(c);
}

static void stopRecording(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    pthread_mutex_lock(&c->lock);
    c->recording = false;
    pthread_mutex_unlock(&c->lock);
}

static int recordingEnabled(camera_device_t *dev) {
    return toCamera(dev)->recording;
}

static void releaseRecordingFrame(camera_device_t *dev, const void *opaque) {
    Camera *c = toCamera(dev);
    pthread_mutex_lock(&c->lock);
    if (c->videoMemory && c->videoSize) {
        ptrdiff_t offset = (const uint8_t *)opaque - (const uint8_t *)c->videoMemory->data;
        if (offset >= 0 && offset / c->videoSize < NUM_VIDEO)
            c->videoBusy[offset / c->videoSize] = false;
    }
    pthread_mutex_unlock(&c->lock);
}

static int autoFocus(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    /* fixed focus: always done */
    if (c->notify && (c->messages & CAMERA_MSG_FOCUS))
        c->notify(CAMERA_MSG_FOCUS, 1, 0, c->user);
    return 0;
}

static int cancelAutoFocus(camera_device_t *) {
    return 0;
}

/* Stills have the preview's size; the frame thread makes the JPEG. */
static int takePicture(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    c->takePicture = true;
    return c->threadRunning ? 0 : startThread(c);
}

static int cancelPicture(camera_device_t *dev) {
    toCamera(dev)->takePicture = false;
    return 0;
}

static const char *kDefaultParameters =
    "preview-size=640x480;preview-size-values=1280x720,640x480,320x240;"
    "preview-format=yuv420sp;preview-format-values=yuv420sp,yuv420p;"
    "preview-frame-rate=30;preview-frame-rate-values=30,15;"
    "preview-fps-range=15000,30000;preview-fps-range-values=(15000,30000);"
    "picture-size=640x480;picture-size-values=1280x720,640x480;"
    "picture-format=jpeg;picture-format-values=jpeg;"
    "jpeg-quality=90;jpeg-thumbnail-quality=90;"
    "jpeg-thumbnail-width=0;jpeg-thumbnail-height=0;jpeg-thumbnail-size-values=0x0;"
    "video-frame-format=yuv420p;"
    "focus-mode=fixed;focus-mode-values=fixed;focal-length=2.8;"
    "focus-distances=0.5,1.0,Infinity;"
    "horizontal-view-angle=60;vertical-view-angle=47;"
    "exposure-compensation=0;exposure-compensation-step=0;"
    "max-exposure-compensation=0;min-exposure-compensation=0;"
    "whitebalance=auto;whitebalance-values=auto;rotation=0;"
    "zoom-supported=false;video-snapshot-supported=false";

/* "a=1;b=2" lookup */
static bool getValue(const char *params, const char *key, char *out, size_t size) {
    size_t keyLength = strlen(key);
    for (const char *p = params; p && *p; ) {
        const char *end = strchr(p, ';');
        size_t length = end ? (size_t)(end - p) : strlen(p);
        if (length > keyLength && p[keyLength] == '=' && !strncmp(p, key, keyLength)) {
            size_t n = length - keyLength - 1;
            if (n >= size) n = size - 1;
            memcpy(out, p + keyLength + 1, n);
            out[n] = 0;
            return true;
        }
        p = end ? end + 1 : NULL;
    }
    return false;
}

static bool validSize(int w, int h) {
    return (w == 640 && h == 480) || (w == 320 && h == 240) ||
           (w == 1280 && h == 720);
}

static void applyParameters(Camera *c) {
    char value[64];
    int w, h;
    if (getValue(c->parameters, "preview-size", value, sizeof(value)) &&
        sscanf(value, "%dx%d", &w, &h) == 2 && validSize(w, h)) {
        c->width = w;
        c->height = h;
    }
    if (getValue(c->parameters, "preview-format", value, sizeof(value)))
        c->previewNv21 = strcmp(value, "yuv420p") != 0;
    if (getValue(c->parameters, "jpeg-quality", value, sizeof(value)))
        c->jpegQuality = atoi(value) > 0 ? atoi(value) : 90;
}

static int setParameters(camera_device_t *dev, const char *params) {
    Camera *c = toCamera(dev);
    char value[64];
    int w, h;
    if (getValue(params, "preview-size", value, sizeof(value)) &&
        (sscanf(value, "%dx%d", &w, &h) != 2 || !validSize(w, h)))
        return -EINVAL;
    free(c->parameters);
    c->parameters = strdup(params);
    /* a new size takes effect at the next start of the preview */
    if (!c->threadRunning) applyParameters(c);
    return 0;
}

static char *getParameters(camera_device_t *dev) {
    return strdup(toCamera(dev)->parameters);
}

static void putParameters(camera_device_t *, char *params) {
    free(params);
}

static int sendCommand(camera_device_t *, int32_t, int32_t, int32_t) {
    return -EINVAL;
}

static void release(camera_device_t *dev) {
    Camera *c = toCamera(dev);
    stopThread(c);
    c->window = NULL;
}

static int dumpCamera(camera_device_t *, int) {
    return 0;
}

static int closeDevice(hw_device_t *device) {
    Camera *c = reinterpret_cast<Camera *>(device);
    stopThread(c);
    if (c->callbackMemory) c->callbackMemory->release(c->callbackMemory);
    if (c->videoMemory) c->videoMemory->release(c->videoMemory);
    close(c->fd);
    pthread_mutex_destroy(&c->lock);
    pthread_mutex_destroy(&c->windowLock);
    free(c->parameters);
    free(c->scaled);
    free(c);
    return 0;
}

static camera_device_ops_t gOps;

static int openDevice(const hw_module_t *module, const char *id, hw_device_t **device) {
    if (strcmp(id, "0")) return -EINVAL;

    Camera *c = (Camera *)calloc(1, sizeof(Camera));
    if (!c) return -ENOMEM;
    if (hw_get_module(GRALLOC_HARDWARE_MODULE_ID, (const hw_module_t **)&c->gralloc) ||
        (c->fd = openWebcam()) < 0) {
        free(c);
        return -ENODEV;
    }
    pthread_mutex_init(&c->lock, NULL);
    pthread_mutex_init(&c->windowLock, NULL);
    c->width = 640;
    c->height = 480;
    c->jpegQuality = 90;
    c->previewNv21 = true;
    c->parameters = strdup(kDefaultParameters);

    gOps.set_preview_window = setPreviewWindow;
    gOps.set_callbacks = setCallbacks;
    gOps.enable_msg_type = enableMsgType;
    gOps.disable_msg_type = disableMsgType;
    gOps.msg_type_enabled = msgTypeEnabled;
    gOps.start_preview = startPreview;
    gOps.stop_preview = stopPreview;
    gOps.preview_enabled = previewEnabled;
    gOps.store_meta_data_in_buffers = storeMetaData;
    gOps.start_recording = startRecording;
    gOps.stop_recording = stopRecording;
    gOps.recording_enabled = recordingEnabled;
    gOps.release_recording_frame = releaseRecordingFrame;
    gOps.auto_focus = autoFocus;
    gOps.cancel_auto_focus = cancelAutoFocus;
    gOps.take_picture = takePicture;
    gOps.cancel_picture = cancelPicture;
    gOps.set_parameters = setParameters;
    gOps.get_parameters = getParameters;
    gOps.put_parameters = putParameters;
    gOps.send_command = sendCommand;
    gOps.release = release;
    gOps.dump = dumpCamera;

    c->device.common.tag = HARDWARE_DEVICE_TAG;
    c->device.common.version = CAMERA_DEVICE_API_VERSION_1_0;
    c->device.common.module = const_cast<hw_module_t *>(module);
    c->device.common.close = closeDevice;
    c->device.ops = &gOps;
    *device = &c->device.common;
    return 0;
}

static int getNumberOfCameras() {
    return 1;
}

static int getCameraInfo(int id, struct camera_info *info) {
    if (id != 0) return -EINVAL;
    memset(info, 0, sizeof(*info));
    /* the stock camera app gives up without a "back" camera */
    info->facing = CAMERA_FACING_BACK;
    info->orientation = 0;
    info->device_version = CAMERA_DEVICE_API_VERSION_1_0;
    return 0;
}

static struct hw_module_methods_t gMethods;

static struct camera_module makeModule() {
    camera_module_t m;
    memset(&m, 0, sizeof(m));
    gMethods.open = openDevice;
    m.common.tag = HARDWARE_MODULE_TAG;
    m.common.module_api_version = CAMERA_MODULE_API_VERSION_1_0;
    m.common.hal_api_version = HARDWARE_HAL_API_VERSION;
    m.common.id = CAMERA_HARDWARE_MODULE_ID;
    m.common.name = "snow webcam";
    m.common.author = "android-snow";
    m.common.methods = &gMethods;
    m.get_number_of_cameras = getNumberOfCameras;
    m.get_camera_info = getCameraInfo;
    return m;
}

camera_module_t HAL_MODULE_INFO_SYM = makeModule();
