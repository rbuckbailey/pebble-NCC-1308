from PIL import Image
import os

input_folder = 'input_images'
output_folder = 'resized_images'
target_size = (48, 48)

# Create the output folder if it doesn't exist
os.makedirs(output_folder, exist_ok=True)

for filename in os.listdir(input_folder):
    if filename.endswith('.jpg') or filename.endswith('.png'):
        img = Image.open(os.path.join(input_folder, filename))
        img = img.resize(target_size)
        output_path = os.path.join(output_folder, filename)
        img.save(output_path)

