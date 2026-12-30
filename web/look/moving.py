"""Moving pictures of the display from the frames of an emulator: moving.py FRAMES_DIR. One GIF for each page, and one of all four for the README."""
import sys
from pathlib import Path
from PIL import Image

PANES, TOP, GAP, MS = ('env', 'wave', 'carter', 'water'), 22, 6, 90	# TOP: the line with the last value, which would flicker
HERE = Path(__file__).parent


def save(frames, path, scale=1):
    colors = sorted({c for f in frames for _, c in f.getcolors(1 << 20)})
    palette = Image.new('P', (1, 1))
    palette.putpalette(sum(map(list, colors), []) + [0] * (768 - 3 * len(colors)))
    frames = [f.quantize(palette=palette, dither=0) for f in frames]
    frames = [f.resize((f.width * scale, f.height * scale), 0) for f in frames]
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=MS, loop=0, disposal=1, optimize=True)
    print(path.name, path.stat().st_size)


def main(folder):
    count = len(list(folder.glob(f'{PANES[0]}*.png')))
    pane = {k: [Image.open(folder / f'{k}{i:02d}.png').convert('RGB').crop((0, TOP, 320, 240)) for i in range(count)] for k in PANES}
    board = []
    for i in range(count):
        board.append(Image.new('RGB', (640 + 3 * GAP, 2 * (240 - TOP) + 3 * GAP), (14, 13, 16)))
        for n, k in enumerate(PANES):
            board[-1].paste(pane[k][i], (GAP + n % 2 * (320 + GAP), GAP + n // 2 * (240 - TOP + GAP)))
    for k in PANES:
        save(pane[k], HERE / f'screens/{k}.gif')
    pane['env'][0].save(HERE / 'screens/still.png')
    save(board, HERE.parents[1] / 'docs/images/screens-moving.gif', 2)


main(Path(sys.argv[1]))
