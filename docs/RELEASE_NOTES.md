Dictionary Search finds words and phrases from a user-supplied CSV dictionary in
text and HTML source, with highlighting, navigation and optional TXT reports.
Processing is local. The interface is Russian; documentation is English and Russian.

This is a **preview release**, not yet listed in Notepad++ Plugins Admin.

### Included

- Separate x64 and x86 installer ZIPs. Choose the architecture of Notepad++.
- DLL at the root of each installer ZIP, documentation and synthetic examples.
- Full source ZIP, SHA-256 checksums and draft catalog metadata.

### Verified

[Build and test run #1](https://github.com/Froliki-NN/npp-dictionary-search/actions/runs/51946981754)
passed all three jobs: Linux, Windows x64 and Windows x86.
Windows checks included MSVC compilation, 34 core scenarios (including 2,000
randomized comparisons), sample-file results, DLL load/unload, required exports,
command records and compiled dialog strings. Linux checks included sanitizers.

The DLL bytes in this release are the exact DLL bytes from that successful run.
The publication job verifies unchanged source code and updates only the packaged
documentation, then generates hashes for the final ZIPs.

### User verification update — 2026-12-27

The tester confirmed plugin operation and Plugins Admin installation, removal
and reinstallation on Notepad++ 8.9.9.1 x64 and x86 (on separate computers).
These results are user-reported; an exact debug build and per-case GUI logs
were not separately provided. Upgrade from an older DictionarySearch release
is not claimed.

The catalog minimum is now 8.9.9.1; the earlier 8.6.5 target was not validated.
The original archives and draft metadata assets are unchanged. Current catalog
metadata is in [PR #1354](https://github.com/notepad-plus-plus/nppPluginList/pull/1354).
See the [live verification report](https://github.com/Froliki-NN/npp-dictionary-search/blob/main/TEST_REPORT.md)
for the latest test scope. Acceptance into the official catalog is pending.
The DLLs are unsigned; no antivirus approval or external security audit is claimed.

### Manual installation

Close Notepad++, extract the matching DLL into
`plugins/DictionarySearch/DictionarySearch.dll`, then restart the editor.
Load `examples/dictionary.csv` (UTF-8, column 1, header enabled).
Expected default totals: 9 matches in `sample.txt`, 12 in `sample.html`.
HTML is searched as raw source, including tags, attributes and comments.
