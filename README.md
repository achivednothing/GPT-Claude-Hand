<p align="center"><img src="docs/icon.png" width="96" height="96" alt="Silver knot and copper starburst, split vertically"></p>
<h1 align="center">GPT &amp; Claude Hand</h1>
<p align="center">Windows x64 · Colored ASCII · 40-second silent loop</p>

<p align="center">
  <a href="https://github.com/achivednothing/GPT-Claude-Hand/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/achivednothing/GPT-Claude-Hand?style=flat-square&color=ffc174&label=download"></a>
  <a href="https://github.com/achivednothing/GPT-Claude-Hand/actions/workflows/windows.yml"><img alt="Windows build" src="https://github.com/achivednothing/GPT-Claude-Hand/actions/workflows/windows.yml/badge.svg?branch=main"></a>
  <a href="LICENSE"><img alt="Source code: MIT" src="docs/code-mit.svg"></a>
</p>

![A silver GPT knot and a copper-orange Claude starburst take turns between two gold hands. Colored ASCII on black.](docs/preview.gif)

<p align="center">
  <strong><a href="https://github.com/achivednothing/GPT-Claude-Hand/releases/latest/download/GPTClaudeHand-windows-x64.zip">Download for Windows x64</a></strong> ·
  <a href="https://github.com/achivednothing/GPT-Claude-Hand/releases/latest/download/GPTClaudeHand-preview.mp4">Full-frame MP4</a> ·
  <a href="docs/FORMAT.md">How it works</a>
</p>

A silver GPT knot and a copper-orange Claude starburst take turns between two gold hands. The loop starts with **20 seconds of GPT**, then **20 seconds of Claude**. At 00:40 it returns to GPT. The hands stay in place across both cuts. The background is pure black, even between letters. The GIF above is cropped for this page.

The saver runs offline at **1920 × 1080 · 30 fps**. It needs no video player, font installation or background service. Windows starts it on demand and the process exits when you return.

## Try it

1. Download the [Windows x64 ZIP](https://github.com/achivednothing/GPT-Claude-Hand/releases/latest/download/GPTClaudeHand-windows-x64.zip) and extract it to a folder you want to keep.
2. Right-click `GPTClaudeHand.scr` and choose **Test**. On Windows 11, you may need **Show more options** first.
3. Move the mouse or press a key to exit. To use it when idle, right-click the file, choose **Install**, then select your wait time in **Screen Saver Settings** and click **Apply**.

To remove it, select a different saver or **None**, click **Apply**, then delete the extracted folder. The saver itself does not change your sign-in or power settings.

> A `.scr` file is a Windows executable. The release is unsigned. If you only want to watch, use the [silent MP4](https://github.com/achivednothing/GPT-Claude-Hand/releases/latest/download/GPTClaudeHand-preview.mp4). To check your ZIP, run `Get-FileHash .\GPTClaudeHand-windows-x64.zip -Algorithm SHA256` in PowerShell and compare the result with [SHA256SUMS.txt](https://github.com/achivednothing/GPT-Claude-Hand/releases/latest/download/SHA256SUMS.txt).

## Under the hood

The player draws a **320 × 120** grid from **1,940** colored character tiles. Between keyframes, only **1.9%** of the cells change on average. The embedded film occupies **2.35 MiB**. The player centers the image without shifting it up or down.

| Switch | Behavior |
| --- | --- |
| `/s` | Play the full 40-second cycle. |
| `/claude` | Optional full-screen preview of the starburst alone. |
| `/p <HWND>` | Draw inside the preview window supplied by Windows. |
| `/c` | Show the about dialog. |

See the [film layout and renderer notes](docs/FORMAT.md) for the byte format and the process behind the artwork.

## Build from source

Use Windows x64, Visual Studio 2022 or Build Tools with **Desktop development with C++** and a Windows SDK, CMake 3.24+, and Python 3.10+ for the tests. The film is included: the default build does not use FFmpeg, NumPy or the original footage.

```powershell
git clone https://github.com/achivednothing/GPT-Claude-Hand.git
cd GPT-Claude-Hand
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The result is `build\Release\GPTClaudeHand.scr`. To try it from PowerShell, run `Start-Process .\build\Release\GPTClaudeHand.scr -ArgumentList '/s'`.

The default tests decode every stored frame and check that the compiled saver contains the correct film. For the optional Windows playback test, see [Contributing](CONTRIBUTING.md).

## License

[MIT](LICENSE) for the source code. The animation, previews, icon and branding are separate; see [the artwork notice](NOTICE.md).
