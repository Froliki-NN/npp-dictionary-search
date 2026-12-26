# Changelog

## 0.2.0 — publication candidate

- Present the plugin as general dictionary-based search in text and HTML source.
- Rename the DLL/folder to DictionarySearch and the display name to Dictionary Search.
- Add explicit single-column CSV import, preserving punctuation in phrases.
- Reject ambiguous automatic delimiter detection and inspect all records, not just 40.
- Clear stale import previews when decoding or parsing fails.
- Invalidate matches after Notepad++ Replace All (NPPN_GLOBALMODIFIED).
- Add English/Russian documentation, synthetic examples, release packaging, catalog
  entry generation and a Windows x64/x86 CI workflow.

The prototype's explicit UTF-8 resource compilation fix, literal-space semantics,
CSV encoding support and search behavior are retained.
