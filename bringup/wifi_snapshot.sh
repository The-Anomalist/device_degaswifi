#!/system/bin/sh
# Run on the tablet via adb shell before and after a drop. Capture only
# counters and interface state, never network names, addresses or credentials.
set -eu
debug=/proc/mwlan/wlan0/debug
net=/sys/class/net/wlan0
printf 'uptime_seconds='
cut -d ' ' -f 1 /proc/uptime
printf 'supplicant=%s p2p_supplicant=%s\n' \
    "$(getprop init.svc.wpa_supplicant)" "$(getprop init.svc.p2p_supplicant)"
if [ ! -d "$net" ]; then
    echo 'wlan0=absent'
    exit 1
fi
for item in operstate carrier statistics/rx_errors statistics/tx_errors statistics/tx_dropped; do
    value=$(cat "$net/$item" 2>/dev/null) || value=unavailable
    printf '%s=%s\n' "$item" "$value"
done
if [ ! -r "$debug" ]; then
    echo 'Marvell counters unavailable; check adb root and driver state.' >&2
    exit 1
fi
grep -E '^(ps_mode|ps_state|is_deep_sleep|num_evt_(deauth|disassoc|link_lost)|num_cmd_(deauth|assoc_ok|assoc_fail|timeout)|num_tx_timeout|num_(rx_c2h|tx_h2c|cmd_h2c|int_read)_fail)=[0-9]+$' "$debug"
