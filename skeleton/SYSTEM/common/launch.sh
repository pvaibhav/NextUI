#!/bin/sh
# The handheld launchers set PLATFORM and SDCARD_PATH before sourcing this file.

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
export HOME="$USERDATA_PATH"

. "$SYSTEM_PATH/bin/governor.sh"

check_power_requests() {
	if [ -f /tmp/poweroff ]; then
		device_poweroff
		exit 0
	fi
	if [ -f /tmp/reboot ]; then
		device_reboot
		exit 0
	fi
}

prepare_launch() {
	check_power_requests
	mkdir -p "$BIOS_PATH" "$ROMS_PATH" "$SAVES_PATH" "$CHEATS_PATH" \
		"$LOGS_PATH" "$HOOKS_PATH" "$SHARED_USERDATA_PATH/.minui"
}

read_radio_settings() {
	local key value digits action
	WIFI_ACTION=stop
	BLUETOOTH_ACTION=stop
	[ -r "$SHARED_USERDATA_PATH/minuisettings.txt" ] || return 0
	while IFS='=' read -r key value || [ -n "$key" ]; do
		[ "$key" = wifi ] || [ "$key" = bluetooth ] || continue

		# CFG_sync writes 0 or 1. Match CFG_init's %i for hand-edited values
		# without evaluating settings as shell expressions.
		value=${value#"${value%%[![:space:]]*}"}
		value=${value#[+-]}
		case "$value" in
			0[xX]*) digits=${value#??}; digits=${digits%%[![:xdigit:]]*} ;;
			0*) digits=${value%%[!0-7]*} ;;
			[1-9]*) digits=1 ;;
			*) continue ;;
		esac
		case "$digits" in
			*[!0]*) action=start ;;
			*) action=stop ;;
		esac
		case "$key" in
			wifi) WIFI_ACTION=$action ;;
			bluetooth) BLUETOOTH_ACTION=$action ;;
		esac
	done < "$SHARED_USERDATA_PATH/minuisettings.txt"
}

run_hooks() {
	local hook
	for hook in "$HOOKS_PATH/$1"/*.sh; do
		[ -f "$hook" ] || continue
		"$SYSTEM_PATH/bin/run_hooks.sh" "$1"
		return
	done
}

launch_pak() {
	export HOOK_EMU_PATH="$1" HOOK_ROM_PATH="${2-}"
	HOOK_TYPE=pak
	[ "$#" -gt 1 ] && HOOK_TYPE=rom
	HOOK_LAST=
	if [ -f /tmp/last.txt ]; then
		IFS= read -r HOOK_LAST < /tmp/last.txt || true
	fi
	export HOOK_CMD HOOK_TYPE HOOK_LAST

	run_hooks pre-launch.d
	"$@"
	run_hooks post-launch.d
}

launch_next() {
	local HOOK_CMD=
	# Paks start in Performance and can pick their own governor.
	set_governor performance
	[ -f /tmp/next ] || return 0
	# queueNext writes quoted paths without a trailing newline. Only a
	# newline in the input requires reading beyond the first line.
	if IFS= read -r HOOK_CMD < /tmp/next; then
		HOOK_CMD=$(cat /tmp/next)
	fi
	if [ -n "$HOOK_CMD" ]; then
		# A syntax error in eval can terminate its shell. Keep cleanup in the parent.
		( eval "launch_pak $HOOK_CMD" ) || true
	fi
	rm -f /tmp/next
	# NextUI switches back to Auto once the menu has started.
	set_governor performance
}

log_launch() {
	if [ -n "${LAUNCH_LOG:-}" ]; then
		echo "launch: $1 $(date)" >> "$LAUNCH_LOG"
	fi
}

run_nextui() {
	# The platform has already run the user's auto.sh.
	run_hooks boot.d
	cd "$SYSTEM_PATH/paks/MinUI.pak" || exit 1
	killall -9 show2.elf > /dev/null 2>&1

	: > /tmp/nextui_exec
	while [ -f /tmp/nextui_exec ]; do
		log_launch "starting nextui.elf"
		nextui.elf > "$LOGS_PATH/nextui.txt" 2>&1
		log_launch "nextui.elf exited $?"
		launch_next
		check_power_requests
	done
	device_poweroff
}
