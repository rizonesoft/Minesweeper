# D01 T01 §33: Build and tests on GitHub

## Plan self-check:

1. The sum of the parts is compared with what `unittest` discovers, so a job that ran nothing fails; a planted failing test, a source that does not compile and a test in no part each have to turn a real run red.
2. A `sdk.json` without a full commit stops before the fetch. A part whose machine dies leaves no result, and the last job fails for want of it. Each job ends by itself after 30 minutes. Nothing is written outside the machine of the run, so there is nothing to undo.
3. Nothing of a user is touched. The one side effect is the store of tools between runs, which has the pinned SDK commit in its key.
4. Read 2026-12-23: `tools/app_build.py` of the SDK (`--no-test`, `--out`, the pin copied from history), `tools/bootstrap.py` (`IMPOSSIBLE_TOOLS`), `tools/windows_capture.py` (takes a path as it is in Windows), and `.github/workflows/build.yml` of the SDK, which builds and tests on the same machines.
5. `unittest` discovers 65 tests in 9 files today. `.github/workflows` holds `pre-commit-commits.yml` alone, which a kit owns and which stays as it is.
6. Nothing reads the workflow or its results yet but `scripts/ci_status.py`, which takes every workflow by its name.
7. A missing, doubled, failed, or wrongly skipped test and a reason that is no longer true are each refused in the sum; an unreadable result counts as a missing part.
8. Runs share nothing but the store of tools, which GitHub writes whole and once for a key. A newer push does not stop the run of an older one, so each commit of `main` keeps its own result.
9. The build is made on both systems. Tests that need Windows run on Windows; paths in `tests/test_check_native.py` are made for both.
10. The workflow only reads. A pull request sees no secret, and what it stores is out of reach for `main`, as GitHub divides the store by branch.
11. Every item has one action, a path, a Done when and a cheaper substitute.
12. Refusals are named in the items: no full commit, no result of a part, a permission, a tag instead of a commit, a value of a pull request in a command. A run is tried again with `scripts/ci_status.py --rerun`.
13. The line names systems and Python version, that there is no second writer, the store of tools and the stranger's pull request as the hostile input.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T06:32:26Z
- Candidate: 3dba36908662c3cb5991f4a75e5e6ee51cc7f16c
- Effort: medium
- Lenses: plan
- Lines: 28
- Digest: c0ba1998c61c39ac

1. **P1.** Two automated tests have no runnable hosted environment. Path: GitHub runs the existing suite on separate Windows and Linux machines. Evidence: traced §33 lines 1375, 1395 and 1398 against `tests/test_store.py:21-51` and `tests/test_appearance.py:17-20,35-38,149-170`. `test_sdk_faults` needs Unix build tools and Windows execution. `test_page_advances` skips Windows but its class setup executes a Windows binary. Add explicit hosted execution paths for both, with the separate fault build preserved, and prove both actually run.

2. **P1.** The test accounting contradicts the platform requirements. Path: a portable test runs on both supported machines. Evidence: traced §33 lines 1379, 1396 and 1398. The aggregate rejects duplicate names while the workflow requires Windows coverage and additional Linux coverage. A Windows-only result can satisfy the name count without proving Linux coverage. Define expected test identities per platform and reject missing, duplicate or unexpected results against that matrix.

3. **P1.** Pull requests can receive no build check at all. Path: a contributor opens or updates a pull request. Evidence: traced §33 lines 1386, 1392, 1400 and 1401. A push-only workflow satisfies every stated execution proof. Require `pull_request` coverage, including fork submissions and subsequent updates, and verify that the workflow runs for the submitted candidate.

4. **P1.** The workflow safety test cannot establish the promised trust boundary. Path: a stranger submits repository changes that GitHub executes. Evidence: traced §33 lines 1381, 1386 and 1400. The listed text checks do not establish effective read-only permissions, full action commit pins, isolation of cached tools between trust levels, or safe handling of indirectly supplied event values. Require semantic workflow checks and negative fixtures for each guarantee, including proof that a pull request cannot populate tools subsequently consumed by `main`.

5. **P1.** The SDK provenance proof accepts the wrong build. Path: a contributor changes `sdk.json` or the workflow's SDK checkout. Evidence: traced §33 lines 1386 and 1397 against `sdk.json:2-3` and pinned SDK `tools/app_build.py:353-367`. Executable hashes and rejection of an incomplete commit do not prove which SDK repository and revision were used. Require validation of exactly 40 hexadecimal digits before SDK retrieval, verification of the fetched repository and revision, and negative tests for an invalid full-length value and a mismatched checkout.

6. **P1.** Failed or incomplete jobs can escape aggregate verification. Path: a hosted machine times out, loses a result artifact, fills its disk or terminates during a result write. Evidence: traced §33 lines 1379, 1386, 1396 and 1399. The threat model omits these ordinary failure conditions, and the proposed tests cover individual missing names without proving that the final job executes and rejects missing, truncated or unreadable reports and unsuccessful upstream jobs. Extend the model and require those failures to produce a failed aggregate with the affected job identified.

7. **P2.** The documented skip can become permanently stale. Path: the hosted display configuration changes to 150 percent. Evidence: traced §33 lines 1376, 1379 and 1396 against `tests/test_window.py:91-94` and `tools/measure_input.py:134`. Comparing a reported reason with `NOT_THERE` cannot establish that the underlying restriction still exists. Require a capability check and a regression where the restriction disappears while the recorded reason remains unchanged.

8. **P2.** The proof does not establish that every Windows part tests the same build. Path: Windows jobs download incomplete, incorrect or independently rebuilt artifacts. Evidence: traced §33 lines 1397-1398 against `tests/test_window.py:88-112` and `tests/test_store.py:17-19`. Logging the application executable's digest at build time does not establish the identity of the test executables consumed by each job. Require a candidate-bound artifact manifest, verification by each consumer and a negative test for a missing or mismatched executable.

9. **P2.** The final checkpoint cannot prove the required GitHub outcome reliably. Path: an earlier status poll consumes the completed run, or GitHub reports a skipped check. Evidence: traced §33 line 1405 against `scripts/ci_status.py:63,259-265,346-355`. `--since-last` reports newly observed results and treats skipped and neutral conclusions as green. Require a repeatable lookup of `build.yml` for the exact candidate SHA with a completed `success` conclusion and the required jobs executed.

10. **P2.** The checkpoint conflates local unit tests with remote failure demonstrations. Path: the builder executes the prescribed checkpoint after the proof branch has been deleted. Evidence: traced §33 lines 1393, 1396, 1401 and 1405. The proposed local tests have no specified mechanism to exercise a compiler failure, hosted timeout or failed GitHub job. Separate executable local fault fixtures from candidate-bound remote evidence and identify which check proves each acceptance condition.

11. **P3.** The comparator inventory is incorrect. At §33 line 1375, `tests/test_window.py:105,1164,1222` contains three tests marked `WSL native comparator`, not six. Correct the inventory and identify the intended tests by name.

12. **P3.** The documentation check accepts an incomplete guide. At §33 line 1402, checking excluded names alone permits missing exclusion reasons, platform coverage and instructions for running excluded tests locally. Require the guide test to verify those details against the actual workflow and exclusion table.

LENS plan: findings
HIGHEST: P1
PLAN: gaps
OVERALL: needs-attention
