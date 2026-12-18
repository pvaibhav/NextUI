#!/bin/sh
# MinUI.pak

# recover from readonly SD card -------------------------------
# touch /mnt/writetest
# sync
# if [ -f /mnt/writetest ] ; then
# 	rm -f /mnt/writetest
# else
# 	e2fsck -p /dev/root > /mnt/SDCARD/RootRecovery.txt
# 	reboot
# fi

export PLATFORM="tg5050"
export SDCARD_PATH="/mnt/SDCARD"
export BIOS_PATH="$SDCARD_PATH/Bios"
export ROMS_PATH="$SDCARD_PATH/Roms"
export SAVES_PATH="$SDCARD_PATH/Saves"
export CHEATS_PATH="$SDCARD_PATH/Cheats"
export SYSTEM_PATH="$SDCARD_PATH/.system/$PLATFORM"
export CORES_PATH="$SYSTEM_PATH/cores"
export USERDATA_PATH="$SDCARD_PATH/.userdata/$PLATFORM"
export SHARED_USERDATA_PATH="$SDCARD_PATH/.userdata/shared"
export LOGS_PATH="$USERDATA_PATH/logs"
export HOOKS_PATH="$USERDATA_PATH/.hooks"
export DATETIME_PATH="$SHARED_USERDATA_PATH/datetime.txt"
export HOME="$USERDATA_PATH"

#######################################

if [ -f "/tmp/poweroff" ]; then
	poweroff
	exit 0
fi
if [ -f "/tmp/reboot" ]; then
	reboot
	exit 0
fi

#######################################

mkdir -p "$BIOS_PATH"
mkdir -p "$ROMS_PATH"
mkdir -p "$SAVES_PATH"
mkdir -p "$CHEATS_PATH"
mkdir -p "$USERDATA_PATH"
mkdir -p "$LOGS_PATH"
mkdir -p "$HOOKS_PATH"
mkdir -p "$SHARED_USERDATA_PATH/.minui"

export TRIMUI_MODEL=`strings /usr/trimui/bin/MainUI | grep ^Trimui`
if [ "$TRIMUI_MODEL" = "Trimui Smart Pro S" ]; then
	export DEVICE="smartpros"
fi

export IS_NEXT="yes"

#######################################

# taken from stock launch sequence
sync
echo 3 > /proc/sys/vm/drop_caches
sync

#5V enable
# echo 335 > /sys/class/gpio/export
# echo -n out > /sys/class/gpio/gpio335/direction
# echo -n 1 > /sys/class/gpio/gpio335/value

#rumble motor PH12
echo 236 > /sys/class/gpio/export
echo -n out > /sys/class/gpio/gpio236/direction
echo -n 0 > /sys/class/gpio/gpio236/value

#Left/Right Pad PK12/PK16 , run in trimui_inputd
# echo 332 > /sys/class/gpio/export
# echo -n out > /sys/class/gpio/gpio332/direction
# echo -n 1 > /sys/class/gpio/gpio332/value

# echo 336 > /sys/class/gpio/export
# echo -n out > /sys/class/gpio/gpio336/direction
# echo -n 1 > /sys/class/gpio/gpio336/value

#DIP Switch PL11 , run in trimui_inputd
# echo 363 > /sys/class/gpio/export
# echo -n in > /sys/class/gpio/gpio363/direction

#syslogd -S

#######################################

export LD_LIBRARY_PATH=$SYSTEM_PATH/lib:/usr/trimui/lib:$LD_LIBRARY_PATH
export PATH=$SYSTEM_PATH/bin:/usr/trimui/bin:$PATH

echo before leds `cat /proc/uptime` >> /tmp/nextui_boottime

# leds_off
echo 0 > /sys/class/led_anim/max_scale

# start gpio input daemon
trimui_inputd &

echo performance > /sys/devices/platform/soc@3000000/1800000.gpu/devfreq/1800000.gpu/governor

# Very little libretro cores profit from multithreading, even stock OS is 
# only very seldomly using more than 1+2 cores. Use as a baseline, the 
# higher-end cores can just enable more cores themselves if needed.

# little Cortex-A55 CPU0 - 408Mhz to 1416Mhz
echo 1 > /sys/devices/system/cpu/cpu0/online
echo 1 > /sys/devices/system/cpu/cpu1/online

echo 0 > /sys/devices/system/cpu/cpu3/online
echo 0 > /sys/devices/system/cpu/cpu2/online

# big Cortex-A55 CPU4 - 408Mhz to 2160Mhz
echo 1 > /sys/devices/system/cpu/cpu4/online

