# D01 T01 §31: README, banner and pictures

## Plan self-check:

1. The kit's `check` compares each picture with what the program draws now, byte for byte, and each generated part of the README with `app.json`. `tests/test_readme.py` plants eleven faults and wants each by name, so an empty README or an empty list of highlights fails.
2. The kit writes the pictures only when all are taken and pass its look, and leaves the old ones otherwise. A program that is not built is refused by name. Setting the description on GitHub is one call that can be made again; `check --live` reads it back, and an answer that does not come is told as not known and exits 1.
3. The address of a site that does not exist would be a dead link, so `address` is null until §34.
4. Read from the SDK at the pin 8a4589b7: `tools/program_pages.py` has `readme`, `screenshots`, `site` and `check` with `--check`, `--live`, `--no-pictures` and `--built`; its capture build is `<name>-capture.exe` with `--design-state`, `--theme`, `--scale` and `--out`.
5. Checked today: the scenes of `src/capture.c`, the target `window-capture` in `CMakeLists.txt` (it gets the kit's name), `identity/README.md`, the workflow `.github/workflows/build.yml`, and the dependencies §32 and §33, both stamped.
6. `app.json` gets `page`, which the SDK reads since the pin. The name of the capture build changes in the tests and tools that call it, and nothing outside of this repository calls it.
7. A missing text of a picture, a text under ten characters, a heading that is gone, a wrong version and a highlight without a test each fail by name.
8. One writer. The kit replaces each picture by a temporary file and a rename, and two runs write the same bytes.
9. The pictures are drawn into memory by the Windows program, started from Windows or WSL alike; paths are `pathlib`'s, and the README is written with LF.
10. The kit refuses a folder of pictures that leads out of the program. The test copies the repository into a temporary folder and plants its faults there.
11. Each item names its file, an end that can fail and a cheaper substitute.
12. Reading GitHub can fail for want of a network: that is told and is not a pass. The rest reads and writes local files and is run again.
13. The threat model names Python and both systems, one writer, no network for the pictures, dead links and badges, and that nothing private is written.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-24T02:30:46Z
- Candidate: 63178c9ce83620916c2e8bf2c80181305f0bd765
- Effort: medium
- Lenses: plan
- Lines: 18
- Digest: 106f8b47e5792c28

1. **P2.** Capture build changes leave existing consumers behind. §31 lines 1384, 1399 must require updating the CMake target, native checker, guide commands and their tests together, preserving the existing invocation without `--scale` and testing explicit 100 and 200 percent captures. Path: developers follow the published capture instructions or run existing native checks after the executable is renamed. Evidence: traced `CMakeLists.txt:10`, `tools/check_native.py:84`, `docs/building.md:82-95`, `tests/test_guide.py:269-283,571-572`, `tests/test_window.py:141,1146-1150` and `src/capture.c:257-265`. The pinned SDK requests both scales at `../SDK/tools/program_pages.py:270,288`.

2. **P2.** Screenshot completeness and correctness can pass without the promised gallery. §31 lines 1395-1399, 1404-1407 must independently assert all six required scene names, both themes, correct scene content and corresponding alternative text. Plant an omitted scene and a swapped scene or caption. Path: a maintainer removes or mislabels a screenshot in `app.json` and regenerates the README. Evidence: traced `../SDK/tools/app_json.py:307-313` accepts an empty screenshot array, `../SDK/tools/program_pages.py:304-312` returns success for it, and lines 280-294 check distinctness and dimensions without establishing scene identity.

3. **P2.** The release wording contradicts the generated status. §31 lines 1380, 1401 and 1404 must explicitly permit the required no-release statement while rejecting affirmative release and download claims. Test both outcomes. Path: the initial README is generated from the current version. Evidence: traced `app.json:4` through `../SDK/tools/program_pages.py:142-143,188-189`. The kit necessarily writes a sentence about release status, which line 1401 literally prohibits.

4. **P2.** The C23 badge has no generation or regression-test provision. §31 lines 1402-1407 must specify where the additional badge belongs outside the generated marks, its authoritative destination and a test rejecting its omission or incorrect destination. Path: a maintainer regenerates the README using the pinned kit. Evidence: traced `../SDK/tools/program_pages.py:168-181`, which generates the other four badges only. The planted faults at line 1404 do not require detection of an absent badge.

5. **P2.** The live metadata check can succeed without reading GitHub. §31 lines 1395, 1403 and 1407 must require the actual public repository URL, reject a null or incorrect repository, and include successful live read-back of description and topics in completion evidence. Test unavailable and mismatched responses separately. Path: a maintainer supplies a null repository while configuring the initially absent website. Evidence: traced `../SDK/tools/app_json.py:268-271`, `../SDK/tools/program_pages.py:176-177,461-464,493-501`. A null repository suppresses both the build badge and the live query, and the stated checkpoint runs offline.

6. **P2.** The threat model omits interrupted generation and ordinary filesystem failures. §31 lines 1391, 1399 and 1407 must cover full disks, denied replacement, Windows sharing violations and interruption between picture and manifest writes. Require a visible failure, detection of incomplete output and successful regeneration without losing unrelated README prose. Path: Windows or WSL generation stops after replacing some pictures. Evidence: traced `../SDK/tools/program_pages.py:205-218,348-352`. Replacement protects individual files, while the twelve pictures and their provenance record are written separately.

7. **P2.** The feature-claim proof can pass on a reference to an unrelated test. §31 lines 1384, 1401 and 1404 must require each advertised capability to map to an existing executable test that exercises that capability, and reject missing or mismatched mappings. Include the three named limitations in the assertions until their owning sections ship. Path: a README highlight changes while its recorded test reference remains unchanged. Evidence: traced `../SDK/tools/program_pages.py:192-194,422-436` and `todo/01-minesweeper/TODO-01-minesweeper.md:1384,1404-1407`. Generated text equality and the specified planted faults do not establish behavioural coverage.

LENS plan: findings
HIGHEST: P2
PLAN: gaps
OVERALL: needs-attention
