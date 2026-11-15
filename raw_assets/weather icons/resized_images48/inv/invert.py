from PIL import Image
import os

folder_path = './'

for filename in os.listdir(folder_path):
    if filename.endswith(('.png', '.jpg', '.jpeg', '.gif')):
        img_path = os.path.join(folder_path, filename)
        img = Image.open(img_path)
        
        # Split the image into RGB(A) bands
        bands = img.split()
        
        # Check if the image has an alpha (transparency) channel
        if img.mode == 'RGBA':
            R, G, B, A = bands
            inverted_img = Image.merge('RGBA', (Image.eval(R, lambda x: 255 - x),
                                                Image.eval(G, lambda x: 255 - x),
                                                Image.eval(B, lambda x: 255 - x),
                                                A))
        else:
            inverted_img = Image.eval(img, lambda x: 255 - x)
        
        inverted_img.save(os.path.join(folder_path, 'inverted_' + filename))

