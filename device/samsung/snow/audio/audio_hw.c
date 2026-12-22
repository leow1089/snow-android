/*
 * Audio HAL for snow (Samsung XE303C12): one tinyalsa card, max98095 codec.
 * 48 kHz stereo 16-bit both ways. Speaker, headphones and microphones.
 */
#define LOG_TAG "audio_snow"

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <cutils/log.h>
#include <cutils/properties.h>
#include <cutils/str_parms.h>
#include <hardware/audio.h>
#include <hardware/hardware.h>
#include <system/audio.h>
#include <tinyalsa/asoundlib.h>

#define CARD 0
#define DEVICE 0
#define RATE 48000
#define PERIOD 1024
#define PERIODS 4

struct snow_dev {
    struct audio_hw_device hw;
    pthread_mutex_t lock;
    bool mic_mute;
    audio_devices_t out_dev;
    audio_devices_t in_dev;
    char jack_applied[PROPERTY_VALUE_MAX];
    char hdmi_applied[PROPERTY_VALUE_MAX];
};

struct snow_out {
    struct audio_stream_out stream;
    struct snow_dev *dev;
    struct pcm *pcm;
    uint64_t written;
};

struct snow_in {
    struct audio_stream_in stream;
    struct snow_dev *dev;
    struct pcm *pcm;
};

/* ---- mixer ---- */

static void set_ctl(struct mixer *m, const char *name, int value)
{
    struct mixer_ctl *c = mixer_get_ctl_by_name(m, name);
    unsigned int i;

    if (!c) {
        ALOGW("no mixer control '%s'", name);
        return;
    }
    for (i = 0; i < mixer_ctl_get_num_values(c); i++)
        mixer_ctl_set_value(c, i, value);
}

static void set_percent(struct mixer *m, const char *name, int percent)
{
    struct mixer_ctl *c = mixer_get_ctl_by_name(m, name);
    unsigned int i;

    if (!c) {
        ALOGW("no mixer control '%s'", name);
        return;
    }
    for (i = 0; i < mixer_ctl_get_num_values(c); i++)
        mixer_ctl_set_percent(c, i, percent);
}

static void hdmi_state(char *setting, char *mode)
{
    property_get("persist.audio.snow.hdmi", setting, "tv");
    property_get("sys.snow.hdmi_mode", mode, "");
}

