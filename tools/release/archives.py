"""从指定提交制作两种源码归档；按 Git 原件逐一核对，不从当前工作树打包。"""

import argparse
from io import BytesIO
import json
from pathlib import Path
import re
import stat
import subprocess
import tarfile
import tempfile
import zipfile

from source import check_tree, manifest, read_sources
from verify import checksums, render, verify


def project_version(files):
    # 不执行待交付的工程脚本。根工程改用非字面版本时须重新审阅此规则。
    declaration = rb"^\s*project\(X76CStyleCore\s+VERSION\s+(\d+\.\d+\.\d+)\s+LANGUAGES\s+CXX\s*\)"
    matches = re.findall(declaration, files.get("CMakeLists.txt", b""), re.MULTILINE)
    if len(matches) != 1:
        raise ValueError("Expected a single literal X76CStyleCore project version")
    return matches[0].decode("ascii")


def write_archives(directory, base, files):
    directory.mkdir()
    with zipfile.ZipFile(directory / f"{base}-source.zip", "x", zipfile.ZIP_DEFLATED) as zipped, \
            tarfile.open(directory / f"{base}-source.tar.gz", "x:gz") as packed:
        for name, data in files.items():
            path = f"{base}/{name}"
            zipped.writestr(path, data)
            entry = tarfile.TarInfo(path)
            entry.size = len(data)
            packed.addfile(entry, BytesIO(data))


def unpack(archive, base, files, root):
    # 只落盘已与 Git 条目逐字节比对的普通文件，不让归档控制输出路径。
    remaining = {f"{base}/{name}": name for name in files}
    is_zip = isinstance(archive, zipfile.ZipFile)
    for entry in archive.infolist() if is_zip else archive:
        if is_zip:
            path = entry.filename
            regular = not entry.is_dir() and stat.S_IFMT(entry.external_attr >> 16) in (0, stat.S_IFREG)
            size = entry.file_size
        else:
            path, regular, size = entry.name, entry.isfile(), entry.size
        if not regular or path not in remaining:
            raise ValueError(f"Unexpected or duplicate entry: {path}")
        name = remaining.pop(path)
        if size != len(files[name]):
            raise ValueError(f"Wrong size: {path}")
        with archive.open(entry) if is_zip else archive.extractfile(entry) as stream:
            data = stream.read()
        if data != files[name]:
            raise ValueError(f"Wrong contents: {path}")
        target = root / base / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    if remaining:
        raise ValueError(f"Archive missing: {next(iter(remaining))}")
    check_tree(root / base, files)


def check_archives(directory, base, files):
    with tempfile.TemporaryDirectory() as temp:
        first = Path(temp) / "zip"
        second = Path(temp) / "tar"
        with zipfile.ZipFile(directory / f"{base}-source.zip") as archive:
            unpack(archive, base, files, first)
        with tarfile.open(directory / f"{base}-source.tar.gz", "r:gz") as archive:
            unpack(archive, base, files, second)
        for name in files:
            if (first / base / name).read_bytes() != (second / base / name).read_bytes():
                raise ValueError(f"Archives differ: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("build", "check"))
    parser.add_argument("commit")
    parser.add_argument("version")
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    files = read_sources(args.commit)
    version = project_version(files)
    if version != args.version:
        raise ValueError(f"Project version is {version}, requested {args.version}")
    base = f"x76c-style-core-{version}"
    metadata = manifest(args.commit, files)
    metadata["version"] = version
    output = args.directory
    if args.action == "build":
        if output.exists():
            raise ValueError(f"Output already exists: {output}")
        output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=output.parent) as temp:
            stage = Path(temp) / "trial"
            stage.mkdir()
            write_archives(stage / "assets", base, files)
            check_archives(stage / "assets", base, files)
            assets = stage / "assets"
            (assets / "SHA256SUMS").write_bytes(render(checksums(assets, version)))
            metadata["attachments"] = verify(assets, version)
            record = json.dumps(metadata, ensure_ascii=False, indent=2)
            (stage / "manifest.json").write_text(record + "\n", encoding="utf-8")
            stage.rename(output)
    else:
        check_archives(output / "assets", base, files)
        metadata["attachments"] = verify(output / "assets", version)
        if json.loads((output / "manifest.json").read_bytes()) != metadata:
            raise ValueError("Manifest does not match the selected commit and version")
    print(f"Verified {args.commit} {base}: {len(files)} files per archive")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError, tarfile.TarError, zipfile.BadZipFile) as error:
        raise SystemExit(str(error))
