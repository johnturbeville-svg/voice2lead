# Building Voice2Lead

## Shortcut: download the plugin GitHub already built

Every push to `main` is built on Windows by GitHub (the **Windows build** check; a green tick next to the latest commit means it built and every test passed).
1. On the repo page, open **Actions → Windows build**, then the newest run with a green tick.
2. Under **Artifacts**, download **Voice2Lead-VST3-Windows** (it's a .zip; you must be signed in to GitHub). Artifacts are kept for 14 days.
3. Unzip it and copy the `Voice2Lead.vst3` folder to `C:\Program Files\Common Files\VST3\` (replace the old one, with FL closed), then go to step 8 below.

Build it yourself (below) if you want a Debug build or a run is older than 14 days.

## Windows 11 (Visual Studio 2026)

1. Install Visual Studio 2026 with the **Desktop development with C++** workload. It includes CMake. You also need **Git for Windows**, because the first configure downloads JUCE 9.0.6 with git.
2. In Visual Studio, use **File → Open → Folder…** and pick this repo folder.
3. Wait for "CMake generation finished" in the Output window. The first run takes a few minutes while JUCE downloads.
4. In the configuration drop-down at the top, choose **x64-Release** (add it from *Manage Configurations…* if only x64-Debug is listed).
5. In the build-target drop-down, choose **Voice2Lead_VST3** (or **Voice2Lead_Standalone**), then **Build → Build All** (Ctrl+Shift+B).
6. The plugin ends up in
   `out\build\x64-Release\plugin\Voice2Lead_artefacts\Release\VST3\Voice2Lead.vst3`
   (the Standalone `.exe` is in the `Standalone` folder next to it).
7. Copy `Voice2Lead.vst3` to `C:\Program Files\Common Files\VST3\`.
8. In FL Studio: **Options → Manage plugins → Find installed plugins**, then add Voice2Lead to a mixer insert on your vocal track.
9. On that mixer track, press **Ctrl+Enter** and set **Monitor external input** to **On**. FL's default (**When armed**) sends Voice2Lead silence unless the track is armed.

## Tests (Windows or Linux)

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target v2l_tests v2l_plugin_tests
ctest --test-dir build --output-on-failure
```

On Windows, run these from the **x64 Native Tools Command Prompt for VS 2026**, or in Visual Studio pick the `v2l_tests` target and use **Test → Run CTests**.

## Linux (compile checks)

Install JUCE's dependencies first:

```
sudo apt-get install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libxext-dev libfreetype-dev libfontconfig1-dev libgl-dev libcurl4-openssl-dev \
  libwebkit2gtk-4.1-dev libgtk-3-dev
```

Then run the same commands as above, plus `cmake --build build --target Voice2Lead_VST3 Voice2Lead_Standalone`.