static void apply_routes(struct snow_dev *d)
{
    struct mixer *m = mixer_open(CARD);
    bool headphones = d->out_dev &
            (AUDIO_DEVICE_OUT_WIRED_HEADSET | AUDIO_DEVICE_OUT_WIRED_HEADPHONE);
    bool headset_mic = d->in_dev == AUDIO_DEVICE_IN_WIRED_HEADSET;
    char jack[PROPERTY_VALUE_MAX];

    /* Settings > Sound > Headphone jack */
    property_get("persist.audio.snow.jack", jack, "auto");
    if (!strcmp(jack, "headset") && headphones) {
        headset_mic = true;
    } else if (!strcmp(jack, "headphones")) {
        headset_mic = false;
    } else if (!strcmp(jack, "mic")) {
        headphones = false;
        headset_mic = true;
    }

    /* Settings > Sound > HDMI sound. The kernel feeds HDMI from the same
     * stream as the codec, so this only switches the two outputs. */
    char hdmi[PROPERTY_VALUE_MAX], mode[PROPERTY_VALUE_MAX];
    hdmi_state(hdmi, mode);
    bool to_tv = mode[0] && strcmp(hdmi, "laptop");
    bool speakers = !headphones && !(mode[0] && !strcmp(hdmi, "tv"));
    snprintf(d->hdmi_applied, sizeof(d->hdmi_applied), "%.40s %.40s", hdmi, mode);

    ALOGI("routes: setting=%s out=0x%x in=0x%x headphones=%d headset_mic=%d",
          jack, d->out_dev, d->in_dev, headphones, headset_mic);
    strcpy(d->jack_applied, jack);
    if (!m) {
        ALOGE("cannot open mixer");
        return;
    }
    set_ctl(m, "HDMI Playback Switch", to_tv);
    set_ctl(m, "Left Speaker Mixer Left DAC1 Switch", speakers);
    set_ctl(m, "Right Speaker Mixer Right DAC1 Switch", speakers);
    set_ctl(m, "Speaker Switch", speakers);
    set_ctl(m, "Left Headphone Mixer Left DAC1 Switch", headphones);
    set_ctl(m, "Right Headphone Mixer Right DAC1 Switch", headphones);
    set_ctl(m, "Headphone Switch", headphones);
    /* kept below full scale to be gentle on the small speakers */
    set_percent(m, "Speaker Volume", 70);
    set_percent(m, "Headphone Volume", 65);

    /* The built-in microphone is digital (DMIC1); the jack's is analog (MIC2).
     * While DMIC1 is on, the codec records from it whatever the mixer says. */
    set_ctl(m, "DMIC1 Left Capture Switch", !headset_mic);
    set_ctl(m, "DMIC1 Right Capture Switch", !headset_mic);
    set_ctl(m, "Left ADC Mixer MIC1 Switch", !headset_mic);
    set_ctl(m, "Right ADC Mixer MIC1 Switch", !headset_mic);
    set_ctl(m, "Left ADC Mixer MIC2 Switch", headset_mic);
    set_ctl(m, "Right ADC Mixer MIC2 Switch", headset_mic);
    /* the "External MIC" selector never reaches the codec; this switch does */
    set_ctl(m, "MIC2 External Mic Switch", headset_mic);
    set_ctl(m, "MIC2 Boost Volume", 1); /* +20 dB */
    set_percent(m, "MIC1 Volume", 75);
    set_percent(m, "MIC2 Volume", 75);
    set_percent(m, "ADCL Volume", 80);
    set_percent(m, "ADCR Volume", 80);
    mixer_close(m);
}

static struct pcm *open_pcm(unsigned int flags)
{
    struct pcm_config config;
    struct pcm *pcm;

    memset(&config, 0, sizeof(config));
    config.channels = 2;
    config.rate = RATE;
    config.period_size = PERIOD;
    config.period_count = PERIODS;
    config.format = PCM_FORMAT_S16_LE;
    pcm = pcm_open(CARD, DEVICE, flags, &config);
    if (!pcm || !pcm_is_ready(pcm)) {
        ALOGE("pcm_open: %s", pcm ? pcm_get_error(pcm) : "no memory");
        if (pcm)
            pcm_close(pcm);
        return NULL;
    }
    return pcm;
}

static int routing_from(const char *kvpairs, audio_devices_t *device)
{
    struct str_parms *parms = str_parms_create_str(kvpairs);
    int value, found = 0;

    if (str_parms_get_int(parms, AUDIO_PARAMETER_STREAM_ROUTING, &value) >= 0 &&
            value != 0) {
        *device = (audio_devices_t)value;
        found = 1;
    }
    str_parms_destroy(parms);
    return found;
}

/* ---- common stream functions ---- */

static uint32_t stream_rate(const struct audio_stream *s) { (void)s; return RATE; }
static int stream_set_rate(struct audio_stream *s, uint32_t r) { (void)s; (void)r; return -ENOSYS; }
static size_t stream_buffer_size(const struct audio_stream *s) { (void)s; return PERIOD * 4; }
static audio_format_t stream_format(const struct audio_stream *s) { (void)s; return AUDIO_FORMAT_PCM_16_BIT; }
static int stream_set_format(struct audio_stream *s, audio_format_t f) { (void)s; (void)f; return -ENOSYS; }
static int stream_dump(const struct audio_stream *s, int fd) { (void)s; (void)fd; return 0; }
static char *stream_get_parameters(const struct audio_stream *s, const char *k) { (void)s; (void)k; return strdup(""); }
static int stream_effect(const struct audio_stream *s, effect_handle_t e) { (void)s; (void)e; return 0; }

/* ---- output ---- */

