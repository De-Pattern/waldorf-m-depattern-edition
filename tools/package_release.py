#!/usr/bin/env python3
"""Packs the patch and the installer page.

package_release.py M_FW_1_11.zip
package_release.py --without-results

The released patch names the hashes of the images it must give, so this needs Waldorf's download once. Nothing of it goes
into the package. Without the download the page still checks the hash of Waldorf's files before it patches them, but not that of
the result.
"""
import base64
import hashlib
import json
import re
import shutil
import subprocess
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import patcher

PATCH = ROOT / 'build/waldorf-m.wmpatch'
PAGE_NAME = 'waldorf-m-depattern-edition-patcher.html'
MODULES = ('patcher', 'update', 'sounds', 'app')
SOUNDS = ROOT / 'tallent-edition-sounds.syx'
SCRIPT_MARKER = '<!-- PATCHER_SCRIPT -->'
VERSION_MARKER = '{{VERSION}}'
LOOK_MARKER = '/*LOOK*/'


def scope(name):
    """A module of web/ as a function that gives its exports, so that the names of one do not meet those of another."""
    code = (ROOT / f'web/{name}.mjs').read_text()
    code = re.sub(r"^import (\{.*\}) from '\./(\w+)\.mjs';$", r'const \1 = \2;', code, flags=re.M)
    names = re.findall(r'^export (?:async )?(?:function|const) (\w+)', code, flags=re.M)
    code = re.sub(r'^export ', '', code, flags=re.M)
    return f'const {name} = (() => {{\n{code}\nreturn {{{", ".join(names)}}};\n}})();'


def deflated(data):
    """Base64 of a raw deflate stream, as inflate() of patcher.mjs reads it"""
    packer = zlib.compressobj(9, zlib.DEFLATED, -zlib.MAX_WBITS)
    return base64.b64encode(packer.compress(data) + packer.flush()).decode()


def check_script(script):
    node = shutil.which('node')
    if node and subprocess.run([node, '--input-type=module', '--check'], input=script, text=True).returncode:
        sys.exit('the script of the page does not run')


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    patch = json.loads(PATCH.read_text())
    patch['version'] = version = (ROOT / 'VERSION').read_text().strip()
    images = {} if sys.argv[1] == '--without-results' else patcher.patch_download(patch, Path(sys.argv[1]).read_bytes())
    for name, image in images.items():
        patch['images'][name]['result'] = {'image_sha256': hashlib.sha256(image).hexdigest()}
    dist = ROOT / 'dist'
    dist.mkdir(exist_ok=True)
    (dist / PATCH.name).write_text(json.dumps(patch, indent=1) + '\n')

    web = ROOT / 'web'
    script = '\n'.join(scope(name) for name in MODULES)
    check_script(script)
    payload = json.dumps(patch, separators=(',', ':')).replace('<', '\\u003c')
    script = (f'<script id="firmware-data" type="application/json">{payload}</script>\n'
              f'<script id="sounds-data" type="text/plain">{deflated(SOUNDS.read_bytes())}</script>\n'
              f'<script type="module">\n{script}\n</script>')
    template = (web / 'patcher.template.html').read_text()
    template = template.replace(LOOK_MARKER, (web / 'look/look.css').read_text())
    if template.count(SCRIPT_MARKER) != 1 or VERSION_MARKER not in template:
        sys.exit('the page template needs one script marker and the version')
    html = template.replace(VERSION_MARKER, version).replace(SCRIPT_MARKER, script)
    (ROOT / 'patcher.html').write_text(html)
    (dist / PAGE_NAME).write_text(html)
    files = {name: hashlib.sha256((dist / name).read_bytes()).hexdigest() for name in (PATCH.name, PAGE_NAME)}
    (dist / 'manifest.json').write_text(json.dumps(
        {'format': 2, 'version': version, 'files': files,
         'images': {name: {k: part[k] for k in ('firmware', 'result') if k in part} for name, part in patch['images'].items()}},
        indent=2) + '\n')
    print(f'Packed version {version} in {dist}. It holds none of Waldorf\'s firmware.')


if __name__ == '__main__':
    main()
