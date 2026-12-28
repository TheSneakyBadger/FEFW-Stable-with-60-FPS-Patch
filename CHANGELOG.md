# Changelog

## v1.7.6.19

Freezes and crashes after hours of play are fixed at their main cause, and a damaged shader cache no longer stops the game from starting. If you play long sessions, please update.

- **No more running out of graphics address space after hours of play** ([#101](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/101)). When the game gave back a block of graphics memory next to one that was already free, Fortune's Eden kept counting it as used for good. A little more was lost each time, so after hours it ran out with gigabytes still free. The game then slowed down, froze or crashed, often when a new scene loaded, and the log said "Ran out of SMMU address space!". v1.7.6.17 only fixed part of this. Now all of it is given back. If the space ever does run out, the log says how much was asked for and how much is free. Thanks to neku-46 for the report, and to the Linux player whose 7-hour log led to the cause.
- **A damaged shader cache no longer ends the game at every start** ([#102](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/102)). The part that's still good is kept, one bad entry is skipped, and the rest is rebuilt as you play. This could be what stopped v1.7.6.17 from starting for some people, but that isn't confirmed yet.
- **Windows:** the crash file `user\log\fortunes-eden-crash.txt` now covers one more kind of crash that used to leave nothing.
- Part of the address space fix is adapted from Lichii.
- Built with v1.7.6.5's speed profile. The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.18](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.18).

## v1.7.6.18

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

## v1.7.6.17

Long sessions with lots of battles no longer end in a crash, HD Rumble feels closer to the console, and stopping the game is safer.

- **No more slowdown and crash after long sessions with lots of battles** ([#101](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/101)). When the emulated graphics memory space filled up, the code meant to free the buffers the game had finished with checked the wrong buffer. So it freed nothing and retried forever, flooding the log with "Ran out of SMMU address space!" until the game crashed. It now frees them and carries on. The same bug is in Eden, Eglantine and Lichii. Thanks to neku-46 for the report and log.
- **HD Rumble: RenHDrum 0.8.0.** Pro Controllers and Xbox pads have a new rumble curve for Switch 2 games, closer to the console, and small rumbles are clear again. A held rumble is now sent again while it lasts, so it doesn't stop after a second.
- **Stopping the game** ([#100](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/100)):
  - If NVIDIA's DLSS (Streamline) shutdown never returns, stopping carries on after 5 seconds instead of hanging.
  - The "taking a long time" window no longer freezes while the hang file is written.
  - The log shows each step of closing down the graphics, including how long releasing the graphics pipelines takes.
  - Thanks to xiaobaihe12306 for all the testing.
- **Graphics fixes from Lichii and Eglantine:**
  - Two shader bit-field instructions (BFI and BFE) handle fields that run past bit 31.
  - A 64-bit wrapping shift (SHF.W) no longer shifts one bit short.
  - Clearing only some colour channels no longer wipes the depth and stencil buffers.
  - A page-table range ending exactly on a boundary no longer touches one entry too many.
  - The first launch after updating can take a little longer while the graphics driver rebuilds its saved shaders.
- **AMD and Intel cards:** the 10-second GPU report in the log now includes how busy the GPU is, from Windows' own counters.
- F8 and F9 no longer change hidden settings in the middle of a game ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)).
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.16](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.16).

## v1.7.6.16

Carriage routes fit the ultrawide world map, and a stuck stop now leaves a file that shows why.

- **Ultrawide: carriage routes on the world map now line up with the roads** ([#87](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/87)). Only the large road network was fitted into the centred 16:9 area, so a carriage route drawn on top of it still stretched across the full width. Thanks to Chaoscontrol for the report.
- **When stopping the game hangs, Fortune's Eden writes a file that shows why** ([#100](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/100)). If stopping the game (F5) or closing Fortune's Eden hasn't finished after 10 seconds, `fortunes-eden-hang-<number>.dmp` is written to `user\log`. It holds only each thread's call stack, none of the game's memory or saves. If this happens to you, please attach it with `eden_log.txt` to #100. Thanks to xiaobaihe12306 for the report.
- **More detail in the log about the heavy-scene slowdown** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)): while the game is waiting on a texture table, the log says how that table changes, every 10 seconds.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.15](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.15).

## v1.7.6.15

Long sessions no longer get slower and choppier, and the Stats page charts are back in their circles in ultrawide.

- **Long sessions stay smooth.** After an hour or two, especially after many battles, the game could drop to around 45–50 FPS with stutters until Fortune's Eden was restarted. Whenever the game read memory that a texture had ever been on, it waited its turn to check with the texture cache, and that memory only ever grew, from about 1.6 GB to 4.6 GB in under 20 minutes of battles. It now only checks where the graphics card actually drew, which is very little of it. Thanks to umachwan for the report and log, and to Sunzong236 for testing this fix.
- **Ultrawide: the radar charts on a unit's Stats page are in their circles again** ([#97](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/97)). Our fix for the world map routes ([#87](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/87)) adjusted a camera the game shares with many other things, and the ultrawide patch had already moved the charts, so they were moved twice. Only the route lines are adjusted now. Thanks to AJCazz901 for the report.
- **Fewer texture cleanups when other programs use some video memory** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). With a browser, Discord or a recorder using about 1.5 GB of the card, cleanups started 1 GB sooner than they needed to and came every 15 seconds or so, adding to stutters at scene changes. Now a small drop changes nothing, and a bigger one lowers the limits only by as much as the budget fell. Thanks to Sunzong236 for spotting it.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.14](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.14).

## v1.7.6.14

Fewer slowdowns with NVIDIA DLSS frame generation and in heavy scenes, and save slots can have labels.

- **No more long slowdowns to about 40 FPS in heavy scenes** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). The game rewrites some of its texture lists on the GPU every frame; Fortune's Eden normally uses its own copy without waiting. After a list changed once (often at a scene change), it was waited for at every frame for the rest of the session, which in a heavy scene held the game at about 40 FPS with the GPU looking fully busy. Now it's only waited for until it has stayed the same for a couple of seconds. Thanks to Sunzong236 for the logs and testing.
- **NVIDIA DLSS frame generation no longer holds the game back.** NVIDIA Reflex now only marks frames for frame generation; its sleep is gone. The sleep could keep the game below 60 with the GPU far from busy, for example after a long pause, and each fix for that only caught one more case. Instead, a new frame waits only while frame generation has no free frame to work with.
- **Save slot labels** ([#96](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/96)). In **Emulation → Save Slots**, **Label…** adds a note to a slot's name, **Back Up Now** asks for one, and a checkbox makes F7 ask too. The note after F7 shows the slot's name, and pressing F7 again within 5 seconds no longer makes a second copy. Thanks to wikid24 for the ideas.
- **NVIDIA DLSS stays on after stopping and starting a game.** With DLSS upscaling but AMD or no frame generation, the next game quietly used AMD FSR while the settings still said DLSS. It now restarts Fortune's Eden for the next game, as it already did with DLSS frame generation. Thanks to mbay16 for the report.
- **New option: Switch 2 texture detail** (Graphics → Advanced, off by default). With an upscaler drawing the scene bigger than the game does, textures keep more detail at a distance than on the console. Turned on, they use the Switch 2's detail levels, so small details such as the red highlights in characters' eyes fade with distance as they do on the console.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.13](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.13).

## v1.7.6.13

Home screen fixes: loose game files get the logo, your chosen copy is remembered, and a game folder can be removed.

- **Loose game files show the game's logo.** With the game as loose files (an `exefs` and a `romfs` folder), the home screen showed the written title instead of the logo, and its layout sat lower. The logo is now read from the `romfs` folder, so it looks the same as with a packed game, and the copy list names loose files by the game's folder ("FEFW (loose files)") instead of "exefs".
- **The copy you chose is remembered.** With more than one copy of the game, Fortune's Eden went back to the first one at every start: the game list and the recent files list wrote the same path differently, so it never matched. It now picks your last choice again.
- **Remove a game folder.** **Mods / Saves → Remove a game folder…** lists the folders you added; the one you choose is no longer searched for games. Nothing in it is deleted.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.12](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.12).

## v1.7.6.12

F6 restart works again, closing no longer hangs, and your save can be backed up with F7.

- **F6 restart works with NVIDIA DLSS** ([#95](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/95)). With DLSS or DLSS frame generation on, a restart closes the window and opens a new Fortune's Eden with the game, because NVIDIA's frame generation can't be started twice in one run. The new one never started (Fortune's Eden just closed), and once that was fixed it froze, because the game it was asked to start arrived empty. Both are fixed: restarting, or stopping and starting the game again, brings it back after a few seconds.
- **Closing no longer hangs or crashes** ([#94](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/94)). A background GPU thread could miss the signal to stop, so closing hung (v1.7.6.9's 20-second auto-quit then ended Fortune's Eden), or keep running after part of the graphics code was gone, which ends Fortune's Eden instantly with no error. From Lichii.
- **Save slots** ([#96](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/96)). **F7** backs up your save, also while playing, with a note at the top of the game. **Emulation → Save Slots** lists the backups newest first, and restores one (while no game is running; your current save is kept as a "before restore" slot first), deletes one or opens the folder. Backups go in `user\save-backups`. F7 can be changed in the hotkey settings.
- **Uploads during long loads.** When the game's uploads backed up during a long load, new ones could overwrite data that hadn't reached the GPU yet, and a texture could then show the wrong picture for the rest of the session. From Lichii.
- **Shaders treat invalid numbers like the Switch 2's GPU**, which can show up as white blobs in bloom. The first start rebuilds some graphics pipelines, so it may load a little longer once. From Eglantine.
- A rare texture setup no longer crashes Fortune's Eden. From Lichii.
- The firmware version is no longer shown at the bottom right (it's still in the log).
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.11](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.11).

## v1.7.6.11

Every dialogue speaker now keeps their shape on ultrawide screens.

- **Ultrawide: speakers like Hong Hua are no longer squeezed.** Some speakers' pictures are framed slightly off-centre, and like Zarcone before v1.7.6.10, they showed up narrow and faded beside the dialogue text. Fortune's Eden now checks the game's passes over the speaker picture the same way the game frames them, so every speaker is covered: tested with around 20 characters.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.10](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.10).

## v1.7.6.10

A fix for some dialogue speakers looking squeezed on ultrawide screens, and mouse panning is remembered.

- **Ultrawide: every dialogue speaker keeps their shape.** Since v1.7.6.8, a few speakers, Zarcone among them, showed up narrow and faded beside the dialogue text. Their picture isn't quite square, and one of the game's passes over it wasn't recognised, so it was squeezed twice. They now look like everyone else: whole and the right shape.
- **Mouse panning stays on after a restart** ([#92](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/92)). It turned itself off every time Fortune's Eden started. It's now saved like other settings: once you turn it on (Controls → Player 1 → Mouse panning, or Ctrl + F9), it stays on. It still starts off for anyone who never turned it on.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.9](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.9).

## v1.7.6.9

Closing Fortune's Eden no longer needs Task Manager, and Discord shows the game.

- **Closing no longer hangs forever** ([#94](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/94)). Sometimes the game didn't stop when you closed the window, and Fortune's Eden stayed open in the background until it was ended in Task Manager. Now, if the game hasn't stopped 20 seconds after you close the window, Fortune's Eden saves its settings and quits on its own. When you only stop the game, the "taking a long time to close" box now comes to the front instead of hiding behind the window. Each step of closing is written to the log, to find the cause.
- **Discord shows FE Fortune's Weave** ([#62](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/62)). Your Discord status names the game from the moment Fortune's Eden opens, with the game's picture from Nintendo's eShop page instead of the Eden logo. Discord loads the picture from Nintendo; nothing is included in the download.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.8).

## v1.7.6.8

The speaker beside the dialogue text is no longer cut off on ultrawide screens.

- **Ultrawide: the dialogue speaker is shown whole.** With the ultrawide patch, the character drawn beside the dialogue text was cut off at the edge of the old 16:9 area, the same place for every character. Fortune's Eden now draws the speaker with a wider view and lets their picture reach the left edge of the screen, so the speaker keeps their shape and nothing is cut off. Nothing changes without the ultrawide patch.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.7](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.7).

## v1.7.6.7

Fewer long slowdowns when video memory runs short.

- **Video memory cleanups no longer drag the frame rate down for seconds** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). When a new scene pushed video memory past its limit, each cleanup could spend 60-85 ms waiting for the GPU to copy images back, only to free one or two of them, and the game's threads waited behind it: 30 FPS for about 20 seconds on a 16 GB card. After a cleanup like that, the next ones skip the copying for 2 seconds and free other images instead.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.6](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.6).

## v1.7.6.6

A fix for the frame rate locking low with NVIDIA Reflex until you open a menu.

- **The frame rate no longer stays locked low with NVIDIA Reflex** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). When Reflex gets stuck holding the game back, Fortune's Eden stops its sleep. But a single hitch right after that could look like frame generation running out of frames and turn Reflex back on for the rest of the session. On some laptops it then kept getting stuck and held the game at about 39 FPS (78 shown with 2x) until a menu reset it. Short hitches no longer count: the waits now have to last, and even then Reflex is only let back for a minute or two before the guard can step in again.
- Built with v1.7.6.5's speed profile.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.5](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.5).

## v1.7.6.5

No more crash when closing the emulator, DLC from a loose folder, MFG Unlocker 1.7.2, and a little less work per draw.

- **No crash when closing.** On shutdown, the renderer wrote one last time into the game's GPU state after it had been freed, which could crash the emulator as it closed. The fix is from Lichii.
- **DLC dumped as loose files is loaded** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). Put each add-on in a `dlc` folder next to your `.nup` (or in your loose dump's folder, next to `exefs` and `romfs`), as `dlc\<title id>\romfs`, the same layout Obelisk Chamber uses. The log says which DLC it found.
- **MFG Unlocker 1.7.2** for 3x and 4x DLSS frame generation on RTX 40 and older cards. It brings dashdogy's latest fixes, including how it shuts down with Streamline. An installed 1.7.1 keeps working, and Settings offers the update.
- **A little less work per draw for the draw thread**, from Lichii (DuskDarf1): disabled vertex streams aren't looked up again on every draw, buffers are marked as used once a frame, recent buffer lookups are remembered, and a per-draw lock is skipped when there's nothing to do. In testing, about 2% less draw-thread time per draw at the busiest Dagsion spot. `EDEN_DRAW_TRIM=0` turns it off.
- **The Graphics settings page scrolls** on short screens (720p, Steam Deck) instead of squeezing its rows, which hid the DLSS and MFG Unlocker options.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.4](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.4).

## v1.7.6.4

Less work for the draw thread in busy places and battles, DLC found in a NUP next to the game, and Linux updates that don't miss a release.

- **The game's small uploads go to the draw thread in one piece** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). The game's macros send small uploads, mostly the settings for each compute job, one 4-byte word at a time, and each word was handed to the draw thread and written to graphics memory on its own: up to 1.4 million words a second in a battle. Consecutive words now go as one entry and one write. In testing, the draw thread needed about 10% less time per draw at the busiest Dagsion spot, and in a battle it went from 49% to 38.5% busy. This helps most on CPUs where the draw thread is what holds the frame rate down. `EDEN_INLINE_RUNS=0` turns it off.
- **DLC in another NUP next to the game is loaded** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). Only the add-ons inside the NUP you start were loaded, so DLC in a separate NUP (or in another copy of the game) wasn't seen. Add-ons in the other NUP files in the same folder that belong to the same game are now loaded too, and the log says which file each came from.
- **Built with a fresh speed profile** recorded in Dagsion, a battle and the Saramis hub, for the new code.
- **Linux: automatic updates find the newest release that has its AppImage** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). A new release's Linux files are built and uploaded about half an hour after it goes up; in that time the updater found no AppImage and offered nothing. It now offers the newest release whose AppImage is already there.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing.

Everything else is as in [v1.7.6.3](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.3).

## v1.7.6.3

A little more speed in busy places, a controller that works without setting it up, and a frame generation note removed.

- **Built with a fresh speed profile, now covering more of the emulator.** Profile-guided and whole-program optimisation now also cover the CPU emulator, input and the app, not only the GPU emulation, with a new profile recorded in Dagsion, the Saramis hub and a battle. In the busiest Dagsion spot tested, the GPU thread needs about 2% less time per draw. The buffer tracker also no longer allocates memory each time the game writes its own constant data.
- **A controller works out of the box.** Player 1 used the keyboard until a controller was picked in Controls ("Any" keeps the current buttons as they are). Now, while Player 1 still has the keyboard buttons Fortune's Eden comes with, the first controller found is mapped to it. Choosing a device in Controls, or mapping your own buttons, keeps your choice.
- **No more "AMD FSR 3.1 is usually smoother" note** for NVIDIA DLSS multi frame generation on RTX 40 and older cards with the MFG Unlocker.
- The compiled-code list that comes with Fortune's Eden has the newest entries from testing, including a battle.

Everything else is as in [v1.7.6.2](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.2).

## v1.7.6.2

Fewer stalls when the game reads back from the graphics card, a lighter draw thread in busy places, cleaner DLSS frame generation, DLC from NUP packages, and AMD FSR 4 inside the Linux AppImage.

- **Game reads no longer wait for the draw thread** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63), [#82](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/82)). When the game read memory the graphics card had written, its check waited for the buffer cache's lock, which the draw thread holds while it works: up to 0.6 s of waiting every 10 s after a scene change. The check now has its own small lock.
- **Less work on the draw thread in busy places** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). The game's small inline uploads no longer clear the buffer and shader caches one at a time; that work is gathered up for the next draw. In testing it went from 16% of the draw thread's time to 8%.
- **DLSS frame generation gets the game's own depth and motion** ([#91](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/91)). It was given the dilated copies made for FSR 3 frame generation, which DLSS doesn't expect and which can smear edges. It now gets plain copies.
- **NVIDIA Reflex no longer keeps holding the game back** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). If resetting Reflex has to happen 5 times within a minute, its waits stay off for the rest of the session.
- **Fewer crashes when video memory runs short** ([#86](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/86)). A buffer the driver still refuses is tried in any memory type, in a block of its own, a few more times before giving up, and the log says how much system memory was free.
- **DLC in NUP packages is loaded** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)), from n2den's NUP work.
- **Linux: AMD FSR 4 works from the AppImage** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). The fsr4-vk library was only in the tar.gz; it's now inside the AppImage too.
- The log says where the game's reads of graphics memory spend their time ([#82](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/82)), and the compiled-code list and texture colours that come with Fortune's Eden have the newest entries from testing.

Everything else is as in [v1.7.6.1](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6.1).

## v1.7.6.1

A fix for DLSS frame generation stalling in v1.7.6, and AMD FSR 4 in the Linux build.

- **DLSS frame generation no longer stalls after a few minutes** ([#82](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/82), [#90](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/90)). v1.7.6's new rule turned NVIDIA Reflex's waits off when they seemed to hold the game back. On PCs where the graphics card has little time to spare, those waits are what keep frame generation fed: without them, frames waited seconds for a free slot and the game stuck at 30–46 FPS with stutter. The rule is now off by default, so Reflex works as in v1.7.5.15. (Setting `EDEN_DLSSG_REFLEX_HOLD_GUARD=1` turns it on; it now also puts Reflex back by itself if frame generation starts to stall.)
- **Linux: AMD FSR 4** ([#89](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/89)). The Linux build now includes FSR 4 through [fsr4-vk](https://github.com/Astyyyyy/fsr4-vk), an independent Vulkan version built from the models in AMD's FidelityFX SDK, since AMD's own FSR 4 library is Windows-only. Thanks to **elunesgraces** for testing it.

Everything else is as in [v1.7.6](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.6).

## v1.7.6

Smoother busy towns with NVIDIA frame generation, and world map routes in the right place on ultrawide screens.

- **NVIDIA Reflex no longer holds the game back in busy places** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). With DLSS frame generation in full screen, Reflex could keep the game at 50–55 FPS in the Dagsion crowds while the graphics card and CPU had time to spare: it was asleep most of every frame. Now, when the game runs more than 3% below its frame rate and Reflex is asleep over a quarter of the time, its waits are turned off for 30 s, and for the rest of the session if it happens again. In testing, the same spots run at or close to 60 FPS.
- **Ultrawide: the world map routes are where they belong** ([#87](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/87)). With the ultrawide option on, the paths between places on the world map were drawn across the full width while the map itself sits in the centred 16:9 area. They're now fitted into the same area. Thanks to **Chaoscontrol** for the report.
- **Less work for the GPU emulation in crowded scenes.** The game's graphics commands write millions of plain registers a second; they now reach the emulator's draw thread in batches instead of one at a time, about 5% less work there in the Dagsion crowds.
- Built with a fresh speed profile (profile-guided optimisation) recorded in Dagsion, a battle and the Saramis hub, and the compiled-code list and texture colours that come with Fortune's Eden have the newest entries from testing.

Everything else is as in [v1.7.5.15](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.15).

## v1.7.5.15

Hair and capes as at 30 FPS, no more freezes when a Bluetooth headset switches off, and fixes for the updater and for a rare crash.

- **Hair and capes hang and sway in 60 FPS mode as they do at 30 FPS.** The game moves its cloth a set step every frame, so running it twice as often made hair and capes hang and sway differently. Their gravity and wind are now scaled per frame so each point settles where it would at 30 FPS.
- **No more freeze when the sound output goes away** ([#84](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/84)). When a Bluetooth headset switched off with the Auto (cubeb) output engine, the game could wait forever for the sound to be taken. Now after half a second the queued sound is dropped and the output is reopened on the current default device.
- **The updater starts even where Windows PowerShell isn't found by name** ([#85](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/85)). It now starts it by its full path, then by name, then PowerShell 7, and if none starts it says where the checked download is and how to install it by hand.
- **A rare crash when video memory ran short is gone** ([#86](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/86)). When the graphics driver's budget refused a buffer or image, Fortune's Eden ended the session. It now tries again over the budget, then in system memory.
- **Fixes from the Lichii and Orchid forks**: texture cache bounds and sparse segments, thread cleanup outside the scheduler lock, a shader bitfield edge case, and a race when game code is recompiled.
- **More in the log for long sessions** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)): every 10 s, the time the game's threads spend in the emulator's GPU caches, to find why some sessions slow down after an hour. It costs well under 0.1% of a CPU core.
- The compiled-code list that comes with Fortune's Eden has the newest blocks from testing.

Everything else is as in [v1.7.5.14](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.14).

## v1.7.5.14

A fix for NVIDIA DLSS frame generation slowing the game down on long battle maps.

- **NVIDIA DLSS frame generation no longer holds the game at 44–58 FPS** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). On a long battle map, NVIDIA Reflex could slowly start pacing the game itself: over a few minutes its waits grew from almost nothing to the whole frame, and the game settled at exactly 44.2 FPS with the graphics card half idle, until a menu turned frame generation off. The safeguard from v1.7.5.8 only stepped in at much longer waits (the 19 FPS case after a loading screen). Now Reflex is reset as soon as it waits more than 10 ms a frame beyond what your display's frame rate cap asks for, which catches it minutes earlier, while it is still building up. Thanks to **jh238800** for the log that showed it.
- **Gaps in the game's sound are written to the log.** When the game's sound stops arriving for half a second or more, the log says when and for how long, to find the cause of a rare few seconds of silence.

Everything else is as in [v1.7.5.13](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.13).

## v1.7.5.13

A bigger compiled-code list, for less stutter the first time you reach later maps.

- **The compiled-code list that comes with Fortune's Eden grew to 602,000 blocks** on the main core (from 544,000), with code from later maps and battles (the list comes with the Windows build; on Linux it builds up as you play). Thanks to **InfinitePicaro** for sharing theirs.
- **The steps of closing a game are written to the log**, with the thread behind any read of GPU memory that is no longer there, to find the cause of a crash some players get when pressing Stop.

Everything else is as in [v1.7.5.12](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.12).

## v1.7.5.12

Textures no longer stay a flat colour for long, a choice of which copy of the game to play, and more detail in the log for the remaining hitches.

- **New textures don't stay a flat colour** ([#83](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/83)). Since v1.7.5.11, a texture seen for the first time shows its average colour while it waits to be converted, a few a frame. When a scene brought in hundreds at once, big ones (a character's clothes in a dialogue close-up) could stay flat for seconds. Now any texture that has waited a quarter of a second is converted straight away.
- **Choose which copy of the game Play starts.** With more than one copy of Fortune's Weave in your game folders (a modded copy beside the plain one, say), a list under Play picks which one it starts, and remembers your choice. Before, Play always started the first one found.
- **Check for Updates works in the Linux AppImage.** The button said Linux builds don't update themselves, although the AppImage updates itself at startup. It now runs the same check.
- **Long frames in the log.** Each frame that takes 0.2 s or more gets a line saying which of the game's threads used the CPU in that time and how long the game's file reads, saves and file opens took on your PC, to find what's behind the remaining short hitches at battle and scene transitions. `EDEN_LONG_FRAMES=0` turns it off.
- **A rare crash in the code translator now logs where it happened**, so a log alone is enough to find its cause.
- The compiled-code list that comes with Fortune's Eden grew to 544,000 blocks on the main core. Thanks to **Sunzong236** again.

Thanks to **KawaseMina**, **Donlot** and **Sunzong236** for the reports behind these.

Everything else is as in [v1.7.5.11](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.11).

## v1.7.5.11

Much less stutter the first time you enter an area, even in a brand-new install.

- **New areas no longer hitch while their textures are converted** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63), [#82](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/82)). The first time an area is shown, hundreds of its textures had to be converted for your graphics card at once, up to 780 in 10 seconds, which made 300–750 ms hitches. Now each texture shows its average colour for a moment and is converted a few at a time over the next frames. Fortune's Eden comes with the colours of practically every texture in the game (`texture-colours`, about 100 KB: one colour per texture, none of the game's images), worked out from the game's files and checked against the colours collected in play (99% the same textures, colours within 0.35 of 255). So this works from your very first session. The texture colours and the compiled-code list come with the Windows build; on Linux, both build up as you play. `EDEN_TC_DEFER_CONVERT=0` turns it off.
- **Much bigger compiled-code list.** The game code compiled while testing, which is compiled when the game starts instead of during play, grew from 384,000 to 525,000 blocks on the main core, now including later-game battles. Thanks to **Sunzong236** for sending theirs.
- **Your own texture cache counts too.** On the first start of this version, the colours of every texture already in your texture cache are worked out in the background (a few seconds), including any from before colours were kept.
- **Texture colours and the compiled-code list are saved while you play.** They were only written when the game stopped cleanly; on a PC where Fortune's Eden closed abruptly on Stop, neither was ever saved. The colours are now written every minute they change, and the code list first after a minute of play, then every 3 minutes.
- **A GPU line in the log every 10 s**: how busy the graphics card is, its clock, temperature and power and whether anything held it back, and how much of Fortune's Eden's memory is on the card and in shared GPU memory. It helps tell slowdowns on the card itself apart from everything else. `EDEN_GPU_REPORT=0` turns it off.

Thanks to **Sunzong236**, **InfinitePicaro** and **jh238800** for the logs and data behind these.

Everything else is as in [v1.7.5.9](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.9).

## v1.7.5.9

- **Less stutter in a new install's first session.** The game code compiled while testing Fortune's Eden now comes with the Windows build (`jit-warmup`, about 4 MB: only where the game's code blocks are, no game code and nothing about anyone), so it's compiled when the game starts (about 3 s) instead of in the middle of play. In a first session that was 235,000 blocks (over 2 s of hitches) in the first area alone. It covers the start of the game, Dagsion and the battles tested so far, and grows with each release; what you play beyond it is still remembered for your next session, as in v1.7.5.7.
- **The compiled-code list is saved every 3 minutes of play**, not only when the game stops cleanly. A 51-minute session that ended with Fortune's Eden closing on Stop saved nothing.
- The video memory budget from v1.7.5.7 no longer logs small moves of a few MiB as "lowered" and back.

Everything else is as in [v1.7.5.8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.8).

## v1.7.5.8

- **No more getting stuck at about 39 FPS with NVIDIA DLSS frame generation** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). After a loading screen, NVIDIA Reflex could keep making every frame wait about 50 ms, for minutes, with the CPU and graphics card nearly idle (19.4 game frames a second, about 39 shown at 2x), until it happened to reset itself. Fortune's Eden now notices when Reflex waits that long on 30 frames in a row and resets it.

Everything else is as in [v1.7.5.7](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.7).

## v1.7.5.7

No more stutter when entering an area, without black textures; game code compiled once instead of every session; and frame generation that reads your other frame rate caps.

- **No more stutter as an area loads, and no black textures** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). A texture still being read from the texture cache on disk now shows its average colour for a moment instead of the frame waiting for it (or showing it black); the real texture replaces it as soon as it's read. Textures with see-through parts (leaves, hair) stay hidden for that moment instead. Each texture gets its colour the first time it's loaded with this version, so the smoothness shows from your second session on. On an RTX 4090, an area load went from 576 textures converted on the graphics card and frames waiting about 130 ms per 10 s to none converted and under 10 ms. `EDEN_TC_STAND_IN=0` turns it off.
- **The game's code is compiled at start instead of while you play.** The code compiled in earlier sessions is remembered (in `user/cache/jit`) and compiled again when the game starts (about 3 s), so entering a new area no longer stalls on it: 145,000 blocks (1.2 s) compiled during the first 10 s of play became 1,600 (0.05 s). Also from the second session on. `EDEN_JIT_WARM=0` turns it off.
- **Frame generation reads your other frame rate caps.** It paces to the lowest of your display's refresh rate, an RTSS limit (while RTSS is running), the NVIDIA app's or Control Panel's Max Frame Rate, and **Your frame rate cap**, so two limiters no longer fight. The home screen says which one it's using. Turn off **Stay under RTSS and NVIDIA caps** to ignore theirs.
- **No lurch forward after a hitch in 60 FPS mode** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). After a few long frames, the game's timing came back to 60 slowly, so the game ran up to 1.5x fast for a moment. It now goes straight back once two frames in a row are fast again.
- **Busy scenes at 60 Hz without frame generation** ([#78](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/78)): a game frame that finishes just after a vsync is shown within 4 ms instead of a whole vsync later. Off while DLSS frame generation is on, where it could lock the frame rate lower.
- **Fewer textures reloaded after a loading screen** on cards with video memory to spare (7 GB or more for Fortune's Eden to use): the previous area's textures are kept while there's room, so walking back in doesn't reload 1,500–2,000 of them.
- **Fixed stutter and reloading on 6 and 8 GB cards** ([#73](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/73), [#81](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/81)): their textures are now cleaned up from 85% of video memory as on larger cards, instead of only when nearly full.
- **No more slowdown and audio cutting out when other programs take video memory.** The texture cleanup now follows how much video memory Windows lets Fortune's Eden use right now, not just at start. When a browser, Discord or a recorder took video memory, textures spilled into system memory and a 12 GB RTX 3060 ran at 15–25 FPS with the audio cutting out for minutes. It now cleans up to stay under, and goes back up when the memory is free again.
- The texture cache on disk reads with up to 16 threads (all but 4 of your CPU's), instead of 8.
- More of the game's native shaders translated (geometry shader arithmetic, a guarded logic instruction), and harmless messages no longer fill the log as errors.

Thanks to **jh238800**, **Sunzong236** and **InfinitePicaro** for the logs behind these fixes.

Everything else is as in [v1.7.5.6](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.6).

## v1.7.5.6

NVIDIA DLSS frame generation paced the way native PC games do it, and extracted games found from the folder that holds them.

- **Much smoother NVIDIA DLSS frame generation** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). NVIDIA Reflex now waits at the start of the game's frame (its vsync), as in a native game, and it's told when each of the game's frames really starts. The game's frames are spaced by the emulator's vsync timer on a fixed schedule, as with AMD FSR 3.1, with Reflex's frame limit just above it so the two never take turns holding frames back. Before, Reflex waited at the wrong point and was told the wrong start of each frame, so it often took the graphics card to be the bottleneck and held the game back with the card far from busy. On an RTX 4090 at a 120 cap (2x), steady play went from 53–59 FPS with hitches of 50–100 ms to a steady 59.5, with the game's frames 16.8 ms apart, as with AMD FSR 3.1 frame generation. Each time frame generation comes back on (after a menu, a cutscene or standing still), Reflex's long first wait (65–90 ms) is also skipped. `EDEN_DLSSG_VSYNC_SLEEP=0` puts the old pacing back; `EDEN_DLSSG_PACER=reflex` lets Reflex's frame limit pace instead.
- **Tip for frame generation:** use one frame rate cap only. If you also cap in RTSS, the NVIDIA app or the MFG Unlocker, set Fortune's Eden's **Your frame rate cap** to the same number or lower (it paces 1 below it), and turn off RTSS's Reflex limiter for Fortune's Eden. If the motion isn't even, lower the cap a little (110 at 2x, for example).
- **An extracted game is found from the folder that holds it.** "Choose game folder" found loose files only when you picked their `exefs` folder. Picking the game's own folder (or a folder of games) now works too.
- The home screen's menu button now says **Mods / Saves** instead of "⋯".
- Windows' long-path setting is now picked up (the manifest declared it under the wrong name; from Orchid).

Thanks to **jh238800**, whose laptop logs showed Reflex holding the game back with the card far from busy.

Everything else is as in [v1.7.5.5](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.5).

## v1.7.5.5

Smoother NVIDIA DLSS frame generation, far fewer textures reloaded, the AMD shading fix on Linux, and the texture cache on disk tuned for smaller PCs.

- **NVIDIA DLSS frame generation no longer holds up the game** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). Two things made the game itself wait while NVIDIA paced its frames, so on a laptop RTX 4080 a busy map ran at 47–57 FPS instead of 60 and frame generation kept switching off and on. NVIDIA Reflex's wait now happens before a frame's work is queued, not in the middle of handing work to the graphics card. And frames are now shown on a GPU queue of their own, so the game's work never waits behind NVIDIA's pacing. That queue is used wherever the card has one to spare (NVIDIA cards); `EDEN_PRESENT_QUEUE=0` turns it off.
- **Far fewer textures freed and loaded again** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). Since v1.7.5 the cleanup freed up to 2,000 textures a minute that had been unused for under a second, even with half the video memory free, and each was loaded again the next time it was drawn (a unit's portrait and menus, for example). Now only textures unused for 30 seconds go, until memory gets fuller: 80–150 a minute instead of about 1,800 on an RTX 4090.
- **Shading no longer goes black on AMD cards on Linux** ([#44](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/44)). With SSAO on, caves, the Obelisk chamber and night streets were far too dark on RADV, because the shading pass asked for a larger drawing area than the card supports. It's now kept within the card's limit.
- **Texture cache on disk on smaller PCs** ([#75](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/75)): off by default on graphics cards with 4 GB of video memory or less, where textures are reloaded too often for the disk to keep up (the home screen says so); it reads with 1 thread instead of up to 8 on CPUs with 4 fast cores or fewer; and frames wait for it at most 100 ms a second. Its reads are also faster: a draw's textures are read side by side, straight into place.
- The log now shows where frames wait (every 10 s) and how much of the game's code was compiled, to help track down stutter.

Thanks to **jh238800** for the long, careful testing on [#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63), with side-by-side logs of every setting, behind these fixes, and to **BreakingIce16** for finding the cause of [#44](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/44).

Everything else is as in [v1.7.5.4](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.4).

## v1.7.5.4

- **No more texture pop-in at cutscene cuts** ([#74](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/74)). A cut needs a whole new scene's textures at once, and those read from the texture cache on disk that weren't ready in time were drawn empty for a few frames. A frame now waits for them (up to 40 ms in all, with up to 8 read at a time), and any still not ready are converted on the GPU at once, as before the cache. So a cut or a new area costs a brief hitch at most, never pop-in.

Everything else is as in [v1.7.5.3](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.3).

## v1.7.5.3

- **No more black textures for a split second when arriving somewhere you've been.** Textures from the texture cache on disk were read in the background and could be drawn a frame or two before they were ready, showing black. They're now read 4 at a time, and one the game is about to draw is uploaded first (waiting up to 4 ms a frame in all; most take 1–2 ms).

Everything else is as in [v1.7.5.2](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.2).

## v1.7.5.2

Smoother long sessions on 10 and 12 GB graphics cards, and steadier NVIDIA DLSS frame generation.

- **No more stutter when selecting units on battle maps after a long session** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). v1.7.5 was meant to keep more textures loaded on cards with 10 GB or more, but it compared against the memory Fortune's Eden may use (about three quarters of the card), so only 16 GB cards got it. A 12 GB card started cleaning up with over 2.5 GB still unused, and on battle maps freed and reloaded about 3,500 textures a minute, which stuttered whenever a unit's portrait and menus were loaded. 10 and 12 GB cards now clean up from 85% too.
- **NVIDIA DLSS frame generation stays on through short gaps.** When the game had no motion for a frame or two in the middle of play, DLSS frame generation switched off and straight back on, which restarts NVIDIA's frame pacing for a hitch of its own. It now rides through gaps of up to 6 frames. Menus, loading screens and movies still switch it off.

Everything else is as in [v1.7.5.1](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5.1).

## v1.7.5.1

A fix for freezes on hard drives in v1.7.5.

- **No more freezes on hard drives.** v1.7.5's texture cache on disk reads and writes many small files while you explore, and on a hard drive the game's own reads (its maps and movies) had to wait behind them, for freezes of a few seconds. When Fortune's Eden is on a hard drive the cache is now off, and the home screen says so. On an SSD it works as before.

Everything else is as in [v1.7.5](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.5).

## v1.7.5

Much less stutter in places you've been before, with textures kept on disk, steadier long sessions, and DLDSR in fullscreen.

#### 💾 Texture cache on disk

- **Places you've been load without stutter** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). The game's textures are ASTC, which PC graphics cards can't use, so each one is converted on the GPU the first time it's seen, and again whenever it was cleaned out of video memory. Converted textures are now kept on disk (in `user\cache\textures`), so a texture seen before is loaded instead. Choose the size with **Texture cache on disk** on the home screen: **2 GB** (default), **4 GB**, **8 GB** or **Off**. The oldest are dropped once it's full. Most useful on graphics cards with less video memory.
- Textures are read from disk in the background and uploaded a few at a time, so arriving somewhere doesn't hold up the frame.

#### 🧹 Video memory

- **Steadier over long sessions** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). Images from earlier scenes (and dungeons) unused for 5 minutes are now cleaned up once memory is getting full, instead of being kept until the hard limit while the game's own textures were evicted and loaded again. The sky in use is still kept.
- **Cards with 10 GB or more** start cleaning up at 85% of their video memory (92% for the hard limit), so more stays loaded.
- **Bursts of new textures no longer stall the frame:** spare video memory is used instead of waiting for the GPU every few textures, staying below the cleanup level.

#### 🖥️ DLDSR in fullscreen

- **DLDSR (fullscreen)** on the home screen: with NVIDIA's DLDSR on (*NVIDIA app → Graphics → DSR - Factors*), choose **1.78x** or **2.25x**, and fullscreen plays at that resolution. The upscaler draws to it and NVIDIA's AI filter scales it down to your monitor: with DLSS or DLAA, the sharpest picture. The desktop goes back to its own resolution when you leave fullscreen, switch to another window or close Fortune's Eden. Windows only.
- **On AMD cards it's VSR** (*AMD Software → Display → Virtual Super Resolution*), with every factor the driver offers.
- **1X resolution is recommended:** at other resolutions, the home screen says why and offers a **Use 1X** button.
- The home screen's settings are in three rows, so nothing is cut off.

#### 🔧 Fixes ported from Lichii and Orchid

- **Geometry shaders are drawn** instead of the draws being skipped (ported from [Lichii](https://github.com/zortos293/Lichii) and [Orchid](https://github.com/MythosOfs/Orchid), GPL-3.0), with fixes for them on AMD and Intel cards.
- **Texture cache and memory fixes:** cleanups that freed nothing, images over memory the CPU changed, uploads and copies seen by every stage that uses them, and bounds checks in the texture decoders (which could write into other images on AMD).
- Faster texture unswizzling (from Eglantine).

#### 🔊 Audio

- **The Volume setting is back** in *Settings → Audio* (0–200%) ([#72](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/72)).

Everything else is as in [v1.7.4](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.4).

## v1.7.4

Multi frame generation (3x and 4x) for AMD FSR 3.1 and NVIDIA DLSS, and much smoother frame generation.

#### 🚀 Frame generation

- **Multi frame generation.** Choose **2x**, **3x** or **4x** (**Frames** on the home screen, **Multi frame generation** in *Settings → Graphics*): at 3x and 4x, two or three frames are made for each of the game's, so 60 FPS can fill a 165 Hz or 240 Hz display.
  - **AMD FSR 3.1:** 3x and 4x on any card.
  - **NVIDIA DLSS:** NVIDIA allows 3x and 4x on GeForce RTX 50 cards only. On RTX 40 and older, choosing 3x or 4x offers to download the community [MFG Unlocker](https://github.com/dashdogy/MFG-Unlocker) by dashdogy (MIT licence, not made by NVIDIA and not included in Fortune's Eden). It's checked before it's used. On those cards, FSR 3.1 at 3x or 4x is usually smoother, because RTX 40 cards lack the RTX 50's hardware frame pacing.
- **Much smoother frame generation.** The game's frames are now spaced evenly to fit what your display can show with the made frames between them (a 165 Hz display at 3x: about 54 game frames a second). In 60 FPS mode the game's speed follows, as it always does between 30 and 60 FPS.
- **Your frame rate cap.** If you cap your frame rate (NVIDIA Reflex, RTSS or the driver), type the cap in **Your frame rate cap** on the home screen or in *Settings → Graphics*, so the frames fit under it rather than some being dropped. With NVIDIA DLSS, the same rate goes to NVIDIA Reflex's frame limiter.
- **NVIDIA DLSS keeps 3x or 4x when a game is started again.** A game with NVIDIA DLSS starts in a new Fortune's Eden; the new one used to fall back to 2x with the MFG Unlocker, and didn't write its log.

Everything else is as in [v1.7.3](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.3).

## v1.7.3

A new home screen just for Fortune's Weave, Xbox and PlayStation button icons in the game, and frame generation that no longer halves the frame rate for seconds at a time.

#### 🏠 Home screen

- **Fortune's Weave only.** The game list is gone: the home screen shows the game's icon with its own title logo (read from your copy of the game), the version and play time, **Play**, and a panel with the main settings: 60 FPS, Ultrawide, HDR and paper white, HD Rumble, upscaler and quality, frame generation and button icons.
- **Performance Settings, Game Settings, Settings and Check for Updates** sit under the settings, and the **⋯** button has what the game list's right-click menu did: add a game folder, open the save or mods folder, and install an update or DLC.
- **Until the game is found,** the home screen asks for the folder that holds it, with a **Choose game folder** button.
- **No multiplayer menu or room status.** Fortune's Eden doesn't use Eden's multiplayer rooms, so the *Multiplayer* menu and the "Not Connected" text at the bottom of the window are gone.

#### 🎮 Button icons

- **Xbox or PlayStation button icons in the game.** Choose **Button icons** on the home screen or in *Settings → Controls*: Nintendo Switch (the game's own), Xbox or PlayStation. The game's button pictures are redrawn as it loads them, in your copy only: face buttons, LB/RB and LT/RT (L1/R1, L2/R2), Menu and View (Options and Create), and the d-pad.
- **They follow your mapping.** Each of the game's A, B, X and Y shows the controller button you have it on. With the usual mapping, the game's A (confirm) shows Xbox B or PlayStation ○, the button on the right.
- **The mouse mode prompt shows your shortcut.** Where the game shows SL + SR for switching mouse mode, it now shows Fortune's Eden's own shortcut (Ctrl + Enter by default, or whatever you set it to).
- The icons are drawn as the game starts: if you change them, your controls or the shortcut during a game, Fortune's Eden says they'll update next time you start it.

#### 🚀 Frame generation

- **No more frame rate halving for seconds at a time** ([#55](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/55)). Frame generation (AMD FSR 3.1 and NVIDIA DLSS) paused whenever the graphics card's work briefly backed up, which mostly happens for a moment as the game enters a new area. Each pause could last up to 4 seconds. It now only pauses when the work stays backed up for about a second, comes back as soon as it clears, and doesn't pause at all when pausing wouldn't help.

Everything else is as in [v1.7.2](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.2).

## v1.7.2

Fixes for coloured blocks on battle maps, black characters on some graphics cards, stutters on smaller graphics cards, blocky textures after one bad start, and a game that restarted after stopping it.

#### 🔧 Fixes

- **No more orange blocks and yellow bars on battle maps** ([#60](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/60)). With reactive flushing on (the default), the graphics card's data was copied back into the game's memory at the wrong moment and could overwrite something the game had just written there. The cursor and the movement paths were drawn from those lost writes. Writes the game hasn't sent yet are now left alone.
- **No more black characters on some graphics cards** ([#69](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/69)). As the game starts, the graphics card now converts a few test textures to BC7 and Fortune's Eden checks them. If they come out wrong, it uses BC3 instead.
- **Smoother exploring on graphics cards with less than 8 GB** ([#70](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/70)). BC7 takes much more work to make than BC3, and on a 4 GB card that made exploring stutter. Those cards now use BC3, as v1.6.8.9 did.
- **No more blocky textures after one bad start** ([#71](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/71)). v1.7.1 switched to BC3 until the next update after a single start that ended before the game's first frames, even if the game had just crashed or been closed for another reason. It now takes two such starts in a row.
- **The game no longer starts again after stopping it with F5** ([#67](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/67)). A button still held as the game stopped could press Play on the home screen. Play is now ignored for 1.5 seconds after a stop.
- **Sharp game icons** ([#68](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/68)) on the home screen and in the game list, on scaled screens too.

Everything else is as in [v1.7.1](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7.1).

## v1.7.1

A fix for v1.7 not starting on some AMD cards, a Mouse mode page in Settings, a scroll wheel that only zooms where it should, and fixes for a black sky, long-session stutters and textures the game rewrites.

#### 🖱️ Mouse mode

- **Its own page in Settings.** *Configure → Mouse mode* has the mouse sensitivity, a **Mouse wheel zooms on battle maps** box, and a **Mouse controls** tab where you set the keys and buttons used while mouse mode is on. The Controls page now always shows your normal controls.
- **The scroll wheel only zooms on battle maps.** It used to push the left stick, which zooms on battle maps but walked you forwards and backwards everywhere else. Outside battle maps it now does nothing.
- **WASD works in mouse mode.** With a controller set up, the mouse set of controls had no keyboard keys, so WASD did nothing. Turning mouse mode on now gives it the default keyboard controls once (WASD moves), if it has none.

#### 🖥️ Ultrawide

- **Kompas9's ultrawide v1.2:** the radar charts on the unit Stats page now sit inside the centred 16:9 area.

#### 🔧 Fixes

- **No more hang at game start on some AMD cards** ([#65](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/65)). v1.7 converts textures to BC7 with a converter the graphics driver builds as the game starts, and on some AMD drivers that build never finished. If it isn't ready within 10 seconds, Fortune's Eden now uses BC3 (as v1.6.8.9 did) and the game starts; it remembers that, and tries BC7 again after a driver or Fortune's Eden update.
- **Dagsion's sky no longer turns black after time in menus** ([#64](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/64)). The sky is drawn once and then kept in use; while a shop or other menu covered the screen for a minute, graphics memory cleanup freed it. Anything drawn in the current scene is now kept until the next loading screen.
- **No more stutters building up over long sessions** ([#63](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/63)). When there was nothing to clean up, the graphics memory cleanup still ran every frame, and each run got slower as the session went on (on a 12 GB card, from 37 ms a minute to 940 ms a minute after 18 minutes). It now waits half a second after a run that found nothing.
- **Textures the game rewrites no longer come back wrong** ([#60](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/60)). When the game rewrote a texture after the graphics card had drawn into it, an older drawn copy could win over the new data. Whichever was written last now wins. Ported from Eglantine (kraibse).

Everything else is as in [v1.7](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.7).

## v1.7

HD Rumble for your controller (experimental), and lips that render properly.

#### 🎮 HD Rumble (experimental)

- **The game's detailed vibration on your controller.** Tick **HD Rumble** on the launch screen (beside HDR), then restart Fortune's Eden or reconnect your controller. Fortune's Weave sends fine-grained vibration, and [RenHDrum](https://github.com/trzz1214/RenHDrum) plays it as HD Rumble on a Switch Pro Controller or Joy-Con, as haptics on a DualSense, as rumble on Xbox controllers, and on the grips of the Steam Controller (2026, experimental). Off by default; with it off, rumble is the same as before. Windows only for now.

#### 🎨 Graphics

- **Lips render properly** ([#56](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/56), [#49](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/49)). The game's textures are stored as ASTC, which most PC graphics cards can't read, so Fortune's Eden re-compresses them on the graphics card. They used to go to BC3, which can't hold textures that keep separate masks in red, green and blue, such as the lips one. They now go to BC7: the same video memory, and more accurate across the board.

Everything else is as in [v1.6.8.9](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.9).

RenHDrum is by Three-Dola and contributors (MIT / Apache-2.0); Fortune's Eden uses its Eden integration by samaBR85.

## v1.6.8.9

A fix for broken textures and flashes that v1.6.8.8 brought in.

#### 🔧 Fixes

- **No more broken textures or flashes after a few minutes in the same place** ([#60](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/60)). v1.6.8.8 cleared out graphics data unused for 5 minutes, and some of what it cleared had been drawn by the game itself. It came back wrong: broken textures when selecting units, texture errors on the world map and in caves, dungeon floors flashing blue, or a bright white flash. That clean-up is gone. Graphics memory is still freed at every loading screen, so the #55 fix stays.

Everything else is as in [v1.6.8.8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.8).

## v1.6.8.8

Steady frame generation in busy battles, smooth play map after map, and the Discord setting you can actually reach.

#### 🎨 Graphics

- **NVIDIA DLSS frame generation no longer drags busy battles below 60 FPS.** In battles full of lit effects (many torches and magic floor tiles), one stall could leave the graphics card's work piling up faster than it could be sent, and frames reached the screen late. Frame generation now steps aside for a moment when that happens, usually a quarter of a second, and comes back on as soon as the backlog has cleared.

#### 🔧 Fixes

- **Performance no longer drops map after map** ([#55](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/55)). Battle maps keep loading small files while you play, so the loading screen between them was never recognised and the previous map's textures stayed in graphics memory. Loading screens in battles are now caught, and textures unused for 5 minutes are freed.
- **Discord Rich Presence can be turned on.** In v1.6.8.7 its setting was on a tab that wasn't shown anywhere. It's now in *Configure → General → Discord*.

Everything else is as in [v1.6.8.7](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.7).

## v1.6.8.7

Fixes for frame generation crashes, AMD FSR 4 at high resolutions, menu speed at 60 FPS, and pausing during cutscenes.

#### ⏱️ 60 FPS mode

- **Menus, the map and teleports run at their normal speed again** ([#51](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/51)). v1.6.8.6 slowed UI animations down at 60 FPS, but the game already times them by the clock, so they ended up at half speed. Spoken text still prints at its normal speed.

#### 🎨 Graphics

- **AMD FSR 3.1 frame generation no longer crashes after a few minutes** ([#52](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/52)).
- **NVIDIA DLSS frame generation no longer crashes** when the window changes size or goes in or out of fullscreen.
- **AMD FSR 4 works at 2x resolution and above** ([#53](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/53)). Before, only the menus were drawn and the game stayed black.
- **The NVIDIA DLSS panel points to the NVIDIA app's model override** if you see thin lines with DLSS ([#50](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/50)).

#### 🔧 Fixes

- **Pausing (F4) no longer fast-forwards cutscenes** ([#54](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/54)). The game's clock now stops while paused, so scenes carry on where they were and the voices stay in sync.
- **Games in very deep folders load** ([#48](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/48)). Files with paths over 260 characters couldn't be opened, which left some areas stuck on the loading screen.
- **Buttons in the Fortune's Eden theme are no longer too wide** ([#47](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/47)).

#### ✨ New

- **Discord Rich Presence** shows that you're playing Fortune's Weave on Discord. It's off until you turn it on in *Configure → Web*.

Everything else is as in [v1.6.8.6](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.6).

## v1.6.8.6

60 FPS mode with menus and spoken text at their normal speed ([#46](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/46)), and cutscene effects that no longer jump.

#### ⏱️ 60 FPS mode

- **Menus, windows and other UI animations play at their normal speed.** The game moves every UI animation on by one step per frame, so at 60 FPS menu transitions, windows opening and closing and other UI effects ran twice as fast. Each step is now scaled to the real frame time, so they play as they do at 30 FPS, at any frame rate in between too.
- **Spoken text prints at its normal speed.** Each frame, the game shows 3 more letters of the current line, so at 60 FPS lines printed twice as fast. Letters now come in on the game's own 30 steps a second, so text prints as fast as it does at 30 FPS. Pressing the button to show the whole line works as before.

#### 🎨 Graphics

- **Effects no longer jump back mid-animation.** Some effects, such as the dust clouds in cutscenes, could snap back to an earlier frame now and then. Reactive flushing (Graphics > Advanced) fixes this and is now on by default. Existing settings are switched on once; you can turn it off again if you want.

#### 🔧 Fixes

- **Menu check boxes no longer overlap the text** in the Fortune's Eden and Qt Dark themes ([#39](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/39)).

Everything else is as in [v1.6.8.5](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.5).

## v1.6.8.5

60 FPS mode with mods that reach the game's other modules ([#45](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/45)).

#### 🔧 Fixes

- **60 FPS mode no longer freezes the game on Continue with some mods.** Since v1.6.8.3, when a mod uses the free space after the game's code, 60 FPS mode puts its routines in memory Fortune's Eden adds. That memory went right after the game's main code, which moved the rest of the game's code along a little. Mods whose code reaches those other parts at fixed distances, such as settings mods that add their own options, then read the wrong places and the game froze when loading a save. The memory now goes after all of the game's code, so nothing moves.

Everything else is as in [v1.6.8.4](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.4).

## v1.6.8.4

Pre-rendered cutscenes that keep up in their heaviest scenes ([#22](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/22)).

#### 🎬 Cutscenes

- **The busiest 1440p cutscenes keep up with the voices.** Scenes full of fire or fast camera moves took 30–43 ms per frame to decode, over the 33 ms a 30 FPS video has, so the movie fell further and further behind. The video decoder now works on 4 frames at once, so a finished frame comes out every 10–15 ms.
- **No more frozen movies or a game that won't close.** With several frames at once, the video decoder's threads sometimes all went to sleep with work still left, on PCs with many cores. The movie then froze for good, and closing the game left it running in the background. Fortune's Eden now notices within 20 ms and wakes them, so the movie carries on without dropping frames. (This is a known problem in the decoder itself, [dav1d #444](https://code.videolan.org/videolan/dav1d/-/issues/444).)

Everything else is as in [v1.6.8.3](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.3).

## v1.6.8.3

A fix for a crash in cutscenes with frame generation, and 60 FPS mode with mods ([#30](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/30), [#39](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/39)).

#### 🔧 Fixes

- **No more crash in long pre-rendered cutscenes with frame generation on.** In v1.6.8.2, about 30 seconds into a pre-rendered video, Fortune's Eden could close to the desktop. Frame generation kept a reference to the game's UI image, which the new video memory cleanup freed while the video played (it was unused for 30 seconds), and NVIDIA's driver crashed when the next frame used it.

#### ⚡ 60 FPS mode

- **Works alongside more mods.** Mods that use the free space after the game's code (settings and quality-of-life mods among them) turned 60 FPS mode off, because its routines go in that same space. They now go in memory Fortune's Eden adds after the game's code. A mod that changes the same game code as 60 FPS mode still turns it off.

Everything else is as in [v1.6.8.2](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.2).

## v1.6.8.2

Video memory that no longer builds up over long sessions ([#31](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/31), [#37](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/37)), and less waiting on the emulator in busy scenes ([#41](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/41)).

#### 🧠 Video memory

- **Cleaned up at loading screens.** Fortune's Eden now notices when the game loads a new area (from its reads of the map's data). Once the new area is running, it frees what the previous one used. Memory drops at each area change instead of climbing all session: in testing, one area change took it from 12.4 GB back to 5.6 GB.
- **Old render targets are freed after 30 seconds unused.** Before, they were only freed once memory reached the faster cleanup level (12.6 GB on a 24 GB card). Even then, the cleanup threw out the game's textures first, so memory sat at that level, reloading textures every few seconds.
- **Small leftover images go after 5 minutes unused.** They used to be kept for good, and grew to 3.6 GB over an hour.

This helps cards with 8 GB or less most: they start each area with a clean cache.

#### ⚡ Performance

- **The game's writes to graphics memory no longer wait for the drawing thread.** On busy battle maps the game makes tens of thousands of these writes a second. Each one waited while the emulator's drawing thread drew, which caused small freezes when moving units on some CPUs ([#41](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/41)). They're now collected and applied together before the GPU uses them.

#### ⚙️ Settings

- **"Turn ambient occlusion off"** replaces the "Ambient occlusion" box on the Performance page. Ambient occlusion stays on unless you tick it, and if you had already turned it off, it stays off. Every tick box on the Performance page now makes the game lighter.
- **60 FPS mode moves to the Graphics page**, next to Ultrawide. It's still on the launch screen too.
- **F10 no longer switches between docked and handheld.** It was easy to hit by accident, and handheld mode drops the game to 1080p. The menu item and the controller shortcut (Home+X) still work.

#### 🐧 Linux

The Linux build now comes with each release: **Fortunes-Eden-linux-x86_64.tar.gz** below. Extract it and run `./start-fortunes-eden.sh`. From this version on it updates itself, like the Windows build. It's newer and tested on fewer PCs, so please [report how it goes](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues).

Everything else is as in [v1.6.8.1](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8.1).

## v1.6.8.1

A quick fix for three frame generation problems in v1.6.8.

#### 🔧 Fixes

- **Frame generation is back in Settings → Graphics.** In v1.6.8 it only showed on the launch screen, so the **Download from NVIDIA** button for NVIDIA's frame generation files was missing too. Choose **NVIDIA DLSS** there to see the button.
- **No more UI ghosting with HDR on.** With AMD FSR 3.1 frame generation and HDR, the UI moved with the scene and left trails when the camera moved. The UI now stays still, as it does without HDR.
- **NVIDIA DLSS frame generation works when you start a game again.** After you stopped a game, starting it again fell back to AMD FSR 3.1 for both the upscaler and frame generation. NVIDIA's software can't be set up twice in one run, so after NVIDIA frame generation has run, **Play** now reopens Fortune's Eden straight into the game.
- **Clearer log when NVIDIA frame generation can't start.** If NVIDIA's frame generation files are missing, the log now names them. Before, it blamed the graphics card or Windows.

Everything else is as in [v1.6.8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/releases/tag/v1.6.8).

## v1.6.8

Frame generation (AMD and NVIDIA), the main settings on the launch screen, and video memory that no longer creeps up over long sessions.

#### 🎞️ Frame generation (experimental)

A frame made between each two of the game's, so **60 FPS shows as 120** (or 30 as 60). Choose it on the launch screen or in **Settings → Graphics → Frame generation**. It's off by default and applies when the game starts.

| Option | What it needs |
|---|---|
| **AMD FSR 3.1** | Any graphics card. |
| **NVIDIA DLSS** | A GeForce RTX 40 or 50 card, hardware-accelerated GPU scheduling on in Windows, and NVIDIA's frame generation files: **Settings → Graphics → Frame generation** has a **Download from NVIDIA** button for them (NVIDIA's files aren't included). If it can't run, AMD's is used instead. |

- **Works with any upscaler**, and with HDR and the ultrawide patch.
- **The UI stays still.** The game draws its UI separately, so frame generation moves only the 3D scene. Menus, prompts and the minimap don't ghost or shimmer when the camera moves.
- **Each shown frame gets its own motion.** The game presents a frame after it has already started the next two; frame generation matches every frame to the motion and UI it was drawn with.
- **Only in the 3D scenes.** It uses the game's own motion data, which menus and movies don't have, and pauses there.
- **Needs a display faster than the game's frame rate**: 120 Hz or more for 60 FPS. It adds about half a frame of input delay.
- **The status bar shows which one is running**, next to the upscaler (for example *NVIDIA DLSS Frame Gen*).
- Built on AMD's FidelityFX SDK 1.1.4 (FSR 3.1 frame interpolation and optical flow, MIT) and NVIDIA Streamline 2.14 (DLSS frame generation, loaded from your own DLLs: none are included).

#### 🐧 Linux (test build)

Updated to v1.6.8: **[Fortunes-Eden-linux-x86_64.tar.gz](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/raw/test-builds/Fortunes-Eden-linux-x86_64.tar.gz)**

- NVIDIA DLSS (upscaling and frame generation) is Windows-only.
- AMD FSR 3.1 frame generation is included, but untested on Linux so far.

#### 🏠 The main settings on the launch screen

Beside **Play**, so nobody misses them:

- **60 FPS**, **Ultrawide** and **HDR** (with its **paper white** slider) checkboxes.
- **Upscaler**, **Upscaler quality** and **Frame generation** drop-downs.
- A **Performance Settings** button that opens the Performance page.

They're the same settings as in the Settings window and take effect when the game starts.

#### 🧠 Video memory over long sessions ([#31](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/31), [#35](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/35), [#37](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/37), [#38](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/38))

Over an hour or two, video memory crept up until the card was full. On 8 GB cards that meant drops to 10 FPS or red and green garbage and a crash; on bigger cards, slowdown after a couple of hours.

- **The cause:** images the GPU had drawn into but couldn't copy back to the game were never cleaned up. These were mostly render targets from earlier scenes, and they piled up.
- **Now** those unused for 30 seconds are freed once memory passes the cleanup level, so memory levels off.
- **On low-memory cards**, cleanup no longer copies back and frees images used in the last 2 seconds, which caused stretches of 20 FPS on 6 GB cards.
- **NVIDIA DLSS stays on** if it fails while video memory is over budget, instead of switching to AMD FSR 3.1 for the rest of the session. It also falls back to FSR 3.1 when it fails inside NVIDIA's code.

#### 🎛️ 60 FPS mode

- **Works with mods ([#30](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/30), [#39](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/39)).** It's applied after mods and only into space no mod uses, so the two no longer crash together. If a mod changes the same instructions, 60 FPS mode turns itself off and the mod still works.
- **Other game versions:** 60 FPS mode turns on when all 57 places it changes are found unchanged (it was made for 1.1.0).
- The old **60fps** add-on folder becomes the setting.

#### ⚡ Speed and sound

- **About 30% less game CPU time** in busy scenes such as the Saramis hub: the game's writes to memory the GPU wrote no longer wait for the draw thread.
- **Cutscenes ([#22](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/22)):** the video decoder runs on its own thread.
- **New: Settings → Performance → Reduced scenery detail**, for slower PCs.
- **New: Settings → Audio → Audio buffer** (Low, Medium, High) for crackling sound ([#29](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/29)).
- **Controller rumble** is sent from its own thread, so it no longer holds up the game ([#36](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/36)).

#### 🔧 Other changes

- **HDR paper white** setting ([#33](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/33)).
- **The updater resumes dropped downloads** ([#32](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/32)).
- **Mouse mode:** the hint next to its button points at the button (right-click it for the sensitivity).
- The log says what the emulator built during slow frames, and what the cached images are every 5 minutes, to help with reports.

## v1.6.7.4

A proper 60 FPS mode, a new Performance page, and video memory that stays put in long sessions.

#### 🎞️ 60 FPS mode, built in

Turn it on in **Settings → Performance → 60 FPS mode**, then start the game. It's off by default.

- **No more slow motion.** The old 60 FPS cheat forced a fixed 60, so the whole game slowed down whenever your PC dropped below it. Now game speed follows your real frame rate anywhere from **30 to 60 FPS**: at 45 FPS the game still runs at normal speed, just with fewer frames.
- **About 50 per-frame timers fixed.** The map cursor and markers, menu animations and scrolling text, physics, cutscene screen shake, character creation, look-at and hold timers all keep their normal speed at any frame rate.
- **Smooth capes and hair.** They're simulated every frame, with gravity, wind, damping and stiffness scaled to the frame time.
- **Steadier on hitches.** A single slow frame (a shader being built) is ignored instead of making the game jump.
- Only for game version **1.1.0**. An old `60fps` add-on folder still turns it on; you can delete it.
- Thanks to **Jbuck7**, whose 60 FPS cheat was the map of where the game counts per frame. The fixes themselves are new code.

#### 🎛️ New Performance page

Lighter versions of the game's own graphics effects, for PCs that can't hold the frame rate. Nothing on disk is changed; they apply when the game starts.

| Option | What it does |
|---|---|
| **Reflections** | Full, Reduced (8 rays instead of 32, a little grainier) or Off. Mostly helps in the hubs. |
| **Ambient occlusion** | The soft shading in corners. Off saves GPU time everywhere, with flatter lighting. |
| **Reduced crowd detail** | Crowd characters switch to simpler models twice as soon, lightening busy towns and battles. |

#### 🧠 Video memory stays put in long sessions

On a 24 GB card, video memory used to climb towards 18 GB within 15 minutes and then clean up in stutter-causing bursts. At 1x it now settles around 14 GB.

- **Freed memory goes back to the driver.** Large textures get their own allocation and the rest use smaller blocks, so cleanups no longer leave gigabytes stranded.
- **Cleanup measures what's really in use**, so it stops throwing out textures it doesn't need to.
- **Unused buffers are freed** after 30 seconds (before, most cards never freed them).
- **Busy scenes are cleaned up straight away** instead of filling to the limit, while images the GPU drew into that can't be written back are kept, so effects don't go black.

This should also help the slowdown some players saw over an hour or two, and 8 GB cards. If you still see a slowdown in long sessions, please send your log.

#### 🔧 Other fixes

- The **Play** button on the launch screen is tall enough for its text again.
- **Linux (test build):** no more "Too many open files", and the updater is Windows-only.

## v1.6.7.3

Mouse controls, faster busy scenes and cutscenes, and fixes for long sessions.

- **New: mouse mode.** Fortune's Weave has a Joy-Con mouse cursor on Switch 2, and your PC mouse can now drive it: the cursor moves with the mouse, left and right click work, and the scroll wheel zooms (like W/S).
  - Turn it on with the **Click to turn mouse mode on** button at the bottom of the window, or **Ctrl + Enter**. While it's on, the PC cursor is hidden and kept inside the game window; Ctrl + Enter or the button turns it off again.
  - **Right-click the button to set the mouse sensitivity** (1–20, default 4), also while the game is running.
  - **Separate controls for mouse play.** Player 1 now has two sets of controls, normal and mouse, and turning mouse mode on or off swaps between them. Pick which set to edit in *Settings → Controls*. The mouse set starts as a copy of your normal controls.
  - The game normally only shows its cursor while the right Joy-Con lies flat; a small built-in patch to the game's 1.1.0 executable lets the PC mouse show it whatever the controller is doing.
- **Cutscenes decode much faster ([#22](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/22)).** The game's 1440p AV1 cutscenes are one tile per frame, and the old decoder could only use one CPU thread for that, so a heavy frame took about 50 ms and some cutscenes dropped to 5–8 FPS on slower CPUs. They're now decoded with dav1d, which splits each frame across all threads and has AVX2/AVX-512 code. (The old decoder is still there as a fallback.)
- **The Saramis Guesthouse and other busy scenes run faster ([#27](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/27)).**
  - A shader instruction the game uses to add up values in shared memory reported every successful update as a failure, so the game's loops kept adding until their safety limit: wrong results and a ~10 ms compute shader that held the Guesthouse at 45 FPS. Found and measured by nanachi7700.
  - Crowds bind three texture arrays of 1,024 entries on every draw; they're now capped at 256 entries, which KektJ measured at about 40 ms frames instead of 52–66 ms, with correct textures.
  - The texture cache no longer goes through every cached image view and framebuffer each time it removes an image (nanachi7700's patch).
- **VRAM Usage Mode is now hidden and kept at Conservative.** On Aggressive the texture cache grew until it filled the card (an RX 7700 XT log showed it reach 10 GiB over 90 minutes, with the game down to 16 FPS until restarted). Some players still see a gradual slowdown over an hour or two on Conservative; that is being looked into, and restarting the game clears it.
- **NVIDIA DLSS no longer gives up for the whole session after one failure ([#31](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/31)).** On an 8 GB RTX 3070 Laptop, DLSS ran out of video memory after 15 minutes; the emulator then switched to AMD FSR 3.1 for good while still holding DLSS's memory, and the game fell to 15–30 FPS. Now DLSS's memory is freed, FSR 3.1 stands in for 30 seconds and DLSS is tried again (up to 3 times). On 8 GB cards, *Upscaler quality* Performance uses the least video memory.
- **Volume is always 100%.** The volume setting, its status-bar button and hotkeys are gone; use your PC's volume instead. Mute still works.
- ***File → Open Save Data Location* opens the folder that really holds your save**, next to Fortune's Eden.exe. With a `.nup` or loose files it used to open an empty folder.
- **The launch screen and game list show the game's real version** for `.nup` and loose files, instead of 1.0.0 (based on a55uka's Eglantine change).
- **Fixes from a Linux player's investigation (RX 6700 XT):** some of the game's compute shaders wrote far past their local memory (a GPU fault and lost device on Linux's RADV driver), presentation could wait longer than needed, and one shader feature was declared incompletely.
- Two more fixes from Eglantine: shader inputs at the top of the attribute range (gabrielskaminski) and the compute subgroup size on GPUs that only support it for other stages (Yuri Olive).
- The source is now also on this repository's [`source`](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/tree/source) branch, with each release's exact source on a `source-v<version>` branch, as well as in `source.zip`.

## v1.6.7.2

- **AMD FSR 3.1 for everyone who updated from v1.6.2 or earlier.** v1.6.3 replaced the old upscaler tick boxes with one *Upscaler* list and made AMD FSR 3.1 the default, but a config with no box ticked was moved to the game's own DLSS, the default before then. So most players who've been updating since then were still on the game's own DLSS, with *Upscaler quality* greyed out. They're now moved to AMD FSR 3.1 once. If you prefer the game's own DLSS, choose it again in *Settings → Graphics → Upscaler*; that choice is kept.

## v1.6.7.1

- **Updated installs get the tuned image and speed settings.** A fresh install starts from the package's settings file, but an update keeps your own, where settings you never changed say "use the default", and that default was the emulator's built-in value, not the package's. So updated installs had vsync FIFO instead of Mailbox, asynchronous shaders off, anisotropic filtering Automatic instead of 16x, reactive flushing on and FSR sharpening 25% instead of 150%. The built-in defaults are now the package's values, so they apply after updating too. Settings you changed yourself are kept.
- **Text fits in buttons, tabs and lists at Windows display scaling** (125%, 150%): the theme's padding was too big, and the launch screen's Play button sized itself from a smaller font than it drew.
- **No more "Decryption keys are missing" question at startup.** *Tools → Install Decryption Keys* is still there.
- **The .exe's icon updates with the app's icon in future builds.** If Explorer still shows Eden's old icon for `Fortune's Eden.exe` after updating, that's Windows' icon cache: run `ie4uinit.exe -show` (Win+R) or sign out and back in.

## v1.6.7

A new look and a much shorter Settings window.

- **New look.** A Fortune's Eden theme (deep plum and gold, rounded controls, card-style groups, a sidebar-style settings list) is the new default; if you were on the previous default dark theme you're switched to it once, and a theme you picked yourself is kept. A new app icon (original artwork: a sword through a woven gold-and-crimson ring with laurel) replaces Eden's.
- **Launch screen.** Above the game list, a card for Fire Emblem: Fortune's Weave shows its icon, version and play time, the upscaler and its mode, and **Play**, **Game Settings**, **Settings** and **Check for Updates** buttons.
- **Settings cleaned up.** About 55 settings that don't apply to Fortune's Weave, duplicate the upscaler, or only tune the emulator's internals are no longer shown. Settings now has six pages: **General, System, Graphics, Audio, Controls** and **Advanced** (advanced graphics and post-processing effects, game folders and paths, logging).
  - Gone from view: library applet modes, the window filter and anti-aliasing (the upscaler does those jobs), the frame pacing target (its "60 FPS" never unlocked 60 FPS: the 60fps add-on does), the renderer (Vulkan only: the upscalers, HDR and FSR 4 need it), aspect ratio (Ultrawide covers 21:9), region, time zone and custom clock, the microphone, the network page (no online play), and GPU and CPU emulation internals.
  - **Hidden settings are reset to the right values every time Fortune's Eden starts**, so nothing changed in an older version can stay stuck with no way to change it back: Vulkan, multi-core on, 16:9, no anti-aliasing, Bilinear window filter, Auto frame pacing, the 12 GB memory layout the game needs, GPU mode Fast, ASTC recompression Auto, and the rest at their defaults.
- **Game Settings has only Add-Ons and Input Profiles ([#27](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/27)).** A per-game value of any other setting used to silently beat the one in Settings (a per-game Upscaler quality of Native kept a player at DLAA after they'd chosen Performance). Per-game values of those settings are now ignored, so Settings always applies.
- **Add-ons can be changed while the game is running ([#26](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/26)),** applied the next time the game starts. If you start the game from its file, you can now tick the 60fps add-on from *Emulation → Configure Current Game → Add-Ons*.

## v1.6.6.2

- **The Saramis hub (war arc) no longer drops to 15–20 FPS on mid-range PCs ([#18](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/18)).** The game builds some texture lookup tables on the GPU. The emulator reuses its own copy and checks it against the GPU's a frame later, but as a safety net it also did a real, blocking read of each table every 250 ms. A blocking read waits for all the work queued on the GPU; in the hub on an RTX 3060 that took about 85 ms, about 6 times a second, with the game's own threads stalled behind it (and a pause menu brought the frame rate straight back). The safety read now runs every 2 seconds; the per-frame check is unchanged.

## v1.6.6.1

- **Fixed: a broken picture with NVIDIA DLSS (and FSR) in some cutscenes.** In one cutscene the game's motion vectors sat in memory the emulator had first seen used for an 8-bit colour image, and the upscaler was handed them in that colour format: DLSS got garbage motion (smearing, warped edges), and NVIDIA's Streamline logged "Cannot have undefined format" several times a frame. The upscalers now read the colour, motion, depth and output images in the formats the game's own DLSS pass reads them in.

## v1.6.6

- **AMD FSR 4 now really starts on Radeon cards.** v1.6.4 and v1.6.5 still fell back to FSR 3.1 ("FidelityFX error 1", seen on an RX 7700 XT). AMD's FSR 4.1.2 library (FSR SDK 2.4) requires the app to say which API version it was built for, and takes the Vulkan device under a newer descriptor type; the emulator now does both, as AMD documents (and still tries the older way if that fails). Confirmed working on an RX 7700 XT. No particular AMD driver version is needed.
- **The status bar names the upscaler's mode:** *NVIDIA DLSS - DLAA*, *AMD FSR 3.1 - Balanced*, *AMD FSR 4 - Quality* and so on, instead of the scene's scale. *Scale* now always shows the picture's scale (1x with the quality modes).
- **Upscaler quality settings explain themselves:** above 1X resolution, a note under the list says the modes only work at 1X; with the game's own DLSS chosen, the list is greyed out, with a note that it always runs at Performance.

## v1.6.5

- **New: Upscaler quality.** *Emulation → Configure → Graphics → Upscaler quality* chooses how big the game's 3D scene is drawn before the upscaler brings it to the full picture. Fortune's Weave itself always draws at 720p and upscales to 1440p (Performance); the emulator can now draw the scene bigger while the menus, text and the rest of the picture stay at 1440p:

  | Mode | 3D scene (docked, 1X) | NVIDIA DLSS runs as |
  |---|---|---|
  | Native | 2560×1440 | DLAA |
  | Ultra Quality | 1920×1080 | Quality |
  | Quality | 1680×945 | Quality |
  | **Balanced (new default)** | 1600×900 | Balanced |
  | Performance | 1280×720 (the game's own) | Performance |

  Native is the sharpest and the heaviest: the upscaler only smooths edges. Each step up costs GPU time (Balanced draws about 56% more scene pixels than Performance), so on a laptop or an older card Performance may still be the better choice. It works with AMD FSR 3.1, NVIDIA DLSS and AMD FSR 4 at the 1X resolution (the default). At other resolutions, and with the game's own DLSS, it stays at Performance for now. Takes effect when a game starts; the status bar shows the scene's scale (e.g. *Scale: 1x, scene 1.25x*).
- **AMD FSR 4: the log now says why it can't start.** On some Radeon cards AMD's FSR 4 library still refused to start ("FidelityFX error 1") and FSR 3.1 ran instead; AMD's own messages are now written to the log. (Fixed in v1.6.6; a driver update didn't help.)
- This build reuses v1.6.3's PGO profile, as v1.6.4 did.

## v1.6.4

- **Busy scenes run faster: each draw is prepared about 40% faster where the game draws a lot** ([#18](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/18), [#21](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/21), [#28](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/28)). Measured standing still in the Saramis hub (war arc), with the per-draw timing statistics: 8.9 µs per draw in v1.6.3, 5.3 µs now; the thread that prepares draws went from 89% busy to 68%, and the hub from 53–55 FPS to a steady 60 with the 60 FPS mod on a Ryzen 7 9800X3D. Slower CPUs that dropped to 15 or 25 FPS there should gain the most.
  - The game's large texture arrays (about 2,800 entries a draw) are decoded once and shared by every render pipeline instead of each pipeline rebuilding its own copy: rebuilds went from about 9,000 a second to about 560, and 99% of draws now reuse their texture descriptors as they are.
  - The per-draw check for a draw sampling its own depth target only does that work when a depth target is attached, through a per-texture-bank list, instead of going over every bound texture on every draw.
- **Automatic updates.** On start, Fortune's Eden checks GitHub for a newer release and asks whether to update (*Update Now*, *What's New*, *Skip This Version* or *Later*; during a game it waits until you stop). Update Now downloads the new version with a progress bar, checks it against the SHA-256 checksum GitHub lists (no checksum, no install), then closes, installs and restarts into the new version. The `user` folder (saves, settings, keys, mods, shader cache) is never touched. Turn it off with *Check for updates* in the settings. **From v1.6.3 or older, download v1.6.4 by hand once**; later versions arrive through the updater.
- **AMD FSR 4 now starts on AMD cards.** The emulator's workaround for broken float16 maths in recent AMD drivers (and on NVIDIA RTX 30-series and newer, and Intel) switched float16 off for the whole device, which FSR 4's networks need, so it always fell back to FSR 3.1 (seen on an RX 7700 XT). Float16 now stays available to FSR 4 while the emulator's own shaders still avoid it.
- **Corrected: the FSR 4 library is AMD's own.** `amd_fidelityfx_upscaler_vk.dll` in v1.6.2 and v1.6.3 was AMD's signed FSR 4.1.2 Vulkan library from the FSR SDK 2.4, not the fsr4-vk community port the notes named. The notes and licences now say so (`licenses\amd-fsr4`), and the build only packages an AMD-signed copy. It supports Radeon RX 6000, 7000 and 9000.
- The timing statistics (`EDEN_BACK_THREAD_STATS=1`) split out texture-table builds, render-target updates and the feedback-loop check; the texture-table statistics (`EDEN_TEXTURE_TABLE_STATS=1`) show how many changed arrays came from another pipeline's decode.
- This build reuses v1.6.3's PGO profile: code unchanged since v1.6.3 keeps its profile-guided optimisation; the reworked draw setup is optimised without it.

## v1.6.3

- **Speed back to v1.6.1 levels: the v1.6.2 download was built without profile-guided optimisation (PGO).** Every release since v1.3 was a PGO build, with whole-program optimisation; v1.6.2 was a plain build by mistake, so the emulator's CPU-side code ran noticeably slower (typically 10–20% for an emulator). That showed most in CPU-limited moments: busy battles, turning around in Dagsion, ultrawide, 60 FPS and laptops. v1.6.3 is a PGO build again, trained on v1.6.3's own code.
- **Video memory no longer creeps past the limit in long sessions ([#23](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/23)).** v1.6.2 took memory still waiting to be destroyed off its measurement of video memory in use. Under steady texture cleanup on 6 GB cards that let real use climb up to 2 GB past the limit over a couple of hours, spilling into system memory, with growing stutter and audio dropouts. v1.6.3 measures real use again and instead pauses cleanup for 6 frames after a pass (what the v1.6.2 change was trying to achieve), except near the limit, where it cleans up every frame as v1.6.1 did. GPU texture conversion also no longer runs past its memory limit when a batch of large textures loads. The once-a-minute "Video memory in use" log line now also shows the texture estimate and that minute's cleanup activity.
- **Video memory: cleanup starts earlier on big cards.** Long sessions could creep towards the limit, where the driver and other programs push video memory over and performance drops. Faster cleanup now starts at 70% of the limit and hard cleanup at 85%, instead of 2.4 GB and 0.8 GB below it. A 24 GB card now settles around 12–15 GB instead of 15–17 GB; a 16 GB card around 8.4–10.2 GB; 8 GB cards are almost unchanged.
- **AMD FSR 3.1 is the default upscaler**, and the upscaler is now one dropdown, *Emulation → Configure → Graphics → Upscaler*, instead of three tick boxes: **AMD FSR 3.1** (any card, the default), **Game's own DLSS**, **NVIDIA DLSS** (GeForce RTX, the best picture; the download button appears under the list when it's chosen) and **AMD FSR 4** (Radeon RX 7000/9000). FSR 3.1 replaces the game's own DLSS network, which runs as dozens of emulated compute passes a frame, so it takes work off the emulator; the game's own DLSS is still there if you prefer its look. NVIDIA DLSS and FSR 4 fall back to FSR 3.1 when they can't start. **Updating keeps your choice:** if you'd ticked NVIDIA DLSS or FSR 4 it stays selected, otherwise you keep the game's own DLSS (v1.6.2's default); new installs and reset settings get FSR 3.1.
- **RomFS mods now work with `.nup` games ([#24](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/24)):** translations and texture replacements under `user\load\04007EF01F8AE000\<mod>\romfs` were listed in Add-Ons but never applied to a `.nup` (or a loose-file dump). Patch by ZinthosFett, adapted from Eglantine.
- **The status bar shows which upscaler is running**, next to the resolution: AMD FSR 3.1, NVIDIA DLSS, AMD FSR 4 or Game's own DLSS. If NVIDIA DLSS or FSR 4 can't start, it shows the FSR 3.1 that replaced it.
- **Experimental, for slow AV1 cutscenes ([#22](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/22)):** `EDEN_VIDEO_LOOKAHEAD=4` (2–8) lets the game queue several cutscene frames before it waits for one to be decoded. Normally every frame the game hands in waits for the oldest one, so the multi-threaded AV1 decoder only ever has about one frame to work on, and very heavy 1440p scenes (~50 ms a frame) drop the cutscene to 5–8 FPS. Off by default until it's confirmed not to break any cutscene.
- Build script: warns when a portable build is made without PGO.

## v1.6.2

A big fixes release: a full review of the emulator's code (about 120 findings) went into it, plus HDR and two new optional upscalers.

- **New: HDR output (HDR10).** Fortune's Weave has its own HDR mode on Switch 2, and it now runs on PC: turn on Windows HDR, then tick *Emulation → Configure → Graphics → HDR output (HDR10)* and start the game. The game's *Brightness* and *UI Brightness* options then work. Off by default; without Windows HDR the picture stays SDR.
- **New: optional AMD FSR 3.1 and AMD FSR 4** in place of the game's own DLSS (*Graphics*):
  - **Use AMD FSR 3.1 in place of the game's DLSS** runs on any graphics card (AMD's FidelityFX SDK, MIT; the upscaler from Eglantine, Duck912). In testing the game's own DLSS looked better at this game's 2× upscale, so FSR 3.1 is off by default; it's there for anyone who prefers it. Its sharpening follows the FSR Sharpness slider.
  - **Use AMD FSR 4 in place of the game's DLSS** is for AMD Radeon RX 7000/9000 cards, through [fsr4-vk](https://github.com/Astyyyyy/fsr4-vk), a community Vulkan port of FSR 4.1.1 (not made or endorsed by AMD; RX 9000 runs the full FP8 model, RX 7000 the INT8 one; RX 6000 cards may run the INT8 one too, more slowly, but that's untested). Its provider, `amd_fidelityfx_upscaler_vk.dll`, is next to the exe. It didn't start on an NVIDIA RTX card in testing; when it can't start, FSR 3.1 (when ticked) or the game's own DLSS runs instead.
  - Order: FSR 4 or NVIDIA DLSS when ticked (only one of the two), then FSR 3.1 when ticked, else the game's own DLSS, the default. **On GeForce RTX cards, NVIDIA DLSS looks much better than either.**
- **New default image settings** (new installs and reset settings; your own settings are kept): *Window Adapting Filter* **Bilinear** (was FSR), anti-aliasing **off** (was FXAA, which only softened the game DLSS's ghosting and blurred text), **vsync Mailbox** (was off: no tearing, little added latency; drivers without Mailbox fall back to normal vsync) and FSR sharpness **25%** (only FSR 3.1 and the FSR window filter use it).
- **Crash fixes:**
  - Service threads reading memory the GPU had cached wrote past a 6-entry per-core table (random heap corruption).
  - The GPU's page-kind map was changed without its lock while the GPU thread read it.
  - Textures kept alive for a queued download could be destroyed while the GPU still used them (device lost); they now wait the usual 8 frames, and are no longer written back into memory the game has released.
  - A texture lookup could return a texture deleted earlier in the same pass.
  - The graphics driver service's open-file table had no lock; its fence callbacks are now removed before it's destroyed (crash at stop).
  - A stop that takes over 10 seconds no longer kills the emulation thread and reuses the half-stopped system (crash or hang on the next start): it asks to keep waiting or quit. The status bar no longer reads statistics while the game shuts down.
  - Switching between two 8 GB-plus memory layouts no longer keeps the old memory block.
- **Saves:**
  - Old saves from loose-file dumps (title 0) are now copied across even when an empty save folder for the game already exists, which some boot paths create first; the copy goes into a temporary folder and is only moved into place once it's complete, and the old save is kept. (Renaming folders always failed before; fixed.)
  - A `user` folder copied from another build, with a custom NAND folder set, now uses this build's own `user\nand` saves instead of the custom NAND.
- **Sound:**
  - Clicks at sound loops and where streamed sounds join: the ADPCM decoder read every sample with the wrong sign.
  - Battle sound stutter on 4-core CPUs ([#8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/8)): the thread that answers the game's audio calls ran at normal priority while holding the lock the top-priority mixer needs. It now runs at top priority, and 6 sound buffers are queued instead of 4 (10 ms more latency, more margin).
  - A sound buffer could be played before its samples were written (garbage audio and growing latency, rarely).
  - Master volume above 100% dipped at 101% and clipped badly at 200%; it's now a straight 2× gain at 200%.
- **Graphics:**
  - Alpha-tested edges (foliage, hair, fences) no longer lose or gain one level of transparency (v1.5.1's fade fix rounded the cut-off onto a step instead of between steps).
  - Float atomic shaders reading through more than one buffer no longer fail to build (a missing effect; the bath scenes use them).
  - Engine uploads and the software blitter now use the Switch 2's texture layout.
  - A clear of one layer of a layered target no longer wipes every layer.
  - Shader fixes: unsigned shifts by 32 or more give 0; folded bit-field inserts are masked; each nested loop gets its full safety budget; the AMD-only discard reordering no longer drops discards or moves them out of loops.
  - AMD RX 5000/6000/7000/9000 cards keep min/max sampler filtering (it was switched off on every AMD card).
  - Drawing an upscaler's output (or the game's texture draws) no longer leaves the next draw thinking its pipeline is still bound.
  - A minimised window no longer spins the CPU.
  - HDR's 10-bit picture is shown with the right format.
- **Performance:**
  - **8 GB cards:** the texture cleanup counted video memory still waiting to be freed as in use, so it cleaned up again every frame for several frames, about 6× more than needed; and every texture written back waited for the GPU separately (up to 40 waits, the 20–90 ms hitches). Both fixed: one wait per pass.
  - About 1–3 ms less work per frame on the GPU thread: draws no longer copy their whole descriptor list.
  - GPU texture conversion submits work every 8 textures instead of after each one.
  - Shader builds: each block uses 4 KB instead of 12.5 KB, and the largest compute shaders sort their jumps much faster (smaller hitches).
  - Cheats that only write data no longer pause every CPU core 12 times a second to flush compiled code.
  - The sound mixer no longer clears 32 KB per voice every 5 ms.
- **Other fixes:** cheat files load once (Windows found them under both letter cases, so toggle cheats cancelled out); a `.nup` whose first update has no version name no longer shows 1.0.0; ultrawide only stretches the picture when its patch actually applied; corrupt `.romfs`, `.nup` and keys files can no longer hang or crash the loader; a rumble dropped by the 15 ms filter is no longer recorded as sent; writes crossing a 2 KiB boundary no longer lose half their GPU tracking; after three cancelled GPU waits the next one no longer pauses every CPU core; cutscene frames are invalidated after being written, and a stopped video decoder hands back its unshown frames.
- `EDEN_NVIDIA_VIDS=1` turns on dynamic vertex input on NVIDIA drivers 580.119.02 and newer (the old driver check was broken and always turned it off). Off by default, because it changes every pipeline and the shader cache would rebuild.

## v1.6.1

- **Fixed: 8 GB graphics cards dropping to about 2 FPS for minutes** (reported on an RX 7600 at nightfall). To re-compress a texture on the GPU, v1.6 first decodes it into a temporary full-colour image four times the texture's size, which can't be freed until the GPU is done with it. When a scene loads many textures at once, these piled up: on that card, 757 MB in half a second, past what the driver allows, so textures spilled into system memory and the game crawled at 2 FPS for three minutes. The temporary images now share a limit of 1/64 of the card's memory (128 MB on an 8 GB card, at most 256 MB), and over it the GPU's earlier work is waited for and its images reused. The log notes the first 20 times this happens.
- **Correction: v1.6 never had a UI ghosting bug.** The ghosting reported during v1.6 testing (button prompts at the screen edges leaving a faint shifted copy while moving) came from **NVIDIA Smooth Motion**, the driver's frame generation, which was switched on for `Fortune's Eden.exe` in the NVIDIA app. It only showed with that exe name, which is why renamed test builds looked clean, and it was wrongly blamed on a faulty v1.6 build. If you see UI smearing while moving, turn off Smooth Motion (NVIDIA app → Graphics → Program Settings) or frame generation in Lossless Scaling for this program.
- **The resolution options show this game's real sizes.** They still listed the original Switch 1 sizes (1X as 720p/1080p). Fortune's Weave on Switch 2 draws its 3D scene at 720p and upscales it with its own DLSS to 1440p, and the setting scales both, so the options now read 1X (1440p, native), 1.5X (2160p, 4K), 2X (2880p, 5K), 3X (4320p, 8K) and so on (docked mode).

## v1.6

- **Battle starts no longer freeze while textures convert: ASTC textures are now re-compressed on the GPU** (ported from Eglantine, Duck912). The game's textures are ASTC, which PC graphics cards can't use directly. Until now there were two choices: *Uncompressed*, converted on the GPU but needing so much video memory that only 20 GB cards could use it safely, or *BC3*, a quarter of the size but converted on the CPU, on the thread that prepares every frame, so the picture and sound froze for a moment whenever a battle loaded many textures at once. Now, with *ASTC decoding* on *GPU* (the default), the graphics card decodes each texture and re-compresses it to BC3 itself, off the CPU. In testing, a large battle on BC3 that used to freeze ran at 57-60 FPS throughout, using 7-11 GB of video memory where Uncompressed used 15-19 GB.
- **ASTC recompression Auto now always picks BC3** when the GPU re-compresses (Vulkan with *ASTC decoding* on *GPU*). The 20 GB rule is gone, so 8-16 GB cards get the same smooth result as big ones. With the CPU decoding modes or OpenGL, Auto keeps the v1.5.1 rule. *Uncompressed* is still there for anyone who wants the best image and has the video memory; *BC1* and *BC3* chosen by hand are re-compressed on the GPU too. The log says what Auto picked and when the first texture is re-compressed on the GPU. `EDEN_GPU_BCN_TRANSCODE=0` goes back to re-compressing on the CPU, for comparisons.
- **Smoother play when video memory fills up.** ASTC textures are slow to convert, so the texture cache kept them until memory was almost full and then had to throw many away at once, which stuttered. Once memory use passes the expected level, ASTC textures that haven't been used for 30 seconds are now freed early instead. In testing with video memory capped at 7 GB, a scene that dropped to about 35 FPS ran at 55-60.
- Includes v1.5.2's fix for the NVIDIA DLSS crash.

## v1.5.2

- **Fixes a crash with NVIDIA DLSS on** (ported from Eglantine, Duck912). A few minutes into some sessions, often at a scene change, the emulator closed with an error in `nvoglv64.dll` (NVIDIA's driver). Drawing DLSS's output into the game's image read its target framebuffer on the graphics driver's thread, after the texture cache could already have removed it, so the driver was asked to draw into a framebuffer that no longer existed. It now reads the framebuffer when the command is recorded. This was also in v1.5 and v1.5.1.

## v1.5.1

- **Game updates: the right version, and loose updates** ([#11](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/11)). The game's main menu always showed v1.0.0 for a `.nup` or a loose dump, even with an update in it, because the emulator only knew the version of installed games. It now reports the update's version, also for a `.nup` that doesn't record one (it then reads the update's own control data, or recognises the 1.1.0 build). Loose dumps can now carry an update too: put it in an `updates\<number>\` folder (with its `exefs`, `romfs` and `control.nacp`) next to the dump's `exefs`/`romfs`, or next to a `base` folder holding the dump. The newest one runs, with its files laid over the base's. **Note:** the ultrawide option is made for game version 1.1.0 (code build `DB93B012…`); other versions have different code, so it doesn't apply to them. The 60 FPS patch is set up for 1.1.0 too and may also work on 1.0.0 (not confirmed yet). The log's `name=main` line shows which build is running.
- **Big graphics cards can use more of their video memory.** The default *VRAM Usage Mode* (Conservative) capped every card from 8 GB up at about 7 GB, even a 24 GB one, so at higher resolutions or with the ultrawide option the emulator kept clearing and reloading textures. It now allows three quarters of the card's memory, and never less than before: 8 GB and smaller cards are unchanged, a 12 GB card gets 9 GB, a 16 GB card 12 GB, a 24 GB card 18 GB. The free quarter avoids the stutter *Aggressive* can cause by running right up to the card's limit. The log shows the limit.
- **ASTC recompression is now Auto by default.** The game's textures are ASTC, which PC graphics cards can't use directly, so the emulator converts them. *Uncompressed* is converted on the GPU (smoothest, best quality) but needs a lot of video memory; *BC3* takes a quarter of the space but is converted on the CPU, which can freeze the picture and sound for a moment when a battle loads many textures at once. *Auto* picks for you at each start: **Uncompressed** when the emulator may use about 15 GB of video memory or more (in practice 20 GB cards and up, such as an RTX 3090/4090 or RX 7900 XT/XTX) and the resolution is below 1.5x (with the ultrawide option, only at 1x); **BC3** otherwise. The log says which it picked and why. Choosing Uncompressed, BC1 or BC3 yourself still works as before. New installs get Auto, and so do configs that never changed this setting.
  > ⚠️ **Don't pick Uncompressed by hand on a card with less than 20 GB of video memory.** The game used 13.5 GB within a minute at 1x with ultrawide on Uncompressed: on smaller cards it runs out of memory, and the game stutters or drops to single-digit FPS (an RX 7700 XT fell to about 5 FPS in Dagsion). If you copied an old `user` folder that has Uncompressed set, change it to Auto in *Graphics → Advanced → ASTC recompression*.
- **Sound no longer stutters when the CPU is busy** ([#8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/8)). The threads that mix the game's sound ran at a lower priority than the emulated CPU cores and the GPU threads, so on CPUs with 4 fast cores they only got leftover time in battles and busy cutscenes, and the sound stuttered or crackled. They now run at the same top priority. They only mix for a few milliseconds at a time, so nothing else slows down.
- **The emulator's threads wait properly on newer CPUs** (ported from Eglantine #120 and #137). On Intel 12th gen and newer, and in some cases on AMD, a thread waiting for a set time could wake early and report "timed out" (or miss a signal), so threads like the timing thread kept waking and rechecking instead of sleeping, using CPU the game could have had. They now wait until the deadline or the signal.
- **Laptops and 4-core CPUs: smoother sound.** This build splits the GPU work over two busy threads for extra speed. On CPUs with only 4 fast cores (many laptops have 4 fast and 4 slow ones) that second thread competed with the game's own threads, and battles' sound crackled or beeped even at 30 FPS ([#8](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/8)). It's now off automatically on CPUs with 4 or fewer fast cores; the log says which way it went. `EDEN_GPU_SPLIT=2` turns it back on, `EDEN_GPU_SPLIT=0` turns it off anywhere.
- **Logs show frame pacing again, without growing back.** Every 10 seconds one line gives the FPS, the average and worst time between frames, and how many frames took over 50 ms and over 100 ms. So a log shows whether a PC keeps up, at about 360 lines an hour instead of one line per frame (v1.4.2's 27 MB logs).
- **Logs show video memory use** about once a minute, the texture cache's limits at the start, and any cleanup of old textures that takes 20 ms or more.
- **Logs record what NVIDIA DLSS is given whenever it changes**, not only at the start, to track down scenes where it misbehaves ([#5](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/5)).
- **Fewer shader hitches during fades** (from Eglantine #544, measured on this game: one scene built 101 shaders instead of 925). When the game fades something in or out with its alpha test on, the cut-off value moved by less than one visible step each frame, and each value built a new shader. It's now rounded to the 256 steps the game's textures can actually show.
- **Cutscene video keeps up with the voices** (adapted from Eglantine). The game shows one video frame for each frame it draws, so on a PC that runs a cutscene below the video's frame rate, the picture fell further and further behind the sound. Frames the sound has already passed are now skipped, so the picture catches up. Nothing changes on a PC that keeps up. `EDEN_VIDEO_PACE=0` turns it off.
- **Crash fixes from Eglantine:**
  - The GPU no longer keeps old data after some memory copies.
  - The window can be resized, fullscreened or alt-tabbed without the swapchain being destroyed while the GPU still uses it.
  - A shader that fails to build no longer crashes the driver; its draws are skipped.
  - A depth-buffer copy no longer loses the device on NVIDIA.
  - Two threads can no longer clear the same list of GPU-written memory at once.
  - Stopping the game no longer crashes with *ASTC decoding* set to *CPU Asynchronously* (a texture still decoding wrote into freed memory).

## v1.5

- **Fixed: the sky turning black after opening the map** (in Dagsion: blue in the menu, black after the map, sometimes staying black). The emulator's texture cache frees images that haven't been used for a few frames. Images the GPU drew into are normally kept or copied back to game memory first, but some (ones that overlap other images awkwardly) were freed with nothing kept. The game draws its sky colour table once and keeps reading it, so when the map covered the screen long enough for the table to be freed, the emulator rebuilt it from game memory, which never had it: black sky, clouds still fine. Small images the GPU drew (up to 4 MB; the sky table is one) are now always kept, even when video memory is nearly full; larger ones are still freed as before. In testing the sky stayed blue through every map visit (it went black on the first visit before), keeping at most about 160 MB more.
- **Slightly smoother busy scenes.** In crowds the GPU back thread, which limits the frame rate there, asks "has the GPU written to this memory?" about 850,000 times a second, and 87% of the answers are no. A bitmap with one bit per 4 KiB page now answers most of those without searching the range tree. The answers are exactly the same (a page is only cleared after a full search finds it empty); tested against a byte-by-byte reference over about 1.7 million random queries. A small gain in crowded towns, none elsewhere. `EDEN_NO_PAGE_FILTER=1` turns it off.
- **Fixed: recurring stutter for some players** ([#2](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/2)). Since v1.3.1, each CPU core skipped the GPU-cache check for the last 16 pages it wrote to instead of only the last one. Testing had already shown that this made the game "feel like 10 FPS" while the FPS counter looked fine: the game's writes reached the GPU one batch late, so frames came out unevenly. It went into the build anyway, by mistake, and the docs said it was off. It's off now (back to 1 page, as in v1.3). `EDEN_CPU_WRITE_PAGES=16` still turns it on for testing. Thanks to the player who traced it.
- **Fixed: cutscene voices missing and dialogue animations ending early with CPU Clocks on Boost or Overclock** ([#1](https://github.com/TheSneakyBadger/FEFW-Stable-with-60-FPS-Patch/issues/1)). Those settings made the game's clock run 1.7× (Boost) or 2× (Overclock) too fast, so movies played at about 51 FPS instead of 30 and their voices dropped out. The game's clock now always runs at the real rate, and the CPU Clocks setting is gone; a saved Boost or Overclock no longer does anything.
- **Much smaller logs.** A 34-minute session wrote a 27 MB log, too big to send most places: 87% of it was one line written every frame. That line now only appears for the first few frames and when the picture size changes, and "Unmapped Device ReadBlock" is logged once per read instead of once per 4 KiB page. The same session now writes about 1-2 MB.
- **The version is in the window title** (*Fortune's Eden v1.5*) and at the top of the log, so it's clear which release a log came from.
- **Optional ultrawide 3440x1440 (21:9) setting, off by default.** *Graphics → Ultrawide 3440x1440 (21:9) for Fortune's Weave* applies [Kompas9](https://github.com/Kompas9/Switch-Game-Patches)'s ultrawide patch (v1.1, MIT, built in) when the game starts and stretches the picture to the window: the 3D camera is widened to 3440x1440 and the HUD, menus and movies stay centred at 16:9 (movies get black bars). For 21:9 monitors, played fullscreen. Only for game version 1.1.0 (build ID `DB93B0125F485060`); other versions are left alone. A setting rather than a mod folder, so it stays off when an older `user` folder is copied over this build.

**Updating from v1.4.2:** replace `Fortune's Eden.exe` with the new one, or extract v1.5 to a new folder and copy your old `user` folder into it.

## v1.4.2

- **Fixed: 3D scenes losing their background** (bath scenes went black around the characters, sometimes only after a while). Some scenes use a compute shader with a shared-memory compare-and-swap (`ATOMS.CAS`), which the native shader translator didn't support, so every run of it was skipped. It's now translated (to a Vulkan atomic compare-exchange).
- **Another bath-scene shader no longer skipped:** a float add to GPU memory (`RED.ADD.F32`) is now translated too.

**Updating from v1.4.1:** replace `Fortune's Eden.exe` with the new one, or extract v1.4.2 to a new folder and copy your old `user` folder into it.

## v1.4.1

- **Cutscenes no longer drop to about 5 FPS.** Fortune's Weave's 1440p cutscenes are AV1 videos, and in their busiest scenes decoding a frame took up to ~40 ms, more than the 33 ms a 30 FPS video allows. Whenever the video fell behind, the game's frame rate collapsed until the scene got lighter. Their frames are encoded as a single tile, so the decoder (libgav1) worked mostly on one thread however many it had. It now decodes several frames at once (frame-parallel, 12 threads on a 16-thread CPU): in the same cutscene the decoder now keeps up with time to spare, and the cutscene plays at a steady 30 FPS. `EDEN_AV1_THREADS=N` sets the thread count; `EDEN_AV1_FRAME_PARALLEL=0` decodes one frame at a time as before.
- **Stricter check on the v1.3.1 handle-table shortcut** (a precaution for the sky sometimes turning dark in Dagsion). The shortcut reuses texture-handle tables the game builds on the GPU instead of waiting for them, and checks the GPU's copy afterwards. A table now needs 32 identical reads before the shortcut is used for it (was 8), a table that ever changes is always waited for from then on, and every table is still read for real at least every 250 ms. Changes are logged (`Texture-handle table ... changed`). In testing no table changed, so 60 FPS keeps the v1.3.1 gain. `EDEN_SPECULATIVE_HANDLES=0` still turns the shortcut off.

- **A copied `user` folder now uses its own saves.** Settings stored the full path of the build's NAND, SD, mod and dump folders, so a `user` folder copied into a new build (as the update steps say) kept using the folders of the build it came from: saves kept going to the old folder, and *Open Save Data Location* opened that one. Paths pointing at another build's `user\nand` (and `sdmc`, `load`, `dump`, `tas`) are now ignored in favour of this build's own, and this build's own folders are stored without a full path, so the `user` folder works wherever it is copied. A folder you picked yourself elsewhere is kept. If you updated by copying a `user` folder before, your latest saves may still be in the old build's `user\nand`: copy that `nand` folder over this build's `user\nand`.

**Updating from v1.4:** extract v1.4.1 to a new folder and copy your old `user` folder into it.

## v1.4

> **30 FPS is how Fortune's Weave runs on Switch 2**, and this build runs it smoothly by default. The 60 FPS patch stays **off by default**.

- **Optional NVIDIA DLSS in place of the game's own DLSS** (GeForce RTX cards). The game upscales with a small DLSS network made for the Switch 2, which can leave ghosting around moving characters. With *Graphics → Use NVIDIA DLSS in place of the game's DLSS* ticked, the full PC version of NVIDIA DLSS (through NVIDIA Streamline) does that step instead, from the game's own colour, depth, motion vectors and camera jitter. Off by default. NVIDIA's files aren't included: the **Download from NVIDIA** button under the setting fetches them from NVIDIA's Streamline release (or uses the DLSS the NVIDIA app has downloaded). If DLSS can't run, the game's own DLSS runs as before. Ported from Duck912's work in Eglantine; this build looks up DLSS's input images without creating any, which stopped driver crashes in an early port.
- **New default image settings:** AMD FSR window filter at **0% sharpness** (was 50%) and **FXAA** anti-aliasing (was off). FXAA softens the ghosting of the game's own DLSS, and 50% sharpness looked oversharpened with NVIDIA DLSS.

**Updating from v1.3.1:** extract v1.4 to a new folder and copy your old `user` folder into it. A copied `user` folder keeps your old image settings: set *Window Adapting Filter* sharpness to 0% and *Anti-Aliasing* to FXAA yourself if you want the new defaults.

## v1.3.1

> **30 FPS is how Fortune's Weave runs on Switch 2**, and this build still runs it smoothly by default. The 60 FPS patch stays **off by default**, but it's noticeably smoother in busy scenes now; on a fast PC, try it at **1x resolution**.

- **Smoother 60 FPS in busy scenes.** The game builds some texture-handle tables with compute shaders and draws with them a few draws later. Reading them back made the emulator wait for the GPU about once a frame (up to ~1.3 ms), although the tables never change. Once a table has come back identical 8 times in a row, the emulator uses the copy it already has, checks the GPU's version once it's ready, and goes back to waiting for that table if they ever differ (in testing they never did). `EDEN_SPECULATIVE_HANDLES=0` turns this off.
- **Less lock contention from CPU writes.** Each CPU core now remembers the last 16 GPU-owned pages it wrote to (was 1), so repeated writes skip the cache lock: up to ~200,000 fewer lock calls a second in busy scenes. `EDEN_CPU_WRITE_PAGES=1` restores the old behaviour.
- **Fewer shader-compile stutters:** translated shaders are reused between graphics pipelines that share them (Wael3rd, from PokeDinner, an Eglantine fork). `EDEN_NX2_SHADER_REUSE=0` turns it off.
- **Measured** on a Ryzen 7 9800X3D + RTX 4090 at 60 FPS, 1x, running the same loop in Dagsion: doubled frames in the busiest section went from about 45% to about 20%; over the whole run, frames on time went from 78% to 89%.
- **Profile-guided optimisation retrained** with these changes.
- **Build script:** `-Symbols` builds a copy with debugging symbols for profiling (same code).

**Updating from v1.3:** extract v1.3.1 to a new folder and copy your old `user` folder into it (saves, settings and shader cache), or just `user\nand` for saves only.

## v1.3

> **30 FPS is how Fortune's Weave runs on Switch 2**, and this build runs it smoothly by default. The 60 FPS patch stays **off by default**; on a fast PC, try it at **1x resolution**.

> **Saves are stored next to `Fortune's Eden.exe`** (in `user\nand`), **not** in `%APPDATA%\eden`. See [Saves](README.md#saves).

- **Renamed to Fortune's Eden:** the app is now `Fortune's Eden.exe`, and its window is titled *Fortune's Eden*.
- **Profile-guided optimisation** trained on Fortune's Weave (Dagsion, battles, menus). The emulator's CPU-side code is laid out for the paths the game uses; still runs on any x64 CPU. At 60 FPS it cut doubled frames by about a quarter in testing; at 30 FPS the game was already on time almost every frame.
- **Loose files and `.nup` share one save folder.** Loose-file dumps now register the game's real ID (`04007EF01F8AE000`) instead of `0000000000000000`. The first time you start the game, an old loose-file save is copied across automatically if there's no save under the new ID yet (the old folder is kept).
- **Shutdown and restart fixes** from PokeDinner (an Eglantine fork): no hang on stop when the audio renderer outlives its manager (kraibse); starting the game again in the same window no longer hangs or crashes (Takoroka).
- **Error-reporting crash fix** and clearer logs for unsupported system calls and missing keys (xDarkWindx).
- **60 FPS advice:** measured on a Ryzen 7 9800X3D + RTX 4090, 1x resolution halved the 60 FPS choppiness compared with 2x (doubled frames 3.4% vs 6.5%).
- **Build script:** portable PGO (`-Pgo Train` / `-Pgo Use`) and `Save-PGO.ps1`.

**Updating from v1.2.x:** extract v1.3 to a new folder and copy your old `user\nand` folder into it (and `user\cache` to keep the shader cache). Loose-file saves are carried over automatically.

## v1.2.1

- **All settings are now global** (*Emulation → Configure*) instead of in a Fortune's Weave per-game profile, including the 12 GB memory layout. A per-game profile only applies when the game's ID matches exactly, so some dumps (for example a `.nup` packed with a different ID) or an old `user` folder copied over could fall back to the defaults, including 4 GB, which hangs on loading. The global settings now match what the profile had: GPU accuracy Fast, asynchronous shaders on, vsync off, 16x anisotropic filtering, reactive flushing off, VRAM Conservative, FSR at 50% sharpness, anti-aliasing off. The emulator itself is unchanged from v1.2.

**Updating from v1.2:** no need to re-download if your game loads. Otherwise set *Emulation → Configure → System → Memory Layout* to **12 GB**, or extract v1.2.1 and copy your `user\nand` folder into it.

## v1.2

> **The 60 FPS patch is now OFF by default.** Its frame pacing is poor and can feel choppy, while 30 FPS runs flawlessly. It's still included: to try it, right-click the game → *Properties → Add-Ons* and tick **60fps**.

> **Saves are stored next to `eden.exe`** (in `user\nand`), **not** in `%APPDATA%\eden`. See [Saves](README.md#saves).

- **60 FPS patch off by default** (unticked under *Add-Ons*; the files are still included).
- **AMD graphics fix:** shader registers read before being written are now zero, as on NVIDIA, instead of leftover garbage that can show as stray coloured patches on AMD GPUs. Ported from [Djihads80's Eglantine](https://github.com/Djihads80/Eglantine) (by arisqz). No change on NVIDIA.
- **Preset graphics:** AMD FSR window adapting filter at 50% sharpness, anti-aliasing off (was FXAA).
- **Building from source fixed:** `cmake-options.txt` is now in the repo, and the README lists exactly what to put together.
- `source.zip` updated with the AMD fix.

**Updating from v1.1:** extract v1.2 to a new folder and copy your old `user\nand` folder into it to keep your saves. If you copy the whole old `user` folder instead, your old graphics and 60 FPS settings come with it.

## v1.1

> **The 60 FPS patch has poor frame pacing: it can feel choppy and uneven. At the game's normal 30 FPS this build runs flawlessly.**
> The patch is on by default. For the smoothest experience, turn it off. If it still feels choppy **delete** the folder `user\load\04007EF01F8AE000\60fps` (next to `eden.exe`). Unticking it under *Add-Ons* isn't always enough.

> **Saves are stored next to `eden.exe`** (in `user\nand`), **not** in `%APPDATA%\eden`. Copy your `nand` folder in to keep existing saves. See [Saves](README.md#saves).

- **`.nup` support.** Fortune's Weave can now be played from a single `.nup` package as well as from loose files. Add the folder that holds it to the game list, or open it with *File → Load File*. The NUP loader is ported from [Djihads80's Eglantine](https://github.com/Djihads80/Eglantine) (GPL-3.0-or-later). Only playing is supported: packing, unpacking and editing NUPs aren't included, and add-on content inside a `.nup` isn't loaded.
- **VRAM Usage Mode is now Conservative** in the Fortune's Weave profile (it was Aggressive). On Aggressive the texture cache can grow to almost the whole graphics card during a long session and spill into system RAM, causing repeated one-second freezes of picture and sound after about half an hour. Conservative caps it at about 6 GB plus 1 GB per resolution-scale step.
- The download zip now uses standard forward-slash paths, so it extracts correctly with 7-Zip and other tools as well as Windows.
- `source.zip` is updated with the NUP code.
- **Switching from loose files to `.nup`?** The two save to different folders (`0000000000000000` vs `04007EF01F8AE000` inside your profile folder). Copy the first to the second to carry your progress over. See [Saves](README.md#saves).

**Updating from v1.0:** extract v1.1 to a new folder, then copy your old `user\nand` folder into it to keep your saves (or copy the whole old `user` folder to keep your settings and shader cache too). If you copy the whole `user` folder, set VRAM Usage Mode to Conservative yourself: right-click the game → *Properties → Graphics → Advanced*.

## v1.0

- First release: portable build of xDarkWindx's eden-fefw 1.12 (on Duck912's Fortune's Weave fork) with a start-up crash fix, settings tuned for Fortune's Weave, the 60 FPS patch and the Microsoft C++ runtime included.
