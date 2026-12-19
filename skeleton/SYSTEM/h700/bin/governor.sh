#!/bin/sh
# Usage: governor.sh [auto|performance|powersave]
. "${SDCARD_PATH:-/mnt/SDCARD}/.system/common/governor.sh"

# H700's simple_ondemand GPU governor struggles under vsync. Use the highest
# available floor except in powersave, and rediscover devices on each change.
set_gpu_floor() {
	local devfreq frequencies freq floor
	for devfreq in /sys/class/devfreq/*gpu*; do
		[ -r "$devfreq/available_frequencies" ] && [ -w "$devfreq/min_freq" ] || continue
		read -r frequencies < "$devfreq/available_frequencies" || true
		floor=
		for freq in $frequencies; do
			if [ -z "$floor" ]; then
				floor=$freq
			elif [ "$1" = min ]; then
				[ "$freq" -lt "$floor" ] && floor=$freq
			else
				[ "$freq" -gt "$floor" ] && floor=$freq
			fi
		done
		[ -n "$floor" ] && echo "$floor" > "$devfreq/min_freq" 2>/dev/null || true
	done
}

set_governor() {
	local cpu=/sys/devices/system/cpu
	local governor max_freq status=0
	case "$1" in
		auto)        governor=schedutil;   max_freq=max;    set_gpu_floor max ;;
		performance) governor=performance; max_freq=max;    set_gpu_floor max ;;
		powersave)   governor=schedutil;   max_freq=936000; set_gpu_floor min ;;
		*)
			echo "governor.sh: unknown mode '$1' (expected auto, performance or powersave)" >&2
			return 1
			;;
	esac

	set_policy "$cpu/cpufreq/policy0" "$governor" min "$max_freq" || status=$?
	set_policy "$cpu/cpu0/cpufreq" "$governor" min "$max_freq" || status=$?
	return "$status"
}

# The launcher sources this file and sets the mode when it's ready.
if [ "${0##*/}" = governor.sh ]; then
	set_governor "${1:-auto}"
fi
