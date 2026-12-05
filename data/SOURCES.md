# Question pools and figures

The NCVEC Question Pool Committee released these pools into the public domain.
The [NCVEC pools](https://www.ncvec.org/index.php/amateur-question-pools) and
[ARRL VEC pool page](https://www.arrl.org/question-pools) provide original pools,
syllabi, figures, and errata.

| Pool | Committed snapshot | Questions | Sections | Figures |
| --- | --- | ---: | ---: | ---: |
| Technician, July 2026–June 2030 | `technician-2026-2030.json` | 409 | 35 | 3 |
| General, July 2023–June 2027 | `general-2023-2027.json` | 423 | 35 | 1 |
| Extra, July 2024–June 2028 | `extra-2024-2028.json` | 599 | 50 | 10 |

The unmodified JSON snapshots and corresponding PNGs came from
[HamExamTrainer](https://github.com/gregweir/HamExamTrainer/tree/f1cae15bf43225d284f8c1acdeb18c03c047d221/data/raw/us)
and its generated `dist/figures/us-tech`, `us-general` and `us-extra` directories.
[HamExamTrainer’s source notes](https://github.com/gregweir/HamExamTrainer/blob/f1cae15bf43225d284f8c1acdeb18c03c047d221/data/raw/SOURCES.md)
credit [Russ Olsen’s ham_radio_question_pool project](https://github.com/russolsen/ham_radio_question_pool)
for packaging the public-domain NCVEC data. Its [Apache-2.0 license](Apache-2.0.txt)
is included here. This app changes the payload layout and resizes and quantizes the
figures during the build. The committed snapshots retain the original wording,
answer order, answer keys and references.
