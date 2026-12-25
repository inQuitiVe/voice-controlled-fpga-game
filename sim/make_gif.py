#!/usr/bin/env python3
"""Turn the pictures and the trace of `make play` into docs/play.gif.

Needs Pillow. usage: make_gif.py build/play docs/play.gif
"""
import csv
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

WIDTH, HEIGHT, BAR = 400, 300, 34
folder, output = pathlib.Path(sys.argv[1]), sys.argv[2]
data = (folder / "play.rgb").read_bytes()
rows = list(csv.DictReader((folder / "play.csv").open()))
size = WIDTH * HEIGHT * 3
font = ImageFont.load_default(13)

palette = Image.new("P", (1, 1))
colors = [0, 255, 255, 80, 80, 80, 0, 0, 0, 255, 255, 255, 30, 30, 30, 60, 180, 75, 240, 150, 30, 150, 150, 150]
palette.putpalette(colors + [0] * (768 - len(colors)))

frames = []
for i in range(len(data) // size):
    row = rows[min(3 * (i + 1), len(rows) - 1)]
    volume = int(row["volume"])
    picture = Image.new("RGB", (WIDTH, HEIGHT + BAR), (30, 30, 30))
    picture.paste(Image.frombytes("RGB", (WIDTH, HEIGHT), data[i * size:(i + 1) * size]), (0, 0))
    draw = ImageDraw.Draw(picture)
    draw.text((8, HEIGHT + 9), "sound", fill=(255, 255, 255), font=font)
    draw.rectangle((56, HEIGHT + 10, 256, HEIGHT + 24), outline=(150, 150, 150))
    action = "jump" if row["jump"] == "1" else "walk" if int(row["run_speed"]) else "stand"
    if volume:
        draw.rectangle((57, HEIGHT + 11, 57 + 2 * volume, HEIGHT + 23), fill=(240, 150, 30) if action == "jump" else (60, 180, 75))
    draw.text((270, HEIGHT + 9), action, fill=(255, 255, 255), font=font)
    frames.append(picture.quantize(palette=palette, dither=Image.Dither.NONE))
frames[0].save(output, save_all=True, append_images=frames[1:], duration=50, loop=0, optimize=True)
print(f"{output}: {len(frames)} pictures, {pathlib.Path(output).stat().st_size / 1e6:.1f} MB")
