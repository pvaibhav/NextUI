# v6.15.0-pvaibhav.6

This release adds variable refresh rate (VRR) support for Anbernic H700 devices running BaseOS 1.6.x.

- **Automatic panel refresh matching.** When **Core Sync** is set to **Auto** and HDMI is disconnected, `minarch` locks the LCD refresh rate to each emulator core's native frame rate whenever it falls within the panel's supported range. This removes frame pacing stutter on NTSC, PAL, and non-60 Hz games without relying on audio resampling.
- **Clean recovery and sleep handling.** NextUI restores the stock panel refresh rate when exiting a game, switching **Core Sync** away from **Auto**, or starting up after a crash. It re-applies the matched refresh rate after sleep and when a core changes video timing.
- **Unchanged on other setups.** Devices without `/sys/kernel/baseos_panel`, older BaseOS builds, TrimUI devices, and HDMI sessions keep the existing sync behaviour.

On an existing fork install, open **Updater (pvaibhav)** and choose **Quick Update**. Choose **Full Update** if you also want to install Extras.

[Installation and update guide](https://nextui.loveretro.games/usage/#getting-started).