static audio_channel_mask_t out_channels(const struct audio_stream *s) { (void)s; return AUDIO_CHANNEL_OUT_STEREO; }
static audio_devices_t out_get_device(const struct audio_stream *s) { return ((struct snow_out *)s)->dev->out_dev; }
static int out_set_device(struct audio_stream *s, audio_devices_t d) { (void)s; (void)d; return 0; }

static int out_standby(struct audio_stream *s)
{
    struct snow_out *out = (struct snow_out *)s;

    pthread_mutex_lock(&out->dev->lock);
    if (out->pcm) {
        pcm_close(out->pcm);
        out->pcm = NULL;
    }
    pthread_mutex_unlock(&out->dev->lock);
    return 0;
}

static int out_set_parameters(struct audio_stream *s, const char *kvpairs)
{
    struct snow_out *out = (struct snow_out *)s;
    audio_devices_t device;

    if (routing_from(kvpairs, &device)) {
        pthread_mutex_lock(&out->dev->lock);
        out->dev->out_dev = device;
        apply_routes(out->dev);
        pthread_mutex_unlock(&out->dev->lock);
    }
    return 0;
}

static uint32_t out_latency(const struct audio_stream_out *s) { (void)s; return PERIOD * PERIODS * 1000 / RATE; }
static int out_set_volume(struct audio_stream_out *s, float l, float r) { (void)s; (void)l; (void)r; return -ENOSYS; }

static ssize_t out_write(struct audio_stream_out *s, const void *buffer, size_t bytes)
{
    struct snow_out *out = (struct snow_out *)s;
    int err = 0;

    pthread_mutex_lock(&out->dev->lock);
    /* a change in Settings takes effect while sound is playing */
    {
        char jack[PROPERTY_VALUE_MAX];
        property_get("persist.audio.snow.jack", jack, "auto");
        if (out->pcm && strcmp(jack, out->dev->jack_applied))
            apply_routes(out->dev);

        char hdmi[PROPERTY_VALUE_MAX], mode[PROPERTY_VALUE_MAX], now[PROPERTY_VALUE_MAX];
        hdmi_state(hdmi, mode);
        snprintf(now, sizeof(now), "%.40s %.40s", hdmi, mode);
        if (out->pcm && strcmp(now, out->dev->hdmi_applied)) {
            pcm_close(out->pcm); /* HDMI audio starts with the stream */
            out->pcm = NULL;
        }
    }
    if (!out->pcm) {
        apply_routes(out->dev);
        /* Android reads the play position against the monotonic clock */
        out->pcm = open_pcm(PCM_OUT | PCM_MONOTONIC);
    }
    if (out->pcm)
        err = pcm_write(out->pcm, buffer, bytes);
    else
        err = -ENODEV;
    out->written += bytes / 4;
    pthread_mutex_unlock(&out->dev->lock);

    /* keep real time even when the card is unusable */
    if (err)
        usleep((useconds_t)(bytes / 4) * 1000000 / RATE);
    return bytes;
}

static int out_render_position(const struct audio_stream_out *s, uint32_t *frames) { (void)s; (void)frames; return -EINVAL; }

static int out_presentation_position(const struct audio_stream_out *s, uint64_t *frames,
                                     struct timespec *timestamp)
{
    struct snow_out *out = (struct snow_out *)s;
    unsigned int avail;
    int ret = -ENODATA;

    pthread_mutex_lock(&out->dev->lock);
    if (out->pcm && pcm_get_htimestamp(out->pcm, &avail, timestamp) == 0) {
        int64_t played = (int64_t)out->written - (PERIOD * PERIODS - avail);
        if (played >= 0) {
            *frames = played;
            ret = 0;
        }
    }
    pthread_mutex_unlock(&out->dev->lock);
    return ret;
}

/* ---- input ---- */

static audio_channel_mask_t in_channels(const struct audio_stream *s) { (void)s; return AUDIO_CHANNEL_IN_STEREO; }
static audio_devices_t in_get_device(const struct audio_stream *s) { return ((struct snow_in *)s)->dev->in_dev; }
static int in_set_device(struct audio_stream *s, audio_devices_t d) { (void)s; (void)d; return 0; }

