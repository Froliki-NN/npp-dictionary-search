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

### Still pending

Full integration in Notepad++: docking, interactive import, highlighting, theme
switching, edit notifications and Plugins Admin install/update/remove. The target
minimum is Notepad++ 8.6.5; the host-version range has not yet been validated.
Catalog metadata is a draft and must not be merged before these checks complete.
The DLLs are unsigned; no antivirus approval or external security audit is claimed.

### Manual installation

Close Notepad++, extract the matching DLL into
`plugins/DictionarySearch/DictionarySearch.dll`, then restart the editor.
Load `examples/dictionary.csv` (UTF-8, column 1, header enabled).
Expected default totals: 9 matches in `sample.txt`, 12 in `sample.html`.
HTML is searched as raw source, including tags, attributes and comments.
