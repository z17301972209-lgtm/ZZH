import fitz
doc = fitz.open('D:/ai-fluent/cheat_sheet.pdf')
text = doc[0].get_text()
print(text)
doc.close()
