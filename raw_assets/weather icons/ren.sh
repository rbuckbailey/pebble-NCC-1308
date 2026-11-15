count=0
for file in *png; do
    mv "$file" "$count.${file##*.}"
    ((count++))
done

