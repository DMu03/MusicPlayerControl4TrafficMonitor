# 适配播放器

[English](#adding-a-player) · [返回首页](../README.md)

如果 Windows 的媒体控件能显示这款播放器的歌名，也能切歌，可以先复用现成的控制代码。

1. 播放一首歌，确认播放器在 Windows 媒体会话里的 `SourceAppUserModelId`。下方有[查询方法](#session-id)。
2. 在 [src/player.cpp](../src/player.cpp) 中，先把 `makePlayer()` 的返回值换成下面的示例，填入实际名称和 ID。

```cpp
return makeSessionPlayer(L"Example Music", L"ExampleMusic.exe");
```

3. 需要桌面歌词时，实现 [DesktopLyrics](../include/player.h)，把实例作为第三个参数传给 `makeSessionPlayer`。可以参考 [QQ 音乐的实现](../src/qq_lyrics.cpp)。省略这个参数，歌词按钮会自动变灰。
4. 如果播放器有自己的控制接口，实现 [Player](../include/player.h) 的 `read()` 和 `perform()`。前者返回当前曲目和可用按钮，后者执行点击操作。新加的源文件记得写进 [build.ps1](../build.ps1)。

### 编译和提 PR

安装 Visual Studio 2022 的「使用 C++ 的桌面开发」和 Windows 11 SDK。在项目目录用 PowerShell 运行 `.\build.ps1 -Test`，编译好的插件在 `dist\MusicPlayerControl.dll`。

用新播放器试一下切歌、暂停和重启，再让浏览器同时播放一段视频，确认按钮只控制目标播放器。提交时保留 QQ 音乐的入口，在 PR 里写清播放器版本、切换方式和已验证的功能。

## Adding a player

If the Windows media controls show the song and let you skip tracks, try the existing session adapter first.

1. Play a song and [look up the session ID](#session-id).
2. For a local test, change the return statement in [makePlayer()](../src/player.cpp) to `return makeSessionPlayer(L"Example Music", L"ExampleMusic.exe");` using the actual name and ID.
3. For native desktop lyrics, implement [DesktopLyrics](../include/player.h) and pass a `std::unique_ptr` to it as the third argument. See [QQ Music](../src/qq_lyrics.cpp) for an example. Omitting it disables the lyrics button.
4. For a custom playback API, implement [Player](../include/player.h). Return the track, playback state and available actions from `read()`. Handle clicks in `perform()`. Add new source files to [build.ps1](../build.ps1).

Install Visual Studio 2022 with **Desktop development with C++** and the Windows 11 SDK. Run `.\build.ps1 -Test` in PowerShell. The DLL is in `dist`.

Test skipping, pausing, and restarting the player. Play a browser video alongside it and check which app gets the commands. Keep QQ Music available in your PR and tell us how to switch players, which version you tested, and what works.

## Session ID

在 **Windows PowerShell 5.1** 中运行以下命令。切换播放器前后对比列表，就能找到它的 ID。

Run this in **Windows PowerShell 5.1**. Compare the list before and after opening the player.

```powershell
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$type = [Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager,Windows.Media.Control,ContentType=WindowsRuntime]
$method = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
} | Select-Object -First 1
$task = $method.MakeGenericMethod($type).Invoke($null, @($type::RequestAsync()))
$task.GetAwaiter().GetResult().GetSessions() | Select-Object SourceAppUserModelId
```
