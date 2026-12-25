#!/usr/bin/env python3
"""Write data/twiddle.mem: cos and -sin of 2 pi k / 256, 18 bits each, 1.0 = 65536."""
import math

for k in range(128):
    angle = 2 * math.pi * k / 256
    real, imag = round(65536 * math.cos(angle)), round(-65536 * math.sin(angle))
    print(f"{(real & 0x3FFFF) << 18 | (imag & 0x3FFFF):09X}")
