# MusicPlayerControl for TrafficMonitor

[简体中文](README.md)

A TrafficMonitor plugin for Music Players on Windows. It shows the track title and artist on the taskbar, with controls for playback, skipping tracks and toggling desktop lyrics.
Supports Qplayer. Now. PRs for other players are welcome.
![Track first](docs/preview.png) ![Controls first](docs/preview-on.png)

## Installation

1. Download from Releases, quit TrafficMonitor.
2. Copy `MusicPlayerControl.dll` into the `plugins` folder next to `TrafficMonitor.exe`.
3. Start TrafficMonitor. Right-click its taskbar area and select **Display items → 音乐控制** (Music controls).

Click **词** to toggle desktop lyrics. A slash through the icon means lyrics are off.

## Settings

Right-click the title or a button and select **MusicPlayerControl4TrafficMonitor → Options** to change the layout, spacing and scroll speed.

- **固定总宽度 (fixed total width)** — Hiding buttons gives the title more space.
- **固定曲目宽度 (fixed title width)** — The title keeps its width as you add or remove buttons.

## Contributing

Pull requests for Apple Music, Spotify or other players are welcome. See the [adapter guide](docs/adapters.md#adding-a-player) for build instructions and examples.
