#!/bin/sh
# Usage: governor.sh [auto|performance|powersave]
. "${SDCARD_PATH:-/mnt/SDCARD}/.system/common/governor.sh"

set_governor() {
	local policy=/sys/devices/system/cpu/cpufreq/policy0
	case "$1" in
		auto)        set_policy "$policy" schedutil   min second_max ;;
		performance) set_policy "$policy" performance min max ;;
		powersave)   set_policy "$policy" schedutil   min 1008000 ;;
		*)
			echo "governor.sh: unknown mode '$1' (expected auto, performance or powersave)" >&2
			return 1
			;;
	esac
}

# The launcher sources this file and sets the mode when it's ready.
if [ "${0##*/}" = governor.sh ]; then
	set_governor "${1:-auto}"
fi
