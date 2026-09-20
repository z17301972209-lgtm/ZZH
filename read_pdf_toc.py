import fitz

doc = fitz.open('D:/ai-fluent/Ansys_Fluent_Users_Guide.pdf')
print(f'总页数: {doc.page_count}')

# 提取目录
toc = doc.get_toc()
print(f'\n=== 目录共 {len(toc)} 项 ===')
for item in toc[:80]:
    level, title, page = item
    indent = '  ' * (level - 1)
    print(f'{indent}[p{page}] {title}')

doc.close()
