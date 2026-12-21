/*
 * Copyright (C) 2012 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#define LOG_TAG "PowerHAL"
#include <utils/Log.h>

#include <hardware/hardware.h>
#include <hardware/power.h>

#define POWER_HAL_CONF "/etc/powerhal.conf"
#define FB_CONTROL "/sys/class/graphics/fb0/device/power/control"
#define TOUCH_CONTROL "/sys/bus/i2c/devices/1-0020/power/control"

#define PM_CONTROL "control"
#define PM_STATUS "runtime_status"

#define DEV_MAX 2048
#define ERR_MAX 256
#define STATUS_MAX 64

static const char *pm_state_auto = "auto";
static const char *pm_state_on = "on";

struct node{
    char device[DEV_MAX];
    struct node *next;
    struct node *prev;
};

struct list{
    struct node *first;
    struct node *last;
};

struct list devices;

int add_to_list(char *device)
{
    struct node *node = malloc(sizeof(struct node));
    if(node == NULL){
        ALOGE("malloc failed for creating new node");
        return -1;
    }

    memset(node, 0, sizeof(struct node));
    strcpy(node->device, device);

    if(devices.first == NULL){
        devices.first = devices.last = node;
    }else{
        devices.last->next = node;
        node->prev = devices.last;
        devices.last = node;
    }

    return 0;
}

int is_pm_supported(char *control, char *status)
{
    char buf[ERR_MAX];
    char sbuf[STATUS_MAX];

    int ret;
    int fd;

    ret = access(control, F_OK);
    if (ret < 0) {
        ALOGW("%s doesn't exist\n", control);
        return -1;
    }

    fd = open(status, O_RDONLY);

    if (fd < 0) {
        strerror_r(errno, buf, sizeof(buf));
        ALOGW("Error opening %s: %s\n", status, buf);
        return -1;
    }

    ret = read(fd, sbuf, 12);
    if (ret < 0) {
        strerror_r(errno, buf, sizeof(buf));
        ALOGW("Error reading %s: %s\n", status, buf);
        close(fd);
        return -1;
    }

    if(strncmp(sbuf, "unsupported", 11) == 0){
        ALOGW("%s is unsupported\n", status);
        close(fd);
        return -1;
    }

    close(fd);
    return 0;
}

void wait_for_set_complete(char *status, int on)
{
    int fd;
    int ret;
    char buf[80];
    char sbuf[64];
    int count = 1000;

    do{
        memset(sbuf, 0, 64);
        fd = open(status, O_RDONLY);

        if (fd < 0) {
            strerror_r(errno, buf, sizeof(buf));
            ALOGE("Error opening %s: %s\n", status, buf);
            return;
        }

        ret = read(fd, sbuf, 12);
        if (ret < 0) {
            strerror_r(errno, buf, sizeof(buf));
            ALOGE("Error reading %s: %s\n", status, buf);
            close(fd);
            continue;
        }

        if(strncmp(sbuf, "unsupported", 11) == 0){
            ALOGE("%s is unsupported\n", status);
            close(fd);
            break;
        }

        if((on && (strncmp(sbuf, "active", 6) == 0)) || (!on && (strncmp(sbuf, "suspended", 9) == 0))){
            close(fd);
            break;
        }

        close(fd);

        usleep(1000);
        count--;
    }while(count > 0);

    if(count <= 0){
        ALOGW("DEVICE SUSPEND/RESUME FAILED!\n");
    }

    ALOGI("wait_for_set_complete done, status is %s", sbuf);
}

static void set_runtime_power(const char *path, int on)
{
    const char *state = on ? pm_state_on : pm_state_auto;
    size_t len = strlen(state);
    int fd = TEMP_FAILURE_RETRY(open(path, O_WRONLY | O_CLOEXEC));
    if (fd < 0) {
        ALOGE("Cannot open %s: %s", path, strerror(errno));
        return;
    }
    ssize_t ret = TEMP_FAILURE_RETRY(write(fd, state, len));
    if (ret != (ssize_t)len)
        ALOGE("Cannot set %s to %s: %s", path, state,
              ret < 0 ? strerror(errno) : "short write");
    close(fd);
}

int pm_set_for_device(char *devname, int on)
{
    char status[DEV_MAX];
    char control[DEV_MAX];
    char buf[ERR_MAX];
    char sbuf[STATUS_MAX];

    int ret;
    int fd;

    ALOGI("power_set_for_device %s with on %d\n",  devname, on);

    strcpy(control, devname);
    strcat(control, "/");
    strcat(control, PM_CONTROL);

    strcpy(status, devname);
    strcat(status, "/");
    strcat(status, PM_STATUS);

    if (is_pm_supported(control, status) != 0){
        return -1;
    }

    fd = open(control, O_RDWR);

    if (fd < 0) {
        strerror_r(errno, buf, sizeof(buf));
        ALOGE("Error opening %s: %s\n", control, buf);
        return -1;
    }

    ALOGI("%s opened\n", control);
    if (on){
        ret = write(fd, pm_state_on, strlen(pm_state_on));
        if (ret < 0) {
            strerror_r(errno, buf, sizeof(buf));
            ALOGE("Error writing %s to %s: %s\n", pm_state_on, control, buf);
            goto err;
        }
        ALOGI("write %s done\n", pm_state_on);
    } else {
        ret = write(fd, pm_state_auto, strlen(pm_state_auto));
        if (ret < 0) {
            strerror_r(errno, buf, sizeof(buf));
            ALOGE("Error writing %s to %s: %s\n", pm_state_auto, control, buf);
            goto err;
        }
        ALOGI("write %s done\n", pm_state_auto);
    }

    wait_for_set_complete(status, on);

err:
    close(fd);
    return ret;

}

/* PM QoS votes belong to the open descriptor, not the governor policy.
 * Keep notifier work off the framework's input and activity threads. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int interactive = 1;
static int64_t launch_until, touch_until, cpu_until;

static int64_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int vote(const char *path, int32_t khz)
{
    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd >= 0 && write(fd, &khz, sizeof(khz)) == sizeof(khz))
        return fd;
    ALOGE("Cannot request %s: %s", path, strerror(errno));
    if (fd >= 0)
        close(fd);
    return -1;
}

static void *boost_worker(void *unused)
{
    int gpu = -1, cpu = -1, gpu_active = 0, cpu_active = 0;
    pthread_mutex_lock(&lock);
    for (;;) {
        int64_t now = now_ms();
        int64_t gpu_end = launch_until > touch_until ? launch_until : touch_until;
        int64_t cpu_end = launch_until > cpu_until ? launch_until : cpu_until;
        int want_gpu = gpu_end > now;
        int want_cpu = cpu_end > now;
        if (want_gpu != gpu_active || want_cpu != cpu_active) {
            pthread_mutex_unlock(&lock);
            if (want_gpu && !gpu_active)
                gpu = vote("/dev/gpu_freq_3d_min", 624000);
            else if (!want_gpu && gpu_active && gpu >= 0)
                close(gpu);
            if (want_cpu && !cpu_active)
                cpu = vote("/dev/cpu_freq_min", 624000);
            else if (!want_cpu && cpu_active && cpu >= 0)
                close(cpu);
            gpu_active = want_gpu;
            cpu_active = want_cpu;
            pthread_mutex_lock(&lock);
            continue;
        }
        if (gpu_active || cpu_active) {
            int64_t end = !cpu_active || (gpu_active && gpu_end < cpu_end)
                          ? gpu_end : cpu_end;
            struct timespec deadline = {end / 1000, (end % 1000) * 1000000};
            pthread_cond_timedwait_monotonic_np(&changed, &lock, &deadline);
        } else {
            pthread_cond_wait(&changed, &lock);
        }
    }
    return NULL;
}

static void power_init(struct power_module *module)
{
    pthread_t worker;
    /* Older BT532 kernels start with touch powered but control set to auto.
     * Establish the initial on state even if the first hint is screen-off. */
    set_runtime_power(TOUCH_CONTROL, 1);
    if (pthread_create(&worker, NULL, boost_worker, NULL) == 0)
        pthread_detach(worker);
    else
        ALOGE("Cannot start GPU boost worker");

    FILE *conf = fopen(POWER_HAL_CONF, "r");

    if (conf == NULL)
    {
        ALOGI("No additional power devices in %s", POWER_HAL_CONF);
        return;
    }

    char line[DEV_MAX];
    int i = 0;

    memset(line, 0, DEV_MAX);
    while (fgets(line, DEV_MAX, conf) != NULL)
    {
        //skip comment,nl and space
        if (line[0] == '#' || line[0] == 0x0a || line[0] == 0x20)
            continue;

        line[strlen(line) - 1] = '\0'; //eliminate line break

        ALOGI("add device %s to list\n", line);
        if (add_to_list(line) != 0){
            ALOGE("add device %s to list failed\n", line);
        }
        memset(line, 0, DEV_MAX);
    }

    fclose(conf);

}

