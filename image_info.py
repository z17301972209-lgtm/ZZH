import fitz
img = fitz.open('D:/ai-fluent/.reasonix/attachments/clipboard-20260726-125252.332797-000001.png')
print('Pages:', img.page_count)
pix = img[0].get_pixmap()
print('Size:', pix.width, 'x', pix.height)
print('Channels:', pix.n)
print('Format:', 'RGBA' if pix.n == 4 else 'RGB' if pix.n == 3 else 'Grayscale')
img.close()
