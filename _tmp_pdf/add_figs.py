# -*- coding: utf-8 -*-
"""在 v1 报告里插入 4 张图，输出 v2。"""
import sys, shutil
import docx
from docx.shared import Cm, Pt
from docx.enum.text import WD_ALIGN_PARAGRAPH

sys.stdout.reconfigure(encoding='utf-8')

SRC = r'D:\小平三面\工作报告\智能小车项目报告_v1.docx'
DST = r'D:\小平三面\工作报告\智能小车项目报告_v2.docx'
FIG = r'D:\SmartCar_Project\_tmp_pdf'

shutil.copyfile(SRC, DST)
doc = docx.Document(DST)


def find_heading(text):
    for p in doc.paragraphs:
        if p.style.name.startswith('Heading') and p.text.strip().startswith(text):
            return p
    return None


def add_figure(anchor, img, caption, width_cm=15.6):
    p = anchor.insert_paragraph_before('')
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run()
    run.add_picture(img, width=Cm(width_cm))
    cap = anchor.insert_paragraph_before(caption)
    cap.alignment = WD_ALIGN_PARAGRAPH.CENTER
    for r in cap.runs:
        r.font.size = Pt(10)
        r.bold = True


jobs = [
    ('2.2 主控板设计', 'fig1.png', '图 2-1  系统总体框图', 15.6),
    ('2.3.2 保护与滤波设计', 'fig4.png', '图 2-2  电源分配框图', 15.6),
    ('3.2 电机控制与运动控制', 'fig3.png', '图 3-1  程序主流程', 13.2),
    ('3.4 问题分析与改进方案', 'fig2.png', '图 3-2  状态机示意图', 14.4),
]

for anchor_text, img, cap, w in jobs:
    a = find_heading(anchor_text)
    if a is None:
        print('未找到锚点:', anchor_text)
        continue
    add_figure(a, FIG + '\\' + img, cap, w)
    print('已插入', img, '->', anchor_text)

doc.save(DST)
print('已生成:', DST)
print('图片数:', len(doc.inline_shapes), ' 段落:', len(doc.paragraphs), ' 表格:', len(doc.tables))
