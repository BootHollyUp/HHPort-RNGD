# Build and relink · Sestavení

Windows x64, PowerShell 7, Git, JDK 17, Android SDK Platform android-37.0, Build Tools 37.0.0, NDK 28.2.13676358, CMake 3.22.1 and Ninja. Set ANDROID_SDK_ROOT and JAVA_HOME. Extract the tagged source to a short path. No game data or external submodules are needed.

Run from the root. The default local build generates a local signing key under build and uses a separate package ID. Edit openal-soft or the LZO sources in upstream/open-commando/Code/WWLib before repeating the build to relink with your modifications. Keep the same key for local updates.

    ./tools/build-engine.ps1 -OpenAlSource ./openal-soft -Jobs 4
    adb install -r build/HHPort-RNGD-local.apk

For a personal build using the beta ID, pass -Beta -KeyStore with your own PKCS12 path and set HH_RNGD_PASS in the current process to its password. Use a separate device or profile without a conflicting signature. Never uninstall a build with saves you need. The publisher's private key is not required for rebuilding.

## Česky

Ve Windows použijte výše uvedené nástroje, nastavte ANDROID_SDK_ROOT a JAVA_HOME a rozbalte zdroje do krátké cesty. Spusťte oba příkazy z kořene. Pro vlastní úpravy změňte openal-soft nebo soubory LZO ve WWLib a opakujte sestavení. Místní varianta vytvoří vlastní klíč ve složce build. Pro aktualizace jej zachovejte. Pro vlastní sestavení s ID bety použijte přepínače -Beta a -KeyStore s cestou k vlastnímu PKCS12 a proměnnou HH_RNGD_PASS s heslem. Jiný podpis neumožňuje přepsat původní aplikaci. Použijte samostatné zařízení.

## Sources and terms

Android engine adapted from Open Commando 451983254bc11fce5149ccff9c4ec7dea153e74c. See CHANGES.md. OpenAL Soft 1.23.1 is included in source form from the idTech4A++ tree c53202afa3f41b944aa31fb294a5b57267070502. OpenAL Soft and the embedded LZO routines retain their GNU Library GPL v2 or later terms. You may modify and relink these libraries and debug those modifications. See licenses/OpenAL/COPYING and licenses/LZO. The Android app uses no web runtime. Keep LICENSE.md, NOTICE.md and licenses with distributions.
