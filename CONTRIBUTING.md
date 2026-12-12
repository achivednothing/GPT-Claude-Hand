# Contributing to GPT & Claude Hand

For a playback problem, open an issue with your Windows version, monitor resolution and scale, the release tag, and whether it happens in full screen, the Settings preview, or both. A cropped screenshot is useful. Leave out personal paths and desktop content.

For a change, branch from `main` and follow the [build instructions](README.md#build-from-source). Keep the player offline and self-contained. Do not commit raw footage, audio, font files, generated executables or machine-specific settings.

- **Film checks:** `python -m unittest discover -s tests -v` walks all 600 stored frames with the standard library. The test checks the archived digest, order and bounds of tile changes, negative space, presence of the hands and center, and distinct frames.
- **Windows build:** CTest also reads the compiled file as data and checks that the original film occurs exactly once. These checks are the default CI suite.
- **Desktop changes:** on a Windows machine with one 16:9 display, enable the optional integration test below. It runs the built saver on a separate desktop without switching to it. It checks full-screen motion and emblem colors across the loop, a fixed hand landmark at 1080p, mouse and keyboard dismissal, the preview host and the settings dialog. It does not install the saver or change your idle timer.

```powershell
cmake -S . -B build -A x64 -DGPTCLAUDEHAND_DESKTOP_TEST=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

If you cannot run the desktop test, note that in the pull request. Describe the behavior before and after the change, and include a short capture for visible changes. Please discuss changes to the [film layout](docs/FORMAT.md) before replacing the artwork.
