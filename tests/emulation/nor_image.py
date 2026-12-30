"""A formatted, empty internal flash for the board model: littlefs with the geometry the firmware's own lfs_config has."""
from littlefs import LittleFS
def blank():
    for kw in({'disk_version':0x20000},{}):
        try:fs=LittleFS(block_size=4096,block_count=2048,read_size=256,prog_size=256,cache_size=256,lookahead_size=256,**kw);break
        except TypeError:continue
    return bytearray(fs.context.buffer)
def names(nor):
    fs=LittleFS(block_size=4096,block_count=2048,read_size=256,prog_size=256,cache_size=256,lookahead_size=256,mount=False);fs.context.buffer=bytearray(nor);fs.mount()
    return {n:fs.stat('/'+n).size for n in fs.listdir('/')}
