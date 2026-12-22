#!/usr/bin/env python3
"""Prepare an isolated, verified Zephyr 4.1 USB patch tree; never edit source."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess


def prepare(source, target, patches):
    source, target, patches = map(lambda p: Path(p).resolve(), (source, target, patches))
    series = json.loads((patches/'series.json').read_text())
    head = subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip()
    if head != series['zephyr_head']:
        raise ValueError('USB patch requires pinned Zephyr 4.1 HEAD')
    if target.exists() or target == source or source in target.parents or target in source.parents:
        raise ValueError('USB patch destination must be new and outside shared Zephyr')
    for name, expected in series['input_files'].items():
        if hashlib.sha256((source/name).read_bytes()).hexdigest() != expected:
            raise ValueError('USB patch source drift: '+name)
    patch = patches/series['patch']
    # Full copy, not hardlinks: patch writes must never reach the source tree.
    shutil.copytree(source, target, symlinks=True)
    subprocess.run(['git', 'apply', '--check', str(patch)], cwd=target, check=True)
    subprocess.run(['git', 'apply', str(patch)], cwd=target, check=True)
    outputs = list(series['input_files']) + ['drivers/usb/device/usb_dc_dw_lab_esp32s3.h']
    return {'base_head': head, 'patch_sha256': hashlib.sha256(patch.read_bytes()).hexdigest(),
            'files': {name: hashlib.sha256((target/name).read_bytes()).hexdigest() for name in outputs}}


def prepare_hal(source, target, patches):
    source, target, patches = map(lambda p: Path(p).resolve(), (source, target, patches))
    series = json.loads((patches/'series.json').read_text())
    if target.exists() or source in target.parents or target in source.parents:
        raise ValueError('HAL patch destination must be new and isolated')
    for name, expected in series['hal_input_files'].items():
        original=source/name
        if original.is_symlink() or hashlib.sha256(original.read_bytes()).hexdigest() != expected:
            raise ValueError('USB HAL patch source drift: '+name)
        copied=target/name
        copied.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(original,copied)
    patch=patches/series['hal_patch']
    subprocess.run(['git','apply','--check',str(patch)],cwd=target,check=True)
    subprocess.run(['git','apply',str(patch)],cwd=target,check=True)
    return {'patch_sha256': hashlib.sha256(patch.read_bytes()).hexdigest(),
            'files': {name:hashlib.sha256((target/name).read_bytes()).hexdigest()
                      for name in series['hal_input_files']}}


def prepare_tinyuf2(source, target, patches):
    """Apply the application startup patch only to the private USB tree."""
    source, target, patches = map(lambda p: Path(p).resolve(), (source, target, patches))
    if target == source or source in target.parents or target in source.parents:
        raise ValueError('TinyUF2 patch requires the isolated USB tree')
    series = json.loads((patches/'tinyuf2-series.json').read_text())
    for name, expected in series['input_files'].items():
        if hashlib.sha256((source/name).read_bytes()).hexdigest() != expected:
            raise ValueError('TinyUF2 patch source drift: '+name)
        if (target/name).is_symlink() or hashlib.sha256((target/name).read_bytes()).hexdigest() != expected:
            raise ValueError('TinyUF2 private input drift: '+name)
    patch = patches/series['patch']
    subprocess.run(['git', 'apply', '--check', str(patch)], cwd=target, check=True)
    subprocess.run(['git', 'apply', str(patch)], cwd=target, check=True)
    return {'patch_sha256': hashlib.sha256(patch.read_bytes()).hexdigest(),
            'files': {name: hashlib.sha256((target/name).read_bytes()).hexdigest()
                      for name in series['input_files']}}
