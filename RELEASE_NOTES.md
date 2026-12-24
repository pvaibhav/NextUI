# v6.15.0-pvaibhav.8

Games launch faster, and Minarch spends less time moving frames to the GPU, running shaders, and handling rewind and audio.

- **Faster game launches.** Skipping redundant screen clears brought the first game frame up **73 ms sooner** on a TrimUI Brick Pro with SUPA and **50 ms sooner** on an Anbernic RG28XX with mGBA. [#95](https://github.com/pvaibhav/NextUI/pull/95)
- **Lower GPU usage with compatible shaders.** Minarch can draw the last shader pass directly to the screen. GPU usage fell from **30.8% to 21.8%** on a Brick Pro with the authentic-dmg shaders and an overlay, and from **54.8% to 52.0%** on an RG28XX with pixellate and lcd3x. [#97](https://github.com/pvaibhav/NextUI/pull/97)
- **Faster video uploads.** Minarch avoids a slow colour conversion on PowerVR GPUs and skips a CPU copy for compatible frames on OpenGL ES 3. In Aladdin on SUPA, copying and uploading each frame on the TrimUI Brick Pro took **1.24 ms**, down from **3.55 ms** with CPU speed set to Auto. [#96](https://github.com/pvaibhav/NextUI/pull/96)
- **Less memory reserved during gameplay.** Minarch now allocates the fade-in buffer only during launch, removing a permanent **8.3 MB** reservation. It also decodes rewind states in place, reduces audio mixing overhead, and refreshes CPU stats in the debug display twice a second. [#94](https://github.com/pvaibhav/NextUI/pull/94)

On an existing fork install, open **Updater (pvaibhav)** and choose **Quick Update**. Choose **Full Update** if you also want to install Extras.

[Installation and update guide](https://nextui.loveretro.games/usage/#getting-started).
