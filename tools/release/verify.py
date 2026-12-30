"""在仓库之外核对下载件。清单验证文件一致性，不能证明发布者身份。"""

import argparse
from hashlib import sha256
from pathlib import Path
import re


def checksums(directory, version):
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("Expected a numeric release version")
    records = {}
    for extension in ("zip", "tar.gz"):
        name = f"x76c-style-core-{version}-source.{extension}"
        records[name] = sha256((directory / name).read_bytes()).hexdigest()
    return records


def render(records):
    return "".join(f"{digest}  {name}\n" for name, digest in records.items()).encode("ascii")


def verify(directory, version, originals=None):
    records = checksums(directory, version)
    contents = (directory / "SHA256SUMS").read_bytes()
    # 按约定的两份实际文件重建整张清单，不能让下载的清单决定检查哪些文件。
    if contents != render(records):
        raise ValueError("SHA256SUMS does not match the two expected archives")
    records["SHA256SUMS"] = sha256(contents).hexdigest()
    if originals is not None:
        if directory.samefile(originals):
            raise ValueError("Expected an independent directory of originals")
        for name in records:
            if (originals / name).read_bytes() != (directory / name).read_bytes():
                raise ValueError(f"File differs from original: {name}")
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version")
    parser.add_argument("directory", type=Path)
    parser.add_argument("--originals", type=Path)
    args = parser.parse_args()
    verify(args.directory, args.version, args.originals)
    print("SHA256SUMS: both files match")
    if args.originals:
        print("All three files match the originals")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        raise SystemExit(str(error))
