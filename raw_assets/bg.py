import os
from PIL import Image

# Pebble's 64-color palette (2 bits per RGB channel: 0x00, 0x55, 0xAA, 0xFF)
PEBBLE_PALETTE = []
for r in (0, 85, 170, 255):
    for g in (0, 85, 170, 255):
        for b in (0, 85, 170, 255):
            PEBBLE_PALETTE.extend([r, g, b])
PEBBLE_PALETTE.extend([0, 0, 0] * (256 - 64))

pal_img = Image.new("P", (1, 1))
pal_img.putpalette(PEBBLE_PALETTE)

def quantize_to_pebble(img, size=None):
    img = img.convert("RGBA")
    if size:
        img = img.resize(size, Image.Resampling.LANCZOS)
    alpha = img.getchannel("A")
    # Threshold alpha to crisp 1-bit transparency so e-paper edges stay sharp
    alpha = alpha.point(lambda a: 255 if a > 128 else 0)
    rgb = img.convert("RGB").quantize(palette=pal_img, dither=Image.Dither.NONE).convert("RGBA")
    rgb.putalpha(alpha)
    return rgb

ASSETS = {
    "background.png": ("lcars_bg.png", (260, 260)),
    "idle-screen.png": ("idle_bg.png", (260, 260)),
    "alarm.png": ("icon_alarm.png", (20, 20)),
    "dnd.png": ("icon_dnd.png", (22, 22)),
}

for src_name, (dst_name, target_size) in ASSETS.items():
    src_path = os.path.join("raw_assets", src_name)
    if os.path.exists(src_path):
        out = quantize_to_pebble(Image.open(src_path), target_size)
        out.save(os.path.join("resources/images", dst_name))
        print(f"Converted {src_name} -> resources/images/{dst_name} ({target_size})")
