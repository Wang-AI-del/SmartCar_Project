# -*- coding: utf-8 -*-
"""v3 -> v4：第一章补 1.2 开发环境、1.3 GitHub 版本控制与协作。"""
import sys, shutil
import docx
from docx.shared import Pt
from docx.enum.text import WD_ALIGN_PARAGRAPH

sys.stdout.reconfigure(encoding='utf-8')

SRC = r'D:\小平三面\工作报告\智能小车项目报告_v3.docx'
DST = r'D:\小平三面\工作报告\智能小车项目报告_v4.docx'
shutil.copyfile(SRC, DST)
doc = docx.Document(DST)


def find_heading(prefix, level=None):
    for p in doc.paragraphs:
        if not p.style.name.startswith('Heading'):
            continue
        if level and p.style.name != 'Heading %d' % level:
            continue
        if p.text.strip().startswith(prefix):
            return p
    return None


def set_heading(p, text):
    p.runs[0].text = text
    for r in p.runs[1:]:
        r.text = ''


def ins(anchor, text, style=None):
    p = anchor.insert_paragraph_before(text)
    if style:
        try:
            p.style = doc.styles[style]
        except Exception:
            pass
    p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    return p


def ins_table(anchor, rows, size=9.5):
    t = doc.add_table(rows=len(rows), cols=len(rows[0]))
    try:
        t.style = doc.styles['Table Grid']
    except Exception:
        pass
    for i, row in enumerate(rows):
        for j, val in enumerate(row):
            c = t.cell(i, j)
            c.text = str(val)
            for p in c.paragraphs:
                for r in p.runs:
                    r.font.size = Pt(size)
                    if i == 0:
                        r.bold = True
    anchor._p.addprevious(t._tbl)
    anchor.insert_paragraph_before('')
    return t


# ---------------------------------------------------------------- 封面加 GitHub
for p in doc.paragraphs[:24]:
    if p.text.strip().startswith('开发工具'):
        p.runs[0].text = ('开发工具：STM32CubeMX 6.15.0 · Keil MDK V5 · '
                          '嘉立创 EDA 专业版 · Git / GitHub')

# ---------------------------------------------------------------- 第一章改标题与补节
h1 = find_heading('一、成员分工', level=1)
h2 = find_heading('二、硬件部分', level=1)

if h1 is not None:
    set_heading(h1, '一、项目概况与成员分工')

# 在"本项目由 1 名硬件组员..."之前插入 1.1 小标题
intro = None
for p in doc.paragraphs:
    if p.text.strip().startswith('本项目由 1 名硬件组员'):
        intro = p
        break
if intro is not None:
    ins(intro, '1.1 成员分工', style='Heading 2')

if h2 is not None:
    a = h2
    ins(a, '1.2 开发环境与技术栈')
    ins(a, '项目启动阶段统一下发并固定了开发环境，避免因工具链差异导致编译与运行结果不一致。'
           '所有代码与工程路径不得包含中文与空格。')
    ins_table(a, [
        ['工具 / 组件', '版本', '用途'],
        ['STM32CubeMX', 'v6.15.0（冻结，禁止升级）', '外设与时钟配置、生成初始化代码'],
        ['STM32Cube F1 固件包', 'V1.8.6', 'HAL 库与 CMSIS'],
        ['Keil MDK', 'V5（AC5 编译器）', '工程管理与编译烧录'],
        ['嘉立创 EDA 专业版', 'v4.1.60', '三块板的原理图与 PCB 设计'],
        ['Git + GitHub', '私有仓库', '版本控制与多人协作'],
        ['调试通道', 'USART1（9600）+ 蓝牙 HC-05', '运行日志与命令下发'],
    ])
    ins(a, '工程采用“底层生成代码与业务代码分离”的结构：Core/ 与 Drivers/ 由 CubeMX 统一生成，'
           '业务代码一律放在 UserCode/ 下的独立模块中，并以 /* USER CODE BEGIN */ 与 '
           '/* USER CODE END */ 为边界隔离，保证重新生成代码时不会覆盖手写逻辑。')

    ins(a, '1.3 版本控制与协作流程')
    ins(a, '全部代码托管在 GitHub 私有仓库（github.com/Wang-AI-del/SmartCar_Project），'
           '以 main 为主分支，全员共用同一远端。协作规则如下：')
    ins_table(a, [
        ['规则', '内容', '解决的问题'],
        ['单点维护底层', '.ioc 与 Keil 工程文件仅由队长修改', '多人同时编辑导致工程损坏'],
        ['新增文件报备', '新建 .c 须先在群内报备，由队长统一加入工程树', '别人拉下代码后找不到文件'],
        ['构建产物不入库', '.gitignore 排除 Objects/、Listings/、*.axf 等', '仓库膨胀、二进制冲突'],
        ['接口冻结', '模块间只通过头文件函数调用，签名不得单方面修改', '并行开发时接口打架'],
        ['每日流程', '早 Pull → 编译 0 Error 再开发；晚 Commit → Pull → Push', '长时间不合并导致冲突'],
    ])
    ins(a, '最终仓库跟踪 129 个文件，包含源码、.ioc、Keil 工程与三块板的 .epro2 设计文件，'
           '不含任何编译产物，克隆后可直接打开工程编译。')
    ins(a, '需要特别说明的一次教训：开发中期，一部分调试代码只停留在本地工作区而没有提交，'
           '队友推送新代码后拉取，本地未提交的改动被覆盖，导致此前完成的诊断打印与保护逻辑丢失，'
           '只能按记录重新实现一遍。这件事让全员形成了“改完即提交”的习惯——'
           '工作区里的改动不等于已经保存，只有进入版本库的代码才是可追溯的。')

doc.save(DST)
print('已生成:', DST)
print('段落:', len(doc.paragraphs), ' 表格:', len(doc.tables), ' 图片:', len(doc.inline_shapes))
