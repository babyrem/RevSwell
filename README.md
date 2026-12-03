# RevSwell VST3

A lightweight reverse reverb riser VST3 plugin for FL Studio.

## Option 1: Build in the Cloud (Zero Installs Required)
1. Create a free repository on GitHub.
2. Upload all files inside this folder (including `.github/workflows/build.yml`).
3. Go to the **Actions** tab on GitHub and wait ~3 minutes for the build to finish.
4. Click the completed run and download `RevSwell-VST3-windows-latest` or `RevSwell-VST3-macos-latest`.
5. Copy `RevSwell.vst3` into your system VST3 folder:
   - **Windows:** `C:\Program Files\Common Files\VST3\`
   - **macOS:** `/Library/Audio/Plug-Ins/VST3/`
6. Open FL Studio -> Options -> Manage plugins -> Find installed plugins.

## Option 2: Build Locally
Requires CMake + Visual Studio 2022 (Windows) or Xcode (macOS). JUCE is downloaded automatically.
```bash
cmake -B build
cmake --build build --config Release
```
