# Android changes by HHPort

### 2026-12-25 · 0.1.0-beta.2

- Clamp bump map samples at texture edges in WW3D2/bitmaphandler.cpp (issue #1).
- Use held D-pad up/down for scoped zoom and left/right for map/EVA in Platform/android/touch_controls.cpp and .h and Combat/input.cpp. Updated English and Czech controls.


15–18 December 2026. HHPort added the Android frontend, manifest, icon, build script, import checks, language switch and documentation. Engine changes relative to Open Commando 451983254bc11fce5149ccff9c4ec7dea153e74c follow. Dates refer to the development history. This source snapshot excludes desktop assets and unrelated build targets.

### 2026-12-18 · Redact local assertion paths and neutralize legacy Android promotional labels

- Code/Commando/CMakeLists.txt
- Code/Commando/chat.rc
- Code/WWNet/CMakeLists.txt
### 2026-12-18 · Remove shader bring-up traces and clarify Q3E attribution

- Code/Platform/android/touch_controls.cpp
- Code/Platform/android/touch_controls.h
- Code/Platform/gfx/d3d9_ffp.cpp
### 2026-12-18 · Exclude the desktop icon from Android dialog resources

- Code/Commando/CMakeLists.txt
- Code/Commando/chat.rc
### 2026-12-18 · Keep TGA 2.0 disk fields 32-bit on LP64 and check record sizes

- Code/WWLib/targa.h
### 2026-12-18 · Prevent a second NativeActivity looper from replacing the live engine host

- Code/Platform/android/main_android.cpp
### 2026-12-18 · Decode the unassigned sender byte before looking up a remote host

- Code/WWNet/connect.cpp
- Code/WWNet/wwpacket.cpp
### 2026-12-18 · Start with the detail WWConfig picks for a fast PC, filtered anisotropically

- Code/Platform/android/main_android.cpp
- Code/WW3D2/texture.cpp
### 2026-12-18 · Antialias edges with a multisampled back buffer on native hosts

- Code/Platform/android/main_android.cpp
- Code/Platform/gfx/d3d9_device.cpp
- Code/Platform/gfx/d3d9_internal.h
- Code/Platform/gfx/d3d9_resources.cpp
### 2026-12-18 · Stop the fixed-function detail cascade at unbound texture arguments

- Code/Platform/gfx/d3d9_device.cpp
### 2026-12-18 · Show the system keyboard for game text fields on Android

- Code/Platform/android/main_android.cpp
- Code/WWUi/editctrl.cpp
### 2026-12-18 · Show save game times in the local time zone on native hosts

- Code/Platform/win32/win32_core.cpp
### 2026-12-18 · Read a module name only behind handles LoadLibrary gave out

- Code/Platform/win32/win32_core.cpp
### 2026-12-18 · Turn the view at the same speed on both axes

- Code/Platform/android/touch_controls.cpp
### 2026-12-18 · Seed the lighting mode WWConfig would pick on Android

- Code/Platform/android/main_android.cpp
### 2026-12-18 · Log each new fixed-function program once during bring-up

- Code/Platform/gfx/d3d9_ffp.cpp
### 2026-12-18 · Keep the reticle square on wide screens

- Code/Combat/hud.cpp
### 2026-12-18 · Turn the view like a console right stick on touch

- Code/Platform/android/touch_controls.cpp
### 2026-12-18 · Give the game camera the screen's aspect ratio (Hor+)

- Code/Combat/ccamera.cpp
- Code/Combat/ccamera.h
### 2026-12-18 · Add on-screen touch controls and gamepad input for play on Android

- Code/Commando/CMakeLists.txt
- Code/Platform/android/main_android.cpp
- Code/Platform/android/touch_controls.cpp
- Code/Platform/android/touch_controls.h
- Code/Platform/gfx/d3d9_device.cpp
### 2026-12-18 · Sign-extend relative mouse counts into the 64-bit axis accumulators

- Code/Combat/directinput.cpp
### 2026-12-18 · Keep the screen on while the game window is in front

- Code/Platform/android/main_android.cpp
### 2026-12-18 · Use the native surface resolution and map touch through the live back buffer

- Code/Platform/android/main_android.cpp
- Code/Platform/gfx/d3d9_device.cpp
### 2026-12-17 · Note the HHPort CCR modifications in NOTICE

- NOTICE.md
### 2026-12-17 · Remove the emulator-only ARM translation codegen option

- CMakeLists.txt
### 2026-12-17 · Add an arm64 check for chunk pointer IDs and the case root

- Code/Platform/CMakeLists.txt
- Code/Platform/tests/ccr_chunk_check.cpp
### 2026-12-17 · Store pointers in chunk files as 32-bit IDs on 64-bit builds

- Code/WWLib/chunkio.cpp
- Code/WWLib/chunkio.h
- Code/WWSaveLoad/persistfactory.h
### 2026-12-17 · Match letter case only below REBEL_CASE_ROOT; accept any spelling of Data

- Code/Platform/android/main_android.cpp
- Code/Platform/win32/path_resolve.cpp
### 2026-12-17 · Add an emulator-only codegen option for ARM translation

- CMakeLists.txt
### 2026-12-17 · Log native faults with module offsets; accept ES2-tagged EGL configs

- Code/Platform/android/main_android.cpp
### 2026-12-17 · Fix remaining pointer truncation in alignment, hashing and handle checks

- Code/Commando/GameSpy_QnR.cpp
- Code/Commando/cnetwork.cpp
- Code/WW3D2/assetmgr.cpp
- Code/WW3D2/dx8renderer.h
- Code/WW3D2/surfaceclass.cpp
- Code/WWPhys/dynamicshadowmanager.cpp
- Code/WWPhys/dyntexproject.cpp
- Code/WWPhys/dyntexproject.h
- Code/WWUi/dialogparser.cpp
- Code/WWUi/multilinetextctrl.cpp
- Code/WWUi/stylemgr.cpp
- Code/WWUi/textmarqueectrl.cpp
### 2026-12-17 · Give scripts pointer-free handles for text files and event parameters

- Code/Combat/scriptcommands.cpp
- Code/Scripts/CMakeLists.txt
- Code/Scripts/Mission03.cpp
- Code/Scripts/Test_Cinematic.cpp
- Code/Scripts/Test_PDS.cpp
- Code/Scripts/Test_RMV_Toolkit.cpp
- Code/Scripts/scriptpointer.cpp
- Code/Scripts/scriptpointer.h
### 2026-12-17 · Pass Miles file handles and sample user data as pointer-sized values

- Code/Platform/audio/mss_openal.cpp
- Code/Platform/compat/mss.h
- Code/WWAudio/AudibleSound.cpp
- Code/WWAudio/Listener.cpp
- Code/WWAudio/Sound2DHandle.cpp
- Code/WWAudio/Sound2DHandle.h
- Code/WWAudio/Sound3D.cpp
- Code/WWAudio/Sound3DHandle.cpp
- Code/WWAudio/Sound3DHandle.h
- Code/WWAudio/SoundHandle.h
- Code/WWAudio/SoundScene.cpp
- Code/WWAudio/SoundSceneObj.h
- Code/WWAudio/SoundStreamHandle.cpp
- Code/WWAudio/SoundStreamHandle.h
- Code/WWAudio/WWAudio.cpp
- Code/WWAudio/WWAudio.h
### 2026-12-17 · Widen WWUi item user data to uintptr_t

- Code/Commando/DlgWOLSettings.cpp
- Code/Commando/dialogtests.cpp
- Code/Commando/dlgcontrolsaveload.cpp
- Code/Commando/dlgevamaptab.cpp
- Code/Commando/dlgevaviewertab.cpp
- Code/Commando/dlgloadspgame.cpp
- Code/Commando/dlgmovieoptions.cpp
- Code/Commando/dlgmplangamelist.cpp
- Code/Commando/dlgmplanhostoptions.cpp
- Code/Commando/dlgmpwolchat.cpp
- Code/Commando/dlgsavegame.cpp
- Code/Commando/dlgserversaveload.cpp
- Code/WWUi/comboboxctrl.h
- Code/WWUi/dropdownctrl.cpp
- Code/WWUi/dropdownctrl.h
- Code/WWUi/inputctrl.h
- Code/WWUi/listctrl.cpp
- Code/WWUi/listctrl.h
- Code/WWUi/mapctrl.cpp
- Code/WWUi/mapctrl.h
- Code/WWUi/treectrl.h
### 2026-12-17 · Align fast allocator blocks to 16 bytes on LP64

- Code/WWLib/FastAllocator.h
### 2026-12-17 · Keep DataSafe keys, checksums and copy loops on 32-bit words

- Code/Commando/datasafe.cpp
- Code/Commando/datasafe.h
### 2026-12-17 · Keep string pool addresses and registry handles pointer-sized on LP64

- Code/Platform/win32/win32_registry.cpp
- Code/WWLib/registry.cpp
- Code/WWLib/registry.h
- Code/WWLib/wwstring.cpp
### 2026-12-17 · Add Android ARM64 engine target: NativeActivity, EGL and OpenAL Soft

- CMakeLists.txt
- Code/Commando/CMakeLists.txt
- Code/Platform/CMakeLists.txt
- Code/Platform/android/exports.map
- Code/Platform/android/main_android.cpp
### 2026-12-17 · Use a portable monotonic clock in the game-side web hooks

- Code/Platform/compat/rebel_time.h
- Code/Platform/web/bots_web.cpp
- Code/Platform/web/debug_web.cpp
- Code/Platform/web/navgrid_web.cpp
- Code/Platform/web/showroom_web.cpp
### 2026-12-17 · Add MK_* mouse flags and keep the imm32 pragma MSVC-only

- Code/Platform/compat/windows.h
- Code/WWUi/IMEManager.cpp
### 2026-12-17 · Copy the unterminated NAT: option prefix with memcpy

- Code/Commando/NAT.cpp
- Code/Commando/natter.cpp
### 2026-12-17 · Keep Win32 32-bit widths for out-parameters and WOL fields on LP64

- Code/Commando/ConsoleMode.cpp
- Code/Commando/ServerSettings.cpp
- Code/Commando/WINMAIN.CPP
- Code/Commando/WOLBuddyMgr.cpp
- Code/Commando/slavemaster.cpp
- Code/WWOnline/GameResField.cpp
- Code/WWOnline/GameResField.h
- Code/WWOnline/GameResPacket.h
- Code/WWOnline/WOLDownload.h
- Code/WWOnline/WOLSession.h
### 2026-12-17 · Add native host hooks to the portable platform layer

- Code/Platform/audio/mss_openal.cpp
- Code/Platform/gfx/d3d9_device.cpp
- Code/Platform/media/binkmovie_web.cpp
- Code/Platform/win32/path_resolve.cpp
- Code/Platform/win32/win32_core.cpp
### 2026-12-17 · Compile all engine libraries for Android ARM64 (LP64, bionic)

- Code/Platform/compat/rebel_portable.h
- Code/WW3D2/dx8wrapper.cpp
- Code/WWBitPack/bitstream.h
### 2026-12-15 · Port common library types to LP64 and link standalone Android MIX diagnostic

- Code/Platform/CMakeLists.txt
- Code/Platform/compat/windows.h
- Code/Platform/gfx/gdi_text.cpp
- Code/Platform/net/vnet.cpp
- Code/Platform/tests/ccr_mix_check.cpp
- Code/Platform/win32/win32_core.cpp
- Code/WWDebug/wwprofile.cpp
- Code/WWDebug/wwprofile.h
- Code/WWLib/bittype.h
- Code/WWLib/chunkio.h
- Code/WWLib/mixfile.cpp
- Code/WWLib/mixfile.h
- Code/WWLib/rawfile.cpp
- Code/WWLib/registry.cpp
- Code/WWLib/verchk.cpp
- Code/WWMath/obbox.cpp
### 2026-12-15 · Fix Win32 scalar and pointer widths and Android malloc include

- Code/Platform/compat/malloc.h
- Code/Platform/compat/windows.h
