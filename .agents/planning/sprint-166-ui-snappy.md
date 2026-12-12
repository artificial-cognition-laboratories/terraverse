# Sprint 166: the UI, snappy and sure

The page has worked for a while, but it lags, sometimes badly, misses keys, and sometimes doesn't change when the
screen does (Play, into the world: the menu's create-world screen left over the game until Esc twice). Found on
11 Dec, reading the shell:

- **Frames lost.** The engine asks Chromium for a frame every one of its own (external begin frames, 80 fps here),
  but Chromium's capturer keeps at most `windowless_frame_rate` (60) a second and drops a frame too soon after the
  last. The last frame of a change, dropped, is never replaced while the page stays still: the stale screen, and
  a typed letter or a hover shown only at the next change (the caret's blink, 500 ms).
- **Keys to the wrong side.** Who has the keyboard is the page's `capture` intent: focus, a query, Chromium's
  thread, the Inbox, the next frame. Keys typed meanwhile go to the game (the palette's first letters); after Esc
  closes it they go to the page (W lost). A press and its release can land on different sides (a stuck key). The
  browser's focused only by a click on the page.
- **Verbs that stall a frame.** `creative.list` 241 ms, `settings.get` up to 29 ms, on the main thread.

## Plan

1. **No frame lost.** Chromium's cap above any engine rate; once the page's gone quiet after a paint, one refresh
   (`Invalidate`), so what it shows last is shown. Counted in the debugger.
2. **The keyboard, decided at once.** Its own leaf out of `Shell`: the engine takes the keyboard for the page the
   moment it opens a screen that types (a column of the screens' table) and gives it back as it closes; the page's
   own focus (the menu's fields) taken on Chromium's thread as it arrives, not a frame later (Chromium's own
   focus callback, `OnVirtualKeyboardRequested`, only fires for focus by a click, so it misses `.focus()`); a
   release goes where its press went; the browser focused as the page loads.
3. **No verb stalls a frame.** The slow ones off the main thread, or cheaper.
4. **Nothing silent.** A page that never paints says so; the UI check able to run above 60 fps.
5. **`shell.cpp` under its limit.** Its verbs out of the constructor into the leaves that own them.

## Log

**11 Dec.**
- **1.** `windowless_frame_rate` 240 for both pages (`PAGE_FRAME_RATE`, `host/settle.h`): only a cap, the frames still
  come when the engine asks. `Settle`: once the page has painted and gone quiet 70 ms, one `Invalidate(PET_VIEW)`, so
  a last frame the capturer dropped is brought back (its own paint asks for no other; given up after 500 ms;
  counted, "UI: page refreshed [#]"). The menu's loop was `sleep(1000 / 60)`, 16 ms frames against the capturer's
  16.7: it's paced as the game is now (`FpsControl`: `fps_max`, `fps_max_unfocused`).
  Not proven by measurement: the UI check's sweep is answered ~16 times a run and never stops, so it can't see a
  last frame lost; old cap and new measure alike on it (p95 25-38 ms, 80 fps, GPU). The developer's eyes are the test.
- **Bench.** `--ui-check` on a headless sway, the game a Wayland client of it (EGL, shared textures: the player's
  path; through Xwayland it's GLX, so the CPU canvas, and with EGL forced the page never painted at all). Its window
  is never focused: `fps_max_unfocused` must be lifted or it runs at 10 fps.
- **2.** `Keyboard` (`host/keyboard.h`): whose a key is, decided as it comes. The page's `capture` is taken on
  Chromium's thread as it arrives (`Bridge::onArrival`; the bridge now parses every query there); a screen that
  types (`ScreenKind::types`: the palette) takes the keyboard for the page as it opens and gives it back as it goes;
  SDL's text switched on with it (it made no text of keys typed before, so the first letters weren't late but gone);
  a key's release and repeats go where its press went; the page focused as it loads (only a click focused it).
- **3.** `Bridge::onPaced`: a verb asked once a frame until it has its answer. `creative.list` draws the icons it
  still lacks 4 ms a frame (all at once: 241 ms). `settings.get` (9-29 ms, rarely) left: it reads a few dozen
  settings, so the time is something else holding `g_settings`; not found.
- **4.** `Unpainted`: a page ready 5 s with nothing painted says so in the log.
- **5.** `shell.cpp` 660 → 249 lines: settings verbs into `Options`, account/profiles/friends into `People`, the
  window's layout beside the debugger into `Layout`, the frames and input into `shell_frame.cpp` (`Impl` in
  `shell_impl.h`, private).
- Checked: build, `TestShellPage` (6), all 111 engine modules, UI check boots clean (CPU and GPU). Not yet seen in game.
