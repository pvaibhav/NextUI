#!/bin/sh

# set_policy PATH GOVERNOR [MIN] [MAX]
# Use kHz or the hardware limits min and max. second_max skips the top step.
set_policy() {
	local policy="$1" governor="$2" min_freq="${3:-min}" max_freq="${4:-max}"
	local table="$policy/scaling_available_frequencies"
	local frequencies freq lowest highest=0 second_max=0 cap= status=0

	[ -r "$table" ] || return 0
	read -r frequencies < "$table" || true
	# Split the kernel's space-separated list of kHz values.
	set -- $frequencies
	[ "$#" -gt 0 ] || return 0

	# Find the limits in one pass. The table can be in either order.
	lowest=$1
	for freq do
		[ "$freq" -lt "$lowest" ] && lowest=$freq
		[ "$freq" = "$max_freq" ] && cap=$freq
		if [ "$freq" -ge "$highest" ]; then
			second_max=$highest
			highest=$freq
		elif [ "$freq" -gt "$second_max" ]; then
			second_max=$freq
		fi
	done
	[ "$#" -eq 1 ] && second_max=$highest
	[ "$min_freq" = min ] && min_freq=$lowest
	case "$max_freq" in
		max) cap=$highest ;;
		second_max) cap=$second_max ;;
	esac

	# Only sort for mid or when the requested cap isn't in the table.
	if [ -z "$cap" ]; then
		set -- $(printf '%s\n' "$@" | sort -n)
		shift $(( ($# - 1) / 2 ))
		cap=$1
	fi

	echo "$governor" > "$policy/scaling_governor" 2>/dev/null || true
	echo "$min_freq" > "$policy/scaling_min_freq" || status=$?
	echo "$cap" > "$policy/scaling_max_freq" || status=$?
	return "$status"
}
