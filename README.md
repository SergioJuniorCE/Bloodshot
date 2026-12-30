<div align="center">

<img src="docs/logo.svg" width="112" alt="Redhanded logo: a red hand inside selection corners">

# Redhanded

**Freeze the screen. Take the shot. Draw on it. Gone.**

A 536 KB screenshot tool for Windows, written in [Blood](https://github.com/anomalyco/blood) and C++.

[![Download](https://img.shields.io/github/v/release/SergioJuniorCE/Redhanded?label=download&color=d3213c)](https://github.com/SergioJuniorCE/Redhanded/releases/latest)
![Windows x64](https://img.shields.io/badge/Windows-x64-17191d)
![536 KB](https://img.shields.io/badge/size-536%20KB-17191d)
![No uploads](https://img.shields.io/badge/uploads-none-17191d)

<img src="docs/annotate.png" width="840" alt="Redhanded with a chart selected, a red arrow and oval drawn on it, and the toolbar pinned to the top of the screen">

</div>

## Why it slaps

- **One shot, then it's out.** Select an area and it is copied, saved and closed. No tray icon, nothing left in the background.
- **Time stops.** The whole desktop freezes, so menus, tooltips and video frames hold still while you aim.
- **Pixel-perfect aim.** A magnifier follows the pointer and shows the exact pixel and selection size.
- **Draw when you want to.** Pen, box, oval, line and arrow, in any color.
- **Copied and saved.** Every shot goes to your clipboard and to a PNG, with a shutter sound when it's done.
- **A toolbar that moves.** Pin it to any screen edge or float it. It remembers where you left it.
- **Stays on your PC.** No uploads and no account. The only network use is checking GitHub for updates, and you can turn that off.

<div align="center">
<img src="docs/select.png" width="840" alt="Dragging out a selection while the round magnifier shows zoomed pixels and the size 592 by 322">
</div>

## Get it

1. Download `Redhanded.exe` from the [latest release](https://github.com/SergioJuniorCE/Redhanded/releases/latest).
2. Run it. There is no installer.

The file isn't code-signed, so Windows SmartScreen may warn you the first time.

### Updates

After a capture, at most once a day, Redhanded asks GitHub for the latest release. If there is a newer one, it downloads it, checks its SHA-256 and swaps it in for next time, using [Aorta](https://github.com/Yoggan/aorta). Nothing about you or your shots is sent.

To turn updates off:

```powershell
reg add HKCU\Software\Redhanded /v AutoUpdate /t REG_DWORD /d 0
```

### Put it on Print Screen

Redhanded takes one capture per launch and has no hotkey of its own. Bind it with any launcher, such as [AutoHotkey v2](https://www.autohotkey.com):

```ahk
PrintScreen::Run "C:\path\to\Redhanded.exe"
```

## Controls

**Aim**

| Input | Action |
| --- | --- |
| Drag | Select an area |
| Click | Select the window under the pointer, as it looks on screen |
| <kbd>M</kbd> | Select the monitor under the pointer |
| <kbd>A</kbd> | Select every monitor |

Selecting copies the shot, saves it and exits. To draw on it first, turn on Draw before you select:

| Input | Action |
| --- | --- |
| <kbd>D</kbd> | Turn Draw on or off for this shot |
| <kbd>1</kbd> to <kbd>5</kbd> | Turn Draw on with that tool |

**Draw**

| Input | Action |
| --- | --- |
| <kbd>1</kbd> <kbd>2</kbd> <kbd>3</kbd> <kbd>4</kbd> <kbd>5</kbd> | Pen, box, oval, line, arrow |
| <kbd>C</kbd> | Open the palette: a color grid, a wheel and a brightness slider. Arrow keys move through the grid. Redhanded remembers your color |
| <kbd>-</kbd> <kbd>+</kbd> | Thinner, thicker |
| <kbd>Z</kbd> | Undo |
| <kbd>S</kbd> | Select a different area and keep your drawings |

**Finish**

| Input | Action |
| --- | --- |
| <kbd>Enter</kbd> or <kbd>Ctrl</kbd>+<kbd>C</kbd> | Copy, save and exit |
| <kbd>Esc</kbd> or right-click | Close the palette, or cancel |
| <kbd>Tab</kbd> | Hide or show the toolbar |

Drag the six-dot tab to move the toolbar.

## Where shots go

Shots are saved in `Pictures\Redhanded`.

> [!WARNING]
> Redhanded keeps the newest 200 shots and **deletes older ones**. Rename or move a shot to keep it forever. Only files still named `Redhanded-YYYYMMDD-HHMMSS-mmm.png`, or `Bloodshot-` and the same numbers, are ever deleted.

Redhanded used to be called Bloodshot. Your first shot renames `Pictures\Bloodshot` to `Pictures\Redhanded`, and your settings move too.

If OneDrive or another service syncs your Pictures folder, it may upload your shots too.

## How it works

| File | Job |
| --- | --- |
| [`main.blood`](main.blood) | The brain: the event loop, tools, shortcuts, selection rules and updates |
| [`desktop.cpp`](desktop.cpp) | The hands: capture, drawing, clipboard, PNG files and shutter sound, on Win32, GDI and GDI+ |
| [`smoke.cpp`](smoke.cpp) | Native tests for drawing, cropping, the toolbar, the magnifier, the shutter sound and cleanup |

Blood calls the C++ side through a small `Desktop` service, so the control flow fits in one short file.

## Build it

You need Blood 0.0.23 and Clang 16 or newer on your `PATH`, plus the Visual Studio C++ tools and a Windows SDK.

```powershell
.\build.ps1
```

This checks and tests the Blood code, runs the native tests and builds `Redhanded.exe`.

## License

[MIT](LICENSE)

---

<div align="center">
<sub>The images show Redhanded's real interface drawn over a sample desktop.</sub>
</div>
