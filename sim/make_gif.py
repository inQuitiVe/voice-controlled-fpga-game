#!/usr/bin/env python3
"""Turn the pictures and the trace of `make play` into a GIF.

Needs Pillow. usage: make_gif.py build/play-pitch docs/play-pitch.gif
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
pitch_mode = folder.name.endswith("pitch")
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

    def bar(x, left, width, name, share, color):
        draw.text((x, HEIGHT + 9), name, fill=(255, 255, 255), font=font)
        draw.rectangle((left, HEIGHT + 10, left + width, HEIGHT + 24), outline=(150, 150, 150))
        if share > 0:
            draw.rectangle((left + 1, HEIGHT + 11, left + 1 + (width - 2) * min(share, 1), HEIGHT + 23), fill=color)

    action = "jump" if row["jump"] == "1" else "walk" if int(row["run_speed"]) else "stand"
    green, orange = (60, 180, 75), (240, 150, 30)
    if pitch_mode:
        pitch = float(row["pitch"])
        bar(8, 66, 62, "loudness", volume / 100, green)
        bar(142, 176, 96, "pitch", pitch / 800, orange if action == "jump" else green)
        mark = 176 + round(96 * 312.5 / 800)           # jumps start here
        draw.line((mark, HEIGHT + 6, mark, HEIGHT + 28), fill=(255, 255, 255))
        draw.text((280, HEIGHT + 9), f"{pitch:.0f} Hz", fill=(255, 255, 255), font=font)
    else:
        bar(8, 66, 200, "loudness", volume / 100, orange if action == "jump" else green)
        mark = 66 + round(200 * 0.7)
        draw.line((mark, HEIGHT + 6, mark, HEIGHT + 28), fill=(255, 255, 255))
    draw.text((350, HEIGHT + 9), action, fill=(255, 255, 255), font=font)
    frames.append(picture.quantize(palette=palette, dither=Image.Dither.NONE))
frames[0].save(output, save_all=True, append_images=frames[1:], duration=50, loop=0, optimize=True)
print(f"{output}: {len(frames)} pictures, {pathlib.Path(output).stat().st_size / 1e6:.1f} MB")
