#!/usr/bin/env python3
"""Applies the patch to Waldorf's download with patcher.py and, when node is installed, with web/patcher.mjs, and
checks that both give the same files.

check_patch.py M_FW_1_11.zip
"""
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import patcher

PATCH = ROOT / 'build/waldorf-m.wmpatch'
NODE_CHECK = '''
import {readFileSync, writeFileSync} from 'node:fs';
import {patchDownload} from '%s';
const [patch, download, out] = process.argv.slice(2);
const files = await patchDownload(new Uint8Array(readFileSync(download)), JSON.parse(readFileSync(patch, 'utf8')));
for (const [name, file] of Object.entries(files)) writeFileSync(`${out}/${name}`, file);
'''


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    images = patcher.patch_download(json.loads(PATCH.read_text()), Path(sys.argv[1]).read_bytes())
    for name, image in images.items():
        print(f'patcher.py: {name} {len(image):,} bytes, SHA-256 {hashlib.sha256(image).hexdigest()[:16]}')
    node = shutil.which('node')
    if not node:
        print('node is not installed: the browser patcher was not checked')
        return
    with tempfile.TemporaryDirectory() as scratch:
        script = Path(scratch) / 'check.mjs'
        script.write_text(NODE_CHECK % (ROOT / 'web/patcher.mjs').as_uri())
        subprocess.run([node, script, PATCH, sys.argv[1], scratch], check=True)
        for name, image in images.items():
            if (Path(scratch) / name).read_bytes() != patcher.dfu_file(image, patcher.IMAGES[name].base):
                sys.exit(f'web/patcher.mjs gives another {patcher.IMAGES[name].file}')
    print('web/patcher.mjs: the same files')


if __name__ == '__main__':
    main()
