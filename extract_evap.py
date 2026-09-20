import sys
import io

# 设置 UTF-8 输出
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')

import fitz
doc = fitz.open('D:/ai-fluent/Ansys_Fluent_Users_Guide.pdf')
toc = doc.get_toc()

# 提取蒸发仿真相关章节的页码范围
evap_sections = []
capture = False
for item in toc:
    level, title, page = item
    lower = title.lower()
    if 'evaporation' in lower or 'condensation' in lower or 'mass transfer' in lower:
        if 'mechanism' in lower:
            evap_sections.append(('机制', page))
            capture = True
        elif 'evaporation-condensation' in lower:
            evap_sections.append(('蒸发冷凝模型', page))
        elif 'film condensation' in lower:
            evap_sections.append(('液膜冷凝', page))
        elif 'evaporated mass' in lower:
            evap_sections.append(('蒸发质量报告', page))

print('找到的关键章节:')
for name, pg in evap_sections:
    print(f'  [p{pg}] {name}')

# 提取第26章目录结构
print('\n\n=== 第26章: 多相流建模 ===')
in_ch26 = False
for item in toc:
    level, title, page = item
    if 'Chapter 26: Modeling Multiphase Flows' in title:
        in_ch26 = True
    if in_ch26:
        indent = '  ' * (level - 1)
        print(f'{indent}[p{page}] {title}')
        if level <= 2 and 'Setting Up the Eulerian Model' in title:
            break

# 提取蒸发冷凝机制部分 (p2984附近)
print('\n\n=== 蒸发冷凝机制 (p2984) ===')
for i in range(2980, 2995):
    if i < doc.page_count:
        page = doc[i]
        text = page.get_text()
        if 'Evaporation-Condensation' in text or 'evaporation-condensation' in text.lower():
            # 提取相关内容
            lines = text.split('\n')
            relevant = []
            capture = False
            for line in lines:
                if 'Evaporation-Condensation' in line or 'evaporation-condensation' in line.lower():
                    capture = True
                if capture:
                    relevant.append(line.strip())
                    if len(relevant) > 60:
                        break
            if relevant:
                print('\n'.join(relevant[:60]))
            print(f'--- (第{i+1}页, 共{len(relevant)}行) ---')

doc.close()
