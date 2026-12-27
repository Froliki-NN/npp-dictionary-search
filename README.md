# Dictionary Search for Notepad++

Find words and phrases from a user-supplied CSV dictionary in text and HTML source.
Import a dictionary, search the active document or a selection, highlight matches,
navigate to their locations, and optionally export a text report.

Version **0.2.0** — publication candidate. Not yet listed in Plugins Admin.
The current user interface is Russian; documentation is available in English and
[Russian](README_RU.md). No dictionary is bundled except synthetic examples.

## Features

- CSV/TSV import with encoding, delimiter, column and header selection and preview.
- UTF-8, Windows-1251 and UTF-16 LE/BE dictionary input.
- Explicit **Single column / Одна колонка** mode for phrases containing commas or semicolons.
- Literal substring search, preserving leading and trailing spaces in dictionary entries.
- Optional case sensitivity and whitespace normalization.
- Dockable results with line, character position, context and match highlighting.
- Background search with cancellation; edits invalidate previous results.
- Light and dark appearance follows the Notepad++ theme.
- Explicit UTF-8 TXT report export. No network calls or external services.

## Matching semantics

| Dictionary entry | Behavior |
| --- | --- |
| `cat` | Matches `cat`, `catalog` and `bobcat`. |
| ` cat ` | Requires an actual space before and after `cat`. Does not match `cat!`, `catalog`, or the start/end of a document without those spaces. |
| `blue sky` | Matches the literal phrase. |
| `C++` | Literal text, not a regular expression. |

CSV quotation marks delimit fields; they are not part of the rule. To include a
literal quotation mark inside a quoted field, double it. No spaces are trimmed.
Disable **First row is a header / Первая строка — заголовок** for a headerless file.
Automatic delimiter detection requires a consistent column count across nonempty
records. Ambiguous input is rejected with a request for an explicit delimiter or
single-column mode; punctuation is never silently discarded.

By default, matching ignores case using Unicode lowercase mappings. This is not
full Unicode case folding or accent normalization; `е` and `ё` remain distinct.
Whitespace normalization is opt-in: whitespace runs (including tabs, newlines and
NBSP) become one space in both text and patterns. This does not add boundary spaces.
Overlapping matches and matches from different rules are counted independently.

**HTML is searched as source code**, including tags, attributes, comments, scripts
and styles. HTML entities are not decoded; words split across tags are not joined.
The plugin neither renders HTML nor executes it.

## Installation

Target: Windows 10/11, Notepad++ 8.9.9.1 or newer, matching x64 or x86 architecture.
The tester confirmed operation and Plugins Admin install/remove/reinstall on
Notepad++ 8.9.9.1 for both x64 and x86. Earlier host versions are not claimed.
ARM64 is not supplied. See [TEST_REPORT.md](TEST_REPORT.md) for completed checks.

1. Download the ZIP matching **Notepad++**, which may differ from the OS architecture.
2. Close Notepad++.
3. Place `DictionarySearch.dll` inside `plugins/DictionarySearch/` alongside the
   Notepad++ executable. Keep the DLL and folder names identical.
4. Restart Notepad++ and open **Plugins → Dictionary Search**.

This is a new plugin identity. When migrating from the private prototype, close
Notepad++ and remove its old plugin folder to avoid loading both implementations.
The dictionary is not persisted, so import it again.

## Quick test

Import `examples/dictionary.csv` using UTF-8, column 1, and a header row. Open
`examples/sample.txt` and run **Проверить вкладку**. Expected: **9 matches** with
default options and **8** with case sensitivity. For `examples/sample.html`, expect
**12** and **11** respectively. These totals include HTML attributes and comments.
Double-click a result to navigate; export the TXT report only when needed.

## Limits and data handling

CSV: 10 MiB, 150,000 data records plus a header, 500 columns. Dictionary: 100,000
unique rules and 1,000,000 total rule characters. Document: 16 MiB.
The first 10,000 matches have details and highlighting; counters include all matches
until the 20-million safety limit, which aborts rather than returns a complete result.
One ordinary selection is supported; rectangular/multiple selections are rejected.

The plugin runs inside Notepad++ with its process permissions; it is not sandboxed.
It reads the chosen dictionary and a snapshot of the active document. Selection
search still reads the complete active document for coordinates and context.
No dictionary, document, path or preference is persisted by the plugin. Explicit
report export writes file paths, matching rules and text excerpts. Notepad++ may
independently keep its own sessions, backups and crash dumps. See [SECURITY.md](SECURITY.md).

## Build and contribute

[BUILD.md](BUILD.md) contains native tests, Linux cross-compilation and Windows MSVC
instructions. CI builds both Windows architectures and runs core, fixture, resource,
DLL-loading and package checks. A configured workflow is not evidence that a run passed.
See [docs/RELEASE.md](docs/RELEASE.md) for the publication and catalog submission procedure.

Licensed under GPL-3.0-or-later. Vendored Notepad++ and Scintilla headers retain
their upstream notices; see [NOTICE.md](NOTICE.md) and `vendor/`.
