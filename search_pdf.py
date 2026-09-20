import sys
import io

# 强制 UTF-8 输出，解决 Windows GBK 编码问题
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8', errors='replace')

import fitz

doc = fitz.open('D:/ai-fluent/Ansys_Fluent_Users_Guide.pdf')
print(f'总页数: {doc.page_count}')
print(f'目录项数: {len(doc.get_toc())}')

# 搜索蒸发仿真相关章节
toc = doc.get_toc()
keywords = ['evaporat', 'condens', 'multiphase', 'phase change', 'vof',
            'eulerian', 'mass transfer', 'lee model', 'surface tension']

print('\n=== 蒸发/多相流相关章节 ===')
seen = set()
for item in toc:
    level, title, page = item
    tl = title.lower()
    for kw in keywords:
        if kw in tl:
            key = (page, title)
            if key not in seen:
                seen.add(key)
                indent = '  ' * max(0, level - 1)
                print(f'{indent}[p{page}] {title}')
            break

doc.close()
print('\n[OK] PDF 读取工具正常')
