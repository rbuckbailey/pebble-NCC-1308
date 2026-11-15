mkdir resized_images
for file in *.jpg *.png; do
    filename=$(basename -- "$file")
    extension="${filename##*.}"
    filename_noext="${filename%.*}"
    convert "$file" -resize 32x32 resized_images/"$filename_noext"_resized.$extension
done

