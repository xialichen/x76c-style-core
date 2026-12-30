"""只从明确给出的 Git 提交导出源码，清单留在交付树之外。"""

import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import subprocess


def git(*args, data=None):
    return subprocess.check_output(["git", "--no-replace-objects", *args], input=data)


def read_sources(commit):
    if not re.fullmatch(r"[0-9a-f]{40}(?:[0-9a-f]{24})?", commit):
        raise ValueError("Expected a full commit ID")
    if git("rev-parse", "--verify", commit + "^{commit}").decode().strip() != commit:
        raise ValueError("Expected a commit, not a tag or abbreviated ID")

    # 直接读跟踪对象，避开暂存区、检出时的换行转换和本机归档配置。
    entries = {}
    for record in git("ls-tree", "-rz", "--full-tree", commit).split(b"\0")[:-1]:
        meta, raw = record.split(b"\t", 1)
        mode, kind, oid = meta.split()
        name = raw.decode("utf-8")
        if mode != b"100644" or kind != b"blob":
            raise ValueError(f"Review non-regular or executable entry: {name}")
        if ("\\" in name or ":" in name or ".git" in name.casefold().split("/")
                or any(part in ("", ".", "..") for part in name.split("/"))):
            raise ValueError(f"Unsupported source path: {name}")
        entries[name] = oid
    if not entries or len({name.casefold() for name in entries}) != len(entries):
        raise ValueError("Empty source tree or case-insensitive path conflict")

    batch = BytesIO(git("cat-file", "--batch", data=b"\n".join(entries.values()) + b"\n"))
    files = {}
    for name, oid in entries.items():
        actual, kind, size = batch.readline().split()
        files[name] = batch.read(int(size))
        if actual != oid or kind != b"blob" or batch.read(1) != b"\n":
            raise ValueError(f"Unexpected Git object: {name}")
    return files


def manifest(commit, files):
    hashes = {name: sha256(content).hexdigest() for name, content in files.items()}
    return {"commit": commit, "files": hashes}


def check_tree(root, files):
    if root.is_symlink() or not root.is_dir():
        raise ValueError(f"Expected source directory: {root}")
    expected = set(files)
    for name in files:
        expected.update(parent.as_posix() for parent in Path(name).parents if parent != Path("."))
    paths = {p.relative_to(root).as_posix(): p for p in root.rglob("*")}
    if expected != paths.keys():
        raise ValueError(f"Unexpected or missing paths: {sorted(expected ^ paths.keys())}")
    for name, path in paths.items():
        if path.is_symlink() or (name not in files and not path.is_dir()):
            raise ValueError(f"Unexpected entry type: {name}")
        if name in files and (not path.is_file() or path.read_bytes() != files[name]):
            raise ValueError(f"Source mismatch: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("export", "check"))
    parser.add_argument("commit")
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    files = read_sources(args.commit)
    source = args.directory / "source"
    record = args.directory / "manifest.json"
    expected = manifest(args.commit, files)
    if args.action == "export":
        if args.directory.exists():
            raise ValueError(f"Export directory already exists: {args.directory}")
        args.directory.mkdir(parents=True)
        for name, content in files.items():
            path = source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        record.write_text(json.dumps(expected, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    if json.loads(record.read_bytes()) != expected:
        raise ValueError("Source manifest does not match commit")
    check_tree(source, files)
    print(f"Verified {args.commit}: {len(files)} files in {source}")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error))
