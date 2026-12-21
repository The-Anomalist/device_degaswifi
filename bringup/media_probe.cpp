/*
 * Opt-in diagnostics: separate codec allocation from policy-routed PCM.
 * Never changes system volume, mixer registers, routing policy or services.
 */
#include <binder/ProcessState.h>
#include <cutils/properties.h>
#include <media/AudioTrack.h>
#include <media/mediaplayer.h>
#include <media/stagefright/OMXClient.h>
#include <media/stagefright/MediaCodecList.h>
#include <utils/Timers.h>
#include <cmath>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace android;

static void snapshot(const char *phase)
{
    const char *paths[] = {
        "/proc/asound/card0/pcm0p/sub0/status",
        "/proc/asound/card0/pcm0p/sub0/hw_params",
        "/sys/devices/platform/sound/ssp_master",
        "/sys/kernel/debug/asoc/pxa-88pm805-dkb-hifi/88pm80x-codec/codec_reg",
        "/sys/kernel/debug/clk/clk_summary"
    };
    printf("SNAPSHOT %s\n", phase);
    for (const char *path : paths) {
        printf("FILE %s\n", path);
        FILE *f = fopen(path, "r");
        if (!f) {
            printf("unavailable errno=%d\n", errno);
            continue;
        }
        char line[512];
        while (fgets(line, sizeof(line), f)) {
            if (strstr(path, "clk_summary") && !strstr(line, "ssp") &&
                    !strstr(line, "i2s") && !strstr(line, "VCXO") &&
                    !strstr(line, "audio") && !strstr(line, "vcxo"))
                continue;
            fputs(line, stdout);
        }
        fclose(f);
    }
}

class Observer : public BnOMXObserver {
    void onMessages(const std::list<omx_message>& messages) override {
        printf("OMX asynchronous messages: %zu\n", messages.size());
    }
};

static int codecs(bool local)
{
    sp<IMediaCodecList> list = local ? MediaCodecList::getLocalInstance()
                                    : MediaCodecList::getInstance();
    if (list != NULL) {
        printf("MediaCodecList count=%zu Vorbis-name-index=%zd Vorbis-type-index=%zd\n",
                list->countCodecs(), list->findCodecByName("OMX.google.vorbis.decoder"),
                list->findCodecByType("audio/vorbis", false));
    } else {
        puts("MediaCodecList unavailable");
    }
    OMXClient client;
    status_t status = client.connect();
    printf("OMXClient::connect=%d\n", status);
    if (status != OK)
        return 1;
    sp<IOMX> omx = client.interface();
    List<IOMX::ComponentInfo> nodes;
    status = omx->listNodes(&nodes);
    printf("listNodes=%d count=%zu\n", status, nodes.size());
    bool vorbis = false;
    for (List<IOMX::ComponentInfo>::iterator i = nodes.begin(); i != nodes.end(); ++i) {
        if (!strcmp(i->mName.string(), "OMX.google.vorbis.decoder"))
            vorbis = true;
        printf("COMPONENT %s\n", i->mName.string());
    }
    const char *names[] = {
        "OMX.google.opus.decoder", "OMX.google.vorbis.decoder",
        "OMX.google.aac.decoder", "OMX.google.mp3.decoder",
        "OMX.google.h264.decoder", "OMX.google.mpeg4.decoder", "OMX.google.h263.decoder",
        "OMX.MARVELL.VIDEO.HW.CODA7542DECODER", "OMX.MARVELL.AUDIO.AACDECODER",
        "OMX.MARVELL.AUDIO.MP3DECODER"
    };
    bool failed = status != OK || !vorbis || list == NULL ||
            list->findCodecByType("audio/vorbis", false) < 0 ||
            list->findCodecByType("audio/opus", false) < 0 ||
            list->findCodecByName("OMX.google.opus.decoder") < 0;
    sp<IOMXObserver> observer = new Observer;
    for (const char *name : names) {
        const bool advertised = list != NULL && list->findCodecByName(name) >= 0;
        if (!advertised && strcmp(name, "OMX.google.vorbis.decoder")) {
            printf("CODEC %s not advertised; no unsupported capability assumed\n", name);
            continue;
        }
        sp<IBinder> binder;
        IOMX::node_id node = 0;
        status_t allocation = omx->allocateNode(name, observer, &binder, &node);
        printf("CODEC %s advertised=%d allocateNode=%d node=%u\n",
                name, advertised, allocation, node);
        status_t released = OK;
        if (allocation == OK) {
            released = omx->freeNode(node);
            printf("CODEC %s freeNode=%d\n", name, released);
        }
        if (advertised && (allocation != OK || released != OK)) failed = true;
    }
    client.disconnect();
    return failed;
}