static int in_standby(struct audio_stream *s)
{
    struct snow_in *in = (struct snow_in *)s;

    pthread_mutex_lock(&in->dev->lock);
    if (in->pcm) {
        pcm_close(in->pcm);
        in->pcm = NULL;
    }
    pthread_mutex_unlock(&in->dev->lock);
    return 0;
}

static int in_set_parameters(struct audio_stream *s, const char *kvpairs)
{
    struct snow_in *in = (struct snow_in *)s;
    audio_devices_t device;

    if (routing_from(kvpairs, &device)) {
        pthread_mutex_lock(&in->dev->lock);
        in->dev->in_dev = device;
        apply_routes(in->dev);
        pthread_mutex_unlock(&in->dev->lock);
    }
    return 0;
}

static int in_set_gain(struct audio_stream_in *s, float g) { (void)s; (void)g; return 0; }
static uint32_t in_frames_lost(struct audio_stream_in *s) { (void)s; return 0; }

static ssize_t in_read(struct audio_stream_in *s, void *buffer, size_t bytes)
{
    struct snow_in *in = (struct snow_in *)s;
    int err;

    pthread_mutex_lock(&in->dev->lock);
    if (!in->pcm) {
        apply_routes(in->dev);
        in->pcm = open_pcm(PCM_IN);
    }
    err = in->pcm ? pcm_read(in->pcm, buffer, bytes) : -ENODEV;
    pthread_mutex_unlock(&in->dev->lock);

    if (err)
        usleep((useconds_t)(bytes / 4) * 1000000 / RATE);
    if (err || in->dev->mic_mute)
        memset(buffer, 0, bytes);
    return bytes;
}

/* ---- device ---- */

#define COMMON(c, channels, standby_fn, getdev, setdev, setparam) do { \
    (c)->get_sample_rate = stream_rate; \
    (c)->set_sample_rate = stream_set_rate; \
    (c)->get_buffer_size = stream_buffer_size; \
    (c)->get_channels = channels; \
    (c)->get_format = stream_format; \
    (c)->set_format = stream_set_format; \
    (c)->standby = standby_fn; \
    (c)->dump = stream_dump; \
    (c)->get_device = getdev; \
    (c)->set_device = setdev; \
    (c)->set_parameters = setparam; \
    (c)->get_parameters = stream_get_parameters; \
    (c)->add_audio_effect = stream_effect; \
    (c)->remove_audio_effect = stream_effect; \
} while (0)

static int open_output(struct audio_hw_device *dev, audio_io_handle_t handle,
                       audio_devices_t devices, audio_output_flags_t flags,
                       struct audio_config *config, struct audio_stream_out **stream,
                       const char *address)
{
    struct snow_out *out = calloc(1, sizeof(*out));

    (void)handle; (void)flags; (void)address;
    if (!out)
        return -ENOMEM;
    out->dev = (struct snow_dev *)dev;
    COMMON(&out->stream.common, out_channels, out_standby, out_get_device,
           out_set_device, out_set_parameters);
    out->stream.get_latency = out_latency;
    out->stream.set_volume = out_set_volume;
    out->stream.write = out_write;
    out->stream.get_render_position = out_render_position;
    out->stream.get_presentation_position = out_presentation_position;
    if (devices)
        out->dev->out_dev = devices;
    config->sample_rate = RATE;
    config->format = AUDIO_FORMAT_PCM_16_BIT;
    config->channel_mask = AUDIO_CHANNEL_OUT_STEREO;
    *stream = &out->stream;
    return 0;
}

static void close_output(struct audio_hw_device *dev, struct audio_stream_out *stream)
{
    (void)dev;
    out_standby(&stream->common);
    free(stream);
}

