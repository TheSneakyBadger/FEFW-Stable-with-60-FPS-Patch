<p align="center">
  <img src="https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/raw/main/images/banner.jpg" alt="Fortune's Eden" width="100%">
</p>

> [!TIP]
> **Which file?**
> - **Windows:** `FEFW-Stable-60FPS-Portable.zip`
> - **Linux:** `Fortunes-Eden-linux-x86_64.tar.gz`. The Linux build is newer and less tested than the Windows build, so please [report how it goes](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues).
> - `Fortunes-Eden-x86_64.AppImage` is for the Linux build's automatic updates: you don't need to download it.

Busy maps run lighter on slower processors, and if Fortune's Eden crashes it now writes down why.

- **Less work for the processor in busy scenes** ([#99](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/99)). Some of the game's compute jobs use 11 memory buffers each, and Fortune's Eden marked up to 70 MB of memory as in use for every one of those jobs, nearly all of it marked already. Now only what's new is marked. The heaviest of these jobs cost about 40% less on our test PC. This helps most where the processor is the limit, on maps that run below 60 FPS. If you already have a steady 60 FPS, you won't notice a difference. Thanks to elunesgraces for the logs.
- **Windows: a crash now leaves a file that says what went wrong** ([#102](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/102)). If Fortune's Eden crashes, look for `user\log\fortunes-eden-crash.txt` and attach it with `eden_log.txt` to your report. It lists the error and which parts of the program were running, not your saves or keys. The error text can include a folder path, so check it for your Windows user name first.
- **HD Rumble: RenHDrum 0.8.1**, a small fix release.
- **Fixes from Lichii and Eglantine:**
  - Two fixes for translating the game's processor code: adding large constants, and carrying between additions.
  - Safer start-up for Joy-Cons and motion controls.
  - A rare crash when a thread ends is fixed.
  - A graphics copy right after an image was resized now waits for the resize to finish.
- For testers: with `EDEN_BACK_THREAD_STATS=1`, the log shows what each compute job spends its time on.
- Built with v1.7.6.5's speed profile.

Everything else is as in [v1.7.6.17](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.17).
