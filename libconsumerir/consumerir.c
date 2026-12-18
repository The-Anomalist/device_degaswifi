/*
 * Copyright (C) 2013 The Android Open Source Project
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
#define LOG_TAG "ConsumerIrHal"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <cutils/log.h>
#include <hardware/hardware.h>
#include <hardware/consumerir.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a[0]))

static const consumerir_freq_range_t consumerir_freqs[] = {
    {.min = 30000, .max = 30000},
    {.min = 33000, .max = 33000},
    {.min = 36000, .max = 36000},
    {.min = 38000, .max = 38000},
    {.min = 40000, .max = 40000},
    {.min = 56000, .max = 56000},
};

#define IR_SEND "/sys/devices/virtual/sec/sec_ir/ir_send"

static int consumerir_transmit(struct consumerir_device *dev,
   int carrier_freq, const int pattern[], int pattern_len)
{
    char buffer[4096];
    int elapsed = 0, previous = 0;
    /* MC96 packet: length, 24-bit frequency, 16-bit intervals, checksum. */
    if (!pattern || pattern_len < 1 || pattern_len > (2048 - 7) / 2 ||
            carrier_freq < 30000 || carrier_freq > 56000)
        return -EINVAL;

    size_t used = snprintf(buffer, sizeof(buffer), "%d", carrier_freq);
    for (int i = 0; i < pattern_len; ++i) {
        if (pattern[i] <= 0 || pattern[i] > 2000000 - elapsed)
            return -EINVAL;
        elapsed += pattern[i];
        /* Round cumulative microseconds to cycles to avoid timing drift. */
        int total = ((int64_t)elapsed * carrier_freq + 500000) / 1000000;
        int cycles = total - previous;
        if (cycles <= 0 || cycles > 65535)
            return -ERANGE;
        previous = total;
        int n = snprintf(buffer + used, sizeof(buffer) - used, ",%d", cycles);
        if (n < 0 || (size_t)n >= sizeof(buffer) - used)
            return -E2BIG;
        used += n;
    }

    int fd = open(IR_SEND, O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return -errno;
    /* One sysfs write is one transmission. Never resend a partial pattern. */
    ssize_t written = write(fd, buffer, used);
    int result = written < 0 ? -errno : (size_t)written == used ? 0 : -EIO;
    close(fd);
    return result;
}

static int consumerir_get_num_carrier_freqs(struct consumerir_device *dev)
{
    return ARRAY_SIZE(consumerir_freqs);
}

static int consumerir_get_carrier_freqs(struct consumerir_device *dev,
    size_t len, consumerir_freq_range_t *ranges)
{
    size_t to_copy = ARRAY_SIZE(consumerir_freqs);

    to_copy = len < to_copy ? len : to_copy;
    memcpy(ranges, consumerir_freqs, to_copy * sizeof(consumerir_freq_range_t));
    return to_copy;
}

static int consumerir_close(hw_device_t *dev)
{
    free(dev);
    return 0;
}

/*
 * Generic device handling
 */
static int consumerir_open(const hw_module_t* module, const char* name,
        hw_device_t** device)
{
    if (!name || strcmp(name, CONSUMERIR_TRANSMITTER) != 0) {
        return -EINVAL;
    }
    if (device == NULL) {
        ALOGE("NULL device on open");
        return -EINVAL;
    }

    *device = NULL;
    if (access(IR_SEND, W_OK) < 0)
        return -errno;
    consumerir_device_t *dev = calloc(1, sizeof(*dev));
    if (!dev)
        return -ENOMEM;

    dev->common.tag = HARDWARE_DEVICE_TAG;
    dev->common.version = 0;
    dev->common.module = (struct hw_module_t*) module;
    dev->common.close = consumerir_close;

    dev->transmit = consumerir_transmit;
    dev->get_num_carrier_freqs = consumerir_get_num_carrier_freqs;
    dev->get_carrier_freqs = consumerir_get_carrier_freqs;

    *device = (hw_device_t*) dev;
    return 0;
}

static struct hw_module_methods_t consumerir_module_methods = {
    .open = consumerir_open,
};

consumerir_module_t HAL_MODULE_INFO_SYM = {
    .common = {
        .tag                = HARDWARE_MODULE_TAG,
        .module_api_version = CONSUMERIR_MODULE_API_VERSION_1_0,
        .hal_api_version    = HARDWARE_HAL_API_VERSION,
        .id                 = CONSUMERIR_HARDWARE_MODULE_ID,
        .name               = "Consumer IR Module",
        .author             = "The CyanogenMod Project",
        .methods            = &consumerir_module_methods,
    },
};
