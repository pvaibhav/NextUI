# v6.15.0-pvaibhav.7

This release speeds up boot, game launches, and menu exits across all supported handhelds, keeps shader caches across reboots, and improves battery life and startup reliability.

- **Snappier boot, game launches, and exits.** Cut out major startup and teardown delays. Based on the individual fixes measured on TrimUI Brick / Smart Pro, that removes roughly **425–450 ms** from launching a game and **350–380 ms** from exiting back to the menu—plus faster menu startup and no more 100 ms fan-service restart pause on the TrimUI Smart Pro S.
- **Shaders stay cached across reboots.** Saved shaders are kept between boots and reused straight away instead of being wiped and recompiled every time.
- **Safer SD card swapping between devices.** Shader caches are now kept separate per device and graphics driver, so moving an SD card between different handhelds (or updating) won't cause clashes or slowdowns.
- **Better battery life in Paks and standalone apps.** Paks that don't pick their own CPU mode now stay in balanced/auto mode instead of running flat out the whole time. Emulators still boost while loading, and normal auto scaling returns when you head back to the menu.
- **More reliable controls and audio at startup.** Fixed startup race conditions affecting button detection (including controllers that initialize late), audio setup, and shared volume/brightness/settings state.
- **Less wear on SD cards and internal storage.** Stopped rewriting unchanged settings, flushing the whole filesystem, and re-applying timezone config on every launch.
- **Fixed GPU temperature reading on TrimUI Brick, Brick Pro, and Smart Pro.** Now reads from the correct temperature sensor.

On an existing fork install, open **Updater (pvaibhav)** and choose **Quick Update**. Choose **Full Update** if you also want to install Extras.

[Installation and update guide](https://nextui.loveretro.games/usage/#getting-started).
