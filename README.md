# GravNav – Native DualSense Compatibility

**v1.0.1** by VexenDeimos

Use a DualSense or DualSense Edge to open and navigate [GravNav](https://www.nexusmods.com/starfield/mods/18995) in the cockpit. The patch translates Starfield’s PlayStation button IDs for GravNav and draws PlayStation prompts in its existing panels.

## Installation

Install the patch as a separate MO2 mod and leave GravNav enabled. The only file to install is `SFSE\Plugins\GravNav_DualSenseCompatibility.dll` under the game’s Data directory. When updating from v1.0.0, replace the previous compatibility DLL. Keep only one copy active. The patch leaves GravNav’s files and settings intact. To uninstall, disable the compatibility mod.

| Connection | Setup |
| --- | --- |
| USB | Starfield's native DualSense support. SAD is optional. |
| Bluetooth | Enable [Starfield Advanced DualSense (SAD)](https://www.nexusmods.com/starfield/mods/18264) for Bluetooth controller events. |
| Optional Edge shortcut | SAD v1.0.1 or a compatible version with the Companion API |

## Supported releases

This DLL supports **GravNav 2.1 (2.1.0) and 2.0.1** on Starfield 1.16.244.0 with SFSE on Windows x64. The patch checks the original GravNav DLL’s SHA256, version, and loaded input and drawing routines before enabling support. It stays inactive on an unknown build.

The same controls and saved Edge shortcut work with either version. GravNav manages its own settings, including the new travel options in 2.1. No changes to SAD or GravNav.ini are needed for this patch.

## Cockpit controls

| Button | Action |
| --- | --- |
| Hold R3 | Open or close GravNav. The default hold is half a second. |
| Tap R3 | Keep the normal ship repair action outside the menu. |
| D-pad up / down | Move through the list. |
| D-pad right / left | Expand a system or return one level. Move along the command bar when selected. |
| L1 / R1 | Switch panels. |
| Cross | Confirm. Follow GravNav’s hold prompt when traveling. |
| Circle | Go back one level. At the top level, return to flight. |
| Square | Add or remove a favorite. |
| Triangle | Change travel mode where available. |

GravNav controls the opening button, hold timing, menu restrictions and travel confirmation. The patch reads those settings as they are. The sticks remain available for flight. Keyboard and mouse prompts follow GravNav’s usual input switching.

### DualSense Edge shortcut

Open **SAD → Edge**, choose an Fn or back button, select **GravNav → Toggle GravNav**, and choose **Apply and Save All**. Tap the mapped button once to open the menu and again to close it. The regular R3 hold remains available. Leave GravNav’s controller opening option enabled with a button assigned. The shortcut follows the same cockpit and menu restrictions.

## Troubleshooting

Check `Documents\My Games\Starfield\SFSE\Logs\GravNav_DualSenseCompatibility.log` for `v1.0.1` and `READY`. The log identifies the original mod as `READY | GravNav 2.1.0` or `READY | GravNav 2.0.1`. A nearby relay is normal when Windows loads the two DLLs far apart. If SAD is disabled, the Edge shortcut will be unavailable and physical controls will stay enabled.

On default settings, a successful R3 hold logs `logical 0x0080 -> native 0x0004`. If the plugin stays inactive or controls do not respond, include both the compatibility log and `GravNav.log` with the connection type. Localized prompts with a missing or ambiguous button token retain the original wording.

## Build from source

Extract the source into a project directory. Run PowerShell 7 from that directory with Visual Studio C++ x64 tools and the Windows SDK installed.

```powershell
.\build.ps1
.\build.ps1 -VerifyOnly
```

The build runs offline checks, compiles the x64 plugin, verifies its SFSE and Windows versions and prints the DLL path and SHA256. The output is `dist\SFSE\Plugins\GravNav_DualSenseCompatibility.dll`. The build never installs the DLL.

Use `-InstalledDll` with the full path of your installed compatibility DLL to compare it against the staged copy. Use `-GravNavDll` with the path of the original GravNav DLL to verify compatibility. A build from a different compiler may have a different hash.

For an optional read-only inspection of both binaries, run Python 3 from the project directory.

```powershell
python .\tests\reference.py 'C:\path\to\GravNav.dll' '.\dist\SFSE\Plugins\GravNav_DualSenseCompatibility.dll'
```

The Windows build uses MSVC. The optional cross-build below uses Zig 0.13.0 from a Linux shell in the project directory. The release DLL uses the same source and Windows version resources in both cases.

```bash
mkdir -p dist/SFSE/Plugins build
zig rc /fo build/Version.res -- src/Version.rc
zig cc -target x86_64-windows-gnu -std=c++17 -fno-rtti -fno-exceptions -fno-sanitize=all -O2 -s -DNDEBUG -Wall -Wextra -Werror -U_WIN32_WINNT -D_WIN32_WINNT=0x0A00 -D_CRT_SECURE_NO_WARNINGS -shared src/Plugin.cpp build/Version.res -lbcrypt -lshell32 -luser32 -lkernel32 -o dist/SFSE/Plugins/GravNav_DualSenseCompatibility.dll
```

## Credits

Thank you to the GravNav author for the cockpit navigation interface and available source. This independent patch redistributes no original GravNav files.
