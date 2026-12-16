<div align="center">
  <img src="packaging/io.github.asyncclyud.lightcap.svg" alt="Lightcap logo" width="128">
  <h1 style="margin-top: 5px;">Lightcap</h1>
</div>

Lightcap is Roblox on Linux, tuned for desktop play. It runs the Android
`x86_64` Roblox client on Linux, including a Linux userspace hosted by
FreeBSD's Linuxulator. It provides the Android ABI and JNI pieces the client
expects, then connects them to SDL3 and Vulkan or OpenGL on the Linux side.

Lightcap is an independent community project. It is not affiliated with Roblox
Corporation or VinegarHQ and does not distribute the Roblox client.

## About this fork

Lightcap is a fork of [this project](https://github.com/CoderDayton/nightcap).
The program and config paths keep the `mocktail` name so upstream fixes still
apply cleanly. The app ID is `io.github.asyncclyud.lightcap`, so Lightcap and
upstream can be installed side by side.

- **Roblox updates.** New versions work soon after release. The last working
  one is kept if an update fails.
- **More games.** Answers a server check some experiences use, so you can join
  and stay.
- **Login and voice chat.** Captchas finish, and your mic survives updates.
- **Mouse and keyboard.** The PC home screen and side menu, raw mouse input,
  and your own cursor theme.
- **Performance.** Less idle CPU use, faster texture loading, and reduced
  VRAM/RAM usage on Vulkan.
- **Custom assets.** Cursors, fonts, sounds and skies go in
  `~/.local/share/mocktail/asset_overlay`, same layout as Sober's. Settings >
  Appearance imports sky packs, zips included, switches between them, swaps
  Roblox's fonts for one of yours, and sets the arrow, pointer and text
  cursors from any PNG. Settings > Sounds swaps the death, jump and other
  character sounds. Fleasion works too.
- **Overlays.** FPS, ping, and the server's location when you join.
- **Discord.** Shows the game you're playing.
- **Plugins.** Small JavaScript add-ons, such as a Now Playing panel, each in
  its own sandbox with only the permissions you accept at install. Settings >
  Plugins imports a plugin folder or `.zip`, checks it first, and starts a new
  one from a TypeScript starter.
- **Settings window.** Every option in one place.

More: [custom textures](textures/README.md) ·
[performance](docs/PERFORMANCE.md) · [FFlags](docs/FFLAGS.md) · [plugins](docs/plugins/README.md) ·
[FAQ](FAQ.md) · [changelog](CHANGELOG.md)

## Availability

Only the AppImage and building from source are available. No other packages,
installers, or distribution repositories are currently provided.

## Install with AppImage

Grab the AppImage from the
[latest release](https://github.com/AsyncClyud/lightcap/releases/latest),
make it executable, and run it:

```bash
chmod +x Lightcap-x86_64.AppImage
./Lightcap-x86_64.AppImage
```

On first run it offers to add Lightcap to your app menu. If you move the
AppImage, run it once from its new place and the entry follows it.

## Build from source

Linux `x86_64` is supported. Experimental FreeBSD 15.1 Linuxulator support has
been tested with an `x86_64` Fedora 44 userspace. On FreeBSD, Lightcap runs
inside Linuxulator; it is not a native FreeBSD binary. Building requires CMake
3.20+, Git, pkg-config, LLD, binutils, a C++17 compiler, SDL 3.4+, SDL3_ttf,
Vulkan, EGL, libplacebo, fontconfig, libcurl, OpenSSL, libelf, libyaml, libpng,
minizip, Capstone 5, utf8proc, nlohmann/json, GTK4, libadwaita 1.6+, and
WebKitGTK 6.0. FFmpeg's libavcodec is optional: without it, in-game video
stays black. libsecret is optional: without it, `auth.use_libsecret` has no
effect and the sign-in stays in a private file.

```bash
git clone --recurse-submodules https://github.com/AsyncClyud/lightcap.git
cd lightcap
make build
./build/mocktail
```

To install it for your user, with an app menu entry and Roblox link handling:

```bash
make install PREFIX=~/.local
```

Use `sudo make install` instead to install system-wide under `/usr`. To make
Roblox website links open the build tree copy without installing, run
`make register-url-handler`.

See the [FreeBSD Guide](packaging/freebsd/README.md) for setup and launch
instructions.

<details>
<summary>Ubuntu 26.04+</summary>

```bash
sudo apt update
sudo apt install build-essential cmake git ninja-build pkg-config lld \
  libsdl3-dev libsdl3-ttf-dev libcurl4-openssl-dev libssl-dev \
  nlohmann-json3-dev libyaml-dev libpng-dev libelf-dev libminizip-dev \
  libcapstone-dev libgtk-4-dev libadwaita-1-dev libwebkitgtk-6.0-dev \
  libsecret-1-dev \
  libutf8proc-dev libfontconfig1-dev libegl-dev libvulkan-dev \
  libplacebo-dev libavcodec-dev zlib1g-dev
```

</details>

<details>
<summary>Arch Linux</summary>

```bash
sudo pacman -S --needed base-devel cmake git ninja pkgconf lld sdl3 sdl3_ttf \
  curl openssl nlohmann-json libyaml libpng libelf minizip capstone gtk4 \
  libadwaita libsecret webkitgtk-6.0 libutf8proc fontconfig libglvnd \
  libplacebo ffmpeg vulkan-headers vulkan-icd-loader zlib
```

</details>

<details>
<summary>Fedora 44+</summary>

```bash
sudo dnf install gcc-c++ cmake git ninja-build pkgconf-pkg-config lld \
  SDL3-devel SDL3_ttf-devel libcurl-devel openssl-devel \
  nlohmann-json-devel libyaml-devel libpng-devel elfutils-libelf-devel \
  minizip-ng-compat-devel \
  capstone-devel gtk4-devel libadwaita-devel webkitgtk6.0-devel libsecret-devel \
  utf8proc-devel fontconfig-devel libglvnd-devel vulkan-headers \
  vulkan-loader-devel libplacebo-devel ffmpeg-free-devel zlib-ng-compat-devel
```

</details>

## How it works

```
Roblox APK -> signature and ABI checks -> Bionic + JNI -> SDL3 + Vulkan/OpenGL
```

The APK is checked before any native code is loaded. It is downloaded on first
launch and is not bundled with Lightcap. The last working copy is kept in case
an update fails.

A leftover `.previous_good-recovery.json` in the payload store marks pending
recovery after a publication or restoration failure and blocks further payload
publication and garbage collection. Check `current.json` and `previous_good.json`
against the saved recovery state and fix the underlying problem before manually
removing the marker.

## Plugins

Plugins are small JavaScript add-ons that run beside the game, each in its
own sandbox. They can show panels over the game, set your Discord status, or
read Roblox's public APIs, but only what you agreed to when you installed
them.

- **Install one:** Settings > Plugins > Import a plugin, then pick its folder
  or `.zip`.
- **Make your own:** Settings > Plugins > New plugin. That starts one from the
  TypeScript starter and opens its folder.

Docs:

- [Plugin guide](docs/plugins/README.md): installing, permissions, and
  writing your first plugin.
- [API reference](docs/plugins/reference.md): every call, event and
  `plugin.json` field.
- [HUD panels](docs/plugins/panels.md): drawing over the game.
- [TypeScript starter](docs/plugins/examples/typescript-starter/README.md)
  and the [Now Playing example](docs/plugins/examples/now-playing/README.md).

## FFlag overrides

Put a JSON object in `$XDG_CONFIG_HOME/mocktail/fflags.json` (usually
`~/.config/mocktail/fflags.json`). Lightcap applies it on the next launch.
[docs/FFLAGS.md](docs/FFLAGS.md) lists recommended flags, ones to avoid, and
which flags Lightcap sets itself.
**Advanced → FFlag overrides** in the [settings window](#settings) edits
this file: each known flag says what it does, like more FPS or less video
memory, and what it costs. Flags can be
turned off without deleting them, and sets of flags are kept as presets in
`fflags-presets.json` beside it. **Edit as Text** edits the file by hand, and
does not save text that Lightcap could not load.

PC profiles use the legacy Charts page by default to avoid the blank screen
caused by `Color3` errors in the newer SDUI page. An explicit
`FFlagLuaAppChartsAppPage` override takes precedence over this default.

PC profiles also set `FIntFlyoutTestVariantRollout12` to `2`, which shows the
desktop side panel menu. An explicit override takes precedence.

PC profiles set `FFlagDebugDisableDRS` to `true`. Roblox's dynamic resolution
otherwise draws the 3D scene a pixel smaller than the window and stretches it,
which blurs everything but the UI. Set it to `false` to let Roblox lower the
resolution when the frame rate drops.

PC profiles compile the app's menus to native code with
`FFlagDebugLuauCodegenAll`, and turn it off while you are in a game. Setting
it yourself turns the switching off and your value applies everywhere. See
[docs/PERFORMANCE.md](docs/PERFORMANCE.md#native-code-in-the-menus).

```json
{
  "FFlagExample": "True",
  "DFIntExample": "120"
}
```

## Settings

Open the settings window from the app menu: right-click Lightcap and pick
Settings. Or run:

```sh
mocktail --settings
```

To open it with a key, bind that command to a keyboard shortcut in your
desktop's settings. If Settings is missing from the menu right after you
install, log out and back in.

The window edits `~/.config/mocktail/config.yaml`. It keeps your comments
and layout, saves each change at once, and does not save a value Lightcap
could not start with. The overlay settings apply at once, even in game.
Other changes apply the next time Lightcap starts. If Lightcap is open, the
window offers to restart it.

You can also edit the file by hand. Useful options:

- `graphics.frame_rate_limit: display` to unlock FPS to your monitor's rate.
- `graphics.vsync: off` for the lowest lag, at the cost of tearing.
- `graphics.backend: opengl` if Vulkan does not work on your GPU.

## License

[Apache License 2.0](LICENSE). Copyright 2026 AsyncClyud. Third-party
components keep their own licenses.
