/*
 * Controlled SM-T230NU audio HAL test, deliberately bypassing media decoding.
 * Run only with explicit user approval and no competing audioserver playback.
 * A completed write does NOT establish audible output.
 */
#include <hardware/audio.h>
#include <hardware/hardware.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <time.h>
#include <unistd.h>
#include <cutils/properties.h>
#include <tinyalsa/asoundlib.h>

struct pcm_observation {
    unsigned long long hw, appl;
    long delay;
    char state[32];
    int valid;
};

static struct pcm_observation pcm_state(void)
{
    struct pcm_observation p = { .delay = -1 };
    char line[256];
    FILE *f = fopen("/proc/asound/card0/pcm0p/sub0/status", "r");
    if (!f) {
        printf("PCM status unavailable: %s\n", strerror(errno));
        return p;
    }
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "state: %31s", p.state) == 1) p.valid = 1;
        (void)sscanf(line, "hw_ptr : %llu", &p.hw);
        (void)sscanf(line, "appl_ptr : %llu", &p.appl);
        (void)sscanf(line, "delay : %ld", &p.delay);
    }
    fclose(f);
    printf("PCM state=%s hw_ptr=%llu appl_ptr=%llu delay=%ld valid=%d\n",
           p.state[0] ? p.state : "closed", p.hw, p.appl, p.delay, p.valid);
    return p;
}

static void read_file(const char *path)
{
    char buf[1024];
    FILE *f = fopen(path, "r");
    printf("FILE %s\n", path);
    if (!f) {
        printf("unavailable errno=%d (%s)\n", errno, strerror(errno));
        return;
    }
    while (fgets(buf, sizeof(buf), f)) fputs(buf, stdout);
    fclose(f);
}

static void snapshot(const char *phase)
{
    static const char *controls[] = {
        "PM805_CODEC_MAIN_POWERUP", "PM805_CODEC_SAI1_SETTING_1",
        "PM805_CODEC_SAI1_SETTING_2", "PM805_CODEC_DIGITAL_BLOCK_EN_1",
        "PM805_CODEC_DIGITAL_BLOCK_EN_2", "PM805_CODEC_PDM_SETTING_1",
        "PM805_CODEC_PDM_SETTING_2", "PM805_CODEC_VOL_CHANNLE_3_4_SEL",
        "PM805_CODEC_VOL_SEL_CHANNEL_3", "PM822_CLASS_D_1",
        "PM822_MIS_CLASS_D_1", "PM822_MIS_CLASS_D_2"
    };
    struct mixer *m;
    printf("\nSNAPSHOT %s\n", phase);
    (void)pcm_state();
    m = mixer_open(0);
    if (!m) {
        printf("mixer_open failed errno=%d (%s)\n", errno, strerror(errno));
    } else {
        for (size_t i = 0; i < sizeof(controls) / sizeof(controls[0]); ++i) {
            struct mixer_ctl *ctl = mixer_get_ctl_by_name(m, controls[i]);
            if (ctl) printf("MIXER %s=%d\n", controls[i], mixer_ctl_get_value(ctl, 0));
            else printf("MIXER %s absent\n", controls[i]);
        }
        mixer_close(m);
    }
    read_file("/proc/asound/card0/pcm0p/sub0/hw_params");
    read_file("/sys/devices/platform/sound/ssp_master");
    read_file("/sys/devices/platform/sound/gssp_master");
    read_file("/sys/kernel/debug/asoc/pxa-88pm805-dkb-hifi/pxa-ssp-dai.1/ssp");
    fflush(stdout);
}

static long long monotonic_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return -1;
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int drain_pcm(size_t submitted)
{
    const struct timespec poll_interval = { .tv_nsec = 10000000 };
    long long start = monotonic_ms();
    if (start < 0) return -errno;
    for (;;) {
        struct pcm_observation p = pcm_state();
        /* Observe actual ALSA consumption, not an estimated playback sleep. */
        if (p.valid && p.appl >= submitted && p.hw >= p.appl) return 0;
        if (!p.valid || (!strcmp(p.state, "PREPARED") && !p.hw)) return -EIO;
        if (monotonic_ms() - start >= 2000) return -ETIMEDOUT;
        nanosleep(&poll_interval, NULL);
    }
}

