# SeeD's tonemapped capture (its encoded 0-1 values in an .exr) as a .png:  python to_png.py in.exr out.png
import os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Calibration"))
import exrio, pngio

w, h, r, g, b = exrio.rgb(sys.argv[1])
pixels = bytearray(w * h * 3)
for k, channel in enumerate((r, g, b)):
    pixels[k::3] = bytes(min(255, max(0, int(v * 255 + 0.5))) for v in channel)
pngio.write_rgb(sys.argv[2], w, h, pixels)
