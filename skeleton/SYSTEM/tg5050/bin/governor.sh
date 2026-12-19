#!/bin/sh
# Usage: governor.sh [auto|performance|powersave]
. "${SDCARD_PATH:-/mnt/SDCARD}/.system/common/governor.sh"

# Mid frequencies are no longer actual mid frequency, but a lower freq around
# 900 mV voltage. In my testing I found this already sufficient for the cores
# you'd want to use under powersave, and it saves quite a lot of power (true
# to its name) because power is proportional to fV². This was tested on both
# tg5040 and h700 but the tg5050 value is taken from the cpu freq table only.
set_governor() {
	local cpu=/sys/devices/system/cpu/cpufreq
	local governor little_max big_max status=0
	case "$1" in
		auto)        governor=schedutil;   little_max=second_max; big_max=second_max ;;
		performance) governor=performance; little_max=max;        big_max=max ;;
		powersave)   governor=schedutil;   little_max=936000;     big_max=1008000 ;;
		*)
			echo "governor.sh: unknown mode '$1' (expected auto, performance or powersave)" >&2
			return 1
			;;
	esac

	set_policy "$cpu/policy0" "$governor" min "$little_max" || status=$?
	set_policy "$cpu/policy4" "$governor" min "$big_max" || status=$?
	return "$status"
}

# The launcher sources this file and sets the mode when it's ready.
if [ "${0##*/}" = governor.sh ]; then
	set_governor "${1:-auto}"
fi
