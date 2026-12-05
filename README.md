# HamExamUSZero

HamExamUSZero 1.0.0-1 is an offline US amateur radio exam trainer for the M5Stack
Cardputer Zero (C154, C154-V1 and C155 Lite). The Debian package is
`hamexamuszero` and the proposed Store share code is `HEUZ`.

| Exam | NCVEC pool | Questions in pool | Simulation | Pass |
| --- | --- | ---: | ---: | ---: |
| Technician | 2026–2030 | 409 | 35 | 26 of 35 |
| General | 2023–2027 | 423 | 35 | 26 of 35 |
| Extra | 2024–2028 | 599 | 50 | 37 of 50 |

The [FCC Part 97 exam standards](https://www.arrl.org/part-97-text) specify the
sitting lengths and passing counts. Blank answers count as incorrect.

See [pool sources](data/SOURCES.md) and [build and package workflow](.github/workflows/build.yml).
The application code is [MIT-licensed](LICENSE).
