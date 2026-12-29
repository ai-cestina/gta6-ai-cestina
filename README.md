# AI Čeština pro GTA 6

![AI Čeština, neoficiální český překlad textů pro GTA 6](images/banner.png)

*Unofficial Czech translation of the GTA 6 texts for PC, made with AI. [English summary](#english)*

Neoficiální český překlad textů ve hře GTA 6: nabídky, titulky, dialogy, zprávy i nápisy. Dabing zůstává anglický. Překlad vytvořila umělá inteligence a ladí se podle ostatních jazykových verzí hry. Není to dílo Rockstar Games ani Take-Two a nejsou s ním nijak spojeni.

> **Kvalita není všude stejná.** Část textů přeložily slabší modely a zatím neprošla podrobnou kontrolou. Můžeš v nich narazit na špatný rod, doslovný překlad nebo jiný význam. Texty se postupně procházejí a [opravit je můžeš i ty](CONTRIBUTING.md).

## Jak překlad vzniká

Základ je anglický originál. Samotná angličtina ale často neřekne, kdo mluví, ke komu a co přesně myslí, proto se porovnává s dalšími jazykovými verzemi hry:

- **polština**: hlavně význam a tón, protože má k češtině blízko,
- **ruština, španělština a francouzština**: rod mluvčího a oslovené osoby a sporné významy.

Texty procházejí umělou inteligencí po celých tabulkách, řádek po řádku, aby seděly i souvislosti mezi větami. Drží se přitom [pravidel stylu](CONTRIBUTING.md) a [slovníčku](SLOVNICEK.md), například:

- lidé na ulici mluví obecnou češtinou, úřady a personál spisovně a vykají,
- věty, které můžou zaznít k Jasonovi i Lucii, jsou bez rodu,
- jména, místa a pojmy se překládají a skloňují všude stejně,
- nadávky a drsný tón zůstávají jako v originálu.

Nakonec se automaticky kontrolují značky pro tlačítka, barvy a časování. Zatím je takhle přepsaná zhruba třetina textů, zbytek přijde na řadu postupně.

## Instalace

Ve hře nastav jako jazyk textů **angličtinu**. Některé texty se podle ní rozlišují.

### Instalátorem

1. Zavři hru a z posledního vydání (**Releases**) stáhni `gta6-ai-cestina-setup-v….exe`.
2. Spusť ho, zaškrtni porty, do kterých chceš češtinu dát, a klikni na **Nainstalovat**.

Porty najde sám: nejdřív podle nastavení launcherů (Vodka, Tequila, AmericasLauncher, ViceLauncher), pak prohledá disky. Když tvůj port chybí, přidej jeho složku ručně. Stejným programem češtinu i aktualizuješ nebo odebereš. Nepotřebuje práva správce, nic nestahuje a nemění soubory hry.

Instalátor není digitálně podepsaný, takže Windows může před spuštěním varovat. Stahuj ho jen odsud. Jeho kontrolní součet najdeš u vydání v `SHA256SUMS.txt`.

### Přes ViceLauncher

1. Zavři hru a v záložce **Mods** vyhledej `čeština`.
2. Mod nainstaluj, zkontroluj, že je zapnutý, a spusť hru.

Když ho v seznamu nevidíš, stáhni si ZIP z posledního vydání (**Releases**), nerozbaluj ho a přidej ho v záložce **Mods** jako mod ze souboru.

### Přes AmericasLauncher

1. Zavři hru a na stránce **Mods** otevři **Browse Portwatch mods**.
2. Vyhledej `čeština`, vyber svůj port, klikni na **Review install**. Ze souborů vyber `cs_hook.dll` (ZIP tenhle launcher nepřijme) a potvrď tlačítkem **Install**.
3. Spusť hru. Modul si texty stáhne sám a proužek pak řekne, že máš hru restartovat.

Když mod nevidíš, vypni filtr **Only reported working**. Nový mod se v něm ukáže, až ho dost hráčů označí jako funkční. Launcher stahuj jen z [jeho GitHubu](https://github.com/isaac-btw/AmericasLauncher), jeho autoři varují před falešnou stránkou.

### Ručně

1. Zavři hru a stáhni si ZIP z posledního vydání (**Releases**).
2. Zkopíruj `cs_hook.dll` a `cs_ui.bin` do složky, odkud se do hry načítají DLL moduly (obvykle `mods`). Oba soubory musí být vedle sebe.
3. Spusť hru.

Když `cs_ui.bin` chybí, modul z vydání si ho při spuštění hry jednou stáhne z téhle stránky na GitHubu, zkontroluje a proužek pak řekne, že máš hru restartovat.

Odinstalace: použij instalátor, nebo smaž oba soubory. Soubory hry se nijak nemění. Linuxový port PengVIn windowsové moduly nenačítá, tam překlad nefunguje.

Pokud máš jiný modul, který mění texty, odstraň ho. Oba najednou fungovat nebudou.

Po spuštění se na 20 sekund ukáže proužek s verzí, počtem textů a adresou téhle stránky. Když je vidět kurzor, dá se na adresu kliknout a stránka se otevře v prohlížeči.

## Aktualizace

Spusť nový instalátor, nebo přepiš oba soubory novými.

Pokud máš mod z ViceLauncheru, můžeš ho aktualizovat i tam.

Modul při každém spuštění hry sám zjistí, jestli nevyšly nové texty, a nabídne je. Bez tvého potvrzení nic nestáhne. Výjimka je chybějící `cs_ui.bin`, ten si stáhne sám.

Když chceš něco změnit, vytvoř vedle `cs_hook.dll` soubor `cs_hook.ini`:

```ini
; Nastavení modulu AI Čeština
[update]
check=1
hotkey=Ctrl+Alt+U
```

- `check`: `1` hledá nové texty (výchozí stav). `0` vypne síť úplně, i stažení chybějících textů.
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
- `src/cs_hook.cpp`: celý modul kromě údajů o konkrétní verzi hry (`game_sites.h`), které tu nejsou. Nahrazuje texty podle jejich hashe. Jednou za spuštění si stáhne `cs_ui.version` a po potvrzení (nebo když texty chybí) `cs_ui.bin`. S `check=0` na síť nejde vůbec. Po kliknutí na adresu v proužku otevře tuhle stránku v prohlížeči. O hráči, počítači ani hře nic neposílá, server vidí jen běžné údaje o spojení (IP adresu) a název `ai-cestina`. Zapisuje jen při aktualizaci soubor s texty a log, pokud ho zapne `cs_log.txt`.
- `src/game_sites.example.h`: prázdná náhrada těchto údajů. Modul se s ní sestaví, ale ve hře nic nezmění.
- `src/setup.cpp`: instalátor. Oba soubory má v sobě a jen je zkopíruje do složky s mody.
- `build.bat`: zkontroluje texty a sestaví `build/cs_hook.dll`, `build/cs_ui.bin` a `build/setup.exe`. Potřebuje Python a Visual Studio C++ tools. Proměnná `UPDATE_URL` nastaví výchozí adresu textů, jinak je prázdná.
- Každý push a pull request se na GitHubu zkontroluje a sestaví, hotový ZIP je u běhu v **Actions** (z cizího forku jen s texty, bez DLL). Tag `v1.2.3` navíc vydá verzi i s `cs_ui.version`, podle kterého modul pozná nové texty (verze, velikost a SHA-256).

## English

Unofficial Czech translation of the GTA 6 texts for PC: menus, subtitles, dialogue, messages and signs. The voices stay English. Not affiliated with Rockstar Games or Take-Two.

- The translation is made with AI and corrected against the other language versions of the game. Part of it comes from weaker models and has not been checked in detail yet.
- How it is made: the English original is compared with the Polish, Russian, Spanish and French versions of the game to get the meaning, tone and gender right, following fixed style rules and a glossary. About a third of the texts has been rewritten this way so far.
- Install: run `gta6-ai-cestina-setup-v….exe` from the latest release and tick your ports. It is not signed, so Windows may warn you. Or put `cs_hook.dll` and `cs_ui.bin` from the ZIP side by side in the folder your port loads DLL mods from, or add the ZIP in ViceLauncher. In AmericasLauncher, open **Mods**, then **Browse Portwatch mods**, search for `czech` and choose the file `cs_hook.dll`; it downloads the texts itself. Keep the game's text language set to **English**.
- Remove: use the installer, or delete the two files. No game file is changed, and this repository contains none.
- Unknown game version: the module changes nothing.
- Network: if `cs_ui.bin` is missing, a released module downloads it once from this repository. It also looks for newer texts once per game start, but installs them only after you click the button or press the hotkey. `check=0` in `cs_hook.ini` turns the network off completely.
- The source of the module is in `src/`. Only the data describing the game version (`game_sites.h`) is not public; without it the module builds but changes nothing.
