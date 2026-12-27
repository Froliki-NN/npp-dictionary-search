# Verification — Dictionary Search 0.2.0

Updated: 2026-12-27. Status: publication candidate, not an approved catalog release.

## Executed locally

- Portable C++17 core: 34 scenarios passed with GCC and warnings treated as errors.
- One scenario compares 2,000 deterministic randomized cases against an independent
  brute-force matcher, across case and whitespace options.
- The same 34 scenarios passed AddressSanitizer and UndefinedBehaviorSanitizer.
  LeakSanitizer was disabled because of the execution environment's ptrace restriction;
  leak checking is not claimed.
- Real CSV/text/HTML fixtures: all four per-rule counter comparisons passed, with
  TXT totals 9/8 and HTML totals 12/11 (insensitive/sensitive).
- New regressions cover punctuation in single-column CSV, ambiguous delimiter
  detection, inconsistencies after row 40 and literal HTML-source matching.
- The native 50,000-rule benchmark returned the three expected matches. Timing
  describes only the local Linux execution; raw environment logs are not published.
- x64 and x86 DLL cross-builds completed using official llvm-mingw 20261215 (UCRT),
  with -Wall -Wextra -Wpedantic -Werror and static C++ runtime linkage.
- The compiler archive SHA-256 matched the digest of the official GitHub release asset.
- Both PE files were checked for architecture, six required exports and imports.
- Both DLLs passed direct RT_DIALOG verification of all 21 non-ASCII labels.
- Per-architecture release ZIPs were checked for DLL root placement and correct
  architecture/version. Checksums were generated from their exact bytes.

## Executed on GitHub Actions

Run: https://github.com/Froliki-NN/npp-dictionary-search/actions/runs/51946981754
Tested source commit: c5e328465fcfba2f4a0d9e726a796718bcb60813.
All three jobs completed successfully: portable, Windows x64 and Windows x86.

The Windows jobs ran MSVC compilation, 34 core scenarios, 2,000 randomized
comparisons, all four example-file checks, LoadLibrary/FreeLibrary, six required
exports, nine command records, Unicode ABI and all 21 non-ASCII dialog labels.
The portable job also ran AddressSanitizer/UndefinedBehaviorSanitizer successfully.
Release packaging reuses exactly those tested DLL bytes and checks that compiled
source files still match that commit (allowing Git line-ending normalization).

## User-reported Windows verification — 2026-12-27

The tester confirmed plugin operation in Notepad++ 8.9.9.1 x64 and, on a second
computer, 8.9.9.1 x86. The tester also confirmed the described local-list/debug
Plugins Admin procedure: installation, removal and reinstallation on both
architectures. These are user-reported results, not an independently observed
GUI session. Per-case GUI logs and the exact debug executable build were not
separately supplied.

The catalog minimum is narrowed from the unverified 8.6.5 target to 8.9.9.1.
The x64/x86 DLLs and installer ZIPs are unchanged. Metadata in the original
release assets records the earlier draft; use the live catalog PR for the
updated minimum: https://github.com/notepad-plus-plus/nppPluginList/pull/1354

## Scope and limitations

- Earlier Notepad++ releases and future releases were not tested.
- Reinstallation does not establish an upgrade from an older DictionarySearch
  release; that scenario is not claimed for this initial public version.
- The detailed Windows checklist remains a regression guide. The user report
  does not supply an individual result for every edge case on that list.
- Antivirus scanning, signing and external security review are not claimed.
- Catalog acceptance remains the maintainers' decision. The plugin is not yet
  included in the official Plugins Admin list.

Packaged documentation describes the checks available at publication time;
this live report records the subsequent user verification. Raw local environment
logs are not published.