static int open_input(struct audio_hw_device *dev, audio_io_handle_t handle,
                      audio_devices_t devices, struct audio_config *config,
                      struct audio_stream_in **stream, audio_input_flags_t flags,
                      const char *address, audio_source_t source)
{
    struct snow_in *in;

    (void)handle; (void)flags; (void)address; (void)source;
    if (config->sample_rate != RATE || config->channel_mask != AUDIO_CHANNEL_IN_STEREO ||
            config->format != AUDIO_FORMAT_PCM_16_BIT) {
        config->sample_rate = RATE;
        config->channel_mask = AUDIO_CHANNEL_IN_STEREO;
        config->format = AUDIO_FORMAT_PCM_16_BIT;
        return -EINVAL;
    }
    in = calloc(1, sizeof(*in));
    if (!in)
        return -ENOMEM;
    in->dev = (struct snow_dev *)dev;
    COMMON(&in->stream.common, in_channels, in_standby, in_get_device,
           in_set_device, in_set_parameters);
    in->stream.set_gain = in_set_gain;
    in->stream.read = in_read;
    in->stream.get_input_frames_lost = in_frames_lost;
    if (devices)
        in->dev->in_dev = devices;
    *stream = &in->stream;
    return 0;
}

static void close_input(struct audio_hw_device *dev, struct audio_stream_in *stream)
{
    (void)dev;
    in_standby(&stream->common);
    free(stream);
}

static int init_check(const struct audio_hw_device *d) { (void)d; return 0; }
static int set_voice_volume(struct audio_hw_device *d, float v) { (void)d; (void)v; return 0; }
static int set_master_volume(struct audio_hw_device *d, float v) { (void)d; (void)v; return -ENOSYS; }
static int set_mode(struct audio_hw_device *d, audio_mode_t m) { (void)d; (void)m; return 0; }
static int set_mic_mute(struct audio_hw_device *d, bool m) { ((struct snow_dev *)d)->mic_mute = m; return 0; }
static int get_mic_mute(const struct audio_hw_device *d, bool *m) { *m = ((const struct snow_dev *)d)->mic_mute; return 0; }
static int dev_set_parameters(struct audio_hw_device *d, const char *k) { (void)d; (void)k; return 0; }
static char *dev_get_parameters(const struct audio_hw_device *d, const char *k) { (void)d; (void)k; return strdup(""); }
static size_t input_buffer_size(const struct audio_hw_device *d, const struct audio_config *c) { (void)d; (void)c; return PERIOD * 4; }
static int dev_dump(const struct audio_hw_device *d, int fd) { (void)d; (void)fd; return 0; }

static int dev_close(hw_device_t *device)
{
    free(device);
    return 0;
}

static int dev_open(const hw_module_t *module, const char *name, hw_device_t **device)
{
    struct snow_dev *d;

    if (strcmp(name, AUDIO_HARDWARE_INTERFACE))
        return -EINVAL;
    d = calloc(1, sizeof(*d));
    if (!d)
        return -ENOMEM;
    pthread_mutex_init(&d->lock, NULL);
    d->out_dev = AUDIO_DEVICE_OUT_SPEAKER;
    d->in_dev = AUDIO_DEVICE_IN_BUILTIN_MIC;
    d->hw.common.tag = HARDWARE_DEVICE_TAG;
    d->hw.common.version = AUDIO_DEVICE_API_VERSION_2_0;
    d->hw.common.module = (struct hw_module_t *)module;
    d->hw.common.close = dev_close;
    d->hw.init_check = init_check;
    d->hw.set_voice_volume = set_voice_volume;
    d->hw.set_master_volume = set_master_volume;
    d->hw.set_mode = set_mode;
    d->hw.set_mic_mute = set_mic_mute;
    d->hw.get_mic_mute = get_mic_mute;
    d->hw.set_parameters = dev_set_parameters;
    d->hw.get_parameters = dev_get_parameters;
    d->hw.get_input_buffer_size = input_buffer_size;
    d->hw.open_output_stream = open_output;
    d->hw.close_output_stream = close_output;
    d->hw.open_input_stream = open_input;
    d->hw.close_input_stream = close_input;
    d->hw.dump = dev_dump;
    *device = &d->hw.common;
    return 0;
}

static struct hw_module_methods_t methods = { .open = dev_open };

struct audio_module HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = AUDIO_MODULE_API_VERSION_0_1,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = AUDIO_HARDWARE_MODULE_ID,
        .name = "snow audio",
        .author = "snow port",
        .methods = &methods,
    },
};
