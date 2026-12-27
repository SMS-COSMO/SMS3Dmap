#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Build the web app and publish artifacts to the GitHub Pages repository.

Usage:
  deploy_github.bat                # build + deploy
  deploy_github.bat --skip-build   # publish current dist/ (and index/sw)
  deploy_github.bat --no-push      # build/copy/commit locally, do not push

Published files: index.html, sw.js, dist/*, .nojekyll
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PUBLISH_REPO = ROOT.parent / 'SMS3Dmap-web'
REMOTE_URL = 'https://github.com/lisirui-Ray/SMS3Dmap-web.git'
BRANCH = 'main'
PUBLIC_URL = 'https://lisirui-ray.github.io/SMS3Dmap-web/'
LOCAL_PROXY_PORTS = (7897, 7890, 10809, 10808, 1080, 2080)


def detect_local_proxy():
    """如果环境没有配置代理，尝试发现本机常见的 Clash/V2Ray 混合端口。"""
    if any(os.environ.get(k) for k in ('HTTPS_PROXY', 'https_proxy', 'HTTP_PROXY', 'http_proxy', 'ALL_PROXY', 'all_proxy')):
        return None
    for port in LOCAL_PROXY_PORTS:
        try:
            with socket.create_connection(('127.0.0.1', port), timeout=0.3):
                return f'http://127.0.0.1:{port}'
        except OSError:
            pass
    return None


def git_env_with_proxy():
    env = os.environ.copy()
    proxy = detect_local_proxy()
    if proxy:
        print(f'Using local proxy: {proxy}', flush=True)
        for key in ('HTTPS_PROXY', 'HTTP_PROXY', 'ALL_PROXY', 'https_proxy', 'http_proxy', 'all_proxy'):
            env.setdefault(key, proxy)
    return env


def run(cmd, cwd=None, check=True, capture=False, env=None):
    print('>', ' '.join(str(x) for x in cmd), flush=True)
    result = subprocess.run(
        cmd, cwd=str(cwd) if cwd else None, text=True,
        encoding='utf-8', errors='replace',
        capture_output=capture, env=env,
    )
    if not capture:
        if result.stdout:
            print(result.stdout, end='')
        if result.stderr:
            print(result.stderr, end='', file=sys.stderr)
    if check and result.returncode != 0:
        raise SystemExit(f'Command failed ({result.returncode}): ' + ' '.join(str(x) for x in cmd))
    return result


def make_version(index_text: str, sw_text: str) -> tuple[str, str, str]:
    index_pat = re.compile(r"(const SW_CACHE_NAME\s*=\s*)'[^']*'")
    sw_pat = re.compile(r"(const CACHE_NAME\s*=\s*)'[^']*'")
    if not index_pat.search(index_text):
        raise SystemExit('index.html: const SW_CACHE_NAME not found')
    if not sw_pat.search(sw_text):
        raise SystemExit('sw.js: const CACHE_NAME not found')
    index_norm = index_pat.sub(r"\1'sms3d-web-BASE'", index_text)
    sw_norm = sw_pat.sub(r"\1'sms3d-web-BASE'", sw_text)
    digest = hashlib.sha256()
    for rel in ('dist/sms3d.js', 'dist/sms3d.wasm', 'dist/sms3d.data', 'dist/web-enhanced.lzma'):
        digest.update((ROOT / rel).read_bytes())
    digest.update(index_norm.encode('utf-8'))
    digest.update(sw_norm.encode('utf-8'))
    version = 'sms3d-web-' + digest.hexdigest()[:12]
    index_out = index_pat.sub(lambda m: m.group(1) + "'" + version + "'", index_text)
    sw_out = sw_pat.sub(lambda m: m.group(1) + "'" + version + "'", sw_text)
    return version, index_out, sw_out


def ensure_publish_repo(git_env):
    if not (PUBLISH_REPO / '.git').is_dir():
        print(f'Cloning {REMOTE_URL} -> {PUBLISH_REPO}')
        PUBLISH_REPO.parent.mkdir(parents=True, exist_ok=True)
        run(['git', 'clone', '--depth', '1', REMOTE_URL, str(PUBLISH_REPO)], cwd=PUBLISH_REPO.parent, env=git_env)
    run(['git', 'fetch', 'origin', BRANCH], cwd=PUBLISH_REPO, env=git_env)
    run(['git', 'checkout', BRANCH], cwd=PUBLISH_REPO, env=git_env)
    run(['git', 'reset', '--hard', f'origin/{BRANCH}'], cwd=PUBLISH_REPO, env=git_env)


def main():
    parser = argparse.ArgumentParser(description='Build and deploy SMS3Dmap web to GitHub Pages.')
    parser.add_argument('--skip-build', action='store_true', help='do not run build.bat first')
    parser.add_argument('--no-push', action='store_true', help='commit locally but do not push')
    args = parser.parse_args()

    for rel in ('dist/sms3d.js', 'dist/sms3d.wasm', 'dist/sms3d.data', 'dist/web-enhanced.lzma', 'index.html', 'sw.js'):
        if not (ROOT / rel).is_file():
            raise SystemExit(f'Missing required file: {rel}')

    if not args.skip_build:
        print('Building web app (build.bat)...', flush=True)
        if sys.platform == 'win32':
            run(['cmd', '/c', 'build.bat'], cwd=ROOT)
        else:
            run(['bash', 'build.bat'], cwd=ROOT)

    index_text = (ROOT / 'index.html').read_bytes().decode('utf-8')
    sw_text = (ROOT / 'sw.js').read_bytes().decode('utf-8')
    version, index_out, sw_out = make_version(index_text, sw_text)
    print(f'Cache/deploy version: {version}')

    git_env = git_env_with_proxy()
    ensure_publish_repo(git_env)

    if (PUBLISH_REPO / 'dist').exists():
        shutil.rmtree(PUBLISH_REPO / 'dist')
    shutil.copytree(ROOT / 'dist', PUBLISH_REPO / 'dist')
    (PUBLISH_REPO / 'index.html').write_bytes(index_out.encode('utf-8'))
    (PUBLISH_REPO / 'sw.js').write_bytes(sw_out.encode('utf-8'))
    (PUBLISH_REPO / '.nojekyll').write_text('', encoding='ascii')

    run(['git', 'add', '-A'], cwd=PUBLISH_REPO, env=git_env)
    status = run(['git', 'status', '--porcelain'], cwd=PUBLISH_REPO, capture=True, env=git_env)
    if not status.stdout.strip():
        print('No changes to deploy. Already up to date.')
        return

    print('--- publishing changes ---')
    print(status.stdout, end='')
    run(['git', 'commit', '-m', f'Deploy web build {version}'], cwd=PUBLISH_REPO, env=git_env)

    if args.no_push:
        print('--no-push set; commit created locally, not pushed.')
        return

    run(['git', 'push', 'origin', BRANCH], cwd=PUBLISH_REPO, env=git_env)
    print()
    print('Deployed: ' + PUBLIC_URL)
    print('GitHub Pages may need a minute to refresh the site.')
    print('Tip: bump the Service Worker cache is automatic (version above).')


if __name__ == '__main__':
    main()