static int codec_config(const char *path)
{
    // For XML fragments only. Test replacement inventories by mounting
    // them in a private namespace and using --local-codec-check instead.
    sp<IMediaCodecList> local = MediaCodecList::getLocalInstance();
    if (local == NULL) {
        puts("Local MediaCodecList unavailable");
        return 1;
    }
    printf("Local original codec count=%zu Vorbis-index=%zd\n", local->countCodecs(),
            local->findCodecByType("audio/vorbis", false));
    printf("Local parser input=%s\n", path);
    static_cast<MediaCodecList *>(local.get())->parseTopLevelXMLFile(path);
    const ssize_t name = local->findCodecByName("OMX.google.vorbis.decoder");
    const ssize_t mime = local->findCodecByType("audio/vorbis", false);
    printf("Local derived codec count=%zu Vorbis-name-index=%zd Vorbis-type-index=%zd\n",
            local->countCodecs(), name, mime);
    return name < 0 || mime < 0;
}

static int pcm()
{
    char service[PROPERTY_VALUE_MAX];
    property_get("init.svc.audioserver", service, "");
    if (strcmp(service, "running")) {
        fprintf(stderr, "Requires the existing audioserver running; got '%s'\n", service);
        return 1;
    }
    puts("PCM via AudioTrack: 3 seconds, 440 Hz, -30 dBFS, stereo S16_LE/44100.");
    puts("Existing policy/device/volume used unchanged. Audibility requires user confirmation.");
    sp<AudioTrack> track = new AudioTrack(AUDIO_STREAM_MUSIC, 44100,
            AUDIO_FORMAT_PCM_16_BIT, AUDIO_CHANNEL_OUT_STEREO);
    status_t status = track->initCheck();
    printf("AudioTrack initCheck=%d\n", status);
    if (status != OK)
        return 1;
    status = track->start();
    printf("AudioTrack start=%d\n", status);
    if (status != OK)
        return 1;
    size_t sent = 0;
    unsigned snapshots = 0;
    int16_t samples[512 * 2];
    const nsecs_t deadline = systemTime(SYSTEM_TIME_MONOTONIC) + seconds_to_nanoseconds(10);
    while (sent < 44100 * 3 && systemTime(SYSTEM_TIME_MONOTONIC) < deadline) {
        size_t count = 44100 * 3 - sent;
        if (count > 512) count = 512;
        for (size_t i = 0; i < count; ++i) {
            int16_t v = static_cast<int16_t>(1036.0 * sin(
                    2.0 * 3.141592653589793 * 440.0 * (sent + i) / 44100.0));
            samples[2 * i] = samples[2 * i + 1] = v;
        }
        // Nonblocking writes keep a stalled server from hiding the deadline.
        ssize_t n = track->write(samples, count * 4, false);
        if (n == WOULD_BLOCK || n == -EINTR) {
            usleep(10000);
            continue;
        }
        if (n < 0 || n % 4 || static_cast<size_t>(n) > count * 4) {
            printf("AudioTrack write=%zd\n", n);
            track->stop();
            return 1;
        }
        sent += n / 4;
        if (sent >= 44100 * (snapshots + 1) && snapshots < 2) {
            snapshot("during framework PCM");
            ++snapshots;
        }
        if (!n) usleep(10000);
    }
    uint32_t position = 0;
    do {
        status = track->getPosition(&position);
        if (status != OK || position >= sent)
            break;
        usleep(10000);
    } while (systemTime(SYSTEM_TIME_MONOTONIC) < deadline);
    printf("AudioTrack submitted=%zu position=%u position-status=%d\n", sent, position, status);
    track->stop();
    return status != OK || sent != 44100 * 3 || position < sent;
}

