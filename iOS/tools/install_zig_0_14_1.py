from __future__ import annotations

import hashlib
import json
import shutil
import urllib.request
import zipfile
from pathlib import Path

VERSION = "0.14.1"
EXPECTED_SHA256 = "554f5378228923ffd558eac35e21af020c73789d87afeabf4bfd16f2e6feed2c"
ROOT = Path(__file__).resolve().parents[1] / ".tools"


def main() -> int:
    destination = ROOT / f"zig-x86_64-windows-{VERSION}"
    executable = destination / "zig.exe"
    if executable.is_file():
        print(f"Zig {VERSION} 已存在：{executable}")
        return 0

    ROOT.mkdir(parents=True, exist_ok=True)
    with urllib.request.urlopen("https://ziglang.org/download/index.json", timeout=60) as response:
        index = json.load(response)
    package = index[VERSION]["x86_64-windows"]
    if package["shasum"].lower() != EXPECTED_SHA256:
        raise RuntimeError("官方下载索引中的 SHA-256 与预期不一致")

    archive = ROOT / f"zig-{VERSION}.zip"
    print(f"下载 {package['tarball']}")
    with urllib.request.urlopen(package["tarball"], timeout=180) as response, archive.open("wb") as output:
        shutil.copyfileobj(response, output)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != EXPECTED_SHA256:
        archive.unlink(missing_ok=True)
        raise RuntimeError(f"Zig 压缩包 SHA-256 校验失败：{digest}")

    temporary = ROOT / f"extract-{VERSION}"
    if temporary.exists():
        shutil.rmtree(temporary)
    with zipfile.ZipFile(archive) as zipped:
        zipped.extractall(temporary)
    extracted = temporary / destination.name
    if destination.exists():
        shutil.rmtree(destination)
    shutil.move(str(extracted), str(destination))
    shutil.rmtree(temporary)
    archive.unlink()
    print(f"Zig {VERSION} 安装完成：{executable}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
