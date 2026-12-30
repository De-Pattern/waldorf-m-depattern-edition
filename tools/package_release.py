#!/usr/bin/env python3
"""Packs the patch and the installer page.

package_release.py M_FW_1_11.zip
package_release.py --without-results

The released patch names the hashes of the images it must give, so this needs Waldorf's download once. Nothing of it goes
into the package. Without the download the page still checks the hash of Waldorf's files before it patches them, but not that of
the result.
"""
import base64
from html import escape as html_text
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
PAGE_NAME = 'waldorf-m-depattern-fw-patcher.html'
MODULES = ('patcher', 'update', 'sounds', 'app')
SOUNDS = ROOT / 'tallent-edition-sounds.syx'
SCRIPT_MARKER = '<!-- PATCHER_SCRIPT -->'
VERSION_MARKER = '{{VERSION}}'
LOOK_MARKER = '/*LOOK*/'
CHANGES_MARKER = '<!-- CHANGES -->'
PATCHES = ROOT / 'patches'
FIRST_OF_TALLENT = '1.3.0'	# from here down CHANGELOG.md is that of the Tallent Edition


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


def data_uri(path, kind):
    return f'data:{kind};base64,' + base64.b64encode(path.read_bytes()).decode()


def dressed(page, look):
    """The page with the look, the fonts, the icon and the pictures of the display in it: one file, for use offline too."""
    face = '@font-face{{font-family:"{}";font-weight:{};font-display:swap;src:url({}) format("woff2")}}'
    fonts = ''.join(face.format(name, weight, data_uri(look / 'fonts' / file, 'font/woff2')) for name, weight, file in (
        ('Space Grotesk', 700, 'space-grotesk-latin-700-normal.woff2'),
        ('JetBrains Mono', 500, 'jetbrains-mono-latin-500-normal.woff2')))
    shots = {name: data_uri(look / f'screens/{name}.gif', 'image/gif') for name in ('env', 'wave', 'carter', 'water')}
    mark = (look / 'icons/icon.svg').read_text()
    icon = f'<link rel="icon" href="{data_uri(look / "icons/icon.svg", "image/svg+xml")}">'
    for marker, text in ((LOOK_MARKER, (look / 'look.css').read_text()), ('/*FONTS*/', fonts), ('<!-- ICON -->', icon),
                         ('<!-- MARK -->', mark.replace('<svg ', '<svg aria-hidden="true" ')), ('{{SHOT_ENV}}', data_uri(look / 'screens/still.png', 'image/png')),
                         ('{{SHOTS}}', json.dumps(shots))):
        if page.count(marker) != 1:
            sys.exit(f'the page template needs {marker} once')
        page = page.replace(marker, text)
    return page


def changes():
    """Our part of CHANGELOG.md as HTML, for the list on the page: headings, paragraphs and lists in two levels."""
    def words(text):
        text = html_text(text, quote=False)
        text = re.sub(r'`(.+?)`', r'<code>\1</code>', re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', text))
        return re.sub(r'\[(.+?)\]\((https?://[^)]+)\)', r'<a href="\2">\1</a>', text)

    text = (ROOT / 'CHANGELOG.md').read_text()
    start, end = re.search(r'^## (?!Unreleased)', text, re.M).start(), text.index(f'\n## {FIRST_OF_TALLENT} ')
    out, depth = [], 0
    # A line that goes on is one with the line before it.
    for line in re.sub(r'\n +(?![-*] )(?=\S)', ' ', text[start:end]).splitlines():
        item = re.match(r'( *)- (.*)', line)
        level = 1 + (len(item[1]) > 0) if item else 0
        if line.strip() or level:
            out += ['<ul>'] * (level - depth) + ['</ul>'] * (depth - level)
            depth = level
        if item:
            out.append(f'<li>{words(item[2])}</li>')
        elif line.startswith('### '):
            out.append(f'<h4>{words(line[4:])}</h4>')
        elif line.startswith('## '):
            name, _, rest = line[3:].partition(' — ')
            out.append(f'<h3>{words(name if name[0].isalpha() else "Depattern fw " + name)}<small>{words(rest)}</small></h3>')
        elif line.strip():
            out.append(f'<p>{words(line)}</p>')
    return '\n'.join(out + ['</ul>'] * depth)


def versions(patch):
    """Every version that the page can install, the newest first, each with its patch. patches/ keeps those that were released."""
    listed = json.loads((PATCHES / 'versions.json').read_text())
    if listed[0]['version'] != patch['version']:
        sys.exit(f'patches/versions.json has to begin with {patch["version"]}')
    (PATCHES / f'{patch["version"]}.wmpatch').write_text(json.dumps(patch, separators=(',', ':')) + '\n')
    for entry in listed:
        data = (PATCHES / f'{entry["version"]}.wmpatch').read_bytes()
        if json.loads(data)['version'] != entry['version']:
            sys.exit(f'patches/{entry["version"]}.wmpatch is of another version')
        entry['patch'] = deflated(data)
    return listed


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
    payload = json.dumps(versions(patch), separators=(',', ':')).replace('<', '\\u003c')
    script = (f'<script id="firmware-data" type="application/json">{payload}</script>\n'
              f'<script id="sounds-data" type="text/plain">{deflated(SOUNDS.read_bytes())}</script>\n'
              f'<script type="module">\n{script}\n</script>')
    template = (web / 'patcher.template.html').read_text()
    template = dressed(template, web / 'look')
    if template.count(SCRIPT_MARKER) != 1 or VERSION_MARKER not in template:
        sys.exit('the page template needs one script marker and the version')
    if template.count(CHANGES_MARKER) != 1:
        sys.exit('the page template needs one place for the changes')
    html = template.replace(CHANGES_MARKER, changes()).replace(VERSION_MARKER, version).replace(SCRIPT_MARKER, script)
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
