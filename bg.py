import os
import re
from PIL import Image, ImageOps

RAW_DIR = "raw_assets"
OUT_IMG_DIR = "resources/images"

# Scale ratio from original Amazfit/Zepp canvas to Pebble Round 2 (260x260)
ORIGINAL_CANVAS_SIZE = 360
SCALE_FACTOR = 260.0 / ORIGINAL_CANVAS_SIZE

os.makedirs(OUT_IMG_DIR, exist_ok=True)

# Build Pebble's 64-color palette (2 bits per RGB channel: 0x00, 0x55, 0xAA, 0xFF)
PEBBLE_PALETTE = []
for r in (0, 85, 170, 255):
    for g in (0, 85, 170, 255):
        for b in (0, 85, 170, 255):
            PEBBLE_PALETTE.extend([r, g, b])
PEBBLE_PALETTE.extend([0, 0, 0] * (256 - 64))

PAL_IMG = Image.new("P", (1, 1))
PAL_IMG.putpalette(PEBBLE_PALETTE)


def convert_to_pebble_png(src_path, dst_path, exact_size=None, scale=1.0, invert_rgb=False):
    img = Image.open(src_path).convert("RGBA")

    if exact_size:
        target_size = exact_size
    elif scale != 1.0:
        w = max(1, round(img.width * scale))
        h = max(1, round(img.height * scale))
        target_size = (w, h)
    else:
        target_size = img.size

    if target_size != img.size:
        img = img.resize(target_size, Image.Resampling.LANCZOS)

    # Threshold alpha to 1-bit transparency so e-paper edges stay crisp
    alpha = img.getchannel("A").point(lambda a: 255 if a > 128 else 0)
    rgb = img.convert("RGB")

    if invert_rgb:
        rgb = ImageOps.invert(rgb)

    quantized = (
        rgb.quantize(palette=PAL_IMG, dither=Image.Dither.NONE)
        .convert("RGBA")
    )
    quantized.putalpha(alpha)
    quantized.save(dst_path)
    return target_size


def main():
    base_files = {
        "background.png": "background.png",
        "idle-screen.png": "idle_screen.png",
    }

    for src_name, out_name in base_files.items():
        src_path = os.path.join(RAW_DIR, src_name)
        if os.path.exists(src_path):
            dst_path = os.path.join(OUT_IMG_DIR, out_name)
            size = convert_to_pebble_png(src_path, dst_path, exact_size=(260, 260))
            print(f"[BASE] {src_path} -> {dst_path} ({size[0]}x{size[1]})")

    subfolders = [
        ("system icons", "sys", True),
        ("weather icons", "weather", False),
    ]

    for folder_name, out_sub, should_invert in subfolders:
        src_folder = os.path.join(RAW_DIR, folder_name)
        if not os.path.isdir(src_folder):
            print(f"[SKIP] Subfolder not found: {src_folder}")
            continue

        out_folder = os.path.join(OUT_IMG_DIR, out_sub)
        os.makedirs(out_folder, exist_ok=True)

        for fname in sorted(os.listdir(src_folder)):
            if not fname.lower().endswith(".png"):
                continue
            src_path = os.path.join(src_folder, fname)
            clean_fname = re.sub(r"[^a-zA-Z0-9._-]+", "_", fname).lower()
            dst_path = os.path.join(out_folder, clean_fname)

            size = convert_to_pebble_png(
                src_path,
                dst_path,
                scale=SCALE_FACTOR,
                invert_rgb=should_invert,
            )
            print(f"[ICON] {src_path} -> {dst_path} ({size[0]}x{size[1]}) invert={should_invert}")


if __name__ == "__main__":
    main()
