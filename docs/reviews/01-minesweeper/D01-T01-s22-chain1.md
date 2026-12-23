# D01 T01 §22: Sounds

## Plan self-check:

1. A silent build fails: the calls of `View.sound` are read for each kind of move, the thread is tested with a player of its own, and the real program is recorded or looked up in Windows' mixer.
2. No device, a lost one, a held one, a refused thread or allocation each drop the sound alone and the next request tries again; the program has no message for it, because the game goes on. Nothing is written, so there is nothing to undo.
3. No player hears anything before the setting is on. No thread and no device exist before the first sound, and none after the program.
4. Read 2026-12-23 in the SDK: `include/impossible/sound.h` and `docs/guide/sound.md`: open and close wait, play, stop and look do not; the player cannot be closed within its fill function; tier 3.
5. `act` stands at `src/play.c:75`, `hint_act` at `src/practice_view.c:77`, `View.clock_ns` at `src/window.h:138`, the card Sounds at `src/settings.c:16` and `settings.sounds` is kept in the file since §20.
6. The file of a player keeps its form: the setting has its place there already. An older program reads the same file.
7. Bounds: a sound of at most 400 ms, a peak of at most 8,231, one request at a time, whatever the number of squares.
8. The request is the one thing that the two threads share, behind a lock; the last one wins. Copies of the program share nothing but Windows' mixer.
9. The script runs in Windows and WSL with whole numbers alone. The program is for Windows.
10. Nothing outside the repository is opened, read or written.
11. Every item has one action, a path, a Done when and a cheaper substitute.
12. Each failure of the device is an item of `tests/sounds_tests.c` with the next request as its recovery.
13. The line names Windows and Python, both threads and several copies, devices that fail, and that the player's moves are the only input.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T07:27:45Z
- Candidate: 09e859c9b77d83729dabbedac608bde8b081cfa2
- Effort: medium
- Lenses: plan
- Lines: 20
- Digest: 14a3961e0c9ac1dc

1. **P1.** Shutdown can wait forever. §22 lines 971, 984, 994-995. Path: A player closes the window while the sound device is opening and Windows never answers. Evidence: traced pinned SDK `src/sound_out.c:173-177,256-261`. The worker waits indefinitely for the device thread, and `sounds_end` waits for the worker. Specify a bounded shutdown mechanism supported by the SDK and test a permanently blocked open. A two-second delay cannot prove this.

2. **P1.** The threat model omits the SDK playback thread. §22 lines 971, 984, 994. Path: A player makes another move, disables Sounds or closes the window while the SDK fills a buffer. Evidence: traced pinned SDK `src/sound_out.c:145-146,256` and `include/impossible/sound.h:50-54`. The proposed architecture has three concurrent threads. Add the SDK thread to the threat model, define ownership and synchronization of sample selection and callback context, and test replacement and teardown during an outstanding fill.

3. **P2.** Turning Sounds off can leave a pending sound audible. §22 lines 969-971, 997. Path: A player enables Sounds, makes a move and switches it off before the device opens. Evidence: traced `design/SPEC.md:124` and `src/settings.c:23`. Suppressing subsequent `View.sound` calls and stopping an already playing sound leave the pending request untested. Require cancellation of queued and opening requests, immediate playback cancellation and a test proving that re-enabling cannot replay an old request.

4. **P2.** The latency check currently measures silent games. §22 line 995. Path: The prescribed measurement launches either a fresh or an existing board. Evidence: traced `tools/measure_input.py:68-82,326,401` and `engine/store.c:276`. Both fixtures set the Sounds byte at offset 16 to zero. Add an enabled fixture, verify its loaded setting and exercise the production sound request path during measurement.

5. **P2.** The audio checks can pass with the wrong sounds. §22 lines 973, 988, 993, 996, 998. Path: A player wins, loses, opens or flags a square. Evidence: traced the contract at §22 lines 993-998. Four identical quiet taps could satisfy the specified waveform checks, while correct `View.sound` identifiers and any audible output satisfy the remaining checks. Require independent assertions for each duration, tap or note sequence, pitch direction and the production mapping from each identifier to its samples.

6. **P2.** Device loss and failed closure lack complete recovery contracts. §22 lines 971, 994. Path: A player removes a device during playback or Windows refuses to join the playback thread. Evidence: traced pinned SDK `include/impossible/sound.h:57-59,68-80,85-88`. The SDK can switch devices automatically, resume from an old position after loss, or return a failed close with a live player pointer. Specify how the worker handles each result, starts the next sound at frame zero and retains ownership until safe cleanup. Exercise these outcomes with the replacement player.

7. **P2.** The real-device proof can accept unrelated audio. §22 line 998. Path: Another Minesweeper instance or another application plays audio during the recording. Evidence: traced §22 lines 984 and 998. The recording alternative requires no attribution to the tested process or expected waveform. Require process-specific evidence or an isolated recording with a verified baseline and expected sound, including simultaneous independent instances with opposite Sounds settings.

8. **P3.** The guide prerequisite is misstated. §22 lines 975, 999. `docs/guide/files.md:20` describes the network restriction without naming tier 1. `tests/test_guide.py:504` contains the tier-specific assertion. Correct the instructions to distinguish the guide's network claim from the test's tier assumption and verify both against the selected SDK.

LENS plan: findings
HIGHEST: P1
PLAN: gaps
OVERALL: needs-attention

- Planned: gap 1, sounds_end waits a second at most and is tested with an open that never returns, in 59658ad
- Planned: gap 2, the playback thread shares nothing, and the threat model gets it with the replan at the start, in 59658ad
- Planned: gap 3, sounds_stop takes back a request that is opening, in 59658ad
- Planned: gap 4, --sounds, read back and proved by the mixer, in 59658ad
- Planned: gap 5, each sound is held to its length, notes and direction, in 59658ad
- Planned: gap 6, each answer of the SDK has its handling, in 59658ad
- Planned: gap 7, the peak of the process alone, with two copies, in 59658ad
- Planned: gap 8, the guide names no tier, the test does, in 59658ad
