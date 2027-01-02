# AI Čeština pro GTA 6

![AI Čeština, neoficiální český překlad textů pro GTA 6](images/banner.png)

*Unofficial Czech translation of the GTA 6 texts for PC, made with AI. [English summary](#english)*

Neoficiální český překlad textů ve hře GTA 6: nabídky, titulky, dialogy, zprávy i nápisy. Dabing zůstává anglický. Překlad vytvořila umělá inteligence a ladí se podle ostatních jazykových verzí hry. Není to dílo Rockstar Games ani Take-Two a nejsou s ním nijak spojeni.

**Přeloženo je 100 % textů**, přes 558 tisíc. V angličtině zůstává jen to, co se nepřekládá: názvy ulic, značky, jména a kódy.

> **Kvalita není všude stejná.** Texty nepřekládal jeden model. Část je od slabších a zatím neprošla podrobnou kontrolou, takže v ní můžeš narazit na špatný rod, doslovný překlad nebo jiný význam. Texty se postupně procházejí ([kdo co přeložil](#kdo-co-přeložil)) a [opravit je můžeš i ty](CONTRIBUTING.md).

## Stažení

**[Stáhni si instalátor z posledního vydání](https://github.com/ai-cestina/gta6-ai-cestina/releases/latest)** (soubor `gta6-ai-cestina-setup-v….exe`), zavři hru, spusť ho, zaškrtni svůj port a klikni na **Nainstalovat**. Ve hře nech jazyk textů **angličtinu**, čeština se ukáže místo ní.

Ostatní způsoby (ViceLauncher, AmericasLauncher, ručně ze ZIPu) jsou hned níž.

## Instalace

Ve hře nastav jako jazyk textů **angličtinu**. Některé texty se podle ní rozlišují.

### Instalátorem

1. Zavři hru a z [posledního vydání](https://github.com/ai-cestina/gta6-ai-cestina/releases/latest) stáhni `gta6-ai-cestina-setup-v….exe`.
2. Spusť ho, zaškrtni porty, do kterých chceš češtinu dát, a klikni na **Nainstalovat**.

Porty najde sám: nejdřív podle nastavení launcherů (Vodka, Tequila, AmericasLauncher, ViceLauncher), pak prohledá disky. Když tvůj port chybí, přidej jeho složku ručně. Stejným programem češtinu i aktualizuješ nebo odebereš. Nepotřebuje práva správce, nic nestahuje a nemění soubory hry.

Instalátor není digitálně podepsaný, takže Windows může před spuštěním varovat. Stahuj ho jen odsud. Jeho kontrolní součet najdeš u vydání v `SHA256SUMS.txt`.

### Přes ViceLauncher

1. Zavři hru a v záložce **Mods** vyhledej `čeština`.
2. Mod nainstaluj, zkontroluj, že je zapnutý, a spusť hru.

Když ho v seznamu nevidíš, stáhni si ZIP z [posledního vydání](https://github.com/ai-cestina/gta6-ai-cestina/releases/latest), nerozbaluj ho a přidej ho v záložce **Mods** jako mod ze souboru.

### Přes AmericasLauncher

1. Zavři hru a na stránce **Mods** otevři **Browse Portwatch mods**.
2. Vyhledej `čeština`, vyber svůj port, klikni na **Review install**. Ze souborů vyber `cs_hook.dll` (ZIP tenhle launcher nepřijme) a potvrď tlačítkem **Install**.
3. Spusť hru. Modul si texty stáhne sám a začne je hned používat. Co zůstane anglicky, se přeloží po restartu hry.

Když mod nevidíš, vypni filtr **Only reported working**. Nový mod se v něm ukáže, až ho dost hráčů označí jako funkční. Launcher stahuj jen z [jeho GitHubu](https://github.com/isaac-btw/AmericasLauncher), jeho autoři varují před falešnou stránkou.

### CNF 2.0

CNF 2.0 samo žádné mody nenačítá, potřebuje k tomu [cnf-loader](https://github.com/scarlettdoppler/cnf-loader). Je to cizí program, návod a podporu najdeš u jeho autora.

1. Zavři CNF a nainstaluj cnf-loader podle jeho návodu.
2. Spusť [náš instalátor](#instalátorem). Od verze 1.1.1 CNF najde sám a dá soubory do správné složky. Když je u CNF napsáno „chybí cnf-loader“, vrať se ke kroku 1.
3. Spusť hru.

Ručně patří `cs_hook.dll` a `cs_ui.bin` vedle sebe do `bin\mods`, tedy do složky `mods` vedle `cnf.exe`. Složka `mods` o úroveň výš, vedle `bin`, nefunguje. Potřebuješ modul 1.1.1 nebo novější, se starším v CNF zamrzne obraz. Vyzkoušeno s cnf-loaderem 0.3.7.

### Ručně

1. Zavři hru a stáhni si ZIP z [posledního vydání](https://github.com/ai-cestina/gta6-ai-cestina/releases/latest).
2. Zkopíruj `cs_hook.dll` a `cs_ui.bin` do složky, odkud se do hry načítají DLL moduly (obvykle `mods`). Oba soubory musí být vedle sebe.
3. Spusť hru.

Když `cs_ui.bin` chybí, modul z vydání si ho při spuštění hry jednou stáhne z téhle stránky na GitHubu, zkontroluje a začne hned používat. Co si hra načetla už předtím, zůstane anglicky do restartu.

Odinstalace: použij instalátor, nebo smaž oba soubory. Soubory hry se nijak nemění. Linuxový port PengVIn windowsové moduly nenačítá, tam překlad nefunguje.

Pokud máš jiný modul, který mění texty, odstraň ho. Oba najednou fungovat nebudou.

Po spuštění se na 20 sekund ukáže proužek s verzí, počtem textů a adresou téhle stránky. Když je vidět kurzor, dá se na adresu kliknout a stránka se otevře v prohlížeči.

## Jak překlad vzniká

Základ je anglický originál. Samotná angličtina ale často neřekne, kdo mluví, ke komu a co přesně myslí, proto se porovnává s dalšími jazykovými verzemi hry:

- **polština**: hlavně význam a tón, protože má k češtině blízko,
- **ruština, španělština, francouzština, italština a portugalština**: rod mluvčího a oslovené osoby a sporné významy.

Texty procházejí umělou inteligencí po celých tabulkách a rozhovorech, řádek po řádku, aby seděly i souvislosti mezi větami. K tomu se čtou texty zaznamenané přímo při hraní, v pořadí, v jakém ve hře zazní. Drží se přitom [pravidel stylu](CONTRIBUTING.md) a [slovníčku](SLOVNICEK.md), například:

- lidé na ulici mluví obecnou češtinou, úřady a personál spisovně a vykají,
- věty, které můžou zaznít k Jasonovi i Lucii, jsou bez rodu,
- jména, místa a pojmy se překládají a skloňují všude stejně,
- nadávky a drsný tón zůstávají jako v originálu.

Nakonec se automaticky kontrolují značky pro tlačítka, barvy a časování. Zbytek textů přijde na řadu postupně.

### Kdo co přeložil

<!-- stats -->
Stav k 2. 1. 2027, celkem 558 637 textů. Každý je započítaný jednou, podle toho, odkud je jeho dnešní znění:

| Čí je dnešní znění | Jak vzniklo | Textů | Podíl |
|---|---|---:|---:|
| Claude Opus 5.5 a 5.6 | čtení celé tabulky v souvislostech, srovnání s angličtinou a polštinou, u sporných vět i s ruštinou, španělštinou a francouzštinou | 104 458 | 18,7 % |
| Claude Opus 5.6 | čtení celých rozhovorů, úkolů, zpráv, nabídek a pouličních hlášek řádek po řádku, kde to jde, v pořadí, v jakém ve hře zazní, u sporných vět podle dalších jazyků | 179 526 | 32,1 % |
| Claude Opus 5.6 | pouliční hlášky složené skriptem z vět, které už byly přeložené a schválené, zkontrolované jen namátkou | 32 996 | 5,9 % |
| Claude Opus 5.5 a 5.6 | oprava jednotlivých vět, které našla kontrola menším modelem, pravopisem, čtením textů zaznamenaných ve hře nebo hledáním podobných chyb | 51 608 | 9,2 % |
| Claude Opus 5.5 a 5.6 | hromadné pravidlo, hlavně rod u Lucie a jednotná jména | 14 208 | 2,5 % |
| Claude Opus 5.5 a 5.6 | nový překlad textů, které v prvním překladu chyběly | 1 663 | 0,3 % |
| Qwen 4 (35B, místní) | návrh opravy po jednotlivých větách podle angličtiny, polštiny a ruštiny, schválený Claudem | 8 451 | 1,5 % |
| první překlad (model neznámý) | přečtený v souvislostech a ponechaný beze změny | 39 701 | 7,1 % |
| první překlad (model neznámý) | zatím nepřečtený v souvislostech, tady je chyb nejvíc | 126 026 | 22,6 % |

V souvislostech je zatím přečteno 343 z 1 227 tabulek, tedy 140 970 textů (25 %). Mimo ně je po celých rozhovorech přečteno dalších 151 479 textů (27 %).
<!-- /stats -->

## Aktualizace

Spusť nový instalátor, nebo přepiš oba soubory novými.

**Tlačítko ve hře aktualizuje jen texty.** Pro nový `cs_hook.dll` použij instalátor, ZIP nebo svůj launcher. Vyplatí se to hlavně ve dvou případech:

- **CNF 2.0** potřebuje modul 1.1.1 nebo novější. Se starším v něm zamrzne obraz.
- **Darner** potřebuje modul 1.1.0 nebo novější. Se starším v jeho nabídce pauzy chybí vlastní položky (třeba achievementy).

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

- **Aktualizovat** nebo zkratka texty stáhne, zkontroluje a od verze 1.0.3 je začne hned používat. Co si hra načetla už předtím, zůstane ve starém znění, proto proužek zoranžoví a doporučí restart hry. Modul verze 1.0.2 a starší nové texty použije až po restartu.
- **×** nabídku zavře. Zavře se i sama a při dalším spuštění se ukáže znovu.

Když hra schová kurzor, tlačítko nereaguje na myš a funguje jen zkratka. Mění se jen soubor s texty, samotný modul nikdy. Předchozí texty zůstanou vedle jako `cs_ui.bin.bak`, vrátíš je přejmenováním na `cs_ui.bin`. Když se něco nepovede, zůstanou původní texty.

Nabídka se ukáže jen u vydaných verzí (například `1.2.3`), ne u vlastního sestavení.

## Když to nefunguje

Modul umí zapisovat log, ale jen když o něj požádáš. Do souboru `cs_hook.ini` vedle `cs_hook.dll` (když tam není, vytvoř ho) přidej tohle a spusť hru znovu:

```ini
[debug]
log=1
```

Pak tam vznikne `cs_hook.log`. Modul verze 1.0.2 a starší místo toho potřebuje vedle sebe prázdný soubor `cs_log.txt`.

| V logu je | Co to znamená |
|---|---|
| `hooks: 1 ok, 2 ok` | Modul se ve hře zapojil správně. |
| `hooks: 1 later, 2 ok` | Totéž v Darneru: první část se zapojí, až se hra rozběhne. Pak v logu přibude `hook 1 ok`. |
| `the game code was not found` | Jiná verze hry. Je potřeba novější vydání překladu. |
| `CONFLICT: ...` | Stejné místo ve hře mění i jiný modul. Log uvádí který, nech jen jeden. |
| `built without game data` | Zkušební sestavení, které do hry nezasahuje. Stáhni si vydání z **Releases**. |
| `no usable cs_ui.bin` | Chybí soubor s texty, nebo je v jiné složce. |
| `update: ...` | Průběh aktualizace textů, u chyby i důvod. |

Až log nebudeš potřebovat, nastav `log=0`.

## Oprava překladu

Našel jsi chybu? Najdi větu na GitHubu a oprav ji přímo v prohlížeči, postup je v [CONTRIBUTING.md](CONTRIBUTING.md). Nebo založ Issue a napiš větu, jak je ve hře, a kdo ji říká.

Od verze 1.0.2 umí modul před každým textem ukázat jeho kód, třeba `[0B7C21D4] Jejda, nechtěla jsem rušit.` Podle něj řádek najdeš hned. Do souboru `cs_hook.ini` vedle `cs_hook.dll` přidej tohle a spusť hru znovu:

```ini
[debug]
hash=1
```

Čísla a texty bez písmen kód nemají. Delší texty se kvůli kódu nemusí vejít, takže po hledání chyb nastav `hash=0`.

Když do stejné části přidáš `logtexts=1`, modul zapíše texty v pořadí, v jakém si o ně hra řekla. Hodí se to, když chceš vidět celý rozhovor za sebou. Vedle `cs_hook.dll` vznikne při každém spuštění nový soubor `cs_texts_….log` s časem, kódem a textem. Text, který je pořád na obrazovce, je v něm jen jednou. Pomlčka před textem znamená, že v překladu není. Ve verzi 1.0.2 se tohle nastavení jmenovalo `log=1`.

Od verze 1.1.0 ukáže `changed=1` ve stejné části hvězdičku před každým textem, který je nový nebo se změnil od předchozího vydání, třeba `*Můžeš řídit?`. Jde to zapnout i spolu s `hash=1`, pak je vidět `*[0B7C21D4] …`. Se zapnutým `logtexts=1` je hvězdička i v záznamu.

## Pro vývojáře

- `texts/`: české texty, jeden soubor na tabulku hry. Anglické texty tu nejsou.
- `src/cs_hook.cpp`: celý modul kromě údajů o konkrétní verzi hry (`game_sites.h`), které tu nejsou. Nahrazuje texty podle jejich hashe. Jednou za spuštění si stáhne `cs_ui.version` a po potvrzení (nebo když texty chybí) `cs_ui.bin`. S `check=0` na síť nejde vůbec. Po kliknutí na adresu v proužku otevře tuhle stránku v prohlížeči. O hráči, počítači ani hře nic neposílá, server vidí jen běžné údaje o spojení (IP adresu) a název `ai-cestina`. Zapisuje jen při aktualizaci soubor s texty, log, pokud ho zapne `log=1`, a seznam textů, pokud ho zapne `logtexts=1`. `collisions=1` ve stejné části `[debug]` ověří ve hře texty, které sdílejí stejný hash, a výsledek zapíše do `cs_hook.log` (zapne ho samo).
- `src/game_sites.example.h`: prázdná náhrada těchto údajů. Modul se s ní sestaví, ale ve hře nic nezmění.
- `src/setup.cpp`: instalátor. Oba soubory má v sobě a jen je zkopíruje do složky s mody.
- `build.bat`: zkontroluje texty a sestaví `build/cs_hook.dll`, `build/cs_ui.bin` a `build/setup.exe`. Potřebuje Python a Visual Studio C++ tools. Proměnná `UPDATE_URL` nastaví výchozí adresu textů, jinak je prázdná.
- Každý push a pull request se na GitHubu zkontroluje a sestaví, hotový ZIP je u běhu v **Actions** (z cizího forku jen s texty, bez DLL). Tag `v1.2.3` navíc vydá verzi i s `cs_ui.version`, podle kterého modul pozná nové texty (verze, velikost a SHA-256).

## English

Unofficial Czech translation of the GTA 6 texts for PC: menus, subtitles, dialogue, messages and signs. The voices stay English. Not affiliated with Rockstar Games or Take-Two.

**All of the texts are translated**, over 558,000; only street names, brands, names and codes stay English. They were not all made by the same model, so the quality varies.

- The translation is made with AI and corrected against the other language versions of the game. Part of it comes from weaker models and has not been checked in detail yet.
- How it is made: the English original is compared with the Polish, Russian, Spanish, French, Italian and Portuguese versions of the game to get the meaning, tone and gender right, following fixed style rules and a glossary. Texts recorded while playing are also read in the order they appear in the game. A little over half of the texts have been read in context so far; about seven in ten have been changed in some way since the first translation. The table under "Kdo co přeložil" counts the texts by model and method.
- Install: run `gta6-ai-cestina-setup-v….exe` from the [latest release](https://github.com/ai-cestina/gta6-ai-cestina/releases/latest) and tick your ports. It is not signed, so Windows may warn you. Or put `cs_hook.dll` and `cs_ui.bin` from the ZIP side by side in the folder your port loads DLL mods from, or add the ZIP in ViceLauncher. In AmericasLauncher, open **Mods**, then **Browse Portwatch mods**, search for `czech` and choose the file `cs_hook.dll`; it downloads the texts itself. Keep the game's text language set to **English**.
- Found a mistake? Put `hash=1` under `[debug]` in `cs_hook.ini` (since 1.0.2) and the game shows a code before every text; search this repository for it. `logtexts=1` writes the texts to a file in the order the game asks for them (in 1.0.2 it was called `log=1`). `changed=1` (since 1.1.0) puts a star before every text that is new or changed since the previous release.
- Something does not work? Put `log=1` under `[debug]` in `cs_hook.ini` and the module writes `cs_hook.log` next to itself (1.0.2 and older: an empty file `cs_log.txt` instead).
- Remove: use the installer, or delete the two files. No game file is changed, and this repository contains none.
- Playing through CNF 2.0? It loads no mods by itself. Install [cnf-loader](https://github.com/scarlettdoppler/cnf-loader) (a third-party program) and then run our installer, which finds CNF since 1.1.1. By hand, put `cs_hook.dll` and `cs_ui.bin` into `bin\mods`, next to `cnf.exe`. Use the module from 1.1.1 or newer, older ones freeze the picture there.
- Playing through Darner? Use the module from 1.1.0 or newer. Older ones made Darner's own items in the pause menu disappear. The button in the game updates only the texts, so install the new `cs_hook.dll` with the installer, the ZIP or your launcher.
- Unknown game version: the module changes nothing.
- Network: if `cs_ui.bin` is missing, a released module downloads it once from this repository and starts using it right away. It also looks for newer texts once per game start, but installs them only after you click the button or press the hotkey. Since 1.0.3 the new texts are used right away, though a restart is still recommended. `check=0` in `cs_hook.ini` turns the network off completely.
- The source of the module is in `src/`. Only the data describing the game version (`game_sites.h`) is not public; without it the module builds but changes nothing.
