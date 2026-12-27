# Windows integration regression checklist

On 2026-12-27, the tester confirmed plugin operation and Plugins Admin
installation/removal/reinstallation on Notepad++ 8.9.9.1 x64 and x86. This is a
user-reported result; individual evidence for every case below was not supplied.
See ../TEST_REPORT.md for scope. The list below remains a regression guide.

Record Windows, Notepad++ and plugin versions, architecture and expected/actual
behavior for each item. Run both x64 and x86, with the declared oldest host version
and a recent host. Do not mark these as passed based only on a successful build.

- Load/unload the DLL and open/close/dock/resize the results panel.
- Import the synthetic examples in every supported encoding, with/without BOM.
- Verify single-column mode preserves punctuation; ambiguous Auto requires a choice.
- Check header toggle, column selection, quoted newlines, blank/duplicate rows and errors.
- Verify sample.txt totals 9/8 and sample.html totals 12/11, insensitive/sensitive.
- Check literal boundary spaces, substring rules, selection offsets and normalization.
- Verify highlighting and navigation after emoji, Cyrillic, tabs and multiline matches.
- Verify normal typing and Replace All both invalidate old results.
- Switch tabs and editor views; close a searched buffer; cancel a long search.
- Toggle light/dark themes, including the CSV import dialog; check readable labels.
- Export a UTF-8 report and compare counts and positions; cancel export safely.
- Close Notepad++ during a search and restart. Confirm no dictionary was persisted.
- Test malformed, oversized and empty CSV, large documents and the detail cap.
- Check installation, update and removal using the official debug Plugins Admin procedure.
- Record antivirus results only if actually scanned; a lack of scan is not approval.
