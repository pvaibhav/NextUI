#!/bin/sh
# MinUI.pak for Anbernic RG XX / Allwinner H700

export PLATFORM="h700"
# Load beside the launcher: /mnt/SDCARD may not be available until mounted below.
. "$(dirname "$0")/../../bin/h700-init.sh"

h700_mount_sdcard

export SDCARD_PATH="$COMPAT_SDCARD_PATH"
. "$SDCARD_PATH/.system/common/launch.sh"
LAUNCH_LOG="$LOGS_PATH/launch.txt"

# H700 needs the bundled runtime even for the early poweroff/reboot checks.
# Prefer bundled tools (including curl, absent from vanilla stock OS) and
# libraries, especially the patched SDL2 used by this port.
export PATH="$SYSTEM_PATH/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
export LD_LIBRARY_PATH="$SYSTEM_PATH/lib:/usr/lib:/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu:$LD_LIBRARY_PATH"
h700_setup_runtime

#######################################

device_poweroff() { poweroff_next || poweroff; }
device_reboot() { reboot_next || reboot; }
prepare_launch
echo "launch: starting $(date)" > "$LAUNCH_LOG"

. "$SYSTEM_PATH/bin/h700-device.sh"
h700_export_device
if [ "$DEVICE" = "rg28xx" ]; then
	export SDL_ROTATION="${SDL_ROTATION:-1}"
fi
export IS_NEXT="yes"
log_runtime_state

#######################################

h700_prepare_stock_os

# BaseOS 1.0 leaves the vendor Mali driver's debugfs counters unmounted.
if [ -c /dev/mali0 ] && ! grep -q ' /sys/kernel/debug debugfs ' /proc/mounts; then
	mount -t debugfs -o nodev,noexec,nosuid debugfs /sys/kernel/debug >> "$LAUNCH_LOG" 2>&1
fi

h700_init_leds

#######################################

set_governor auto

keymon.elf > "$LOGS_PATH/keymon.txt" 2>&1 &
batmon.elf > "$LOGS_PATH/batmon.txt" 2>&1 &

# start fresh, will be populated on the next connect
rm -f "$USERDATA_PATH/.asoundrc"
ensure_system_dbus || echo "launch: system D-Bus unavailable; audio device monitoring may be disabled" >> "$LAUNCH_LOG"
audiomon.elf > "$LOGS_PATH/audiomon.txt" 2>&1 &

read_radio_settings

"$SYSTEM_PATH/etc/bluetooth/bt_init.sh" "$BLUETOOTH_ACTION" > /dev/null 2>&1 &
"$SYSTEM_PATH/etc/wifi/wifi_init.sh" "$WIFI_ACTION" > /dev/null 2>&1 &

#######################################

AUTO_PATH="$USERDATA_PATH/auto.sh"
if [ -f "$AUTO_PATH" ]; then
	"$AUTO_PATH"
fi

run_nextui
