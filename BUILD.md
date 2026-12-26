# Build

C++17. Sources: `src/plugin.cpp` (Win32/Notepad++ UI), `src/core.cpp` (portable CSV/Unicode/search), `src/plugin.rc` (dialogs/version), generated Unicode lowercase table (Python Unicode version noted in its header).

## Linux cross-build

Official llvm-mingw release used: 20261215, UCRT, Ubuntu 22.04 x86_64. Download from https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215 and verify its release checksum. The toolchain itself is not included.

```
bash tools/build-linux.sh /absolute/path/to/llvm-mingw/bin
```

The resource compiler must explicitly receive UTF-8 (`--codepage=65001` for windres, `/c65001` for Microsoft rc). The source pragma alone is insufficient in the tested LLVM pipeline. Verify final PE resources with:

```
python3 tests/resource_tests.py build/x64/DictionarySearch.dll build/x86/DictionarySearch.dll
```

Produces `build/x64/DictionarySearch.dll` and `build/x86/DictionarySearch.dll`. C++ runtime linked statically; Windows system/UCRT DLLs remain required.

## Windows

Open the x64 or x86 Native Tools Command Prompt for Visual Studio 2022 with the C++ workload and Windows SDK installed, then run `tools\build-windows.cmd`. Python 3 must also be on PATH for PE-resource verification. This build route is supplied but has not been executed in the development environment. The selected tool prompt determines architecture. The script builds the DLL, runs core and fixture tests, loads/unloads the DLL and verifies dialog resources. GitHub Actions runs this route for both architectures after the repository is connected and pushed.

## Portable tests

```
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -I src src/core.cpp tests/core_tests.cpp -o core_tests
./core_tests
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -I src src/core.cpp tests/example_tests.cpp -o example_tests
./example_tests
```

`tests/dll_smoke.cpp` is a Windows loader/ABI smoke test. Build with the matching architecture and link against user32. For MSVC, use `/utf-8 /std:c++17 /EHsc /MT /I vendor`. Invoke with an absolute DLL path. It checks loading, six exports, Unicode ABI, nine command records, then unloads. It does not replace a Notepad++ integration test.

## Release packaging

Run from the extracted source root, after building and updating TEST_REPORT.md:

```
python3 tools/package_release.py --arch x64 --dll build/x64/DictionarySearch.dll
python3 tools/package_release.py --arch x86 --dll build/x86/DictionarySearch.dll
```

The script checks architecture, DLL identity and version, puts the DLL at the ZIP
root, builds the matching source archive and writes SHA256SUMS.txt. For a Windows
build, pass `build/windows/DictionarySearch.dll` and the selected architecture.
The generated ZIPs are deterministic for identical input bytes. Source code is in
the separate source ZIP; installer ZIPs alone are not build trees.

## Design notes

Aho–Corasick over Unicode scalars, with byte spans retained for Scintilla highlighting. CSV strings never trimmed. Imported rules are immutable during each worker job. Generation IDs, document identity and cancellation prevent applying an obsolete result. Only the UI thread reads/modifies Scintilla. No network libraries. The plugin reserves its indicator through NPPM_ALLOCATEINDICATOR, rather than assuming an unused ID.
