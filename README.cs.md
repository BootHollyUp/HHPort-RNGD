# HHPort RNGD · Command & Conquer: Renegade pro Android

[English](README.md) · [Vydání](https://github.com/BootHollyUp/HHPort-RNGD/releases) · [Nahlásit chybu](https://github.com/BootHollyUp/HHPort-RNGD/issues/new/choose)

### Veřejná beta — pomozte nám vyladit HHPort RNGD

Děkujeme, že zkoušíte HHPort RNGD! Jde o veřejnou betaverzi. Můžete narazit na pády aplikace, chyby v grafice nebo potíže s ovládáním.

Budeme rádi, když nám pomůžete port otestovat na svém zařízení. Pokud něco nefunguje, napište nám prosím do GitHub Issues, co se stalo, co jste očekávali a jak můžeme chybu zopakovat. Přidejte model zařízení, verzi Androidu a verzi HHPort RNGD. Pomůže nám i krátké hlášení.

Nepřikládejte prosím herní soubory ani osobní údaje. Děkujeme, že nám pomáháte HHPort RNGD vyladit pro všechny hráče!

— Tým HollyHopCore

HHPort RNGD je neoficiální nativní port enginu hry **Command & Conquer: Renegade** pro Android. Potřebujete vlastní legálně získanou PC hru. Herní data nejsou součástí balíčku.

**Hra fungovala na Samsungu Galaxy S26 s Androidem 17. Doporučujeme gamepad. Náš tým úspěšně vyzkoušel ovladač GXTrust. Jiné modely se mohou chovat odlišně.**

## Instalace a spuštění

1. Požadavky sestavení jsou Android 8 nebo novější, ARM64 a OpenGL ES 3.0. Vedle přenesené složky nechte alespoň 1 GB volného místa pro import.
2. Z [vydání](https://github.com/BootHollyUp/HHPort-RNGD/releases) stáhněte APK a soubor SHA-256. Porovnejte kontrolní součet. Otevřete APK, případně povolte instalaci z daného zdroje, nainstalujte a oprávnění zase vypněte.
3. Ve Steamu na PC otevřete místní soubory hry. Do telefonu zkopírujte do vlastní složky, například Download/RNGD, soubory **54251___.TTF**, **ARI_____.TTF** a podsložku **Data**. Zachovejte strukturu. Složku Movies můžete vynechat. Aplikace ověřuje 23 souborů ze Steamu 1.037. Při neshodě ověřte instalaci ve Steamu a zopakujte kopírování.
4. V HHPort RNGD můžete přepnout na **Češtinu**. Klepněte na **Vybrat složku hry**, zvolte složku přímo nad Data a povolte přístup. Jazyk knihovny a nápovědy nemění původní herní data.
5. Po ověření vyberte **Hrát → Single Player → Campaign** a obtížnost. K procvičení slouží Tutorial.

## Ovládání a pozice

Vlevo se pohybujete, vpravo se rozhlížíte. Zaměřovač střílí, USE slouží k interakci a ESC k pauze. V menu klepejte přímo na položky.

### Ovládání gamepadem

| Ovladač | Akce ve hře |
| --- | --- |
| Levá páčka | Pohyb |
| Pravá páčka | Rozhlížení. Čím víc páčku vychýlíte, tím rychleji se otáčíte. |
| RT | Střelba |
| LT | Alternativní střelba |
| A | Skok |
| B | Přikrčení |
| X | Přebití |
| Y | Použití předmětu nebo interakce |
| LB | Předchozí zbraň |
| RB | Další zbraň |
| D-pad ↑ / ↓ (držet) | Přiblížit / oddálit při míření přes puškohled |
| D-pad ← | Mapa |
| D-pad → nebo Select | EVA s cíli mise |
| Start | Nabídka pauzy (Esc) |
| Podržení stisknuté levé páčky (L3) | Chůze |
| Stisk pravé páčky (R3) | Přepnutí pohledu mezi první a třetí osobou |

### Ukládání a načítání pozic

Přes ESC → Save Game pojmenujte pozici. Otevřete ji přes Load Game. Střídejte více pozic. Aktualizaci instalujte přes předchozí betu. Opakovaný import zachová pozice. Export záloh zatím chybí. **Vymazání dat nebo odinstalace v Nastavení → Aplikace smaže soukromé pozice a importovaná data.** Ponechte si originály na PC.

## Testy a omezení

Autor potvrdil hratelnost a funkčnost ovladače. Na S26 proběhl import, menu a začátek M01. Při vývoji jsme ověřili pohyb, míření, střelbu a uložení i načtení. Ve vývojové verzi na S26 proběhly tři přechody mezi misemi za sebou. Vítězství jsme vyvolali testovacím příkazem. Celou kampaň ještě testujeme. Hlášení oceníme zejména u textur vody v M03, přechodů misí, pádů a ovladačů. Videa Bink a multiplayer nejsou podporovány. Aplikace nevyžaduje síť a sama neodesílá logy.

## Poděkování

Děkujeme netanelgiladovi a přispěvatelům Open Commando za port enginu do prohlížeče, který usnadnil přenos na další platformy.
https://github.com/netanelgilad/open-commando

Děkujeme winterheartovi a přispěvatelům projektu Rebel za modernizaci původního kódu a sestavovacího systému, na kterém staví Open Commando.
https://github.com/winterheart/CnC_Rebel

Děkujeme Westwood Studios za hru, Electronic Arts za zveřejnění zdrojového kódu a všem testerům za hlášení chyb.

Ovládání vychází z rozložení Q3E od glKarina a přispěvatelů. [Další autoři](licenses/CREDITS.txt).

## Vývoj s pomocí AI

Autor řídil vývoj a zkoušel hratelnost. Claude Code a Codex pomáhaly s portováním, laděním, testy a dokumentací.

## Licence a sestavení

[GPLv3 s dodatky EA](LICENSE.md) · [Oznámení](NOTICE.md) · [Licence komponent](licenses) · [Změny](CHANGES.md) · [Sestavení ze zdrojů](BUILD.md). Bez záruky.

### Právní upozornění

HHPort RNGD je nezávislý, neoficiální komunitní port herního enginu pro Android kompatibilní se hrou Command & Conquer: Renegade.

Projekt není nijak spojen se společností Electronic Arts Inc. ani s jejími přidruženými společnostmi. Žádná z těchto společností jej neschválila, nesponzoruje ani nepodporuje.

Veškeré ochranné známky a autorská práva náleží příslušným vlastníkům.

Součástí projektu nejsou žádná původní herní data ani je nešíříme. Uživatelé musí dodat vlastní legálně získanou kopii původní hry.

Projekt vychází z upraveného otevřeného zdrojového kódu enginu vydaného pod licencí GNU GPL v3 včetně příslušných dodatečných podmínek společnosti Electronic Arts.

[Anglický originál](README.md#legal-disclaimer)
