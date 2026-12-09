# Využití geometrického dělení digitalizovaného obrazu pro tvorbu esteticky působivých obrázků (C)

Program stylizuje vstupní obrázek pomocí geometrického dělení prostoru. Obrázek rozdělí Voroného diagramem,
Delaunayho triangulací nebo kvadrantovým stromem, každou oblast vybarví podle původního obrázku a volitelně
přidá speciální efekt.

![Mona Lisa: originál, jednobarevná mřížka, vícebarevná mřížka](docs/images/mona_lisa_grid.jpg)
<sub>*Vlevo originální obraz Mona Lisa, uprostřed jednobarevná mřížka, vpravo vícebarevná mřížka.*</sub>

Jde o přepis programu z bakalářské práce (Fakulta aplikovaných věd ZČU, 2025) z Pythonu do jazyka C11.
Program dává stejné výsledky jako [původní program v Pythonu](https://github.com/sarkadv/Deleni-digitalizovaneho-prostoru-pro-tvorbu-esteticky-pusobivych-obrazku),
prochází stejnou sadou testů a je až 80× rychlejší. Delaunayho triangulace, Voroného diagram, kvadrantový
strom i práce s mnohoúhelníky mají vlastní implementaci (Python používá knihovny SciPy a Shapely).

## Ukázky

| Les (Voroného diagram, rovnoměrné rozložení) | Les (Voroného diagram, dělení oblastí dle chyby) |
| :---: | :---: |
| ![](docs/images/forest_voronoi_uniform.jpg) | ![](docs/images/forest_voronoi_error.jpg) |

| Město (Delaunayho triangulace, Laplaceův operátor) | Město (Voroného diagram, dělení oblastí dle chyby) |
| :---: | :---: |
| ![](docs/images/city_delaunay_laplace.jpg) | ![](docs/images/city_voronoi_error.jpg) |

| Efekt papíru | Efekt obdélníků a oválů |
| :---: | :---: |
| ![](docs/images/effect_paper.jpg) | ![](docs/images/effect_rect_ovals.jpg) |

| Efekt různých tvarů |
| :---: |
| ![](docs/images/effect_shapes.jpg) |

## Možnosti programu

| Teselace | Rozložení bodů | Efekty |
| --- | --- | --- |
| Voroného diagram | rovnoměrné, normální, dělení oblastí podle chyby, Mitchellův algoritmus | mřížka, gradienty, papír |
| Delaunayho triangulace | rovnoměrné, normální, Laplaceův operátor, Mitchellův algoritmus | mřížka, gradienty, papír |
| Kvadrantový strom | dané principem teselace | mřížka, gradienty, různé tvary, obdélníky s ovály |

Vstupem je obrázek JPEG, výstupem PNG.

<p align="center"><img src="docs/images/gui.png" width="500" alt="Grafické rozhraní programu"></p>

## Sestavení a spuštění

Potřeba je CMake, pkg-config, cairo, libjpeg-turbo, libpng a Tcl/Tk 8.6. Vyzkoušeno na macOS:

```sh
brew install cmake pkg-config cairo jpeg-turbo libpng tcl-tk@8
cmake -S . -B build
cmake --build build
./build/stylize
```

Program se spouští z adresáře programu (používá relativní cesty `img_input/`, `img_output/` apod.).

## Testy

Testy jsou v Pythonu (pytest) a jsou totožné s testy programu v Pythonu. Program v C testují přes jeho
knihovnu (`ctypes`) i grafické rozhraní. Pod nástrojem Valgrind proběhly bez chyb v práci s pamětí.

```sh
python3.11 -m venv .venv
.venv/bin/pip install -r tests/requirements.txt
.venv/bin/pytest --backend=c --c-lib=$PWD/build/libstylize.dylib --c-app=$PWD/build/stylize
```

Podrobnosti jsou v [tests/docs/](tests/docs/README.md).

## Rychlost

Všech 86 kombinací teselace, rozložení bodů a efektu (Apple M4):

| Obrázek | Python | C |
| --- | ---: | ---: |
| 634×408 | 4,8 min | 8 s |
| 1920×1361 | 30 min | 22 s |

Podrobně v [PERFORMANCE.md](PERFORMANCE.md).

## Struktura

| Adresář | Obsah |
| --- | --- |
| `include/stylize.h` | Rozhraní knihovny `libstylize` |
| `src/` | Logika programu (knihovna `libstylize`) |
| `src/gui/` | Grafické rozhraní (Tcl/Tk) |
| `tests/` | Testy |
| `valgrind/` | Spuštění testů pod nástrojem Valgrind v Dockeru |

### `src/`

| Soubor | Obsah |
| --- | --- |
| `stylize_api.c` | Rozhraní `include/stylize.h`: převod polí na typy knihovny a zpět |
| `common.[ch]` | Společné typy: body, barvy, obrázky, dynamická pole |
| `rng.[ch]` | Generátor náhodných čísel |
| `enums.[ch]` | Teselace, rozložení bodů a efekty s popisky v GUI |
| `image_io.[ch]` | Načtení JPEG/PNG s orientací z EXIF, uložení PNG (Pillow) |
| `distributions.[ch]` | Rozložení bodů |
| `tessellations.[ch]` | Voroného diagram, Delaunayho triangulace, kvadrantový strom |
| `delaunay.[ch]` | Delaunayho triangulace a Voroného diagram s přesnými predikáty (SciPy / Qhull) |
| `polygon_ops.[ch]` | Ořezání a rozdělení mnohoúhelníku (Shapely) |
| `region.[ch]` | Oblast teselace a její vykreslení jednotlivými efekty |
| `visualizer.[ch]` | Vykreslení všech oblastí zvoleným efektem |
| `image_drawer.[ch]` | Kreslicí primitiva nad cairo |
| `color_utils.[ch]` | Práce s barvami |
| `geometry_utils.[ch]` | Geometrické pomocné funkce |
| `convolution.[ch]` | Konvoluce |
| `file_writer.[ch]` | Zápis vygenerovaných bodů do souboru |

### `src/gui/`

| Soubor | Obsah |
| --- | --- |
| `main.c` | Vstupní bod programu; volba `--test-driver` pro testy GUI |
| `controller.[ch]` | Řízení GUI a generování obrázku |
| `options_frame.[ch]` | Rámec s výběrem obrázku a parametrů |
| `generating_frame.[ch]` | Rámec s průběhem generování |
| `result_window.[ch]` | Okno s vygenerovaným obrázkem a jeho uložení |
| `image_scale.[ch]` | Zmenšení obrázku pro okno s výsledkem (Pillow `resize` s filtrem LANCZOS) |
| `gui_util.[ch]` | Pomocné funkce pro tvorbu widgetů Tk z C |
| `test_driver.[ch]` | Testovací režim: příjem příkazů od testů GUI přes stdin/stdout |

Ukázkové obrázky pocházejí z bakalářské práce, zdroje vstupních obrázků jsou uvedeny v seznamu literatury
práce.
