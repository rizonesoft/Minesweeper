# D01 T01 §34: the website

## Plan self-check:

1. The live pages are compared byte for byte with the ones that were built (`tools/site/live.py` of the kit), and the checkpoint wants a failure against a copy with one changed byte. `test_the_website` of `tests/test_readme.py` holds what is this program's own: its board in light and dark, its texts, each page of the guide, the address and the social picture.
2. The kit writes the site into a folder of its own and refuses one that holds something else. An address that does not answer, or a certificate that is not good, is told by name and is not a pass. A run that fails publishes nothing, so the site before it stays.
3. The kit shows still pictures, so the item no longer asks for a moving hero, and the workflow is called `site.yml` as the kit does. Both corrections stand at their items.
4. Read from the SDK at the pin: `tools/program_pages.py` has `site` with `--out` and `--check`, `check` with `--live`, and `.github/workflows/program-site.yml` builds, audits, publishes and compares. It takes the kit at the commit of `sdk.json`.
5. Checked today: GitHub Pages and the DNS of `minesweeper.impossibleos.co` are set, `page.address` of `app.json`, the pages of `docs/guide`, `docs/building.md`, and the dependency §31.
6. The first page of the guide is called `start.md` instead of `README.md`, because the kit makes a page of each file by its name. `tests/test_guide.py` and the links in `README.md` change with it, and a link that leads nowhere fails there.
7. A missing picture, a page of the guide that is not made, another address, a picture that differs from `docs/screenshots` and anything that moves by itself each fail.
8. The workflow publishes one after the other (`concurrency` of the kit). The repair runs first, and the build takes `main` as it is after it.
9. The site is made of text and PNG files with LF on both systems; the same commands work in WSL and on Windows.
10. The kit refuses an address that is no address of a site and a commit that is none, reads no path from outside of the program and writes only below its folder.
11. Each item names its file or address, an end that can fail and a cheaper substitute.
12. Without a network the build uses the last good copy of the family list, and says so. A failed publication is done again by the next push or by hand.
13. The threat model names the browsers, keyboard and screen reader, pages without scripts, nothing loaded from other hosts and no input, and GitHub or the family list out of reach.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-24T14:02:53Z
- Candidate: fe6779a0313ac8c20aca8189337778286cdb3a4f
- Effort: medium
- Lenses: plan
- Lines: 20
- Digest: 9900452a8dd5ed3b

1. **P1.** The threat model excludes input the website actually accepts. §34:1541. Path: Visitors type searches, choose a theme and return with stored preferences. Evidence: traced pinned SDK `site/app.js:5-9,34-87` and `site/program/page.html:9`. Include search input, unavailable or malformed search data, browser storage refusal, and untrusted external responses. Require safe handling and recovery tests.

2. **P1.** The Building page can be missing while publication passes. §34:1546-1547,1551,1556. Path: A visitor follows Building from the guide to learn how to install the unreleased game. Evidence: traced `docs/guide/start.md:3`, pinned SDK `tools/program_site.py:150-153,160-161,211-219` and `tools/site/live.py:27-40`. The kit converts Building into a GitHub link and generates pages only from `docs/guide`. Require a published Building page sourced from `docs/building.md`, working navigation to it and an independent expected-page inventory that fails when any required page is omitted.

3. **P1.** Keeping the last good publication has no acceptance test. §34:1541,1547,1551,1556. Path: GitHub becomes unavailable, the family list cannot be read, a build runs out of disk space or deployment verification fails. Evidence: traced `.github/workflows/site.yml:22-29` and pinned SDK `.github/workflows/program-site.yml:104-130`. Verification occurs after deployment. Require failed builds to leave the previous publication intact, define recovery from a failed post-deployment comparison and exercise both paths against a known good publication.

4. **P2.** Script-free visitors can encounter unusable controls. §34:1541,1552. Path: A phone or desktop visitor disables JavaScript. Evidence: traced pinned SDK `site/program/header.html:2-4`, `site/style.css:38-39`, `site/app.js:5-32` and `tools/site/a11y/audit.mjs:91-106`. The narrow-screen fallback exposes navigation, but the audit never disables scripts. Require usable navigation, readable documentation and code, automatic theme selection and no dead search, theme or copy controls with scripts disabled.

5. **P2.** Search and clipboard behaviour lack complete proof. §34:1552,1556. Path: A visitor searches for a guide topic, gets no matches, loses access to the search index or copies a build command. Evidence: traced pinned SDK `site/app.js:12-21,48-87` and `tools/site/a11y/audit.mjs:148-175,178-200`. The program audit accepts its own selected URL and exercises clipboard refusal only. Require independently expected search destinations, loading, empty, failure and retry states, keyboard dismissal and focus recovery, and clipboard success with exact content read-back.

6. **P2.** The hero can show the wrong board or theme without failing the checkpoint. §34:1550,1556. Path: A visitor opens the site in dark mode or changes the theme. Evidence: traced pinned SDK `tools/program_site.py:108-122,128-133` and `tools/site/a11y/audit.mjs:131-143`. The audit checks the background colour, not which screenshot is visible. Assert the expected capture, matching accessible description, single visible theme variant and correct selection after switching and reloading.

7. **P2.** The promised live visitor checks exceed what the workflow runs. §34:1552,1556. Path: A published external link breaks, social metadata points to the wrong image or the sitemap omits a required page. Evidence: traced pinned SDK `.github/workflows/program-site.yml:84-89,127-130`, `tools/program_site.py:229-246` and `tools/site/live.py:43-79`. The accessibility audit runs locally in Chromium and live verification compares bytes. Require explicit external-link checks, semantic social-card and sitemap assertions, and representative supported browser coverage. Plant failures for each required check.

8. **P2.** Family registration can remain incomplete despite a successful kit check. §34:1545,1553,1556. Path: Visitors reach Minesweeper through the SDK family directory. Evidence: ran `python3 tools/sdk_ready.py --pinned site-kit`, which returned `ready`, while the pinned SDK's `site/family.json` records Minesweeper with `"site": null`. Traced SDK `tools/program_pages.py:447-448`, which checks repository membership only. Require an SDK-owned address update, adoption of the resulting pin and verification of the rendered family link alongside README and GitHub About.

LENS plan: findings
HIGHEST: P1
PLAN: gaps
OVERALL: needs-attention

- Fixed: plan finding 1 (P1) -- the threat model names the search word, the kept choice of light or dark, a list that is missing or broken, and a clipboard, storage or scripts that are refused.
- Fixed: plan finding 2 (P1) -- building stays on GitHub beside the source that it needs, and the item says that the site links to it; it also wants a page for each file of `docs/guide`, so one that is left out fails.
- Fixed: plan finding 3 (P1) -- the section says how the last good site is kept, and its item wants a build with a picture missing to end before anything is published.
- Fixed: plan finding 4 (P2) -- a visit without scripts is part of the item "Check it as a visitor".
- Fixed: plan finding 5 (P2) -- so are a word of each page that has to lead there, a word that is nowhere, a list that cannot be loaded, and the copied command.
- Fixed: plan finding 6 (P2) -- the picture that is seen first is held against the file of this program in each theme, also after a change and a reload.
- Fixed: plan finding 7 (P2) -- links to other sites, the social card, the sitemap and three engines are part of the visit.
- Fixed: plan finding 8 (P2) -- the item wants the family's page on the SDK's own site to lead there.
