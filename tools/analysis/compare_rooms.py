#!/usr/bin/env python3
"""Compare the rooms drawn by goondocks with the screenshots saved by verify_areas.py.

  compare_rooms.py GOONDOCKS_EXE ASSETS_DIR     # needs Pillow and a verify_areas.py run

Colours are not compared by value, as both RGB tables are approximations: in the playfield each of
our colours must correspond to one colour of the screenshot. Sprites account for the differences.
The camera can be anywhere in an area, so every horizontal position is tried.
"""
import os
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

from PIL import Image

REPO = Path(__file__).resolve().parents[2]
TOP, BOTTOM, WIDTH = 48, 224, 256  # playfield rows of the logical screen


def render(exe, assets, layer, area, out):
    """All screens of an area side by side."""
    screens = []
    while True:
        # One file per screen: Pillow may keep an opened bitmap mapped.
        path = out / "screen{}_{}_{}.bmp".format(layer, area, len(screens))
        result = subprocess.run(
            [exe, "--view", "--assets", assets, "--area", "{}:{}".format(layer, area), "--screen",
             str(len(screens)), "--frames", "1", "--screenshot", str(path)],
            capture_output=True, env=dict(os.environ, SDL_VIDEODRIVER="dummy",
                                          SDL_RENDER_DRIVER="software"))
        if result.returncode == 2:  # no such screen
            break
        result.check_returncode()
        with Image.open(path) as image:
            screens.append(image.convert("RGB").crop((0, TOP, WIDTH, BOTTOM)))
    strip = Image.new("RGB", (WIDTH * len(screens), BOTTOM - TOP))
    for index, screen in enumerate(screens):
        strip.paste(screen, (index * WIDTH, 0))
    return strip


def similarity(ours, theirs):
    """Share of pixels explained by a one-to-one reading of our colours."""
    pairs = Counter(zip(ours, theirs))
    best = {}
    for (our, their), count in pairs.items():
        if count > best.get(our, (0, None))[0]:
            best[our] = (count, their)
    return sum(count for count, _ in best.values()) / len(ours)


def main():
    exe, assets = str(Path(sys.argv[1]).resolve()), sys.argv[2]
    worst = 1.0
    with tempfile.TemporaryDirectory() as temporary:
        for run in sorted((REPO / "local" / "areas").glob("*_*")):
            layer, area = (int(v) for v in run.name.split("_"))
            strip = render(exe, assets, layer, area, Path(temporary))
            shot = Image.open(run / "frame_001500.png").convert("RGB")
            theirs = shot.crop((0, TOP, WIDTH, BOTTOM))
            scores = []
            # x is the area column at the left edge; part of the screen may be outside the area.
            for x in range(-WIDTH // 2, strip.width - WIDTH // 2 + 1, 8):
                left, right = max(0, -x), min(WIDTH, strip.width - x)
                ours = strip.crop((x + left, 0, x + right, BOTTOM - TOP))
                part = theirs.crop((left, 0, right, BOTTOM - TOP))
                scores.append((similarity(list(ours.getdata()), list(part.getdata())), x))
            score, x = max(scores)
            worst = min(worst, score)
            print("{}:{:<2} {:6.2%} at x={}".format(layer, area, score, x), flush=True)
    print("worst: {:.2%}".format(worst))


if __name__ == "__main__":
    main()
