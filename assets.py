import os
import re
from PIL import Image, ImageOps

RAW_DIR = "raw_assets"
OUT_IMG_DIR = "resources/images"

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


def quantize_with_alpha(rgba_img, alpha_threshold=128):
    alpha = rgba_img.getchannel("A").point(lambda a: 255 if a > alpha_threshold else 0)
    quantized = (
        rgba_img.convert("RGB")
        .quantize(palette=PAL_IMG, dither=Image.Dither.NONE)
        .convert("RGBA")
    )
    quantized.putalpha(alpha)
    return quantized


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

    alpha = img.getchannel("A")
    rgb = img.convert("RGB")
    if invert_rgb:
        rgb = ImageOps.invert(rgb)

    rgba = rgb.convert("RGBA")
    rgba.putalpha(alpha)
    quantized = quantize_with_alpha(rgba, alpha_threshold=128)
    quantized.save(dst_path)
    return target_size


def process_weather_icon(src_path, dst_white_path, dst_black_path, box_size=26):
    img = Image.open(src_path).convert("RGBA")

    # Trim transparent bounding box so the artwork fills the 26x26 slot
    bbox = img.getbbox()
    if bbox:
        img = img.crop(bbox)

    img.thumbnail((box_size, box_size), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (box_size, box_size), (0, 0, 0, 0))
    canvas.paste(img, ((box_size - img.width) // 2, (box_size - img.height) // 2))

    # White version (primary resource used by Pebble app)
    white_q = quantize_with_alpha(canvas, alpha_threshold=64)
    white_q.save(dst_white_path)

    # Black version (inverted RGB, preserving alpha)
    alpha = canvas.getchannel("A")
    inv_rgb = ImageOps.invert(canvas.convert("RGB"))
    black_canvas = inv_rgb.convert("RGBA")
    black_canvas.putalpha(alpha)
    black_q = quantize_with_alpha(black_canvas, alpha_threshold=64)
    black_q.save(dst_black_path)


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

    # System icons (scaled + inverted)
    sys_src = os.path.join(RAW_DIR, "system icons")
    if os.path.isdir(sys_src):
        sys_out = os.path.join(OUT_IMG_DIR, "sys")
        os.makedirs(sys_out, exist_ok=True)
        for fname in sorted(os.listdir(sys_src)):
            if not fname.lower().endswith(".png"):
                continue
            src_path = os.path.join(sys_src, fname)
            clean_fname = re.sub(r"[^a-zA-Z0-9._-]+", "_", fname).lower()
            dst_path = os.path.join(sys_out, clean_fname)
            size = convert_to_pebble_png(src_path, dst_path, scale=SCALE_FACTOR, invert_rgb=True)
            print(f"[SYS]  {src_path} -> {dst_path} ({size[0]}x{size[1]})")

    # Weather icons (trimmed 26x26 in both white and black)
    weather_src = os.path.join(RAW_DIR, "weather icons")
    if os.path.isdir(weather_src):
        weather_white_out = os.path.join(OUT_IMG_DIR, "weather")
        weather_black_out = os.path.join(OUT_IMG_DIR, "weather_black")
        os.makedirs(weather_white_out, exist_ok=True)
        os.makedirs(weather_black_out, exist_ok=True)
        for fname in sorted(os.listdir(weather_src)):
            if not fname.lower().endswith(".png"):
                continue
            src_path = os.path.join(weather_src, fname)
            clean_fname = re.sub(r"[^a-zA-Z0-9._-]+", "_", fname).lower()
            dst_w = os.path.join(weather_white_out, clean_fname)
            dst_b = os.path.join(weather_black_out, clean_fname)
            process_weather_icon(src_path, dst_w, dst_b, box_size=26)
            print(f"[WTHR] {src_path} -> {dst_w} & {dst_b} (26x26 trimmed)")


if __name__ == "__main__":
    main()
