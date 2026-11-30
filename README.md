# Motion Timeline Workbench

A Windows desktop video editor built with C++17 and Qt 6.

## Current capabilities

- Batch video import, drag and drop, and a persistent asset list with path deduplication.
- Dockable preview, timeline, assets, and export panels with automatic layout restoration.
- Timeline scrubbing, trim, split, reorder, cross-track moves, and undo/redo. The current timeline edits one source video at a time and does not composite overlapping tracks.
- One background music track with synchronized preview and mixed MP4 export through Shotcut's melt.exe and FFmpeg.
- Open, save, and save as for versioned JSON .mtw projects. Projects reference original media files. Window layout is saved separately.

The [Fluent prototype](fluent-prototype/README.md) builds separately and keeps its own application settings. It adds a Fluent-style interface, asset search, File/Edit/View menus, and sidebar navigation between editing and an interactive workflow canvas. Asset understanding and AI workflow execution are design work.

## Build and run on Windows

Install CMake 3.21+, Ninja, Qt 6.4+ with Widgets and Multimedia, a matching C++17 compiler, and Shotcut. For a Qt MinGW installation, add the compiler and Qt binary directories to PATH.

```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/Ninja/ninja.exe -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64
cmake --build build-release
$env:SHOTCUT_PATH = 'C:/path/to/Shotcut'
.\build-release\motion-timeline.exe
```

Set SHOTCUT_PATH to a directory containing melt.exe and ffmpeg.exe, or place a Shotcut directory alongside the executable. To package the application for a machine without Qt, deploy its runtime dependencies with windeployqt.

See the [technical plan](方案_v2_Cpp_Qt.md) for the editor roadmap.
