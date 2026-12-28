# AI Čeština pro GTA 6

![AI Čeština, neoficiální český překlad textů pro GTA 6](images/banner.png)

*Unofficial Czech translation of the GTA 6 texts for PC, made with AI. [English summary](#english)*

Neoficiální český překlad textů ve hře GTA 6: nabídky, titulky, dialogy, zprávy i nápisy. Dabing zůstává anglický. Překlad vytvořila umělá inteligence a ladí se podle ostatních jazykových verzí hry. Není to dílo Rockstar Games ani Take-Two a nejsou s ním nijak spojeni.

> **Kvalita není všude stejná.** Část textů přeložily slabší modely a zatím neprošla podrobnou kontrolou. Můžeš v nich narazit na špatný rod, doslovný překlad nebo jiný význam. Texty se postupně procházejí a [opravit je můžeš i ty](CONTRIBUTING.md).

## Instalace

Ve hře nastav jako jazyk textů **angličtinu**. Některé texty se podle ní rozlišují.

### Přes ViceLauncher

1. Zavři hru a stáhni si ZIP z posledního vydání (**Releases**). Nerozbaluj ho.
2. V záložce **Mods** přidej mod ze souboru a vyber stažený ZIP.
3. Zkontroluj, že je mod zapnutý, a spusť hru.

### Ručně

1. Zavři hru a stáhni si ZIP z posledního vydání (**Releases**).
2. Zkopíruj `cs_hook.dll` a `cs_ui.bin` do složky, odkud se do hry načítají DLL moduly (obvykle `mods`). Oba soubory musí být vedle sebe.
3. Spusť hru.

Když `cs_ui.bin` chybí, modul z vydání si ho při spuštění hry jednou stáhne z téhle stránky na GitHubu, zkontroluje a proužek pak řekne, že máš hru restartovat.

Odinstalace: smaž oba soubory. Soubory hry se nijak nemění. Linuxový port PengVIn windowsové moduly nenačítá, tam překlad nefunguje.

Pokud máš jiný modul, který mění texty, odstraň ho. Oba najednou fungovat nebudou.

Po spuštění se na 20 sekund ukáže proužek s verzí, počtem textů a adresou téhle stránky.

## Aktualizace

Ručně: přepiš oba soubory novými.

Pokud máš mod z ViceLauncheru, aktualizuj ho tam a zbytek téhle kapitoly přeskoč.

Modul umí nové texty najít a stáhnout i sám. Samo od sebe je to vypnuté. Zapneš to souborem `cs_hook.ini` vedle `cs_hook.dll`:

```ini
; Nastavení modulu AI Čeština
[update]
check=1
hotkey=Ctrl+Alt+U
```

- `check=1`: při každém spuštění zjistí, jestli nevyšla nová verze. `check=0` vypne síť úplně, i stažení chybějících textů.
- `hotkey`: zkratka pro aktualizaci. Musí v ní být Ctrl nebo Alt, k tomu písmeno, číslice nebo F1 až F24.
- `url`: jiná adresa, odkud se texty stahují. Vydaný modul má tu správnou v sobě, ve vlastním sestavení je prázdná a bez ní se k síti vůbec nepřipojí.

Když vyšla novější verze, proužek ji na minutu nabídne:

- **Aktualizovat** nebo zkratka texty stáhne a zkontroluje. Začnou platit po restartu hry.
- **×** nabídku zavře. Zavře se i sama a při dalším spuštění se ukáže znovu.

Když hra schová kurzor, tlačítko nereaguje na myš a funguje jen zkratka. Mění se jen soubor s texty, samotný modul nikdy. Předchozí texty zůstanou vedle jako `cs_ui.bin.bak`, vrátíš je přejmenováním na `cs_ui.bin`. Když se něco nepovede, zůstanou původní texty.

Nabídka se ukáže jen u vydaných verzí (například `1.2.3`), ne u vlastního sestavení.

## Když to nefunguje

Modul umí zapisovat log, ale jen když o něj požádáš. Vedle `cs_hook.dll` vytvoř prázdný soubor `cs_log.txt` a spusť hru znovu. Pak tam vznikne `cs_hook.log`:

| V logu je | Co to znamená |
|---|---|
| `hooks: 1 ok, 2 ok` | Modul se ve hře zapojil správně. |
| `the game code was not found` | Jiná verze hry. Je potřeba novější vydání překladu. |
| `CONFLICT: ...` | Stejné místo ve hře mění i jiný modul. Log uvádí který, nech jen jeden. |
| `built without game data` | Zkušební sestavení, které do hry nezasahuje. Stáhni si vydání z **Releases**. |
| `no usable cs_ui.bin` | Chybí soubor s texty, nebo je v jiné složce. |
| `update: ...` | Průběh aktualizace textů, u chyby i důvod. |

Až log nebudeš potřebovat, `cs_log.txt` smaž.

## Oprava překladu

Našel jsi chybu? Najdi větu na GitHubu a oprav ji přímo v prohlížeči, postup je v [CONTRIBUTING.md](CONTRIBUTING.md). Nebo založ Issue a napiš větu, jak je ve hře, a kdo ji říká.

## Pro vývojáře

- `texts/`: české texty, jeden soubor na tabulku hry. Anglické texty tu nejsou.
- `src/cs_hook.cpp`: celý modul kromě údajů o konkrétní verzi hry (`game_sites.h`), které tu nejsou. Nahrazuje texty podle jejich hashe. Na síť jde jen ve dvou případech: když chybí `cs_ui.bin`, a se zapnutým `check=1`. Pak si jednou za spuštění stáhne `cs_ui.version` a po potvrzení `cs_ui.bin`. O hráči, počítači ani hře nic neposílá, server vidí jen běžné údaje o spojení (IP adresu) a název `ai-cestina`. Zapisuje jen při aktualizaci soubor s texty a log, pokud ho zapne `cs_log.txt`.
- `src/game_sites.example.h`: prázdná náhrada těchto údajů. Modul se s ní sestaví, ale ve hře nic nezmění.
- `build.bat`: zkontroluje texty a sestaví `build/cs_hook.dll` a `build/cs_ui.bin`. Potřebuje Python a Visual Studio C++ tools. Proměnná `UPDATE_URL` nastaví výchozí adresu textů, jinak je prázdná.
- Každý push a pull request se na GitHubu zkontroluje a sestaví, hotový ZIP je u běhu v **Actions** (z cizího forku jen s texty, bez DLL). Tag `v1.2.3` navíc vydá verzi i s `cs_ui.version`, podle kterého modul pozná nové texty (verze, velikost a SHA-256).

## English

Unofficial Czech translation of the GTA 6 texts for PC: menus, subtitles, dialogue, messages and signs. The voices stay English. Not affiliated with Rockstar Games or Take-Two.

- The translation is made with AI and corrected against the other language versions of the game. Part of it comes from weaker models and has not been checked in detail yet.
- Install: put `cs_hook.dll` and `cs_ui.bin` from the ZIP side by side in the folder your port loads DLL mods from, or add the ZIP in ViceLauncher. Keep the game's text language set to **English**.
- Remove: delete the two files. No game file is changed, and this repository contains none.
- Unknown game version: the module changes nothing.
- Network: if `cs_ui.bin` is missing, a released module downloads it once from this repository. Looking for newer texts is off unless you set `check=1` in `cs_hook.ini`; `check=0` turns the network off completely.
- The source of the module is in `src/`. Only the data describing the game version (`game_sites.h`) is not public; without it the module builds but changes nothing.
