#!/usr/bin/env python3
"""Makes the Waldorf M Tallent Edition from your own copy of Waldorf's firmware 1.11.

patcher.py M_FW_1_11.zip PATCH [-o FOLDER]

Writes the new M_Host_Firmware.dfu and M_DSP_Firmware.dfu into FOLDER. web/patcher.mjs does the same in a browser.
"""
import argparse
import base64
import hashlib
import io
import json
import struct
import sys
import zipfile
import zlib
from pathlib import Path
from typing import NamedTuple

FORMAT = 'wmpatch 2'


class Image(NamedTuple):
    file: str
    base: int
    limit: int  # what installs the file takes an image that ends at or below this address


# The boot loader installs the host's file, and the host installs the DSP's.
IMAGES = {
    'host': Image('M_Host_Firmware.dfu', 0x08008000, 0x0803FFFC),
    'dsp': Image('M_DSP_Firmware.dfu', 0x08000000, 0x080FFFFC),
}

# DfuSe file: a prefix, one target with one element, a suffix with Waldorf's USB IDs.
DFU_VENDOR = 0x12E6
DFU_PRODUCT = 0x0025
DFU_SPEC = 0x011A
DFU_PREFIX_BYTES = 11
DFU_TARGET_BYTES = 274
DFU_ELEMENT_BYTES = 8
DFU_SUFFIX_BYTES = 16
DFU_NAME_BYTES = 255
DFU_NAME = b'firmware'
# The M shows this when it finds the file. It has room for Waldorf's number only, so it is the 1.11 that the patch
# stands on. The System pages show the whole version.
DFU_VERSION = 0x0111
CRC_FINAL = 0xFFFFFFFF
NOT_FIRMWARE = 'This is not a firmware file of the Waldorf M.'


def dfu_image(data):
    """The image in a DfuSe file for the host or the DSP: one target with one element."""
    start = DFU_PREFIX_BYTES + DFU_TARGET_BYTES
    if len(data) < start + DFU_ELEMENT_BYTES + DFU_SUFFIX_BYTES or data[:5] != b'DfuSe':
        raise ValueError(NOT_FIRMWARE)
    address, size = struct.unpack_from('<II', data, start)
    image = data[start + DFU_ELEMENT_BYTES:start + DFU_ELEMENT_BYTES + size]
    if address not in (target.base for target in IMAGES.values()) or len(image) != size:
        raise ValueError(NOT_FIRMWARE)
    return image


def dfu_file(image, base):
    element = struct.pack('<II', base, len(image)) + image
    target = b'Target' + struct.pack('<BI', 0, 1) + DFU_NAME.ljust(DFU_NAME_BYTES, b'\0') + struct.pack('<II', len(element), 1)
    total = DFU_PREFIX_BYTES + len(target) + len(element) + DFU_SUFFIX_BYTES
    data = b'DfuSe' + struct.pack('<BIB', 1, total, 1) + target + element
    data += struct.pack('<HHHH', DFU_VERSION, DFU_PRODUCT, DFU_VENDOR, DFU_SPEC) + b'UFD' + bytes([DFU_SUFFIX_BYTES])
    return data + struct.pack('<I', zlib.crc32(data) ^ CRC_FINAL)


def read_download(data, target):
    """The image of TARGET in Waldorf's zip."""
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        found = [n for n in z.namelist() if n.rsplit('/', 1)[-1] == target.file and not n.startswith('__MACOSX')]
        if len(found) != 1:
            raise ValueError(f'There is no {target.file} in this zip file.')
        return dfu_image(z.read(found[0]))


def patch_download(patch, data):
    """The patched images by name, from Waldorf's zip."""
    if patch.get('format') != FORMAT:
        raise ValueError('This patcher does not know the format of the patch.')
    return {name: apply_patch(part, read_download(data, IMAGES[name]), IMAGES[name]) for name, part in patch['images'].items()}


def apply_patch(patch, stock, target, under=None):
    """The patched image. UNDER replaces the stock bytes that the patch neither writes nor copies."""
    firmware = patch['firmware']
    if hashlib.sha256(stock).hexdigest() != firmware['image_sha256']:
        raise ValueError(f"This is not Waldorf's firmware {firmware['version']}.")
    size = patch['image_bytes']
    if not len(stock) <= size <= target.limit - target.base:
        raise ValueError('The patch does not fit the Waldorf M.')
    image = bytearray(under or stock) + bytes(size - len(stock))

    def put(address, data):
        at = address - target.base
        if at < 0 or at + len(data) > size:
            raise ValueError('The patch writes outside the image.')
        image[at:at + len(data)] = data

    for w in patch['writes']:
        put(w['address'], base64.b64decode(w['data']))
    for c in patch['copies']:
        at = c['from'] - target.base
        put(c['to'], stock[at:at + c['bytes']])
    return bytes(image)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('download', type=Path)
    ap.add_argument('patch', type=Path)
    ap.add_argument('-o', '--out', type=Path, default=Path('.'))
    args = ap.parse_args()
    try:
        images = patch_download(json.loads(args.patch.read_text()), args.download.read_bytes())
        for name, image in images.items():
            target = IMAGES[name]
            out = args.out / target.file
            out.write_bytes(dfu_file(image, target.base))
            print(f'{out}: {len(image)} bytes, {target.limit - target.base - len(image)} free')
    except (OSError, ValueError, zipfile.BadZipFile) as e:
        sys.exit(f'patcher: {e}')


if __name__ == '__main__':
    main()
