from PIL import Image
import os
import sys

# Check if the required argument is provided
if len(sys.argv) != 2:
    print("Usage: python3 script_name.py <SIZE>")
    sys.exit(1)

SIZE = int(sys.argv[1])
target_size = (SIZE, SIZE)
input_folder = '.'
output_folder = f'resized_images{SIZE}'

# Create the output folder if it doesn't exist
os.makedirs(output_folder, exist_ok=True)

for filename in os.listdir(input_folder):
    if filename.endswith(('.jpg', '.png')):
        img = Image.open(os.path.join(input_folder, filename))
        
        # Resize using the NEAREST method to prevent anti-aliasing
        img = img.resize(target_size, Image.NEAREST)
        
        # Invert colors while preserving the alpha channel
        bands = img.split()
        if img.mode == 'RGBA':
            R, G, B, A = bands
            inverted_img = Image.merge('RGBA', (Image.eval(R, lambda x: 255 - x),
                                                Image.eval(G, lambda x: 255 - x),
                                                Image.eval(B, lambda x: 255 - x),
                                                A))
        else:
            inverted_img = Image.eval(img, lambda x: 255 - x)
        
        output_path = os.path.join(output_folder, filename)
        inverted_img.save(output_path)

