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
  R6 bsp_caps.h 的 BSP_HAS_X=1 必须在 boards/<id>/ 下有对应的 bsp_x_* 函数定义
     （VERSIONING.md §2.1：置 1 表示「有此外设，**且** bsp_* 接口已实现」）

R6 的由来与边界（SOURCE_HARVESTING.md §4.7）：
  amoled_206 取证确认触摸控制器是 FT3168 之后，把 BSP_HAS_TOUCH=1 留了下来 ——
  而那块板目录里一个 bsp_touch_* 都没有。取证做得越好越容易犯这个错：
  型号、地址、引脚全都 [REF] 得干干净净，于是顺手觉得「这块板有触摸」。
  但能力宏是给上层看的承诺，上层会据此去调一个不存在的接口。
  能力宏与 [OK]/[REF]/[DOC] 是两个正交的轴：后者问「值可不可信」，
  前者问「外设能不能用」，而后者答得再好也推不出前者。

  **R6 只检查「符号族是否存在」，不检查它是不是空桩。** geek / epaper_154 的
  board.cpp 目前整片都是 `{}`，符号在、行为没有，R6 一律放行。
  它守住的是「宏声称的外设连接口都不存在」这一类 —— amoled 那个错正属此类。
  想把空桩也管起来，得先决定骨架板该不该把 BSP_HAS_DISPLAY 降到 0，
  那是另一个决定，不要顺手塞进这条规则。

  注释里出现的 `bsp_touch_*` 不算实现 —— 匹配前会先剥掉注释，
  否则 amoled 那句「没有任何 bsp_touch_* 实现」的自述反而会让它自己通过。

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

# R6：能力宏 → 该板必须存在的 bsp_* 函数族。
# 值是符号前缀，只要有任意一个以它开头的函数**定义**即算实现。
# BSP_HAS_WIFI 不在表内：Wi-Fi 由 SDK 提供，没有板级 bsp_wifi_* 接口。
# BSP_UI_REALTIME 也不在：它是刷新语义开关，不声称任何外设。
CAP_IMPL = {
    'BSP_HAS_DISPLAY':   'bsp_ui_',
    'BSP_HAS_BACKLIGHT': 'bsp_backlight',
    'BSP_HAS_TOUCH':     'bsp_touch_',
    'BSP_HAS_AUDIO_OUT': 'bsp_audio_',
    'BSP_HAS_AUDIO_IN':  'bsp_mic_',
    'BSP_HAS_RGB_LED':   'bsp_led_',
    'BSP_HAS_SDCARD':    'bsp_sd_',
    'BSP_HAS_BATTERY':   'bsp_battery_',
    'BSP_HAS_PWR_LATCH': 'bsp_power_off',
    'BSP_HAS_IMU':       'bsp_imu_',
}

# 加一条能力宏就必须回来加一行 —— 否则 R6 对它完全失明，而失明的表现是
# 「门禁通过」，不是报错。amoled 那个 BSP_HAS_TOUCH=1 无实现的错之所以能
# 溜过去，正是因为当时根本没有 R6；新增一个宏而不登记，等于给它开同样的口子。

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


_COMMENTS = re.compile(r'/\*.*?\*/|//[^\n]*', re.S)


def board_symbols(bpath):
    """板目录下所有 bsp_* 函数**定义**的名字集合（注释里的不算）。

    只扫板目录本身，不递归 —— docs/refs/demo/ 里归档的官方示例代码不是本板实现。
    """
    names = set()
    for fn in sorted(os.listdir(bpath)):
        if not fn.endswith(('.c', '.cpp', '.h')):
            continue
        path = os.path.join(bpath, fn)
        if not os.path.isfile(path):
            continue
        text = open(path, encoding='utf-8', errors='ignore').read()
        text = _COMMENTS.sub(' ', text)          # 注释里的 bsp_touch_* 不算实现
        # 只认顶格起（列 0）的函数定义：返回类型 名字(...) {
        # 缩进的 `if (bsp_sd_ready()) {` 之类的**调用**因此不会被误当成实现。
        for m in re.finditer(
                r'^[A-Za-z_][\w\s\*&:<>,]*?\b(bsp_\w+)\s*\([^;{}]*\)\s*\{',
                text, re.M):
            names.add(m.group(1))
    return names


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
                # 扩展名的排列顺序有讲究：`cpp` 必须排在 `c` 前面，否则
                # `foo.cpp` 会被截成 `foo.c` 并报一个不存在的文件。
                # 尾部的否定环视挡住 `devcfg.clock_speed_hz` 这类**根本不是文件名**
                # 的点号表达式（`.c` 后面还跟着字母）。
                # 两者都会产生假报警，而假报警的代价不只是烦 —— 它正是
                # SOURCE_HARVESTING §4.6 那个错误的诱因：报错去不掉，
                # 就有人去把引用改模糊，把证据链毁掉换个清静。
                for cand in re.findall(r'[\w./\\-]+\.(?:cpp|pdf|zip|c|h)(?![\w])', cell):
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

        # ── R6 能力宏 ↔ 接口实现 ──────────────────────────────
        syms = board_symbols(bpath)
        for macro, prefix in sorted(CAP_IMPL.items()):
            if caps_value(caps, macro) != '1':
                continue
            if not any(s.startswith(prefix) for s in syms):
                errors.append(
                    f"{caps_file}: {macro}=1 但 {bpath}/ 下没有任何 {prefix}* 函数定义"
                    f"（VERSIONING.md §2.1：置 1 表示「有此外设**且** bsp_* 接口已实现」；"
                    f"取证到型号不等于有支持，见 SOURCE_HARVESTING.md §4.7）")


def main():
    if not os.path.isdir(BOARDS_DIR):
        print("Error: boards/ 目录不存在")
        return 1

    errors = []
    for b in sorted(os.listdir(BOARDS_DIR)):
        bpath = os.path.join(BOARDS_DIR, b)
        # A documentation move can leave an empty, untracked directory on a
        # developer workstation. It is not a board support package and will
        # not exist in a checkout, so do not manufacture a BSP violation.
        if os.path.isdir(bpath) and os.path.exists(os.path.join(bpath, 'bsp_caps.h')):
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
