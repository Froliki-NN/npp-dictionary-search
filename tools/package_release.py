"""Build deterministic per-architecture ZIPs and the corresponding source archive."""
import argparse
import hashlib
from pathlib import Path
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = "0.2.0"

def archive(path, entries):
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as out:
        for name, content in sorted(entries):
            info = zipfile.ZipInfo(name, (2026, 12, 26, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            out.writestr(info, content)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arch", choices=("x64", "x86"), required=True)
    parser.add_argument("--dll", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=ROOT / "dist")
    args = parser.parse_args()
    data = args.dll.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    assert data[:2] == b"MZ" and data[pe:pe+4] == b"PE\0\0"
    machine = struct.unpack_from("<H", data, pe+4)[0]
    assert machine == {"x64": 0x8664, "x86": 0x14c}[args.arch], "Wrong DLL architecture"
    assert "DictionarySearch.dll".encode("utf-16le") in data, "Wrong DLL identity"
    assert VERSION.encode("utf-16le") in data, "Wrong DLL version"
    args.out.mkdir(parents=True, exist_ok=True)
    binary = args.out / f"DictionarySearch-v{VERSION}-{args.arch}.zip"
    entries = [("DictionarySearch.dll", data)]
    for name in ("README.md", "README_RU.md", "LICENSE.txt", "NOTICE.md", "SECURITY.md", "TEST_REPORT.md", "CHANGELOG.md", "BUILD.md"):
        entries.append((name, (ROOT/name).read_bytes()))
    for path in (ROOT/"examples").iterdir():
        if path.is_file(): entries.append(("examples/"+path.name, path.read_bytes()))
    for name in ("SCINTILLA_LICENSE.txt", "NOTEPADPP_LICENSE.txt"):
        entries.append(("vendor/"+name, (ROOT/"vendor"/name).read_bytes()))
    for path in (ROOT/"docs").glob("*.md"):
        entries.append(("docs/"+path.name, path.read_bytes()))
    archive(binary, entries)
    source = []
    for directory in ("src", "vendor", "tests", "tools", "examples", "docs", ".github", "verification"):
        for path in (ROOT/directory).rglob("*"):
            if path.is_file() and "__pycache__" not in path.parts:
                source.append((str(path.relative_to(ROOT)).replace("\\", "/"), path.read_bytes()))
    for path in ROOT.iterdir():
        if path.is_file() and (path.suffix in (".md", ".txt") or path.name in (".gitignore", ".clang-format")):
            source.append((path.name, path.read_bytes()))
    archive(args.out/f"DictionarySearch-v{VERSION}-source.zip", source)
    sums = []
    for path in sorted(args.out.glob(f"DictionarySearch-v{VERSION}-*.zip")):
        with zipfile.ZipFile(path) as check:
            assert check.testzip() is None
        sums.append(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}")
    (args.out/"SHA256SUMS.txt").write_text("\n".join(sums)+"\n", encoding="utf-8")
    print("PASS package", binary.name, "(DLL at ZIP root, architecture/version verified)")

if __name__ == "__main__":
    main()
