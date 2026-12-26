# Verification summary

Local checks completed for the 0.2.0 candidate:

- 34 portable core scenarios passed.
- 2,000 randomized comparisons passed against an independent matcher.
- AddressSanitizer and UndefinedBehaviorSanitizer checks passed; leak checking was not performed.
- Synthetic text fixture: 9 case-insensitive and 8 case-sensitive matches.
- Synthetic HTML-source fixture: 12 case-insensitive and 11 case-sensitive matches.
- x64 and x86 cross-builds completed; required DLL exports and dialog strings were checked.

Raw local environment logs are not included in the public repository. Windows x64/x86 build, DLL loading, core and resource tests subsequently passed:
https://github.com/Froliki-NN/npp-dictionary-search/actions/runs/51946981754
Full Notepad++ host integration remains pending.
See TEST_REPORT.md at the repository root and GitHub Actions for subsequent results.
