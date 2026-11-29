# bgengine

`bgengine` is a rendering engine for animated desktop wallpapers with support for shader and media based files. It runs as a KDE Plasma 6 wallpaper plugin on Linux and as a standalone tray app on Windows.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

## Preview

```sh
./build/bin/bgengine-preview
```

The preview app can import images, videos, Qt shader binaries (qsb) and local GLSL shader sources (frag/vert). GLSL sources are compiled to qsb in the user cache with `qsb-qt6` in order to preview. Shadertoy fragment snippets are converted automatically for Qt Shader Tools and baked into qsb. There is probably a better way to implement shadertoy shaders but I couldn't figure it out.

There are some example shaders under the /wallpapers directory which I used for testing.

![Demo gif](/assets/demo.gif)

## Install Plasma wallpaper locally

```sh
cmake --install build --prefix "$HOME/.local"
```

The wallpaper package installs to `$HOME/.local/share/plasma/wallpapers` which Plasma can discover through XDG data paths.

```sh
export QML2_IMPORT_PATH="$HOME/.local/lib64/qt6/qml${QML2_IMPORT_PATH:+:$QML2_IMPORT_PATH}"
plasmashell --replace
```

After installing or changing the import environment, restart Plasma Shell or log out and back in then select `BgEngine` from desktop wallpaper settings.

## Windows

### Download

Every push to `master` builds a Windows bundle in GitHub Actions (`.github/workflows/windows.yml`). Grab `BgEngine-windows-x64` from the run's artifacts, or from the Releases page for tagged versions (push a tag like `v0.2.0` to publish one).

Unzip it anywhere and run `Start BgEngine.cmd` (or `bin\bgengine-host.exe`). Nothing needs to be installed; Qt and the MSVC runtime are bundled.

The first time it starts, BgEngine opens its window: click a wallpaper in the gallery (or **Your own** to use a picture or video), adjust **Smoothness** and **Brightness** under the preview, then press **Set as wallpaper**. The window also has switches for starting at sign-in and pausing during games/fullscreen apps or on battery.

After that BgEngine stays in the tray. Click the icon to choose a different wallpaper; right-click for pause and **Turn off live wallpaper**, which puts your normal wallpaper back.

Every `.frag` shader, picture and video in the repo's `wallpapers/` folder ships in the gallery, with the author credit read from the shader's header comment.

Settings are stored in `HKEY_CURRENT_USER\Software\brtcrt\bgengine`.

### How it works

Windows has no wallpaper plugin API, so `bgengine-host` uses the same trick as other live wallpaper apps: it asks Explorer to split the wallpaper into its own `WorkerW` window behind the desktop icons, then parents one `BgEngineView` window per monitor into it (the Windows 11 24H2 layout, where that layer moved under `Progman`, is handled too). This is undocumented Explorer behaviour, so a Windows update can break it. The host reattaches automatically when Explorer restarts or monitors change.

Mouse uniforms don't do anything on Windows: the icon layer sits on top and receives the mouse.

### Building on Windows

With Qt 6.10 or newer (MSVC, plus the Qt Multimedia and Qt Shader Tools modules) and Visual Studio:

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=dist/BgEngine
cmake --build build
cmake --install build
```

`cmake --install` runs `windeployqt` so `dist/BgEngine` is self-contained.

### Build options

| Option | Default | |
|---|---|---|
| `BGENGINE_PLASMA` | ON on Linux, OFF on Windows | Plasma wallpaper package and D-Bus apply in the preview. Needs KDE ECM. |
| `BGENGINE_HOST` | OFF on Linux, ON on Windows | `bgengine-host`. On Linux it opens plain windows instead of drawing on the desktop, which is only useful for testing. |

## Architecture

- `wallpapers/org.brtcrt.bgengine` is the Plasma wallpaper KPackage.
- `src/engine` exposes `BgEngine`, which is a QML module and C++ controller.
- `src/preview` is a test Qt Quick app for fast previews without KDE Desktop testing. On Windows it is also the settings window.
- `src/host` is `bgengine-host`, the Windows tray app that draws `BgEngineView` behind the desktop icons (`desktopintegration_win.cpp` has the Win32 parts).
- `src/common` holds the settings store and the local socket the preview uses to tell the host to reload.
- `src/engine/shaders` contains GLSL compiled to `.qsb` during the build.