int main(int argc, char **argv)
{
    const hw_module_t *module = NULL;
    struct audio_hw_device *dev = NULL;
    struct audio_stream_out *out = NULL;
    struct audio_config config = {
        .sample_rate = 44100,
        .channel_mask = AUDIO_CHANNEL_OUT_STEREO,
        .format = AUDIO_FORMAT_PCM_16_BIT,
    };
    int status;
    size_t sent = 0;
    int16_t samples[512 * 2];
    char service[PROPERTY_VALUE_MAX];
    Dl_info identity;
    int dbfs = -30;
    double amplitude;

    if ((argc != 2 && argc != 3) || strcmp(argv[1], "--hal-play")) {
        fprintf(stderr, "Usage: %s --hal-play [level-dbfs]\n"
                "Explicit playback test: 3 seconds, stereo S16_LE/44100, "
                "440 Hz, default -30 dBFS (allowed -42..-18).\n"
                "No mixer/register writes by this tool.\n"
                "The vendor HAL applies its own existing routes/calibration.\n"
                "Requires audioserver stopped by the authorized operator.\n", argv[0]);
        return 2;
    }
    if (argc == 3) {
        char *end;
        long level = strtol(argv[2], &end, 10);
        if (!*argv[2] || *end || level < -42 || level > -18) return 2;
        dbfs = (int)level;
    }
    property_get("init.svc.audioserver", service, "");
    if (strcmp(service, "stopped")) {
        fprintf(stderr, "Refusing concurrent/unknown audioserver state '%s'\n", service);
        return 1;
    }
    amplitude = 32767.0 * pow(10.0, dbfs / 20.0);
    printf("Authorized playback level=%d dBFS, digital peak=%.0f; hardware gains unchanged\n",
           dbfs, amplitude);
    snapshot("before HAL open");
    status = hw_get_module_by_class(AUDIO_HARDWARE_MODULE_ID, "primary", &module);
    if (status) {
        fprintf(stderr, "primary module lookup: %d\n", status);
        return 1;
    }
    printf("Module: %s, module API 0x%x\n", module->name,
           module->module_api_version);
    if (!dladdr(module, &identity) || !identity.dli_fname) {
        fprintf(stderr, "Cannot establish loaded HAL identity\n");
        return 1;
    }
    printf("Loaded HAL: %s\n", identity.dli_fname);
    status = audio_hw_device_open(module, &dev);
    if (status || !dev) {
        fprintf(stderr, "HAL open: %d\n", status);
        return 1;
    }
    printf("Device API: 0x%x\n", dev->common.version);
    status = dev->init_check(dev);
    printf("init_check=%d\n", status);
    if (status)
        goto done;
    status = dev->open_output_stream(dev, 0, AUDIO_DEVICE_OUT_SPEAKER,
                                    AUDIO_OUTPUT_FLAG_PRIMARY, &config, &out, "");
    printf("open_output_stream=%d, rate=%u channels=0x%x format=0x%x stream=%p\n",
           status, config.sample_rate, config.channel_mask, config.format, out);
    if (status || !out) {
        if (!status) status = -EIO;
        goto done;
    }
    if (config.sample_rate != 44100 ||
        config.channel_mask != AUDIO_CHANNEL_OUT_STEREO ||
        config.format != AUDIO_FORMAT_PCM_16_BIT) {
        fprintf(stderr, "HAL changed requested PCM format; refusing test\n");
        status = -EINVAL;
        goto done;
    }
    /*
     * This HAL opens a PREPARED PCM during stream creation. Enter standby
     * explicitly so the first write exercises its normal resume/routing path.
     * Otherwise a successful DMA-only test can leave the codec powered down.
     */
    status = out->common.standby(&out->common);
    printf("initial standby=%d\n", status);
    if (status)
        goto done;
    status = out->common.set_parameters(&out->common, "routing=2");
    printf("routing=speaker set_parameters=%d\n", status);
    if (status)
        goto done;
    snapshot("configured, before write");
    while (sent < 44100 * 3) {
        size_t frames = 44100 * 3 - sent, offset = 0;
        if (frames > 512) frames = 512;
        for (size_t i = 0; i < frames; ++i) {
            int16_t v = (int16_t)(amplitude * sin(2.0 * 3.141592653589793 *
                                           440.0 * (sent + i) / 44100.0));
            samples[2 * i] = samples[2 * i + 1] = v;
        }
        while (offset < frames * 4) {
            ssize_t n = out->write(out, (char *)samples + offset,
                                   frames * 4 - offset);
            if (n <= 0 || (size_t)n > frames * 4 - offset || n % 4) {
                status = n < 0 ? (int)n : -EIO;
                goto done;
            }
            offset += (size_t)n;
        }
        sent += frames;
        if (sent % 22016 == 0) snapshot("during PCM writes");
    }
    snapshot("all writes accepted, before drain");
    status = drain_pcm(sent);
    printf("Observed ALSA drain=%d\n", status);
    printf("HAL accepted %zu PCM frames; user must confirm audible speaker output.\n",
           sent);
done:
    if (out) {
        int ret;
        snapshot("before standby");
        ret = out->common.standby(&out->common);
        printf("standby=%d\n", ret);
        if (ret && !status) status = ret;
        /* The HAL close_output_stream contract is void; no status is invented. */
        dev->close_output_stream(dev, out);
        puts("close_output_stream completed (void API)");
    }
    {
        int ret = audio_hw_device_close(dev);
        printf("audio_hw_device_close=%d\n", ret);
        if (ret && !status) status = ret;
    }
    snapshot("after close");
    if (status)
        fprintf(stderr, "HAL test failed: %d (%s)\n", status, strerror(-status));
    return status ? 1 : 0;
}
