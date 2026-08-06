# -*- coding: utf-8 -*-
"""状态标记漂移门禁（EVALUATION.md A5）

这个脚本唯一的价值是**检出漂移** —— 同一个事实在两个地方被写成两样，或者
被声称的证据其实不存在。它不做风格检查。

检查项：
  R1 每个 bsp_pins.h 的 #define 都必须带 [OK] / [REF] / [DOC] 标记
  R2 SOURCES.md §3 与 bsp_pins.h 交叉比对：参数存在性、值一致、来源位置一致
  R3 SOURCES.md 声称的本地资料文件必须真实存在（防「refs/xxx.pdf 但仓库里没有」）
  R4 带 [OK] 的板必须有证据载体：docs/hardware_config.md + CHANGELOG 非空「未验证 / 遗留」段
  R5 bsp_caps.h 成熟度与版本号区间一致（VERSIONING.md §4：draft=v0.x / verified,stable>=v1）
     注意 R5 与 §3.1 MAJOR ②（引脚值修正必须升 MAJOR）在 draft 板上必然冲突：
     draft 被钉死在 v0.x，没有 MAJOR 可升。这不是 bug —— §3.1.1 已把该情形
     明确降级为 MINOR，并要求 CHANGELOG 补 `### 撤回` 段作为补偿。
     改这条规则前先读 §3.1.1，不要把两边各改一半。

设计说明（对上一版的修正）：
  上一版有条「draft 板不允许出现 [OK]」的规则，是错的。VERSIONING.md §4 对 draft 的
  定义是「参数**主要**来自文档/官方示例」，并未禁止 [OK]；只有 verified 的准入条件②
  要求引脚全为 [OK]，反向不成立。照那条规则执行会把 lcd_085 六次真实实机验证
  （44b56cf..20fd930）的成果一笔抹掉 —— 那是反向的可信度污染。
  正确的约束是 R4：[OK] 可以存在，但必须有证据载体。
"""

import os
import re
import sys

BOARDS_DIR = 'boards'
MARKERS = ('[OK]', '[REF]', '[DOC]')

# 「位置」列与行内注释比对时忽略的字符（全半角、空白差异）
_NORM = str.maketrans({'　': ' ', '（': '(', '）': ')', '：': ':', '，': ','})


def norm(s):
    return re.sub(r'\s+', ' ', s.translate(_NORM)).strip().lower()


def parse_pins(path):
    """-> {name: (value, marker, source_text, lineno)}"""
    out = {}
    with open(path, encoding='utf-8', errors='ignore') as f:
        for i, line in enumerate(f, 1):
            # 先切掉行尾注释，`false// [OK] ...` 这种没空格的写法也要能解析
            code, sep, comment = line.partition('//')
            m = re.match(r'\s*#define\s+(\w+)\s+(.+?)\s*$', code)
            if not m:
                continue
            name, value = m.group(1), m.group(2)
            marker, src = None, ''
            mm = re.match(r'\s*(\[OK\]|\[REF\]|\[DOC\])\s*(.*)$', comment) if sep else None
            if mm:
                marker, src = mm.group(1), mm.group(2).strip()
            out[name] = (value, marker, src, i)
    return out


def parse_md_table(path, heading):
    """取出 markdown 某个 '## <heading>' 小节下的表格数据行（已切成 cell 列表）"""
    rows = []
    if not os.path.exists(path):
        return rows
    with open(path, encoding='utf-8', errors='ignore') as f:
        lines = f.readlines()

    inside = False
    for line in lines:
        if line.startswith('## '):
            inside = line.startswith('## ' + heading)
            continue
        if not inside:
            continue
        s = line.strip()
        if not s.startswith('|'):
            continue
        cells = [c.strip() for c in s.strip('|').split('|')]
        if not cells or set(''.join(cells)) <= set('-: '):   # 分隔行
            continue
        if cells[0] in ('参数', '#'):                          # 表头
            continue
        rows.append(cells)
    return rows


def caps_value(caps_text, macro):
    m = re.search(r'#define\s+' + macro + r'\s+("?)([\w.]+)\1', caps_text)
    return m.group(2) if m else None


