# HHPort RNGD

Android ARM64 source edition, modified by HHPort, 15–18 December 2026.
See [changes](CHANGES.md) for modified files and dates. The web build and Emscripten mentioned in the original notice below are upstream context. This native edition uses Android, OpenGL ES and OpenAL Soft. It includes no game assets or original desktop application icon. The Q3E input layout inspired the Android controls.

[Component credits](licenses/CREDITS.txt) · [License terms](LICENSE.md) · [Build and relink](BUILD.md)

# Notice

Open Commando is a **modified version** of the game source code that
Electronic Arts Inc. released under the GNU General Public License v3 with
additional terms (see [LICENSE.md](LICENSE.md), which applies to this whole
repository, including all modifications).

- **Origin:** EA's source release (github.com/electronicarts/CnC_Renegade),
  then the "Rebel" project by Azamat H. Hackimov and contributors
  (github.com/winterheart/CnC_Rebel), then this project.
- **Modifications** (2026, Netanel Gilad):
  - a portable platform layer (Win32, Direct3D 9, Miles, DirectInput and
    Bink replacements on POSIX, WebGL 2, OpenAL and HTML video);
  - an Emscripten/WebAssembly build that runs in the browser;
  - engine fixes found along the way.
  - The git history records each change and its date.
- **Further modifications** (December 2026, HHPort CCR, an Android ARM64
  port with AI assistance; commits by "HHPort"):
  - a native Android host (NativeActivity, EGL, OpenGL ES 3) and an
    Android ARM64 shared-library build with OpenAL Soft;
  - 64-bit (LP64) fixes: pointer-sized handles and user data, 32-bit
    on-disk pointer IDs in chunk files, 32-bit Win32 types;
  - the git history records each change and its date.
- **Not affiliated:** this project is not affiliated with, endorsed by or
  associated with Electronic Arts Inc. or its affiliates. It is not the
  original program and must not be presented as such.
- **Trademarks:** "Command & Conquer", "C&C", "Renegade" and related names
  and logos are trademarks of Electronic Arts Inc. They are used here only
  to describe compatibility. No trademark rights are granted.
- **No game assets:** this repository contains no game data (models,
  textures, maps, audio, music, movies, fonts or text from the game).
  Playing requires your own legally obtained copy of the original game.
- **Third-party code:** crunch (public domain), minimp3 (CC0), stb (MIT /
  public domain), see `Code/third_party`. Builds include the Emscripten
  runtime (MIT/NCSA).
- **No warranty:** see the disclaimer in LICENSE.md.