echo 0 > /sys/devices/system/cpu/cpu7/online
echo 0 > /sys/devices/system/cpu/cpu6/online
echo 0 > /sys/devices/system/cpu/cpu5/online

keymon.elf & # &> $SDCARD_PATH/keymon.txt &
batmon.elf & # &> $SDCARD_PATH/batmon.txt &

# start fresh, will be populated on the next connect
rm -f $USERDATA_PATH/.asoundrc
audiomon.elf & #&> $SDCARD_PATH/audiomon.txt &

cfg_on() {
	_v=0
	[ -r "$SHARED_USERDATA_PATH/minuisettings.txt" ] || return 1
	while IFS='=' read -r _k _val || [ -n "$_k" ]; do
		[ "$_k" = "$1" ] || continue
		_val="${_val#"${_val%%[! 	]*}"}"
		_val="${_val#[+-]}"
		case "$_val" in
			0[xX]*) _r="${_val#0[xX]}"; _r="${_r%%[!0-9a-fA-F]*}"; [ -z "$_r" ] && _r=0 ;;
			*) _r="${_val%%[!0-9]*}" ;;
		esac
		[ -n "$_r" ] && case "$_r" in *[!0]*) _v=1 ;; *) _v=0 ;; esac
	done < "$SHARED_USERDATA_PATH/minuisettings.txt"
	[ "$_v" -ne 0 ]
}

# wifi handling
if cfg_on wifi; then
	$SYSTEM_PATH/etc/wifi/wifi_init.sh start > /dev/null 2>&1 &
fi
echo after wifi `cat /proc/uptime` >> /tmp/nextui_boottime

# BT handling
if cfg_on bluetooth; then
	$SYSTEM_PATH/etc/bluetooth/bt_init.sh start > /dev/null 2>&1 &
fi
echo after bluetooth `cat /proc/uptime` >> /tmp/nextui_boottime

#######################################

run_hooks() {
	for _h in "$HOOKS_PATH/$1"/*.sh; do
		if [ -f "$_h" ]; then "$SYSTEM_PATH/bin/run_hooks.sh" "$1"; return; fi
	done
}

set_perf() {
	for _p in /sys/devices/system/cpu/cpufreq/policy0 /sys/devices/system/cpu/cpufreq/policy4; do
		read -r _lo < "$_p/cpuinfo_min_freq" && read -r _hi < "$_p/cpuinfo_max_freq" || continue
		echo performance > "$_p/scaling_governor" || true
		echo "$_lo" > "$_p/scaling_min_freq" || true
		echo "$_hi" > "$_p/scaling_max_freq" || true
	done
} 2>/dev/null

AUTO_PATH=$USERDATA_PATH/auto.sh
if [ -f "$AUTO_PATH" ]; then
	echo before auto.sh `cat /proc/uptime` >> /tmp/nextui_boottime
	"$AUTO_PATH"
	echo after auto.sh `cat /proc/uptime` >> /tmp/nextui_boottime
fi

# Composable boot hooks (run after auto.sh for backward compatibility)
run_hooks boot.d

cd $(dirname "$0")

#######################################
# Hook system

parse_hook_cmd() {
	HOOK_CMD="$1"; HOOK_ROM_PATH=""; HOOK_TYPE="pak"; HOOK_LAST=""
	eval "set -- $HOOK_CMD"
	HOOK_EMU_PATH="${1:-}"
	[ $# -ge 2 ] && { HOOK_TYPE="rom"; HOOK_ROM_PATH="$2"; }
	[ -r /tmp/last.txt ] && IFS= read -r HOOK_LAST < /tmp/last.txt || true
	export HOOK_CMD HOOK_EMU_PATH HOOK_TYPE HOOK_ROM_PATH HOOK_LAST
}

#######################################

# kill show2.elf if running
killall -9 show2.elf > /dev/null 2>&1

EXEC_PATH="/tmp/nextui_exec"
NEXT_PATH="/tmp/next"
touch "$EXEC_PATH"
while [ -f $EXEC_PATH ]; do
	nextui.elf &> $LOGS_PATH/nextui.txt	
	# default launched paks to performance, they can change it themselves after launch if they want
	set_perf

	if [ -f $NEXT_PATH ]; then
		IFS= read -r CMD < "$NEXT_PATH" || true
		parse_hook_cmd "$CMD"
		run_hooks pre-launch.d
		eval $CMD
		run_hooks post-launch.d
		rm -f $NEXT_PATH
		# reset to performance when exiting, UI will reset to auto if needed
		set_perf
	fi

	if [ -f "/tmp/poweroff" ]; then
		poweroff
		exit 0
	fi
	if [ -f "/tmp/reboot" ]; then
		reboot
		exit 0
	fi
done

poweroff # just in case