class PlayerListener : public MediaPlayerListener {
public:
    std::atomic<bool> prepared{false}, complete{false}, error{false};
    void notify(int msg, int ext1, int ext2, const Parcel *) override {
        printf("MediaPlayer event=%d ext1=%d ext2=%d\n", msg, ext1, ext2);
        if (msg == MEDIA_PREPARED) prepared = true;
        if (msg == MEDIA_PLAYBACK_COMPLETE) complete = true;
        if (msg == MEDIA_ERROR) error = true;
    }
};

static int vorbis()
{
    // A host-generated three-second -30 dBFS tone, not an arbitrary loud file.
    // A temporary file in the normal media-data directory needs no relabeling
    // and remains usable when shared storage has not mounted on this build.
    const char *path = "/data/misc/media/degas_phase2_safe_tone_minus30.ogg";
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    struct stat st;
    if (fd < 0 || fstat(fd, &st)) {
        if (fd >= 0) close(fd);
        perror("safe tone");
        return 1;
    }
    sp<MediaPlayer> player = new MediaPlayer;
    sp<PlayerListener> listener = new PlayerListener;
    player->setListener(listener);
    status_t status = player->setDataSource(fd, 0, st.st_size);
    close(fd);
    printf("MediaPlayer setDataSource=%d\n", status);
    if (status == OK) status = player->setAudioStreamType(AUDIO_STREAM_MUSIC);
    if (status == OK) status = player->prepareAsync();
    printf("MediaPlayer prepareAsync=%d\n", status);
    const nsecs_t deadline = systemTime(SYSTEM_TIME_MONOTONIC) + seconds_to_nanoseconds(15);
    while (status == OK && !listener->error && !listener->prepared &&
            systemTime(SYSTEM_TIME_MONOTONIC) < deadline)
        usleep(10000);
    if (status == OK && listener->prepared && !listener->error) {
        status = player->start();
        printf("MediaPlayer start=%d\n", status);
        unsigned ticks = 0;
        while (status == OK && !listener->complete && !listener->error &&
                systemTime(SYSTEM_TIME_MONOTONIC) < deadline) {
            if (++ticks == 100 || ticks == 200) snapshot("during Vorbis playback");
            usleep(10000);
        }
    }
    printf("MediaPlayer prepared=%d complete=%d error=%d status=%d\n",
            listener->prepared.load(), listener->complete.load(),
            listener->error.load(), status);
    player->reset();
    player->disconnect();
    return status != OK || !listener->complete || listener->error;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if ((argc != 2 && !(argc == 3 && !strcmp(argv[1], "--codec-config-check"))) ||
            (strcmp(argv[1], "--codec-check") &&
            strcmp(argv[1], "--local-codec-check") &&
            strcmp(argv[1], "--codec-config-check") &&
            strcmp(argv[1], "--pcm-play") && strcmp(argv[1], "--vorbis-play"))) {
        fprintf(stderr, "Usage: %s --codec-check | --local-codec-check | --codec-config-check [fragment] | --pcm-play | --vorbis-play\n",
                argv[0]);
        return 2;
    }
    ProcessState::self()->startThreadPool();
    if (!strcmp(argv[1], "--codec-check")) return codecs(false);
    if (!strcmp(argv[1], "--local-codec-check")) return codecs(true);
    if (!strcmp(argv[1], "--codec-config-check")) return codec_config(argc == 3 ?
            argv[2] : "/data/local/tmp/degas_phase2_media_codecs.xml");
    return !strcmp(argv[1], "--pcm-play") ? pcm() : vorbis();
}
