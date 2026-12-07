# AvalonVR

Experimental native same-frame stereo VR mod for **Tainted Grail: The Fall of Avalon**, with OpenXR tracking, native DLSS, adjustable fixed quad-view foveation and optional motion controllers with hand/arm IK.

**Supported: game 1.31.004, Unity 6000.3.21f1, D3D11, Windows x64.** The launcher checks the game executable, UnityPlayer and GameAssembly hashes and refuses unsupported builds. Changing hashes alone does not support a different game version.

## Install and launch

1. Download the **runtime ZIP** from [Releases](https://github.com/farmerarmor/AvalonVR/releases) and extract it to a writable folder outside the game directory.
2. Start Steam, connect the headset and start the chosen OpenXR runtime. Oculus/Quest Link and SteamVR through its tested Meta compatibility path have been checked; other hardware needs testing.
3. Close the game normally, then run **Launch-AvalonVR.cmd**. Steam libraries are detected automatically. For a custom location, run `Launch-AvalonVR.ps1 -GameRoot "<game directory>"`.
4. Give the game window keyboard focus for hotkeys. Motion controls default OFF; keyboard/mouse or gamepad remain available.

Keep these five files together: `AvalonVR.dll`, `AvalonVRLauncher.exe`, `AvalonVRCharacterPools.dll`, `AvalonVR.ini` and **`AvalonVR-bow-reticle.bin`**. The character helper must load before game startup. The Microsoft Visual C++ x64 runtime is required. Original game files remain unchanged; close the modded game and launch normally from Steam to play flat.

Extract upgrades to their own folder. Start with the new INI, then copy preferred graphics settings and personal `LeftControllerPose`, `RightControllerPose`, wrist offsets and `MeleePowerLeft/Right` values. Retain the new character-pool/loading and quad-view corrections instead of copying an entire old experimental configuration.

## Headset settings and motion controls

Open settings with **Ctrl+F7**, or **right-stick click + Y** with controllers active. The anchored panel includes rendering, quad views, effects, motion input, calibration and grip/block distances. Arrows/sticks navigate, Enter/A confirms and Escape/B goes back. Keyboard settings work with motion controls off. The panel does not pause the game world.

Enable **Calibration & motion controls / Motion controls**, close the game normally and relaunch. Enabling after a motion-disabled startup shows **restart to enable**. Re-enabling an already installed setup can apply live.

**Restart after turning motion controls OFF to restore normal keyboard movement.** Hands and controller input stop live, but WASD can continue triggering extra native actions until restart. This is a known limitation; the menu's immediate-apply notice describes motion input stopping, not complete keyboard restoration.

For first motion setup, load a save in a safe spot and use settings to:

1. **Calibrate swing strength** before physical melee. Swing each controller during the five-second measurement to set deliberate-attack thresholds and avoid incidental stamina costs.
2. **Calibrate LEFT/RIGHT/BOTH controller poses**. Release all buttons, hold any chosen button on the selected hand to freeze the body/visible hand, reposition the physical controller and release to save. Head tracking continues. The wrist-alignment option captures both controllers held naturally forward.
3. Adjust grip/block distances if needed. Defaults are 20 cm to grab a support point, 15 cm to enter block and 19 cm to leave it. Calibration saves in the INI.

| Controller input | Action |
| --- | --- |
| Left stick / left-stick click | Move / sprint |
| Right stick left-right / up / down | Turn / jump / crouch |
| A/B/X/Y and triggers/grips | Native Xbox actions; a nearby support grip takes priority over quick select |
| Menu button tap / hold over one second | Inventory / pause menu |
| Hold right-stick click | Left stick becomes D-pad; X recenters |
| Right-stick click + Y | Open/close VR settings |
| Left grip near a native two-handed support point | Grab, steer with both hands, release to let go |

Spells and throwing knives follow the corresponding controller. Bow launch/reticle use the left hand, with attachment stabilized through firing. A separate bow-style chevron targets left-hand spells while the normal reticle serves right-hand aim. Broader weapon/spell coverage needs testing.

Physical swings and punches use native damage/stamina rules; resting contact does not repeatedly damage targets. For heavy melee, hold the right trigger to charge and swing while keeping it held. Release physically before charging again. Tracking gaps cannot rearm a consumed hold and cause the previous duplicate attack.

Bring the native blocking weapon's controller near the headset to block, usually left for a shield or right for a main-hand weapon. Leaving that area invokes native parry timing without a force requirement. Deliberate shield swings request native bashes; other native bash-capable weapons start from block, then swing outward. Native permissions/timing/costs still apply. Physical bashes are optional and broader weapon coverage remains experimental.

Two-handed grips use native placement, including short sword hilts. Long-handled main grips are lowered where the original handle permits. Left grip opens quick select away from an eligible support point. Quick select and lockpicking use anchored virtual screens. Low-health vignette removal is enabled by default. **Show mod messages** hides notices without hiding settings or the game HUD.

## Rendering and effects

Dedicated HDRP cameras render both eyes in the **same simulation frame**, rather than alternating eyes or generating stereo from depth. Main-menu/loading uses the desktop image on a VR panel; gameplay switches to stereo after loading. The desktop mirror may freeze because its normal gameplay render is skipped for performance. F8 toggles that render.

HUD/UI are captured once, menus anchor in space and include the cursor. F2 recenters and reanchors panels. Native aim-aligned crosshairs remain when motion controls are off.

Defaults retain DLSS Performance, 100% runtime-recommended output and fixed quad views. Four native views are composed locally into stereo, with 40% focus width/height and 25% peripheral resolution. This uses neither eye tracking nor runtime-native quad-view extensions. Mip matching, shared exposure and matched fog sampling correct tested foliage/brightness/fog seams. Ctrl +/- changes focus size; Shift +/- changes strength. Hold to repeat; tuning saves after release. Ctrl+F12 compares ordinary stereo.

`[Performance] UpscalerPreset`: 1 Quality, 2 Balanced, 3 Performance, 4 Ultra Performance. F11 cycles these; F10 compares full internal resolution. DLSS internal size is independent of output resolution. NVIDIA App overrides can change the DLSS library/cost; the mod does not replace DLSS or alter driver preferences.

The tested character-pool capacity, loading-camera guard and native cleanup are enabled for island/mainland travel. Rotating buffer uploads retain the earlier stall workaround; `AsyncBufferUploads=0` plus restart uses native uploads. There is no general FPS guarantee.

Optional effects:

- `DisableGroundFog=1` removes two marked local fog-volume shaders; default 0 keeps them.
- `DisableMarkedFogLens=1` removes the previously marked fog/lens RGB effect. Set 0 to restore.
- Both effect options reload while running. Shared shaders can affect other scenes too.
- `ShadowFix=1` enables the optional player-centered shadow workaround. It reduces tested head-dependent fading but shortens visible range; default 0 retains normal shadows.

## Hotkeys

| Key | Action |
| --- | --- |
| F1 / F2 | Stereo toggle / recenter and reanchor |
| F3 / F4 | Desktop menu panel / private diagnostic capture |
| F8 / F10 / F11 | Desktop render / full-resolution comparison / DLSS preset |
| Ctrl+F7 | Headset settings, also with motion controls off |
| Ctrl+F12 / Ctrl+Shift+F12 | Quad views / focus border |
| Ctrl +/- / Shift +/- | Focus size / foveation strength |
| Ctrl+F8 / Ctrl+Shift+F8 | Shadow workaround / fog sampling comparison |
| Ctrl+Alt+F12 / Ctrl+Alt+F11 | Mip matching / shared exposure comparison |
| Ctrl+F11 / Insert | Eye-transfer setup / DLSS scheduling comparison |
| End / Page Up-Down / Delete / Home | Start hunter / select shader / mark / restore hunter |

Shader selection repeats every 0.2 seconds while held. F9 retains native quick load. F5/F6/F7 have no standalone mod toggle. See [shader hunter documentation](tools/SHADER-HUNTER.md). Captures can briefly stall and remain private beside the mod; they are not included in the repository/release.

## Validation and build

Targeted headset checks cover stereo/tracking, UI/cursor/menus, depth-dependent lighting, travel/body geometry, quad tuning/mip/exposure/fog corrections, tracked arms/calibration, sticks/buttons, aiming and single charged-swing release across tracking loss. Normal keyboard after a fresh motion-OFF launch and keyboard settings were checked. The restart requirement when switching back to keyboard is accepted and documented above. Broad stability, all cutscenes/dialogue, all weapons/spells and other controller/headset drivers remain unvalidated. Experimental VRS/hidden-area-mask paths did not establish a useful gain and stay off.

Requires Visual Studio 2022 C++ tools, Windows SDK, CMake 3.24+ and PowerShell:

```powershell
.\scripts\Build.ps1
```

This builds the three runtime binaries and runs **24 checks**, including real settings-menu input, calibration, physical-combat state, XInput disconnect and reticle GPU coverage. Output is `build/bin/RelWithDebInfo`; an existing INI is retained. `-GpuValidation` builds additional standalone harnesses. Some require private captured fixtures, which are not distributed. Offline checks complement headset feedback.

Original project code is MIT licensed; dependencies retain their licenses in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). This is an unofficial mod, unaffiliated with the game's developers or publishers.
