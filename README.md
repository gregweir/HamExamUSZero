# HamExamUSZero

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform: Cardputer Zero ARM64](https://img.shields.io/badge/platform-Cardputer%20Zero%20ARM64-234b68.svg)](https://docs.m5stack.com/en/CardputerZero)
[![Build and test](https://github.com/gregweir/HamExamUSZero/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/gregweir/HamExamUSZero/actions/workflows/build.yml)

Copyright (c) 2026 Tartanleaf.com Inc.\
Developed for Tartanleaf.com by Greg Weir VA1GW

HamExamUSZero is a keyboard-only, offline US amateur radio exam trainer for the
M5Stack Cardputer Zero (C154, C154-V1 and C155 Lite). It includes **1,431 questions**
and **14 diagrams** in English.

Provided by [tartanleaf.com](https://www.tartanleaf.com/).

**Version 1.0.0-1 · ARM64 package `hamexamuszero` · Proposed Store share code `HEUZ`**

**Installed size: 1,804 KiB (about 1.85 MB)**, within the 2.3 MB budget.

| Exam | NCVEC pool | Questions in pool | Per sitting | Pass |
| --- | --- | ---: | ---: | ---: |
| Technician | 2026–2030 | 409 | 35 | 26 of 35 |
| General | 2023–2027 | 423 | 35 | 26 of 35 |
| Extra | 2024–2028 | 599 | 50 | 37 of 50 |

The passing threshold is 74%, applied to the exact score. The simulation uses the
official sitting lengths and required passing counts from
[FCC §97.503](https://www.arrl.org/part-97-text). Blank answers count as incorrect.

## Practice and exams

- **Study by section** shows NCVEC groups and their question counts. Select a question and answer it to reveal the correct option. Bookmarks are saved separately for each exam and can be reopened from that exam’s **Bookmarks** list.
- **Simulate exam** samples distinct questions in proportion to section size using largest-remainder allocation. The three bundled pools each yield one question per section. Option order is shuffled when a sitting starts and stays fixed until submission. The exam menu lets you review answered questions, resume, submit, or quit.
- **Results** show the percentage, pass or fail, unanswered count, and correct and total counts for each section. The main menu shows each exam’s last score and **Last result** reopens the breakdown.
- **Figures** appear above the answer choices in study and exam cards. Press **F** to open the diagram at its full embedded resolution and scroll vertically when needed. **Esc** returns to the same position on the card.

| Where | Key bindings |
| --- | --- |
| Any screen | **H**, **Help**, or **F1** opens or closes contextual keyboard help. **Esc** closes help. |
| Menu and lists | **F/X** or **↑/↓** moves. **Enter** opens or confirms. **Esc** goes back, or exits from the main menu. |
| Study card | **A–D** or **1–4** answers. **N** advances. **M** toggles the bookmark at any time, and **B** toggles it after answering. **Esc** returns to the list. |
| Exam card | **A–D** or **1–4** selects or changes an answer. **N/P** moves next/previous. **Esc** opens the exam menu, as does **N** on the last question. |
| Card scrolling | **↑/↓** or **X** scrolls. **F** opens the figure when present and scrolls up on text-only cards. |
| Zoom, results, About and help | **F/X** or **↑/↓** scrolls by 29 pixels. **Esc** goes back. |

On Cardputer Zero, **Fn+F** and **Fn+X** send **↑** and **↓**. Use **Fn+F**
to scroll up on a figure card when bare **F** opens the diagram.
[M5Stack keyboard guide](https://docs.m5stack.com/en/compute/cardputerzero/usage#2-keyboard-operation)

The app makes no runtime network requests and uses no accounts or telemetry.
The three state files `bookmarks.json`, `results.json`, and `settings.json`
are written atomically to `~/.config/hamexamuszero/` on the system microSD.
Settings remember the most recently selected exam. Active simulations live in memory
and only the last submitted result is saved for each exam.

See the free [web trainer at Tartanleaf](https://www.tartanleaf.com/ham-exam-trainer/), the [RadioBook study path](https://www.tartanleaf.com/radiobook/radiobook-getting-your-license/), and the Canadian sibling [HamExamCanZero](https://github.com/gregweir/HamExamCanZero) for the Store.

## Pools and figures

The bundled question text and figures come from the public-domain NCVEC pools
distributed by the ARRL VEC and packaged by the [HamExamTrainer project](https://www.tartanleaf.com/ham-exam-trainer/). See
[pool sources, upstream attribution, and licenses](data/SOURCES.md).

`make data` validates the committed JSON and PNG snapshots and prints each pool’s
question, section, and figure counts. CMake runs the same converter whenever an
input changes. It emits deterministic gzip members from compact JSON with only
`id`, `s`, `q`, `o`, and `a` for ID, section, prompt, choices, and zero-based
answer. The section is the NCVEC group prefix, for example `T5C` in `T5C01`
or `T5C01-2`. References remain in the source snapshots.

ImageMagick, used only at build time, trims the outer white space, scales down
to at most 300 pixels on the long side with a small white border, and strips
metadata. The pipeline quantizes to an indexed PNG and reduces the palette limit
in steps of eight as needed to stay under 15,000 bytes per figure. It preserves
the chosen pixel dimensions throughout quantization. All 14 processed PNGs
total about **124 KB** against a 200 KB budget. The converter verifies that
exactly 45 questions refer to these figures. Thin lines and tightly spaced labels
are softer after reduction, especially the tick labels in E5-1 and E9-3.
The in-card thumbnails trade further label detail for space. Press **F** to read
the full embedded diagram.

Both the three compressed banks and the 14 PNGs are included with `.incbin` and
size symbols in the executable. A separate embedded index maps question IDs to
figures. LVGL’s existing LodePNG support inflates the banks and decodes the PNGs.
The bundled DejaVu Sans subset retains accented UTF-8 text support.

## Build and package

The build uses C++17, CMake, Python 3, and ImageMagick (`magick` or `convert`).
The desktop preview uses SDL2. The ARM64 build uses the Cardputer Zero SDK sysroot
and an `aarch64-linux-gnu` GCC cross-compiler. CMake fetches the pinned LVGL and
nlohmann/json sources and can fetch the BSP for an ARM64 build.

```sh
make data

cmake -S . -B build/desktop -DCMAKE_BUILD_TYPE=Release
cmake --build build/desktop --parallel
ctest --test-dir build/desktop --output-on-failure
build/desktop/hamexamuszero

cmake -S . -B build/arm64 -DUSE_DESKTOP=OFF -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cp0-aarch64-linux-gnu.cmake
cmake --build build/arm64 --parallel
cpack --config build/arm64/CPackConfig.cmake -B dist
(cd dist && sha256sum hamexamuszero_1.0.0-1_arm64.deb > SHA256SUMS && sha256sum -c SHA256SUMS)
dpkg-deb -f dist/hamexamuszero_1.0.0-1_arm64.deb Installed-Size
```

AppBuilder reads `app-builder.json` and runs `scons`, which delegates to CMake
and stages the stripped executable and icon in `dist/`. The CPack build adds the
launcher, licenses and Debian metadata. GitHub Actions tests the SDL preview
and uploads the ARM64 `.deb` and `SHA256SUMS`.

## Screenshots

SDL desktop preview at the native 320 × 170 resolution.

| Main menu | Section list | Study question with figure |
| --- | --- | --- |
| ![Main menu with all three pool counts](screenshots/menu.png) | ![Technician sections and their counts](screenshots/sections.png) | ![Technician question showing figure T-2](screenshots/question-figure.png) |

| Exam simulation | Results |
| --- | --- |
| ![Technician simulation, question 1 of 35](screenshots/simulation.png) | ![Passing Technician score of 26 out of 35 and section breakdown](screenshots/results.png) |

See the [Store listing draft](docs/STORE.md) and
[physical device test checklist](docs/DEVICE-TESTS.md).

The app code is [MIT-licensed](LICENSE). The [question data](data/SOURCES.md)
and [font](assets/fonts/DejaVu-LICENSE.txt) retain their own terms.
