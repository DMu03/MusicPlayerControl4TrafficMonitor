# MusicPlayerControl for TrafficMonitor

[English](readmeEN.md)

在 TrafficMonitor 任务栏中显示音乐的歌名和歌手，支持切歌、播放、暂停和开关桌面歌词。

![曲目在前](docs/preview.png) ![按钮在前](docs/preview-on.png)

## 安装

1. 从 Releases 下载 x64 版，解压并退出 TrafficMonitor。
2. 将 `MusicPlayerControl.dll` 放入 `TrafficMonitor.exe` 所在目录下的 `plugins` 文件夹。
3. 启动 TrafficMonitor，右键任务栏监控区域，在「显示项目」中勾选「音乐控制」。

点击「词」可开关桌面歌词。字上有斜线表示已关闭。

## 设置

右键歌名或按钮，选择「MusicPlayerControl4TrafficMonitor → 选项」。可以调整各项顺序、按钮宽度、曲目与按钮的间距，以及长标题的滚动速度。

- **固定总宽度**　隐藏按钮后，空出的位置留给歌名。
- **固定曲目宽度**　歌名区域保持不变，总宽随按钮数量调整。

## 贡献

欢迎提交 PR，添加对网易云音乐、Apple Music、Spotify 等播放器的支持。编译和接入方法见[播放器适配指南](docs/adapters.md)。
