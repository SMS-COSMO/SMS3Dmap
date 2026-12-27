from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import tarfile
import urllib.request
from pathlib import Path

VERSION = "11.3"
URL = "https://github.com/phracker/MacOSX-SDKs/releases/download/11.3/MacOSX11.3.sdk.tar.xz"
EXPECTED_SHA256 = "cd4f08a75577145b8f05245a2975f7c81401d75e9535dcffbb879ee1deefcbf4"
ROOT = Path(__file__).resolve().parents[1] / ".tools"


def create_directory_link(link: Path, target: Path) -> None:
    link.parent.mkdir(parents=True, exist_ok=True)
    if os.name == "nt":
        result = subprocess.run(["cmd", "/c", "mklink", "/J", str(link), str(target)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            raise RuntimeError(result.stdout.decode("mbcs", errors="replace"))
    else:
        os.symlink(target, link, target_is_directory=True)


def main() -> int:
    archive = ROOT / f"MacOSX{VERSION}.sdk.tar.xz"
    sdk = ROOT / f"MacOSX{VERSION}.sdk"
    if (sdk / ".sms-sdk-complete").is_file():
        print(f"MacOSX SDK 已存在：{sdk}")
        return 0
    ROOT.mkdir(parents=True, exist_ok=True)
    if not archive.exists():
        with urllib.request.urlopen(URL, timeout=180) as response, archive.open("wb") as output:
            shutil.copyfileobj(response, output)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if EXPECTED_SHA256 and digest != EXPECTED_SHA256:
        raise RuntimeError(f"MacOSX SDK SHA-256 校验失败：{digest}")

    links: list[tuple[Path, Path, bool]] = []
    with tarfile.open(archive, "r:xz") as tar:
        for member in tar.getmembers():
            if f"MacOSX{VERSION}.sdk/usr/share/man/" in member.name:
                continue
            destination = ROOT / member.name
            destination.resolve().relative_to(ROOT.resolve())
            if member.isfile():
                destination.parent.mkdir(parents=True, exist_ok=True)
                source = tar.extractfile(member)
                if source is None:
                    raise RuntimeError(member.name)
                with source, destination.open("wb") as output:
                    shutil.copyfileobj(source, output)
            elif member.issym() or member.islnk():
                target = (destination.parent / member.linkname) if member.issym() else ROOT / member.linkname
                links.append((destination, target, member.issym()))

    pending = links
    while pending:
        remaining = []
        progressed = False
        for link, target, is_symlink in pending:
            if not target.exists():
                remaining.append((link, target, is_symlink))
                continue
            link.parent.mkdir(parents=True, exist_ok=True)
            if link.exists():
                progressed = True
                continue
            if target.is_dir():
                create_directory_link(link, target.resolve())
            else:
                shutil.copy2(target, link)
            progressed = True
        if not progressed:
            raise RuntimeError("无法解析 SDK 链接：" + ", ".join(str(link) for link, _, _ in remaining))
        pending = remaining

    sdk.mkdir(parents=True, exist_ok=True)
    (sdk / ".sms-sdk-complete").write_text(digest, encoding="ascii")
    archive.unlink()
    print(f"MacOSX SDK 安装完成：{sdk}（SHA-256 {digest}）")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
