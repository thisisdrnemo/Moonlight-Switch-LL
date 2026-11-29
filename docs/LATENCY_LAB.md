# Latency lab (Moonlight-Switch-LL)

## Summary

Streaming to a Switch Lite had a noticeable delay compared with a Steam Deck
on the same PC and host. Measured against the PC monitor with a
high-resolution timer, the Switch Lite was about **34 ms** behind while the
Steam Deck was at 0 ms. Every screen involved refreshes at 60 Hz, so a
single photo can only show multiples of about 16.7 ms: 34 ms means roughly
**two frames**, and the true average lies somewhere around that. The overlay measurements in this branch traced it to images
queueing in front of the display while V-Sync is on. The new **low latency
mode** turns V-Sync off while streaming and caps drawing (90, 120 or 144 per
second). With it, the measured delay dropped to roughly nothing, and games
(tested with Cyberpunk 2077) felt clearly more responsive, with little
visible tearing.

The code was written with Claude (Anthropic's AI); Dr. NEMO directed the work
and did all testing and measurements on real hardware.

Tested on a Switch Lite overclocked with sys-clk, system version 22.5, Atmosphère
1.12.0|E, with Apollo on a Windows 11 PC (AMD Radeon RX 5700 XT), 720p,
60 fps, 20 Mbps.

## How to use it

* **Settings > Latency > Low latency mode** (also in the in-game menu, where
  it applies immediately). Off by default.
* **Low latency frame cap**: how many images Moonlight prepares per second
  while V-Sync is off. The screen still shows 60; a higher cap means the
  image it shows is fresher, at the cost of more work and battery. 120 is
  the default.
* **Stats overlay**: Off, Compact (one line), Latency, or Full (everything,
  including the original debug stats). Shows battery level and chip
  temperature. **Dark background behind stats** makes the text easier to
  read.

## Notes from the investigation

Goal: find out why streaming to a Switch Lite feels noticeably behind the PC
monitor, while a Steam Deck with the same PC and Apollo feels much faster, and
remove as much of that delay as possible on the Switch side.

This branch starts from the **v1.5.0** release, so every difference we measure
comes from our own changes.

## What happens to a frame on the Switch (v1.5.0)

1. **Network.** Moonlight receives the packets of a frame. The overlay's
   "Average receive time" is the time from the first to the last packet of a
   frame (reassembly), not the network delay itself.
2. **Decode.** FFmpeg with the Tegra hardware decoder, one frame in, one frame
   out (single threaded, low delay). About 2 ms.
3. **Frame queue** (`AVFrameHolder`). A simple first-in first-out queue holding
   up to `frames_queue_size` frames (default 3). Each UI draw takes the oldest
   one. If frames ever pile up, they stay piled up until the queue overflows,
   so a size of 1 is the low-latency choice.
4. **UI draw.** The borealis main loop draws the streaming view once per loop.
   The video frame is picked at the start of the draw. Controller input is also
   read and sent once per loop, after the video is drawn.
5. **Swapchain** (borealis `SwitchVideoContext`). deko3d with **3 swapchain
   images** and V-Sync (swap interval 1). Nothing else slows the loop down, so
   it runs ahead of the display until all images are in use. Each finished
   image can then wait up to 2 refreshes (about 33 ms at 60 Hz) before it is
   shown.
6. **Screen.** The Switch Lite LCD scans out the image.

Main suspect: step 5. Secondary: step 4 (a frame can wait up to one refresh to
be picked, and input is only sent once per refresh).

## What this branch adds

* **Build option `SWITCH_FRAMEBUFFERS`** (2 or 3). Passed to borealis as
  `BRLS_SWITCH_FRAMEBUFFERS_COUNT`. Needs the borealis fork at
  `thisisdrnemo/borealis`, branch `latency-lab`.
* **"Latency lab" section in the stats overlay**, averaged over the last second:
  * *Swapchain images*: 2 or 3, so you can see which build is running.
  * *Host processing (PC)*: capture + encode time reported by Apollo.
  * *Network round trip*: Moonlight's estimate of the round trip time.
  * *Receive -> draw (Switch)*: from the first packet of a frame arriving to
    that frame being picked for drawing (reassembly + decode + queue + waiting
    for the next draw).
  * *Draw interval*: time between UI draws. Should be about 16.7 ms.
  * *Swapchain image wait*: how long the CPU was blocked waiting for a free
    swapchain image. A long wait means finished images are already queued in
    front of the display.
  * *Draws without new frame*: draws that showed the previous frame again
    (stutter indicator).
* **GitHub Actions workflow "Latency lab (Switch)"** that builds test variants
  from the same code (see the experiments below).

## Test protocol

Same setup for every run: same game or desktop, 720p, 60 fps, same bitrate,
`frames_queue_size` = 1, Moonlight started with full RAM (hold R on a game).

1. Copy both `.nro` files to the SD card in separate folders.
2. For each build:
   * Start a stream and open the stats overlay. Note the latency lab numbers.
   * Slow-motion test: millisecond stopwatch on the PC, film the PC monitor
     and the Switch together, read 5 or more frames, average the difference.
3. Do the same slow-motion test once with the Steam Deck as a reference.

| Build | Slow-motion delay vs monitor | Receive -> draw | Image wait | Draws without new frame |
|---|---|---|---|---|
| 3 images (normal) | | | | |
| 2 images | | | | |
| Steam Deck | | n/a | n/a | n/a |

Expected if the swapchain is the culprit: the 2-image build is about 15 to
17 ms faster in the slow-motion test, receive -> draw stays the same, and
draws without new frame stay low.

## Results so far

* Slow-motion test against the PC monitor: Steam Deck 0 ms, Switch about
  60 ms. The PC side and Wi-Fi are fine; the extra delay is on the Switch.
* **Measurement note:** these first photos used an online stopwatch that
  updated more slowly than 60 times per second, which exaggerated the
  difference (about 60 ms). Repeating the test with a proper high-resolution
  timer that updates every frame gave **about 34 ms** (roughly two frames at
  60 Hz). The relative comparisons below (2 vs 3 images) used the first
  stopwatch, so they compare like with like, but the absolute numbers are too
  high.
* Overlay (3 and 2 images alike): network round trip about 1 ms, receive ->
  draw 10 to 13 ms, draw interval 16.7 ms, swapchain image wait about 14.4 ms.
* 2 swapchain images instead of 3: **no measurable difference** (both about
  60 ms with the slow stopwatch).
  The app's own swapchain is not where the delay comes from.

## Experiment 2: V-Sync off while streaming

Build option `SWITCH_STREAM_SWAP_INTERVAL=0` sets the swap interval to 0 while
a stream is open (menus keep V-Sync). Moonlight then hands images to the system
as fast as it can, so the system should always show the newest one. Possible
side effects: tearing, higher CPU/GPU load and battery use.

The workflow now builds two variants with their own names in the homebrew menu:
**Moonlight base** (normal) and **Moonlight nosync** (V-Sync off). The overlay
line "Swapchain images | swap interval" shows which one is running.

### Result

* Accurate timer test (openipc high-resolution timer): Steam Deck 0 ms,
  Switch 34 ms behind the monitor.
* Uncapped V-Sync off crashes when the stream starts: deko3d finds its GPU
  queue in an error state while presenting (`dkQueuePresentImage` ->
  `Queue::flush`). Probably the GPU is flooded and something (likely a decoded
  video surface) is reused while still in use.

## Experiment 3: V-Sync off, capped at 120 draws per second

Option `SWITCH_STREAM_FPS_LIMIT=120` together with swap interval 0. Built as
**Moonlight nosync120**. If it does not crash, the flood was the problem.

### Result

Did not crash. Overlay: draw interval 8.3 ms (120 per second), swapchain
image wait 0.1 ms (was 14.4), receive -> draw 7 ms (was 10 to 13). Timer
test: delay down to roughly nothing. Turned into the runtime **low latency
mode** setting described at the top.

## Ideas for later (not implemented yet)

* Pick the video frame as late as possible before the next refresh, instead
  of at the start of the loop.
* Read and send controller input more often than once per draw.
* Show the video through a separate display layer instead of the UI canvas.
