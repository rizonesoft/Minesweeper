# Findings

Unscheduled defects noticed while working on another section. Record each entry with `file:line` and strike it with its `DNN TNN §N` reference once scheduled via `add-todo`.

- `src/play.c:270` A double tap does not open the neighbours of a finished number: Windows reports a double click for the mouse only, so touch and pen have no way to do it but one square at a time. Found 2026-12-23 while writing the guide (D01 T01 §32), which says so in `docs/guide/keys.md`.
