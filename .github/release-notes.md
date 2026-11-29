Moonlight-Switch-LL is a fork of [Moonlight-Switch](https://github.com/XITRIX/Moonlight-Switch) 1.5.0 by XITRIX, with a low latency mode by Dr. NEMO.

## What's new

* **Low latency mode** (Settings > Latency, or the in-game menu, where it applies immediately). Turns V-Sync off while streaming and caps drawing at 90, 120 or 144 per second. Off by default.
* **Stats overlay styles**: Off, Compact (one line), Latency or Full, with battery level and chip temperature, plus an optional dark background behind the text.

## Why

Streaming to a Switch Lite was about two frames (roughly 33 ms) behind a Steam Deck on the same PC and host. With V-Sync on, finished images queued up in front of the display. With low latency mode the measured delay dropped to under one frame, and games felt clearly more responsive with little visible tearing.

Tested on a Switch Lite overclocked with sys-clk, system version 22.5, Atmosphère 1.12.0|E, with Apollo on a Windows 11 PC, 720p, 60 fps, 20 Mbps. Details and measurements: [docs/LATENCY_LAB.md](https://github.com/thisisdrnemo/Moonlight-Switch-LL/blob/latency-lab/docs/LATENCY_LAB.md).

The code was written with Claude (Anthropic's AI); Dr. NEMO directed the work and did all testing on real hardware.

## Install

1. Download `Moonlight-Switch-LL.nro` below.
2. Put it in its own folder on the SD card, for example `sdmc:/switch/Moonlight-Switch-LL/`. It shares settings and pairings with the original Moonlight-Switch.
3. Launch it with full RAM (hold R while starting a game, not from the Album).
4. Turn on **Settings > Latency > Low latency mode**.

`Moonlight-Switch-LL-debug.elf` is only needed to read crash reports.
