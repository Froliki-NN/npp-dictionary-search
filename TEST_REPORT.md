# Verification — Dictionary Search 0.2.0

Date: 2026-12-26. Status: publication candidate, not an approved catalog release.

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
  is in verification/core-tests.log and describes only this Linux execution.
- x64 and x86 DLL cross-builds completed using official llvm-mingw 20261215 (UCRT),
  with -Wall -Wextra -Wpedantic -Werror and static C++ runtime linkage.
- The compiler archive SHA-256 matched the digest of the official GitHub release asset.
- Both PE files were checked for architecture, six required exports and imports.
- Both DLLs passed direct RT_DIALOG verification of all 21 non-ASCII labels.
- Per-architecture release ZIPs were checked for DLL root placement and correct
  architecture/version. Checksums were generated from their exact bytes.

## Reviewed, but not executed inside Notepad++

The Replace All fix handles NPPN_GLOBALMODIFIED using BufferID from hwndFrom as
specified by the vendored Notepad++ header. Normal edits, buffer changes, import
replacement and options changes invalidate previous results in the existing design.
Review alone does not verify interaction with the editor.

## Pending

- Windows MSVC build and DLL runtime smoke tests; the supplied x86/x64 GitHub Actions
  workflow is prepared; execution results must be recorded after its first run.
- Real Notepad++ integration: docking, theme switching, dialogs, selections, byte
  positions, notifications, cancellation, exports and shutdown.
- Declared oldest/newest Notepad++ compatibility and debug Plugins Admin
  install/update/remove tests (see docs/WINDOWS_CHECKS.md).
- Antivirus scanning, signing and external security review have not been performed.
- Public repository created: https://github.com/Froliki-NN/npp-dictionary-search
- No release or upstream pull request has been created yet.

Raw local evidence is in verification/. A successful cross-build or resource test
must not be described as successful Windows runtime or Plugins Admin testing.
