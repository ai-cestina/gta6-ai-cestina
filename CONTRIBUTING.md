# Jak opravit překlad

Stačí účet na GitHubu a prohlížeč.

1. Do hledání na GitHubu napiš kus české věty v uvozovkách, například `"Jejda, nechtěla jsem rušit"`. Hledej jen v tomto repozitáři. Ještě přesnější je hledat kód textu, ten ti ukáže hra s [`hash=1`](README.md#oprava-překladu).
2. Otevři nalezený soubor a klikni na tužku (**Edit this file**).
3. Oprav text a klikni na **Commit changes**, potom **Propose changes** a **Create pull request**.
4. Napiš, kde ve hře text je, kdo to říká a komu. Bez toho se špatně pozná rod i tykání.

Kontrola proběhne sama. Když něco nesedí, uvidíš to přímo u řádku. Oprava se dostane do hry s dalším vydáním.

## Co na řádku měnit

```
0B7C21D4	~sl:0:2.4~Jejda, nechtěla jsem rušit.
```

- Měň jen český text za tabulátorem. Kód na začátku nech být.
- Všechno mezi vlnovkami (`~sl:0:2.4~`) musí zůstat stejné a ve stejném pořadí. Jsou to značky pro časování, barvy a tlačítka.
- `~n~` je nový řádek, i jeho počet musí zůstat stejný.
- Řádky nepřidávej, nemaž a nepřesouvej.
- Pokud je stejná věta na víc místech, oprav ji všude, kde to dává smysl.
- Soubory neotvírej v Excelu, některé kódy si převede na čísla a poškodí je.

## Kde co je

| Složka | Co v ní je |
|---|---|
| `story-dialogue` | dialogy misí a příběhu |
| `core-dialogue` | lidé na ulici, policie, rádio, televize |
| `core-ui`, `story-ui`, `minigame-ui` | nabídky, nápověda, názvy |
| `core-social`, `story-social` | sociální sítě ve hře |
| `double-texts.tsv` | 37 kódů, které hra používá pro dva různé texty |

Číslo souboru je číslo tabulky ve hře, velké tabulky jsou rozdělené na části.

Řádky jednoho rozhovoru jdou za sebou tak, jak zazní ve hře, a rozhovor není nikdy rozdělený do dvou souborů. Větu tak vidíš i s tím, co jí předchází. Pořadí samotných rozhovorů ale známe jen zčásti: nahoře jsou ty zaznamenané při hraní, pod nimi zbytek. Dvě sousední věty proto můžou patřit ke dvěma různým rozhovorům. U lidí na ulici (`core-dialogue`) jsou řádky za sebou většinou jen různé varianty jednoho výkřiku. Texty, které k žádnému rozhovoru nepatří, jsou na konci souboru a seřazené podle kódu.

## Styl

Jména, přezdívky a ustálené výrazy jsou ve [slovníčku](SLOVNICEK.md).

**Jak postavy mluví**

- Běžné postavy mluví hovorově: `dobrej`, `velký auto`, `bysme`, `jo`, `kámo`, `brácho`, `vole`.
- Úřady, recepce, ostraha, personál, věž na letišti a hlášení mluví spisovně a vykají. Policisté vykají civilistům, kromě těch, co jsou hrubí schválně.
- Kdo si s kým vyká, musí zůstat stejné v celém rozhovoru.
- Nadávky nezjemňuj ani nepřidávej. Pár postav (Zach, Shirley) nadává jen mírně.
- Slangové oslovení „nigga“ je `kámo`, `týpek` nebo `chlap`, nikdy „negr“.

**Rod a číslo**

- Pozor na rod mluvčího i toho, s kým mluví. Když to z textu není jasné, pomůže polská nebo ruská verze hry.
- Hraje se za Jasona i Lucii. Pokud může větu slyšet nebo říct kterýkoliv z nich, napiš ji bez rodu: místo `Udělal jsi to?` třeba `Máš to?`
- Nikdy nepiš `udělal/a` ani `udělal(a)`.
- Když se mluví na oba nebo na skupinu, použij množné číslo.

**Přirozená čeština**

- Překládej význam, ne slova. Věta má znít tak, jak by ji řekl Čech.
- `ses` a `sis` patří jen ke zvratným slovesům: `bál ses`, ale `vypadl jsi` (ne „vypad ses“).
- `bys`, `abys`, `abyste`, ne „by jsi“, „aby jsi“, „aby jste“.
- Sloveso musí sedět k vozidlu: za autem jeď, za lodí pluj, za letadlem leť.
- Americké „second floor“ je naše první patro, většinou stačí `v patře`.
- Po opravě si přečti celý řádek znovu, jestli sedí i zbytek věty.
- Jedna věta může být rozdělená do několika řádků. Musí na sebe navazovat.

**Jména a cizí slova**

- Jména lidí se skloňují a oslovují 5. pádem: `Jasone`, `Lucio`, `Cale`, `Raule`.
- Názvy firem, aut, klubů, aplikací a kapel se nepřekládají a píšou se bez uvozovek.
- Názvy míst zůstávají anglicky (`Watson Bay`, `Little Cuba`), jen se skloňují, kde to jde: `v Port Gellhornu`, `v Ambrosii`, `v Leonidě`.
- Španělská a italská slova v anglické větě zůstávají: `papi`, `mami`, `dale`, `coño`, `ciao`.
- Když je celá věta v cizím jazyce, začíná `Španělsky:`, `Italsky:`, `Kreolsky:` a podobně. Začátek nech, zbytek je česky.

**Zápis**

- České uvozovky `„takhle“`, tři tečky jako `...`, pomlčka s mezerami ` – `.
- Zvuky jsou v hranatých závorkách: `[směje se]`, `[povzdechne si]`, `[odkašle si]`.
- Nabídky a popisky piš krátce, je na ně málo místa.
- Texty skutečných písní neměň.