static void power_set_interactive(struct power_module *module, int on)
{
    pthread_mutex_lock(&lock);
    interactive = on;
    if (!on) {
        launch_until = touch_until = cpu_until = 0;
        pthread_cond_signal(&changed);
    }
    pthread_mutex_unlock(&lock);
    ALOGI("power_set_interactive called with on %d\n", on);
    struct node *node;

    /* Stop periodic touch IRQs before powering down scanout. On wake
     * restore the panel before accepting touches. The backlight alone
     * leaves both mmp_pnpath idle constraints in force. */
    if (on) {
        set_runtime_power(FB_CONTROL, 1);
        for(node = devices.last; node != NULL; node = node->prev) {
            pm_set_for_device(node->device, on);
        }
        set_runtime_power(TOUCH_CONTROL, 1);
    } else {
        set_runtime_power(TOUCH_CONTROL, 0);
        for (node = devices.first; node != NULL; node = node->next) {
            pm_set_for_device(node->device, on);
        }
        set_runtime_power(FB_CONTROL, 0);
    }
}

static void power_hint(struct power_module *module, power_hint_t hint,
                       void *data) {
    if (hint != POWER_HINT_LAUNCH && hint != POWER_HINT_INTERACTION)
        return;
    pthread_mutex_lock(&lock);
    if (interactive) {
        int64_t now = now_ms();
        if (hint == POWER_HINT_LAUNCH) {
            /* JNI passes NULL at launch end. Bound missed end notifications. */
            launch_until = data ? now + 1200 : 0;
            pthread_cond_signal(&changed);
        } else {
            /* Keep the 416 MHz GC bus OPP through the gesture and initial
             * fling. The worker rechecks extensions at the old deadline. */
            if (now >= cpu_until)
                pthread_cond_signal(&changed);
            touch_until = now + 300;
            cpu_until = now + 180;
        }
    }
    pthread_mutex_unlock(&lock);
}

static struct hw_module_methods_t power_module_methods = {
    .open = NULL,
};

struct power_module HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = POWER_MODULE_API_VERSION_0_2,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = POWER_HARDWARE_MODULE_ID,
        .name = "Marvell Power HAL",
        .author = "The Android Open Source Project",
        .methods = &power_module_methods,
    },

    .init = power_init,
    .setInteractive = power_set_interactive,
    .powerHint = power_hint,
};
