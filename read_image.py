import fitz

# 读取图片
img = fitz.open('D:/ai-fluent/.reasonix/attachments/clipboard-20260726-125252.332797-000001.png')
pix = img[0].get_pixmap()

# 保存为 PNG 供 OCR
pix.save('D:/ai-fluent/.reasonix/attachments/img_for_ocr.png')

# 提取图片中的文本区域信息
# 遍历图片像素统计颜色分布
print('Image width:', pix.width)
print('Image height:', pix.height)

# 尝试读取图片中的文本 - 简单的方法是把图片转成灰度后分析
# 但由于没有 OCR 库，我们只能输出基本信息
print('Image saved for processing')

img.close()
