# SE TouchBar

[![Watch the trailer: a MacBook with the Synthwave look on its screen and Touch Bar](https://img.youtube.com/vi/zOhcqccLS3c/maxresdefault.jpg)](https://youtu.be/zOhcqccLS3c)

**[Watch the trailer](https://youtu.be/zOhcqccLS3c)** (82 seconds, with sound). The laptop in it is a 3D model; the looks are the app's own.

Themes for Windows and Linux that move to your music. Pick one of 26 looks, from Windows XP
and Commodore 64 to Matrix and Synthwave, and it goes on:

- **A strip of animated keys** along the bottom of the screen, for mouse or touch: media keys,
  F1-F12, letters, and controls for the app you are using.
- **A border around the whole screen,** if you want one.
- **Windows itself:** colors, taskbar, wallpaper, pointer and sounds. One click undoes it.
- **The Touch Bar** of Intel MacBook Pros running Windows (Boot Camp). This is where the
  project started, and it uses only drivers built into Windows.

Every look can be changed, and you can make your own. It is free and open source.

## Download

Everything is on the [latest release](https://github.com/ShadyEM/SETouchBar/releases/latest) page.

**Windows 10 and 11 (64-bit):** download `SETouchBarInstaller.exe` and open it. The installer
is not signed, so Windows may show "Windows protected your PC". Press **More info**, then
**Run anyway**.

**Ubuntu, Debian and relatives (64-bit PC):** download `setouchbar_amd64.deb` and open it with
your software installer, or run this in the folder you saved it to:

```
sudo apt install ./setouchbar_amd64.deb
```

Then open **SE TouchBar** from your programs. It needs an X11 session, see
[The app on Linux](#the-app-on-linux).

## The app on Windows

The installer adds the app to the Start menu and opens it. Then press **Start**. The keys show
on the Touch Bar if there is one. On any other computer they show on a strip above the
taskbar. A Mac can have both: tick **Show the keys on the screen too**.

On a wide screen the keys stay together in the middle, so the mouse has less far to go. The
key under the mouse lights up, and turning the wheel over the strip changes the volume.

**Carry the look on as a border around the whole screen** (Windows) continues the strip up both
sides and along the top of the main screen, with your windows inside. The taskbar stays below it.
You can also turn it on and off from the tray icon's menu.

Other windows make room for the strip. Tapping or clicking it works in the program you are
using without taking you out of it, and full-screen films and games cover it.

The keys are:

- **Media keys:** brightness, playback and volume, or **F1-F12**. Tap FN on the bar to
  swap. The window has a setting for which comes first. On Windows, the brightness keys
  only show if the screen can be controlled: a laptop's own, or a monitor with DDC/CI
  turned on in its menu.
- **Letters and numbers,** for example when keys of the keyboard are broken. Tap ABC, and FN
  to go back. The arrow at the left is Shift: tap it before a letter, or hold it.
- **Controls for the app you are using,** such as tabs in a browser. Tap KEYS for the
  normal keys and APP to come back. Press **Edit app controls** to change them or add
  apps; the file explains itself and changes apply as soon as you save.

The keys come in 26 looks: Spectrum, Winamp, ICQ, Windows Messenger, Commodore 64,
Amiga, MS-DOS, Windows 95, Windows XP, Classic Mac, Game Boy, CGA, Amber Terminal,
Teletext, Matrix, Synthwave, Arcade Maze, Invaders, Falling Blocks, Snake Phone, Fire,
Plasma, Starfield, Lava Lamp, Shadow Arena and Arcade Brawl. Pick one in the window, or
hold FN on the bar to flip through them. They are drawn from scratch as tributes; the names
belong to their owners, who have nothing to do with this project.

**They all move to the music.** The app listens to what the computer plays, from any program,
and finds the beat and the notes: labels hop, flames and bars rise, lightning strikes on the
beat. The sound is only measured, never recorded or sent anywhere. Each layer has a **music**
setting under Customize, where 0 turns this off.

**Customize...** changes how a look is drawn, with the result live on the bar: its layers,
colors, font, animation and icon. **Save as new mode** keeps the original and makes your
own, and **Reset to original** undoes your changes to a built-in one. Every look, built in
or yours, is a readable JSON file that you can also edit as text and share;
[the mode guide](SETouchBar/data/modes/README.md) describes the format.

**Dress Windows in this look too** puts the look on Windows itself: accent color, title bars,
taskbar, wallpaper, pointer and sounds. Choose another look and Windows follows. Untick it to
get everything back as it was, except what you have changed yourself since; removing the app
does the same. A wallpaper slide show or Windows Spotlight is left alone. It only uses Windows' own
settings, so buttons and window frames keep their shape.

**Give all windows the look's corners, border and title bar** (Windows 11) goes a step further, for
the windows of every program: square corners and a navy title bar for Windows 95, for example.
It works with or without the setting above, follows the look you choose, and ends when you untick
it or quit the app. Browsers and other programs that draw their own title bar keep its color, and
buttons stay as they are.

**Start when I sign in to Windows** opens the app in the tray and carries on as you left it.
After **Stop**, it leaves Boot Camp's own keys alone until you press Start again.

**Show letter keys when Windows asks for my password** puts letters, digits and symbols on the
Touch Bar at the sign-in and lock screens, where the app itself cannot be. Green OK is Enter.
It needs the installed app and a Touch Bar, and Windows asks for permission when you change it.

**Play demo** shows every built-in look for five seconds, then goes back to yours.

Esc is always on the left. The bar dims after a minute without input and goes dark
after five; the first touch wakes it.

Closing the window keeps the app in the tray. On the Touch Bar, **Stop** switches to plain
black and white keys, which work like Boot Camp's own. The controller cannot light up its
real built-in keys again until Windows restarts, so keep the app running until then. Unless
the app starts when you sign in, a restart always brings the real keys back.

If the app crashes while it runs the Touch Bar, it opens itself again and the keys return.
If you choose Quit in the tray menu, the bar stays dark until you open the app again or restart Windows.

Limits: keys cannot reach programs running as administrator, the physical fn key does
not swap the keys, and there is no keyboard backlight control.

### What the installer does

It asks for administrator rights once, and then:

- Copies the app to `C:\Program Files\SE TouchBar` and adds it to the Start menu and to
  the list of installed apps, where you can also remove it. Running a newer installer
  updates the app.
- On a Mac with a Touch Bar, adds a task named **SE TouchBar** to Windows' Task Scheduler.
  Turning on the bar needs administrator rights, and the task lets the app do it without
  asking each time. It only ever runs `touchbar-setup start`. Anyone signed in can run it,
  but only administrators can change it.

If you turn on the letter keys for the sign-in screen, the app also adds a Windows service,
**SE TouchBar sign-in keys** (`touchbar-signin`). It runs as the system, because only the
system can press keys on that screen. It shows the keys only while nobody is signed in or
Windows is locked, it does not appear for permission prompts, and it never stores, writes
down or sends what you type. Unticking the box removes the service.

Your settings, looks and `apps.ini` are in `%APPDATA%\SETouchBar` and
`HKEY_CURRENT_USER\Software\SETouchBar`. Removing the app keeps them unless you tick the box.

You can also run `SETouchBar` from the folder where you built it, without installing. Then
Windows asks for permission each time the Touch Bar is turned on.

## The app on Linux

`setouchbar` shows the same strip, with the same looks, media keys, F1-F12 and app controls.
Its icon in the top bar has the looks, the demo, the settings, Start, Stop and Quit. Name a
look to start with it: `setouchbar fire`. **Border around the screen** in that menu carries the
look on up both sides and along the top, inside GNOME's top bar and the dock.

It needs an X11 session; on Ubuntu, choose "Ubuntu on Xorg" when signing in. Ubuntu 25.10 and
newer no longer offer that with GNOME. Brightness keys
need GNOME, and the icon needs its AppIndicator extension, which Ubuntu has. There is no
editor for the looks yet: `~/.config/setouchbar` has `apps.ini` for the app controls and
`modes` for your own looks.

While music plays, GNOME shows its microphone sign, as it does for every program that
listens to sound. The app only listens to what the computer plays, never the microphone.

## The library

The small C++17 library that draws on the Touch Bar can also be used by itself.

```cpp
#include <TouchBar/SETouchBar.h>

SETouchBar bar;                                // throws SETouchBarError if unavailable
bar.Clear( { 255, 0, 0 } );                    // fill with red
bar.Draw( pPixels, iX, iY, iWidth, iHeight );  // draw an RGB image anywhere on the bar

SETouch touch;
while ( bar.NextTouch( touch, 1000 ) )         // wait up to a second for a finger
{
	if ( touch.m_Kind == SETouch::Down )
	{
		bar.Clear( { 0, 255, 0 } );
	}
}
```

To draw text or shapes, render them to a bitmap with any graphics API and pass it
to `Draw`. [SEMarqueeExample.cpp](TouchBarExamples/source/SEMarqueeExample.cpp) does this with GDI to scroll
rainbow text at 60 frames per second: `touchbar-marquee "Your text"`.

[SEButtonsExample.cpp](TouchBarExamples/source/SEButtonsExample.cpp) shows touch: a row of working Esc, media
and volume buttons in the style of the ZX Spectrum. Run `touchbar-buttons`.

## Build on Windows

Needs Visual Studio with the C++ workload. Pick whichever way you like:

- **Visual Studio 2022:** open `SETouchBar.sln`, choose Release and x64, and build. The
  programs go to `bin\x64\Release`.
- **Makefile:** run `nmake` in an "x64 Native Tools Command Prompt". The programs go to
  `bin\nmake`. `nmake library` builds only the library.
- **CMake 3.21 or newer:** the programs go to `build\Release`.

  ```
  cmake -B build
  cmake --build build --config Release
  ```

Each of these also builds `SETouchBarInstaller.exe`, a single file to give to other people.

When you add a source file, add it to the `.vcxproj` and the `Makefile`; CMake finds it by itself.

To use it in your own CMake project:

```cmake
add_subdirectory(SETouchBar)
target_link_libraries(your_app PRIVATE touchbar)
```

## Build on Linux

On Ubuntu or Debian:

```
sudo apt install g++ cmake pkg-config libx11-dev libxext-dev libxi-dev libxtst-dev \
    libxrandr-dev libxss-dev libfreetype-dev libfontconfig-dev libpulse-dev libdbus-1-dev
cmake -B build
cmake --build build
build/setouchbar
```

This builds the app only; the library is for the Touch Bar under Windows. To make the
package, run `cpack` in the `build` folder.

## Versions and releases

The app shows its version beside its name and in the tray icon's menu; on Linux,
`setouchbar --version` prints it too. In a version such as 1.3.0, the last number goes up for
fixes, the middle one for new features, and the first one when your own looks or settings from
before would no longer work.

To make a release, change the version in `SETouchBar/data/SEVersion.h`, the only place it is
written, and push a tag with the same number, such as `v1.3.0`. GitHub
builds the installer and the package and puts them in a draft release, for you to publish.

## Finding your way in the code

Each folder is a project with its own `header` and `source`, and each class is in a file
named after it.

| Folder | What it is |
|---|---|
| `TouchBar` | The library |
| `TouchBarSetup` | `touchbar-setup`, which switches the bar to display mode |
| `TouchBarSignIn` | `touchbar-signin`, the letter keys at the sign-in screen |
| `TouchBarExamples` | Small programs that use the library |
| `SETouchBar` | The app |
| `SETouchBarInstaller` | The installer for Windows, which has the app inside |

In `SETouchBar`, code for one system is in a `Windows` or `Linux` folder inside these.
Everything outside those is shared:

| Folder | Start with | What it does |
|---|---|---|
| `App` | `SEMainWindow`, or `SETouchBarApp` on Linux | The window, the tray icon and the Customize window (`SEModeEditor`) |
| `Bar` | `SEBarSession` | The keys on the bar: which to show, touches, and drawing them (`SEBarScreen`). `SEBarSurface` is where they appear: `SETouchBarSurface` or `SEScreenStrip` |
| `Modes` | `SEModeLibrary` | The looks: finding, reading and saving their JSON files |
| `Layers` | `SELayerTypes` | Everything a look can draw. The table there lists each layer and its settings |
| `Music` | `SEMusicAnalyzer` | Beat and notes of what is playing. `SENowPlaying` has the title |
| `Apps` | `SEAppProfiles` | Keys for the app in use, from `apps.ini` |
| `Drawing`, `Text` | `SECanvas` | Pixels, fonts and letters |
| `data` | `modes/*.json` | The built-in looks and `apps.ini` |

To add a kind of layer, write its function in the fitting `Layers` file and add a row to the
table in `SELayerTypes.cpp`. The editor and the file format pick it up from there.

## Switching without the app

Programs that use the library need the bar in display mode. The app does this for you;
otherwise, from an administrator prompt:

```
touchbar-setup start
touchbar-setup stop
```

In display mode the bar shows only what programs draw, so Esc and the other built-in
keys are gone until you restart Windows, whether or not you run `stop`.
`touchbar-setup status` shows the current mode and needs no administrator rights.

### What it changes

The Touch Bar controller is a USB device with several configurations. Windows
selects the first, which has the built-in keys but no display. `start`:

1. Closes Boot Camp's helper, which blocks the switch. The app starts it again.
2. Sets `OriginalConfigurationValue` to 1 in the controller's registry key and restarts
   the controller. This is
   [Microsoft's documented way](https://learn.microsoft.com/windows-hardware/drivers/usbcon/selecting-the-configuration-for-a-multiple-interface--composite--usb-d)
   to select the second configuration, which has the display.
3. Installs Windows' own WinUSB driver on the display.
4. Detaches Boot Camp's `AppleDFR` filter driver from the touch input function, where it
   prevents touch from starting, and restarts that function.
5. Puts both settings back. Windows reads them only when a device starts.

`stop` removes the display device and restarts the controller. That returns it to its
first configuration, but it draws the built-in keys only after Windows restarts:
turning its screen on, selecting its keys and resetting its USB port do not help. The FaceTime camera is
part of the same USB device, so it disconnects briefly during both.

### If the Touch Bar goes black and setup says it is not responding

The controller has stopped answering on USB, so Windows cannot see it. On a
2016-2017 model:

1. Run `touchbar-setup stop` as administrator to clear any leftover setting.
2. Shut down fully: hold Shift while clicking Shut down. A restart is not enough.
3. Reset the SMC: with the Mac off, hold the left Shift, left Control and left
   Option keys, then also hold the power button. Keep all four held for 10
   seconds, release, then turn the Mac on.

## Supported Macs

| Models | Chip | State |
|---|---|---|
| 2016-2017 MacBook Pro | T1 | Works on a MacBookPro13,3 (2170x60) |
| 2018-2020 Intel MacBook Pro | T2 | Included from public documentation, untested |

## Notes

- One program can use the Touch Bar at a time.
- The last image stays on the bar after the program exits.
- The wire format is described in [SETouchBarProtocol.h](TouchBar/source/TouchBar/SETouchBarProtocol.h).

## License

[MIT](LICENSE), copyright Split-E, LLC.
