#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
本地 PDF 阅读工具（纯 PyMuPDF，不经过任何 MCP / 云服务）
用法:
  py pdf_tool.py toc                 # 列出目录
  py pdf_tool.py pages 2984 2990     # 读取指定页码范围
  py pdf_tool.py search "evaporation" # 搜索关键词
"""
import sys
import io
import re

# 强制 UTF-8 输出，解决 Windows GBK 编码问题
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8', errors='replace')

import fitz

PDF = 'D:/ai-fluent/Ansys_Fluent_Users_Guide.pdf'


def cmd_toc(doc):
    toc = doc.get_toc()
    print(f'目录共 {len(toc)} 项 (总页数 {doc.page_count})')
    for level, title, page in toc:
        indent = '  ' * max(0, level - 1)
        print(f'{indent}[p{page}] {title}')


def cmd_pages(doc, start, end):
    for pno in range(start - 1, min(end, doc.page_count)):
        text = doc[pno].get_text()
        print(f'\n{"="*60}\n=== PDF 第 {pno+1} 页 ===\n{"="*60}')
        print(text)


def cmd_search(doc, keywords):
    """在所有页面搜索关键词（多词 AND 逻辑），返回页码和上下文"""
    kws = [k.lower() for k in keywords if k.strip()]
    print(f'搜索关键词: {kws} (AND 逻辑)')
    hits = 0
    for pno in range(doc.page_count):
        text = doc[pno].get_text()
        tl = text.lower()
        if all(k in tl for k in kws):
            hits += 1
            print(f'\n--- 第 {pno+1} 页 ---')
            lines = text.split('\n')
            for i, line in enumerate(lines):
                if any(k in line.lower() for k in kws):
                    start = max(0, i - 1)
                    end = min(len(lines), i + 2)
                    for ctx in lines[start:end]:
                        print('   ', ctx.strip())
                    print('   ---')
    print(f'\n共找到 {hits} 页包含所有关键词')


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return

    doc = fitz.open(PDF)
    try:
        cmd = sys.argv[1].lower()
        if cmd == 'toc':
            cmd_toc(doc)
        elif cmd == 'pages':
            cmd_pages(doc, int(sys.argv[2]), int(sys.argv[3]))
        elif cmd == 'search':
            cmd_search(doc, sys.argv[2:])
        else:
            print(f'未知命令: {cmd}')
            print(__doc__)
    finally:
        doc.close()


if __name__ == '__main__':
    main()
