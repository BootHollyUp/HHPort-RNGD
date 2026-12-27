# HHPort RNGD 0.1.0-beta.3-test

This is a private test build for mission controls. It installs alongside beta.2 as **HHPort RNGD Test**. Keep the original app installed. The test app needs a separate import of your own game files and has separate saves.

1. Leave **Compatibility controls** off. Start a mission, wait until you can move, then try the left stick, aiming, jumping and firing. Also try dragging the lower left of the touchscreen. Pause and resume with Start or Back.
2. If input fails, reopen the launcher and enable **Compatibility controls** before pressing Play. Repeat the test.
3. Hold the left stick forward. Read the three dots at the top from left to right. Green means active. The first indicates gameplay, the second a movement request and the third that the engine received movement. Grey dots in the menu are expected.
4. Please report your device, Android version, mission, whether each mode worked, and the dot colors while holding forward. No logs are sent automatically.

The cause on Retroid Pocket 6 and Galaxy A54 is unconfirmed. This build includes no USB gameplay commands. To rebuild with your own local signature, follow BUILD.md and add -InputTest to the build command.

## Česky

Testovací aplikace **HHPort RNGD Test** se instaluje vedle beta.2. Původní aplikaci ponechte v telefonu. Test vyžaduje samostatný import vlastních herních dat a používá oddělené uložené pozice.

1. Nechte **Náhradní ovládání** vypnuté. V misi po skončení úvodní scény vyzkoušejte pohyb, míření, skok a střelbu. Zkuste i tažení vlevo dole na displeji. Otevřete a zavřete pauzu.
2. Při potížích znovu otevřete úvodní obrazovku aplikace, zapněte **Náhradní ovládání** a spusťte hru znovu.
3. Držte levou páčku dopředu. Tři tečky nahoře zleva označují herní režim, požadavek na pohyb a přijetí pohybu enginem. Zelená znamená aktivní stav. V menu jsou šedé tečky v pořádku.
4. K hlášení přidejte zařízení, verzi Androidu, misi, výsledek pro oba režimy a barvy teček při pohybu vpřed. Aplikace sama žádné záznamy neodesílá.
