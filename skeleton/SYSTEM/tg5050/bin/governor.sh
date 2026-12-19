#!/bin/sh
# Usage: governor.sh [auto|performance|powersave]
. "${SDCARD_PATH:-/mnt/SDCARD}/.system/common/governor.sh"

set_governor() {
	local cpu=/sys/devices/system/cpu/cpufreq
	local governor max_freq status=0
	case "$1" in
		auto)        governor=schedutil;    max_freq=second_max ;;
		performance) governor=performance;  max_freq=max ;;
		powersave)   governor=conservative; max_freq=mid ;;
		*)
			echo "governor.sh: unknown mode '$1' (expected auto, performance or powersave)" >&2
			return 1
			;;
	esac

	set_policy "$cpu/policy0" "$governor" min "$max_freq" || status=$?
	set_policy "$cpu/policy4" "$governor" min "$max_freq" || status=$?
	return "$status"
}

# The launcher sources this file and sets the mode when it's ready.
if [ "${0##*/}" = governor.sh ]; then
	set_governor "${1:-auto}"
fi
