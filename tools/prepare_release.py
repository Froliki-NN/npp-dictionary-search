"""Repackage tested DLL bytes with updated documentation; never rebuild or substitute DLLs."""
import hashlib
from pathlib import Path
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = "0.2.0"

def normalized(data):
    # Git checkout on the Windows runner may normalize line endings.
    return data.replace(b"\r\n", b"\n")

def main():
    for arch in ("x64", "x86"):
        artifact = ROOT / "tested" / arch
        binary = artifact / f"DictionarySearch-v{VERSION}-{arch}.zip"
        source = artifact / f"DictionarySearch-v{VERSION}-source.zip"
        expected = {}
        for line in (artifact/"SHA256SUMS.txt").read_text().splitlines():
            digest, name = line.split("  ", 1)
            expected[name] = digest
        for path in (binary, source):
            assert hashlib.sha256(path.read_bytes()).hexdigest() == expected[path.name]
        with zipfile.ZipFile(source) as old:
            for name in old.namelist():
                if name.startswith(("src/", "vendor/", "tests/", "examples/")) or name in (
                    "tools/build-windows.cmd", "tools/build-linux.sh", ".github/workflows/build.yml"
                ):
                    assert normalized((ROOT/name).read_bytes()) == normalized(old.read(name)), (
                        "Code differs from the successful Windows run: " + name
                    )
        with zipfile.ZipFile(binary) as old:
            dll_bytes = old.read("DictionarySearch.dll")
        dll = ROOT/"build"/arch/"DictionarySearch.dll"
        dll.parent.mkdir(parents=True, exist_ok=True)
        dll.write_bytes(dll_bytes)
        subprocess.run([sys.executable, "tools/package_release.py", "--arch", arch,
                        "--dll", str(dll)], cwd=ROOT, check=True)
        with zipfile.ZipFile(ROOT/"dist"/binary.name) as new:
            assert new.read("DictionarySearch.dll") == dll_bytes
        print("PASS unchanged tested DLL and matching source:", arch)
    subprocess.run([sys.executable, "tools/catalog_entry.py", "--repo",
                    "Froliki-NN/npp-dictionary-search", "--author", "Froliki-NN",
                    "--npp-min", "8.6.5"], cwd=ROOT, check=True)

if __name__ == "__main__":
    main()