def check_board(bpath, errors):
    board = os.path.basename(bpath)
    pins_file = os.path.join(bpath, 'bsp_pins.h')
    caps_file = os.path.join(bpath, 'bsp_caps.h')
    sources = os.path.join(bpath, 'docs', 'SOURCES.md')
    hw_config = os.path.join(bpath, 'docs', 'hardware_config.md')
    changelog = os.path.join(bpath, 'CHANGELOG.md')

    if not os.path.exists(pins_file):
        errors.append(f"{bpath}: 缺少 bsp_pins.h")
        return

    pins = parse_pins(pins_file)

    # ── R1 每个 #define 必须带状态标记 ─────────────────────────
    for name, (_v, marker, _s, ln) in pins.items():
        if marker is None:
            errors.append(f"{pins_file}:{ln}: {name} 缺少 [OK]/[REF]/[DOC] 状态标记")

    # ── R2/R3 SOURCES.md 交叉比对 ─────────────────────────────
    if os.path.exists(sources):
        for cells in parse_md_table(sources, '3.'):
            if len(cells) < 4:
                continue
            name, value, origin, where = cells[0], cells[1], cells[2], cells[3]
            if not name.startswith('BSP_'):
                continue
            if name not in pins:
                errors.append(f"{sources}: §3 列出的 {name} 在 bsp_pins.h 中不存在")
                continue
            pv, _marker, psrc, ln = pins[name]
            if norm(pv) != norm(value):
                errors.append(
                    f"漂移: {name} 在 {pins_file}:{ln} 是 {pv}，"
                    f"但 {sources} §3 写的是 {value}")
            if psrc and norm(psrc) != norm(where):
                errors.append(
                    f"漂移: {name} 来源不一致 —— {pins_file}:{ln} 注为「{psrc}」，"
                    f"{sources} §3 注为「{where}」({origin})")

        # R3 §1 声称的本地资料必须真的在
        for cells in parse_md_table(sources, '1.'):
            if len(cells) < 5:
                continue
            local = cells[4]
            if local in ('—', '-', '', 'N/A'):
                continue
            if not os.path.exists(local):
                errors.append(
                    f"{sources}: §1 声称已获取「{cells[2]}」存于 {local}，但该文件不存在")

        # R3 §3 的来源不得指向仓库里没有的文件
        for cells in parse_md_table(sources, '3.'):
            if len(cells) < 4:
                continue
            for cell in (cells[2], cells[3]):
                for cand in re.findall(r'[\w./\\-]+\.(?:pdf|c|h|cpp|zip)', cell):
                    if not os.path.exists(cand):
                        errors.append(
                            f"{sources}: §3 引用了 {cand}（参数 {cells[0]}），"
                            f"但仓库中不存在该文件；若确实读过请入库或改记入 §2")

    # ── R4 [OK] 必须有证据载体 ────────────────────────────────
    ok_lines = [ln for (_v, marker, _s, ln) in pins.values() if marker == '[OK]']
    if ok_lines:
        if not os.path.exists(hw_config):
            errors.append(
                f"{board}: bsp_pins.h 有 {len(ok_lines)} 处 [OK]，"
                f"但缺少 docs/hardware_config.md 作为验证记录载体")
        if not os.path.exists(changelog):
            errors.append(f"{board}: 有 [OK] 但缺少 CHANGELOG.md")
        else:
            text = open(changelog, encoding='utf-8', errors='ignore').read()
            m = re.search(r'###\s*未验证\s*/\s*遗留\s*\n(.*?)(?=\n#|\Z)', text, re.S)
            if not m:
                errors.append(
                    f"{changelog}: 有 [OK] 的板必须保留「### 未验证 / 遗留」段"
                    f"（VERSIONING.md §5：该段不允许为空，真的没有就写「无」）")
            elif not m.group(1).strip():
                errors.append(f"{changelog}: 「未验证 / 遗留」段为空")

    # ── R5 成熟度 ↔ 版本号区间 ────────────────────────────────
    if os.path.exists(caps_file):
        caps = open(caps_file, encoding='utf-8', errors='ignore').read()
        maturity = caps_value(caps, 'BSP_BOARD_MATURITY')
        major = caps_value(caps, 'BSP_BOARD_VER_MAJOR')
        if maturity and major is not None:
            major = int(major)
            if maturity == 'draft' and major != 0:
                errors.append(
                    f"{caps_file}: maturity=draft 但主版本为 {major}"
                    f"（VERSIONING.md §4：draft 对应 v0.x.y）")
            if maturity in ('verified', 'stable') and major < 1:
                errors.append(
                    f"{caps_file}: maturity={maturity} 但主版本为 {major}"
                    f"（VERSIONING.md §4：verified 起于 v1.0.0）")


def main():
    if not os.path.isdir(BOARDS_DIR):
        print("Error: boards/ 目录不存在")
        return 1

    errors = []
    for b in sorted(os.listdir(BOARDS_DIR)):
        bpath = os.path.join(BOARDS_DIR, b)
        if os.path.isdir(bpath):
            check_board(bpath, errors)

    if errors:
        out = "Status sync violations found:\n"
        out += ''.join(f"  - {e}\n" for e in errors)
        sys.stdout.buffer.write(out.encode('utf-8'))
        return 1

    print("Status sync check PASS")
    return 0


if __name__ == '__main__':
    sys.exit(main())
