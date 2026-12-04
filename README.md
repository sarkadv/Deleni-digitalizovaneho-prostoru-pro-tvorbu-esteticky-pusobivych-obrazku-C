# Využití geometrického dělení digitalizovaného obrazu pro tvorbu esteticky působivých obrázků (C)

Přepis programu z bakalářské práce (Fakulta aplikovaných věd, 2025) z Pythonu do jazyka C. Program stylizuje
vstupní obrázek pomocí geometrického dělení prostoru: obrázek rozdělí na oblasti Voroného diagramem,
Delaunayho triangulací nebo kvadrantovým stromem, každou oblast vybarví podle původního obrázku a volitelně
přidá speciální efekt.

Program má stejné grafické rozhraní, stejné volby a stejné výsledky jako původní program v Pythonu (repozitář
`Deleni-digitalizovaneho-prostoru-pro-tvorbu-esteticky-pusobivych-obrazku`) a prochází stejnou sadou testů
(složka `tests/`, totožná v obou repozitářích). Je výrazně rychlejší, viz [Rychlost](#rychlost).

## Jak to funguje

1. **Výběr bodů.** Z obrázku se vybere počáteční množina bodů podle zvoleného rozložení.
2. **Dělení prostoru.** Nad body se vytvoří teselace (dělení prostoru). Delaunayho triangulace, Voroného
   diagram, kvadrantový strom i ořezávání a dělení mnohoúhelníků mají vlastní implementaci (Python používá
   knihovny SciPy a Shapely).
3. **Vykreslení.** Vzniklé oblasti se vykreslí knihovnou cairo podle zvoleného efektu a výsledek se uloží
   jako obrázek PNG.

Vstupem je obrázek ve formátu JPEG (barevný model RGB, šedotónové obrázky se převedou na RGB, orientace
z EXIF se použije). Výstup je ve formátu PNG.

### Teselace, rozložení bodů a efekty

| Teselace                    | Rozložení bodů                                                                                     | Efekty                                                                 |
| --------------------------- | -------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| Voroného diagram            | rovnoměrné, normální (pravidlo třetin), dělení oblastí podle chyby, Mitchellův algoritmus          | mřížka (jednobarevná / vícebarevná), gradienty, papír                  |
| Delaunayho triangulace      | rovnoměrné, normální (pravidlo třetin), Laplaceův operátor (3 varianty), Mitchellův algoritmus     | mřížka (jednobarevná / vícebarevná), gradienty, papír                  |
| Kvadrantový strom           | dané principem teselace                                                                            | mřížka (jednobarevná / vícebarevná), gradienty, různé tvary oblastí, obdélníkové oblasti s ovály |

Delaunayho triangulace je k dispozici ve dvou variantách: rychlejší a s lepšími barvami. Vždy je také možné
nepoužít žádný efekt.

## Instalace

Program je napsaný v C11 a sestavuje se nástrojem CMake (verze 3.20 a novější). Knihovny hledá přes
pkg-config. Vyzkoušeno na macOS (Apple Silicon) s knihovnami z Homebrew.

### Knihovny

| Knihovna            | K čemu                          |
| ------------------- | ------------------------------- |
| cairo               | vykreslení oblastí              |
| libjpeg-turbo       | čtení obrázků JPEG              |
| libpng              | čtení a ukládání obrázků PNG    |
| Tcl/Tk 8.6          | grafické rozhraní               |

- **macOS:** `brew install cmake pkg-config cairo jpeg-turbo libpng tcl-tk@8` (vyžaduje
  [Homebrew](https://brew.sh)). Tk musí být verze 8.6 (`tcl-tk@8`), ne 9. CMake najde knihovny z Homebrew
  sám. Místo samostatného CMake lze použít ten, který je součástí CLionu.
- **Linux (Ubuntu / Debian):** `sudo apt-get install build-essential cmake pkg-config libcairo2-dev
  libjpeg-turbo8-dev libpng-dev tk8.6-dev` (na Linuxu zatím nevyzkoušeno).

### Sestavení

V adresáři programu spusťte:

```
cmake -S . -B build
cmake --build build
```

Vzniknou dva soubory:

- `build/libstylize.dylib` (na Linuxu `libstylize.so`): knihovna s celou logikou programu,
- `build/stylize`: program s grafickým rozhraním.

Bez zadaného typu sestavení se použije `Release`.

## Spuštění

Program používá cesty relativní k pracovnímu adresáři (`logo.png`, `img_input/`, `img_output/`,
`points_output/`), proto se spouští z adresáře programu:

```
./build/stylize
```

Ovládání je stejné jako u programu v Pythonu:

1. Klikněte na **Vybrat obrázek** a zvolte obrázek ve formátu JPEG. Ukázkové obrázky jsou ve složce
   `img_input/`.
2. Volitelně zaškrtněte **Zapsat vygenerované body do souboru**. Body se uloží do složky `points_output/`.
3. Vyberte teselaci, rozložení bodů a efekt.
4. Klikněte na **Generovat**. Po dokončení zobrazte výsledek tlačítkem **Zobrazit** a uložte ho tlačítkem
   **Uložit obrázek**.

## Testy

Testy jsou napsané v Pythonu (pytest) a jsou totožné s testy programu v Pythonu: stejné testy, stejné
referenční výsledky. Program v C testují přes jeho knihovnu (`ctypes`) a přes jeho grafické rozhraní
(program se spustí v testovacím režimu `stylize --test-driver`). Program ani jeho konstanty se při testech
nemění.

Potřeba je Python 3.11 s tkinter a balíčky z `tests/requirements.txt` (pytest, Pillow):

```
python3.11 -m venv .venv
.venv/bin/pip install -r tests/requirements.txt
.venv/bin/pytest --backend=c --c-lib=$PWD/build/libstylize.dylib --c-app=$PWD/build/stylize
```

- Celá sada (326 testů) trvá asi 16 s. Testy grafického rozhraní (`-m ui`) na chvíli otevírají okna
  programu, potřebují proto běžící grafické prostředí.
- Cesty zadávejte ve tvaru `--volba=hodnota` (ve tvaru `--volba hodnota` je pytest bere jako umístění
  testů).
- Jen testy logiky: `pytest --backend=c --c-lib=<cesta> -m "not ui"`.

Podrobnosti jsou v `tests/docs/` (anglicky): [README.md](tests/docs/README.md) (spouštění),
[HOW_TESTS_WORK.md](tests/docs/HOW_TESTS_WORK.md) (jak testy fungují),
[TEST_SCENARIOS.md](tests/docs/TEST_SCENARIOS.md) (všechny testovací scénáře).

Složka `tests/` se do tohoto repozitáře kopíruje z repozitáře programu v Pythonu a musí zůstat totožná
(`diff -r -x __pycache__ <python>/tests tests`).

### Kontrola paměti (Valgrind)

Celá sada testů (326 testů, knihovna i grafické rozhraní) proběhla pod nástrojem Valgrind bez chyb: v kódu
programu nenašel žádné úniky paměti ani chybné přístupy do paměti (čtení/zápis mimo alokovanou paměť,
neinicializované hodnoty, chybné uvolnění). Valgrind hlásí jen úniky uvnitř knihoven fontconfig, Tcl/Tk a
Pythonu, které program uvolnit nemůže.

## Rozdíly oproti programu v Pythonu

- **Náhodná čísla.** Program má jeden vlastní generátor náhodných čísel (xoshiro256**). Stejný seed dává
  stejný výsledek, ale jiný než v Pythonu (NumPy, `random`). Náhodná rozložení bodů a náhodné efekty
  (různé tvary oblastí, papír, barvy rychlejší Delaunayho triangulace) proto vypadají stejně, ale nejsou
  totožné pixel po pixelu.
- **Libovolné volby.** Kde výsledek Pythonu závisí na pořadí, které program nijak neurčuje (pořadí
  trojúhelníků a jejich vrcholů z Qhull, pořadí prvků množiny), volí program v C vlastní pořadí. Projeví se
  to jen při shodě: např. trojúhelník se dvěma stejně častými barvami může dostat tu druhou.
- **Deterministické části** (konvoluce, barvy, geometrie, kvadrantový strom, načtení JPEG, vykreslení
  oblastí) dávají stejné výsledky jako Python, ověřené testy proti uloženým referenčním výsledkům.
- **Návrat z okna s výsledkem** („< Zpět“) postaví okno znovu ve stejném interpretu Tcl; Python vytvoří nové
  Tk. Uživatel vidí v obou případech totéž.

## Rychlost

Program v C je **35–80× rychlejší** než program v Pythonu. Měřeno na Apple M4 se stejnými obrázky
a všemi 86 kombinacemi teselace, rozložení bodů a efektu, které GUI nabízí:

| Obrázek               | Python   | C      | Zrychlení |
| --------------------- | -------: | -----: | --------: |
| malý (634×408)        | 4,8 min  | 8 s    | 35×       |
| střední (960×680)     | 9,4 min  | 11 s   | 52×       |
| velký (1920×1361)     | 30 min   | 22 s   | 80×       |

- Nejvíc zrychlil Mitchellův algoritmus: z asi 3 minut na 0,1 s.
- Delaunayho triangulace a kvadrantový strom jsou 500–1000× rychlejší, efekt gradienty 20–270×.
- Jednoduché efekty (bez efektu, mřížka) jsou stejně rychlé, protože oba programy kreslí knihovnou cairo.

Podrobné výsledky jsou v [PERFORMANCE.md](PERFORMANCE.md).

## Struktura programu

| Soubor / adresář            | Obsah                                                                    |
| --------------------------- | ------------------------------------------------------------------------ |
| `CMakeLists.txt`            | Sestavení knihovny `libstylize` a programu `stylize`                     |
| `include/stylize.h`         | Rozhraní knihovny (funkce `st_*`), používá ho GUI i testy                |
| `src/`                      | Knihovna `libstylize`: logika programu                                   |
| `src/gui/`                  | Grafické uživatelské rozhraní (Tcl/Tk 8.6), program `stylize`            |
| `tests/`, `pytest.ini`      | Testy (totožné s repozitářem programu v Pythonu)                         |
| `valgrind/`                 | Spuštění testů pod nástrojem Valgrind v kontejneru s Linuxem             |
| `PERFORMANCE.md`            | Srovnání rychlosti s programem v Pythonu                                 |
| `logo.png`                  | Logo zobrazené v okně programu                                           |
| `img_input/`                | Ukázkové vstupní obrázky                                                 |
| `img_output/`               | Výchozí složka pro uložení výsledných obrázků                            |
| `points_output/`            | Složka pro soubory s vygenerovanými body                                 |

### `src/`

U každého souboru je v závorce jeho protějšek v programu v Pythonu.

| Soubor                       | Obsah                                                                            |
| ---------------------------- | -------------------------------------------------------------------------------- |
| `stylize_api.c`              | Rozhraní `include/stylize.h`: převod polí na typy knihovny a zpět               |
| `common.[ch]`                | Společné typy: body, barvy, obrázky, dynamická pole                              |
| `rng.[ch]`                   | Generátor náhodných čísel (`random`, `numpy.random`)                             |
| `enums.[ch]`                 | Teselace, rozložení bodů a efekty s popisky v GUI (`enums/`)                     |
| `image_io.[ch]`              | Načtení JPEG/PNG s orientací z EXIF, uložení PNG (Pillow)                        |
| `distributions.[ch]`         | Rozložení bodů (`point_generator.py`, `distributions/`)                          |
| `tessellations.[ch]`         | Voroného diagram, Delaunayho triangulace, kvadrantový strom (`tessellation_generator.py`, `tessellations/`) |
| `delaunay.[ch]`              | Delaunayho triangulace a Voroného diagram s přesnými predikáty (SciPy / Qhull)   |
| `polygon_ops.[ch]`           | Ořezání a rozdělení mnohoúhelníku (Shapely)                                     |
| `region.[ch]`                | Oblast teselace a její vykreslení jednotlivými efekty (`geometry/*_region.py`)   |
| `visualizer.[ch]`            | Vykreslení všech oblastí zvoleným efektem (`visualizer.py`)                      |
| `image_drawer.[ch]`          | Kreslicí primitiva nad cairo (`util/image_drawer.py`)                            |
| `color_utils.[ch]`           | Práce s barvami (`util/color_utils.py`)                                          |
| `geometry_utils.[ch]`        | Geometrické pomocné funkce (`util/geometry_utils.py`, `geometry/point_2d.py`)    |
| `convolution.[ch]`           | Konvoluce (`util/convolution.py`)                                                |
| `file_writer.[ch]`           | Zápis vygenerovaných bodů do souboru (`util/file_writer.py`)                     |

### `src/gui/`

| Soubor                       | Obsah                                                                            |
| ---------------------------- | -------------------------------------------------------------------------------- |
| `main.c`                     | Vstupní bod programu (`main.py`); volba `--test-driver` pro testy GUI            |
| `controller.[ch]`            | Řízení GUI a generování obrázku (`gui/controller.py`)                            |
| `options_frame.[ch]`         | Rámec s výběrem obrázku a parametrů (`gui/options_frame.py`)                     |
| `generating_frame.[ch]`      | Rámec s průběhem generování (`gui/generating_frame.py`)                          |
| `result_window.[ch]`         | Okno s vygenerovaným obrázkem a jeho uložení (`gui/result_window.py`)            |
| `image_scale.[ch]`           | Zmenšení obrázku pro okno s výsledkem (Pillow `resize` s filtrem LANCZOS)        |
| `gui_util.[ch]`              | Pomocné funkce pro tvorbu widgetů Tk z C                                         |
| `test_driver.[ch]`           | Testovací režim: příjem příkazů od testů GUI přes stdin/stdout                   |
