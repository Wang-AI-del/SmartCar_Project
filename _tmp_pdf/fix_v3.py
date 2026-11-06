# -*- coding: utf-8 -*-
"""v2 -> v3：改封面、重写分工表、加章节分页、补入赛道白底数据。"""
import sys, shutil
import docx
from docx.shared import Pt
from docx.enum.text import WD_ALIGN_PARAGRAPH

sys.stdout.reconfigure(encoding='utf-8')

SRC = r'D:\小平三面\工作报告\智能小车项目报告_v2.docx'
DST = r'D:\小平三面\工作报告\智能小车项目报告_v3.docx'
shutil.copyfile(SRC, DST)
doc = docx.Document(DST)


def set_text(p, text):
    """保留第一个 run 的格式，替换整段文字。"""
    if not p.runs:
        p.add_run(text)
        return
    p.runs[0].text = text
    for r in p.runs[1:]:
        r.text = ''


# ---------------------------------------------------------------- 封面
ps = doc.paragraphs
cover = {
    4: '智能小车项目',
    5: '项 目 工 作 报 告',
    7: '—— 硬件设计 · 软件实现 · 系统联调 ——',
    14: '项目名称：自动行驶小车（基础题）',
    15: '项目内容：主控板 / 分电板 / 拓展板设计，嵌入式软件与整机联调',
    16: '主控芯片：STM32F103VET6（LQFP100）',
    17: '开发工具：STM32CubeMX 6.15.0 · Keil MDK V5 · 嘉立创 EDA 专业版',
}
for idx, txt in cover.items():
    set_text(ps[idx], txt)

set_text(ps[18], '项目组：王书宁　陈宇航　薛艺博　邓智翔')
set_text(ps[19], '提交日期：2026 年 11 月')

# 封面居中
for idx in (4, 5, 7):
    ps[idx].alignment = WD_ALIGN_PARAGRAPH.CENTER
for idx in range(14, 20):
    ps[idx].alignment = WD_ALIGN_PARAGRAPH.CENTER

# ---------------------------------------------------------------- 分工表
t = doc.tables[0]
rows = [
    ['角色', '姓名', '负责内容'],
    ['项目队长', '王书宁', '整体统筹与进度把控；主控程序架构与状态机；电机驱动；声光指示；报告汇总'],
    ['软件 · 循迹', '陈宇航', '8 路红外循迹算法（标定 / 归一化 / 加权重心）；串口与命令通道'],
    ['软件 · 姿态', '薛艺博', 'MPU6050 姿态解算（零偏 / 滤波 / 积分 / 回绕）；系统毫秒时基'],
    ['硬件设计', '邓智翔', '三块板的原理图与 PCB 设计、器件选型、BOM 整理、焊接与硬件验证'],
]
# 现有 6 行 → 需要 5 行
while len(t.rows) > len(rows):
    t._tbl.remove(t.rows[-1]._tr)
while len(t.rows) < len(rows):
    t.add_row()
for i, r in enumerate(rows):
    for j, v in enumerate(r):
        cell = t.cell(i, j)
        cell.text = v
        for p in cell.paragraphs:
            for run in p.runs:
                run.font.size = Pt(9.5)
                if i == 0:
                    run.bold = True

# ---------------------------------------------------------------- 章节分页
for p in doc.paragraphs:
    if p.style.name == 'Heading 1' and not p.text.strip().startswith('目'):
        p.paragraph_format.page_break_before = True

# ---------------------------------------------------------------- 补入赛道白底数据
anchor = None
for p in doc.paragraphs:
    if p.style.name.startswith('Heading') and p.text.strip().startswith('5.3'):
        anchor = p
        break
if anchor is None:
    for p in doc.paragraphs:
        if p.text.strip().startswith('5.3 姿态模块测试'):
            anchor = p
            break

if anchor is not None:
    add = [
        '补充说明：模块读数与被测表面的反射率直接相关。在普通白纸上标定时，'
        '白底约为 3000 码值；而实际赛道（覆膜地垫）反射更强，白底约为 3500 码值。'
        '两者的黑白差因此从约 790 下降到约 450，对比度减小约 43%。',
        '这一现象说明：白底标定必须在实际赛道表面完成，不能拿白纸的数据套用到赛道上。'
        '由于循迹模块采用逐路归一化（span = 黑线标定值 − 白底），'
        '黑白差的变化会被归一化吸收，因此不需要为此修改控制参数；'
        '但归一化同时会把噪声同比放大，实际调试中若出现“白底上偶发误判在线”，'
        '应将脱线阈值 LS_DARK_TH 由 300 上调至 400 左右。',
    ]
    for txt in add:
        p = anchor.insert_paragraph_before(txt)
        p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY

doc.save(DST)
print('已生成:', DST)
print('段落:', len(doc.paragraphs), ' 表格:', len(doc.tables), ' 图片:', len(doc.inline_shapes))
