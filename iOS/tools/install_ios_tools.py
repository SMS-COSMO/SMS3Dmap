"""Prepare local SDK and LLVM linker for the Windows build."""
from __future__ import annotations

import hashlib
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / ".tools"
NAME = "iPhoneOS16.5.sdk"
URL = f"https://github.com/theos/sdks/releases/download/master-146e41f/{NAME}.tar.xz"
SHA256 = "5e0fd3f01266cce4ce012d4a99b38eb56578fca40d09edc81cd83dee958202fb"
LLVM = "LLVM-20.1.8-win64.exe"
LLVM_URL = f"https://github.com/llvm/llvm-project/releases/download/llvmorg-20.1.8/{LLVM}"
LLVM_SHA256 = "3197846a2b19063687dd56e93e34cd941e3548d907f23a6131571321bdf9fe7b"
LINKER_SHA256 = "6590ac0122cd5e11fcd05cc9cd5b7ad01cb89961487b9b81c4330fb59abcb5d9"


def check_hash(path: Path, expected: str) -> None:
    digest = hashlib.sha256()
    with path.open("rb") as src:
        for chunk in iter(lambda: src.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != expected:
        raise ValueError(f"SHA-256 不符，请检查 {path}")


def install_linker() -> None:
    dest = ROOT / "llvm-20.1.8" / "ld64.lld.exe"
    if dest.is_file():
        check_hash(dest, LINKER_SHA256)
        print(f"使用已有链接器 {dest}")
        return
    sevenzip = shutil.which("7z") or r"C:\Program Files\7-Zip\7z.exe"
    if not Path(sevenzip).is_file():
        raise FileNotFoundError("首次提取 LLVM 需要 7-Zip，请安装 7-Zip 或用 --linker 指定已有 ld64.lld.exe。")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        archive = ROOT / LLVM
        if not archive.is_file():
            archive = Path(tmp) / LLVM
            print("下载 LLVM 20.1.8，仅提取链接器，不运行安装程序。")
            with urllib.request.urlopen(LLVM_URL, timeout=180) as response, archive.open("xb") as out:
                shutil.copyfileobj(response, out)
        check_hash(archive, LLVM_SHA256)
        subprocess.run([sevenzip, "e", str(archive), "-o" + tmp, r"bin\ld64.lld.exe"], check=True)
        linker = Path(tmp) / dest.name
        check_hash(linker, LINKER_SHA256)
        linker.rename(dest)
    print(f"链接器已就绪 {dest}")


def install_sdk() -> None:
    dest = ROOT / "sdk" / NAME
    if dest.is_dir():
        print(f"使用已有 SDK {dest}")
        return
    dest.parent.mkdir(parents=True, exist_ok=True)
    archive = ROOT / f"{NAME}.tar.xz"
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        source = archive
        if not source.exists():
            source = Path(tmp) / archive.name
            with urllib.request.urlopen(URL, timeout=120) as response, source.open("xb") as out:
                shutil.copyfileobj(response, out)
        check_hash(source, SHA256)
        if source != archive:
            source.replace(archive)
        sdk = Path(tmp) / NAME
        with tarfile.open(archive, "r:xz") as tar:
            for member in tar:
                path = Path(tmp) / member.name
                if not path.resolve().is_relative_to(sdk.resolve()):
                    raise ValueError(member.name)
                if member.isdir():
                    continue
                path.parent.mkdir(parents=True, exist_ok=True)
                if member.issym():
                    # prepare_sdk_overlay.py resolves these without Windows symlink privileges.
                    path.write_text(member.linkname, encoding="ascii")
                elif member.isfile():
                    with tar.extractfile(member) as src, path.open("wb") as out:
                        shutil.copyfileobj(src, out)
                else:
                    raise ValueError(member.name)
        sdk.rename(dest)
    print(f"SDK 已就绪 {dest}")


if __name__ == "__main__":
    install_sdk()
    install_linker()
