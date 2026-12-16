#include <math.h>
#include <SDL2/SDL.h>
#include "ma_internal.h"
#include "ma_cheats.h"
#include "ma_rewind.h"
#include "ma_input.h"
#include "ma_config.h"
#include "ma_runframe.h"
#include "ma_audio.h"

void chooseSyncRef(void) {
	static int sync_initialized = 0;
	static int prev_use_core_fps = -1;
	static double prev_effective_fps = 0.0;

	double before_fps = GFX_getScreenFps();
	int vrr_locked = 0;
	int actual_mhz = 0;

	if (sync_ref == SYNC_SRC_AUTO && core.fps > 1.0 && core.fps < 1000.0 && !hdmi_active) {
		GFX_RefreshCaps caps;
		if (PLAT_getRefreshCaps(&caps) && caps.available) {
			int target_mhz = (int)(core.fps * 1000.0 + 0.5);
			if (target_mhz >= caps.min_mhz && target_mhz <= caps.max_mhz) {
				actual_mhz = PLAT_setRefreshMhz(target_mhz);
				if (actual_mhz > 0)
					vrr_locked = 1;
			}
		}
	}

	double effective_fps;
	if (vrr_locked) {
		use_core_fps = 0;
		effective_fps = actual_mhz / 1000.0;
	} else {
		// Not VRR-locked: restore stock panel rate if a previous core changed it.
		PLAT_setRefreshMhz(0);

		switch (sync_ref) {
			case SYNC_SRC_AUTO:   use_core_fps = (core.get_region() == RETRO_REGION_PAL); break;
			case SYNC_SRC_SCREEN: use_core_fps = 0; break;
			case SYNC_SRC_CORE:   use_core_fps = 1; break;
		}
		effective_fps = use_core_fps ? core.fps : GFX_getScreenFps();
	}

	int timing_changed = !sync_initialized ||
		use_core_fps != prev_use_core_fps ||
		fabs(effective_fps - prev_effective_fps) > 0.0005 ||
		(!use_core_fps && fabs(effective_fps - before_fps) > 0.0005);

	if (timing_changed) {
		GFX_resetFrameStats(effective_fps);
		if (sync_initialized)
			Audio_requestReset();
		sync_initialized = 1;
		prev_use_core_fps = use_core_fps;
		prev_effective_fps = effective_fps;
	}

	if (vrr_locked) {
		LOG_info("%s: VRR locked panel to %.3f Hz (core %.3f Hz, sync_ref=%s, use core fps = no)\n",
			__FUNCTION__, effective_fps, core.fps, sync_ref_labels[sync_ref]);
	} else {
		LOG_info("%s: sync_ref is set to %s, game region is %s, use core fps = %s\n",
			  __FUNCTION__,
			  sync_ref_labels[sync_ref],
			  core.get_region() == RETRO_REGION_NTSC ? "NTSC" : "PAL",
			  use_core_fps ? "yes" : "no");
	}
}

static void limitFF(void) {
	static uint64_t ff_frame_time = 0;
	static uint64_t last_time = 0;
	static int last_max_speed = -1;
	if (last_max_speed!=max_ff_speed) {
		last_max_speed = max_ff_speed;
		ff_frame_time = 1000000 / (core.fps * (max_ff_speed + 1));
	}

	uint64_t now = getMicroseconds();
	if (fast_forward && max_ff_speed) {
		if (last_time == 0) last_time = now;
		int elapsed = now - last_time;
		if (elapsed>0 && elapsed<0x80000) {
			if (elapsed<ff_frame_time) {
				int delay = (ff_frame_time - elapsed) / 1000;
				if (delay>0 && delay<17) { // don't allow a delay any greater than a frame
					SDL_Delay(delay);
				}
			}
			last_time += ff_frame_time;
			return;
		}
	}
	last_time = now;
}

void run_frame(void) {
	Cheats_apply();

	// if rewind is toggled, fast-forward toggle must stay off; fast-forward hold pauses rewind
	int do_rewind = (rewind_pressed || rewind_toggle) && !(rewind_toggle && ff_hold_active);
	if (do_rewind) {
		int was_rewinding = rewinding;
		int rewind_result = Rewind_step_back();
		if (rewind_result == REWIND_STEP_OK) {
			// Actually stepped back - run one frame to render the restored state
			rewinding = 1;
			fast_forward = 0;
			core.run();
			Audio_flush();
		}
		else if (rewind_result == REWIND_STEP_CADENCE) {
			// Waiting for cadence - don't run core, just re-render current frame
			rewinding = 1;
			fast_forward = 0;
			// Poll input manually since core.run() isn't called
			input_poll_callback();
			// Yield briefly while waiting for the next rewind cadence tick
			SDL_Delay(1);
		}
		else {
			int hold_empty = rewind_ctx.enabled && rewind_pressed && !rewind_toggle;
			if (hold_empty) {
				// Hold-to-rewind: freeze when empty to avoid advance/rewind oscillation.
				rewinding = was_rewinding ? 1 : 0;
				// Poll input manually so release is detected while core.run() is skipped
				input_poll_callback();
				GFX_delay();
			} else {
				// Buffer empty: auto untoggle rewind, resume FF if it was paused for a hold
				if (rewind_toggle) rewind_toggle = 0;
				if (ff_paused_by_rewind_hold && ff_toggled) {
					ff_paused_by_rewind_hold = 0;
					fast_forward = setFastForward(1);
				}
				if (was_rewinding) {
					rewinding = 1;
					Rewind_sync_encode_state();
				}
				rewinding = 0;
				core.run();
				Audio_flush();
				Rewind_push(0);
			}
		}
	}
	else {
		Rewind_sync_encode_state();
		rewinding = 0;
		if (ff_paused_by_rewind_hold && !rewind_pressed) {
			// resume fast forward after hold rewind ends
			if (ff_toggled) fast_forward = setFastForward(1);
			ff_paused_by_rewind_hold = 0;
		}

		core.run();
		Audio_flush();
		Rewind_push(0);
	}

	// A rewind must not leave the rumble motor latched on. Cores only push
	// rumble on a change, so nothing clears a rumble we rewound past: kill it
	// when rewind starts and again when it ends, and let the core re-assert it.
	static int rumble_was_rewinding = 0;
	if (rewinding != rumble_was_rewinding) {
		rumble_was_rewinding = rewinding;
		VIB_setStrength(0);
	}

	limitFF();
}
