# Data flow and security

Dictionary Search is a native in-process Notepad++ DLL. The process permissions
also apply to the plugin; there is no additional sandbox or access-control boundary.

Input: an explicitly selected local CSV/TSV file and a snapshot of the active
editor buffer. Selection mode reads the full buffer and searches the selected range.
It does not connect to a database, dictionary service, network endpoint or telemetry
service. HTML is processed as text and is never executed or rendered.

Output: in-memory matches and editor indicators. The only explicit persistent
output is the TXT report chosen by the user, containing source/dictionary paths,
matched rules and source excerpts. The plugin does not save preferences or the
loaded dictionary. This does not prevent host session backups, paging or crash dumps.

The DLLs are unsigned. No antivirus approval, external security audit or complete
Windows integration verification is claimed. Completed local and Windows CI checks are described
in TEST_REPORT.md. Distribution through Plugins Admin would not change these facts.

Do not attach a confidential dictionary, document or report to a public issue.
Report ordinary bugs with a synthetic reproducer, exact versions, architecture,
encoding, import settings and expected/actual results. For sensitive reports, use
the repository owner's private reporting channel if one is enabled after publication.
