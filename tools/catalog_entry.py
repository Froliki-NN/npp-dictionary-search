"""Generate nppPluginList entries from the exact final ZIP bytes. Does not publish."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile
from package_release import VERSION

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", required=True, help="GitHub OWNER/REPOSITORY")
    p.add_argument("--author", required=True)
    p.add_argument("--npp-min", required=True, help="Target minimum; validate host integration before marking the catalog PR ready")
    p.add_argument("--dist", type=Path, default=Path("dist"))
    p.add_argument("--out", type=Path, default=Path("dist/catalog"))
    a = p.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", a.repo):
        p.error("Expected OWNER/REPOSITORY, not a URL")
    if not re.fullmatch(r"\d+(?:\.\d+){1,3}", a.npp_min): p.error("Invalid Notepad++ version")
    a.out.mkdir(parents=True, exist_ok=True)
    for arch in ("x64", "x86"):
        path = a.dist/f"DictionarySearch-v{VERSION}-{arch}.zip"
        with zipfile.ZipFile(path) as z:
            assert "DictionarySearch.dll" in z.namelist(), "DLL must be at ZIP root"
            assert z.testzip() is None
        item = {
            "folder-name": "DictionarySearch",
            "display-name": "Dictionary Search",
            "version": VERSION,
            "npp-compatible-versions": f"[{a.npp_min},]",
            "id": hashlib.sha256(path.read_bytes()).hexdigest(),
            "repository": f"https://github.com/{a.repo}/releases/download/v{VERSION}/{path.name}",
            "description": "Find words and phrases from a user-supplied CSV dictionary in text and HTML source. Literal substring matching, optional case sensitivity and whitespace normalization, highlighting, navigation and TXT export. Local processing. Russian user interface; English and Russian documentation.",
            "author": a.author,
            "homepage": f"https://github.com/{a.repo}",
        }
        (a.out/f"entry.{arch}.json").write_text(json.dumps(item, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")
        print("Generated", a.out/f"entry.{arch}.json")

if __name__ == "__main__": main()
