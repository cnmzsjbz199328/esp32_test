# -*- coding: utf-8 -*-
"""从官方 PDF 里把资料榨干 —— 正文、原始图片、外链、带坐标的文本片段。

用法：
    python tools/harvest_pdf.py <输出目录> <a.pdf> [b.pdf ...]
    python tools/harvest_pdf.py --pairs <schematic.pdf>     # 原理图网络名↔GPIO 配对

为什么要这个脚本（读 docs/SOURCE_HARVESTING.md 再用）：

1. **正文抽取会漏掉图里的字。** Waveshare 的引脚信息常常整节都是一张图，
   `extract_text()` 只会给你一个空标题。所以本脚本必抽 `page.images`，
   而且是**原分辨率无损**抽出，不是页面截图 —— 放大 5 倍能读清丝印上的
   "SDA 16"，而按页面渲染读不出来。

2. **外链是找一手资料的路。** PDF 的链接注解里躺着原理图和示例包的直链。
   ESP32-S3-GEEK 的原理图就是这么找到的，而在那之前 SOURCES.md 里
   它一直记在「未能获取」。所以 `--links` 永远要看。

3. **不要用阅读顺序给标签配对。** `extract_text()` 把原理图上的
   「LCD_CLK ... GPIO12」拆成两个相隔很远的片段，顺序不可信。
   `--pairs` 用 `visitor_text` 拿到每个片段的页面坐标，只认**同一 y 坐标**
   的配对。历史上的引脚错误正是「按顺序猜配对」造成的。

依赖：pypdf、Pillow。栅格化另需 poppler 的 pdftoppm（可选，见文档 §3.4）。
"""

import sys
import os
import re
import json
import math
import hashlib

import pypdf

# Windows 控制台默认 cp1252/cp936，打印 ⇒ ✗ ⚠️ 这些字符会抛 UnicodeEncodeError。
# 崩点通常在最后一行汇总打印上 —— 文件其实已经写完了，但退出码非 0，
# 看起来像整条命令失败了。下一个人在 Windows 上跑第一条命令就会撞到。
# reconfigure 是 3.7+ 的；更老的解释器上静默跳过，反正那时也没人用。
for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(encoding='utf-8', errors='replace')
    except (AttributeError, ValueError):
        pass


def slugify(path):
    base = os.path.splitext(os.path.basename(path))[0]
    return re.sub(r'[^A-Za-z0-9]+', '_', base).strip('_')[:40]


def harvest(pdf_path, outdir):
    """抽正文 + 原始图片 + 外链，写进 outdir，返回清单 dict。"""
    os.makedirs(outdir, exist_ok=True)
    reader = pypdf.PdfReader(pdf_path)
    slug = slugify(pdf_path)

    info = {
        'file': os.path.basename(pdf_path),
        'sha256': hashlib.sha256(open(pdf_path, 'rb').read()).hexdigest(),
        'bytes': os.path.getsize(pdf_path),
        'pages': len(reader.pages),
        'images': [],
        'links': [],
    }

    chunks = []
    for i, page in enumerate(reader.pages, 1):
        chunks.append('\n===== PAGE %d =====\n' % i)
        chunks.append(page.extract_text() or '')

        for annot in (page.get('/Annots') or []):
            obj = annot.get_object()
            uri = (obj.get('/A') or {}).get('/URI')
            if uri and str(uri) not in [l[1] for l in info['links']]:
                info['links'].append((i, str(uri)))

        # 图片按原分辨率导出。小于 120x60 的当图标跳过。
        try:
            for im in page.images:
                w, h = im.image.size
                if w < 120 or h < 60:
                    continue
                name = '%s_p%02d_%s_%dx%d.png' % (slug, i, im.name.split('.')[0], w, h)
                im.image.convert('RGB').save(os.path.join(outdir, name))
                info['images'].append({'page': i, 'file': name, 'size': [w, h]})
        except Exception as e:                      # 少见的编码，记下来别静默
            info['images'].append({'page': i, 'error': str(e)})

    with open(os.path.join(outdir, slug + '.txt'), 'w', encoding='utf-8') as f:
        f.write(''.join(chunks))
    with open(os.path.join(outdir, slug + '.json'), 'w', encoding='utf-8') as f:
        json.dump(info, f, indent=1, ensure_ascii=False)

    print('%-42s pages=%-3d imgs=%-3d links=%-3d sha=%s'
          % (slug, info['pages'], len(info['images']), len(info['links']),
             info['sha256'][:12]))
    for page, uri in info['links']:
        if re.search(r'\.(pdf|zip|7z|rar)$', uri, re.I):
            print('    ⇒ 一手资料直链 (p%d): %s' % (page, uri))
    return info


NET_RE = re.compile(
    r'^(LCD_\w+|SD_\w+|SDIO_\w+|I2S_\w+|TP_\w+|BAT_\w+|CHG_\w+|IMU_\w+|'
    r'U0[TR]XD|SDA|SCL|MOSI|MISO|SCLK|SCK|CS|DC|RST|BL)$')
GPIO_RE = re.compile(r'^(GPIO|IO)\d+$')


def pairs(pdf_path, y_tol=0.6, x_max=120.0):
    """原理图专用：只报告 y 坐标对齐的「网络名 ↔ GPIO」配对。

    对齐是原理图工具的排版事实，不是猜测：同一行的标签共享基线。
    坐标拿不到（旋转文本会退化成 0,0）的片段一律不参与配对，宁可漏报。
    """
    frags = []

    def visitor(text, cm, tm, font_dict, font_size):
        t = text.strip()
        if t:
            frags.append({'t': t, 'x': round(tm[4], 1), 'y': round(tm[5], 1)})

    reader = pypdf.PdfReader(pdf_path)
    for page in reader.pages:
        page.extract_text(visitor_text=visitor)

    good = [f for f in frags if not (f['x'] == 0.0 and f['y'] == 0.0)]
    dropped = len(frags) - len(good)

    nets = [f for f in good if NET_RE.match(f['t'])]
    gpios = [f for f in good if GPIO_RE.match(f['t'])]

    print('片段 %d（丢弃无坐标 %d）｜网络名 %d ｜GPIO %d'
          % (len(frags), dropped, len(nets), len(gpios)))
    print('%-12s %-10s %s' % ('网络', 'GPIO', '同行距离'))

    unmatched = []
    for n in sorted(nets, key=lambda f: (-f['y'], f['x'])):
        row = [g for g in gpios if abs(g['y'] - n['y']) <= y_tol]
        if not row:
            unmatched.append(n['t'])
            continue
        g = min(row, key=lambda g: abs(g['x'] - n['x']))
        dx = abs(g['x'] - n['x'])
        # 同一 y 但横跨半页的，多半是另一个功能块碰巧对齐，不是同一行。
        if dx > x_max:
            unmatched.append(n['t'])
            continue
        print('%-12s %-10s dx=%.1f' % (n['t'], g['t'], dx))

    if unmatched:
        print('\n⚠️ 同行无 GPIO，必须人工看图确认（可能是旋转文本被丢弃）：')
        print('   ' + ', '.join(sorted(set(unmatched))))
    if dropped:
        print('\n⚠️ 有 %d 个片段没有坐标。**不要**用阅读顺序补配对，'
              '改用 pdftoppm 栅格化后裁剪放大，用眼睛确认。' % dropped)


def crop(pdf_path, out_png, x0, y0, x1, y1, page=1, dpi=300, zoom=3):
    """把 PDF 的一块区域栅格化并放大，用于人眼确认配对。

    坐标是 **PDF 点**（--pairs 打印的就是这套坐标），原点在左下角。
    需要 poppler 的 pdftoppm 在 PATH 上。
    """
    import subprocess
    import tempfile
    from PIL import Image

    tmp = tempfile.mkdtemp()
    stem = os.path.join(tmp, 'pg')
    subprocess.run(['pdftoppm', '-r', str(dpi), '-f', str(page), '-l', str(page),
                    '-png', pdf_path, stem], check=True)
    rendered = [f for f in os.listdir(tmp) if f.endswith('.png')]
    im = Image.open(os.path.join(tmp, rendered[0]))

    s = dpi / 72.0
    H = im.size[1]
    box = (int(x0 * s), int(H - y1 * s), int(x1 * s), int(H - y0 * s))
    c = im.crop(box)
    c = c.resize((c.width * zoom, c.height * zoom), Image.LANCZOS)
    c.save(out_png)
    print('%s  %dx%d  (PDF 点 %g,%g..%g,%g @ %ddpi x%d)'
          % (out_png, c.width, c.height, x0, y0, x1, y1, dpi, zoom))


# ── 原件仓（archive/，不被跟踪）与清单（refs/archive.json，被跟踪）────────────
#
# 原件体积大且可按 URL 重新取得，因此不入库。但「不入库」不等于「不记录」——
# 没有被跟踪的清单，这个文件夹就从「随时能复查」退化成「我这台机器上碰巧还有」。
# 清单记下文件名、字节数、sha256 与来源 URL，任何人可以重建并校验。

ARCHIVE_ROOT = 'archive'

MANIFEST_COMMENT = [
    "原件仓的被跟踪清单。archive/ 本身不入库（见 .gitignore），本文件负责让它可重建、可校验。",
    "python tools/harvest_pdf.py --verify <board>    校验本地原件与本清单是否一致",
    "python tools/harvest_pdf.py --fetch  <board>    按 url 重下缺失项",
    "python tools/harvest_pdf.py --manifest <board>  收录新放进去的文件（保留已填的 url/note/kind）",
    "kind=download：可自动重下，sha256 应当一致。",
    "kind=print：浏览器打印出来的，只能人工重新打印，且 sha256 一定不同 —— 打印不是确定性过程。",
]


def _manifest_path(board):
    # A controller may have its own source archive before it has (or needs) a
    # BSP. Prefer that location when it has already been established.
    controller = os.path.join('controllers', board, 'docs', 'refs', 'archive.json')
    if os.path.exists(controller):
        return controller
    return os.path.join('boards', board, 'docs', 'refs', 'archive.json')


def _sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


_WIKI_SUFFIX = ' _ WaveShare Documentation Platform'


def _archive_name(title, product, index):
    """把下载来的文件名规范成 wiki-NN-<kebab>.pdf。主页面排 01。"""
    body = title[:-len(_WIKI_SUFFIX)] if title.endswith(_WIKI_SUFFIX) else title
    if product and body.strip().lower().startswith(product.strip().lower()):
        slug = 'main'
    else:
        slug = re.sub(r'[^A-Za-z0-9]+', '-', body).strip('-').lower() or 'page'
    return 'wiki-%02d-%s.pdf' % (index, slug)


def ingest(board, src_dir):
    """把 src_dir 里的原件**移动**进 archive/<board>/，然后刷新清单。

    移动而不是复制：同一份资料在两处存在，就又是一个会漂的真值来源 ——
    下次谁改了其中一份，没有任何机制能发现。移完 src_dir 应当是空的。

    目标已存在同名文件时：内容相同就删掉源文件（已经归档过），
    内容不同则**保留两者并报告**，绝不覆盖。
    """
    import shutil

    if not os.path.isdir(src_dir):
        print('源目录不存在：%s' % src_dir)
        return 1
    dst_dir = os.path.join(ARCHIVE_ROOT, board)
    os.makedirs(dst_dir, exist_ok=True)

    product = os.path.basename(os.path.normpath(src_dir))
    names = sorted(f for f in os.listdir(src_dir)
                   if os.path.isfile(os.path.join(src_dir, f)))

    # 主页面排 01，其余按字母序。判据是文件名以产品名开头。
    def is_main(f):
        body = f[:-4] if f.lower().endswith('.pdf') else f
        if body.endswith(_WIKI_SUFFIX):
            body = body[:-len(_WIKI_SUFFIX)]
        return body.strip().lower() == product.strip().lower()

    names.sort(key=lambda f: (not is_main(f), f.lower()))

    # 已归档内容的指纹表：改过名也认得出来，避免同一份资料留下两个副本。
    have = {}
    for e in os.listdir(dst_dir):
        p = os.path.join(dst_dir, e)
        if os.path.isfile(p):
            have[_sha256(p)] = e

    keep_name = re.compile(r'(?i)schematic|demo|datasheet|\.zip$|\.7z$|\.rar$')

    conflicts = 0
    idx = 0
    for f in names:
        src = os.path.join(src_dir, f)
        digest = _sha256(src)

        if digest in have:                       # 按内容判重，与文件名无关
            os.remove(src)
            print('  %-38s 已归档为 %s，删除源文件' % ('(重复)', have[digest]))
            continue

        if keep_name.search(f) or not f.lower().endswith('.pdf'):
            new = f                              # 原理图、示例包等保持原名
        else:
            idx += 1
            while os.path.exists(os.path.join(dst_dir, _archive_name(f[:-4], product, idx))):
                idx += 1
            new = _archive_name(f[:-4], product, idx)
        dst = os.path.join(dst_dir, new)

        if os.path.exists(dst):                  # 同名不同容，绝不覆盖
            print('  %-38s ⚠️ 目标已存在且内容不同，两份都保留，请人工判断' % new)
            conflicts += 1
            continue

        shutil.move(src, dst)
        if _sha256(dst) != digest:               # 移动后校验，宁可吵也不静默
            print('  %-38s ✗ 移动后校验失败' % new)
            conflicts += 1
            continue
        have[digest] = new
        print('  %-38s ← %s' % (new, f))

    left = os.listdir(src_dir)
    if not left:
        os.rmdir(src_dir)
        print('源目录已清空并删除：%s' % src_dir)
    else:
        print('⚠️ 源目录仍有 %d 项未处理：%s' % (len(left), src_dir))

    manifest(board)
    return 1 if conflicts else 0


def manifest(board):
    """扫描 archive/<board>/ 生成/更新被跟踪的清单，保留已有的 url 与 note。"""
    src = os.path.join(ARCHIVE_ROOT, board)
    if not os.path.isdir(src):
        print('没有 %s，先把原件放进去' % src)
        return 1

    out = _manifest_path(board)
    old = {}
    if os.path.exists(out):
        with open(out, encoding='utf-8') as f:
            for e in json.load(f).get('files', []):
                old[e['file']] = e

    entries = []
    for name in sorted(os.listdir(src)):
        p = os.path.join(src, name)
        if not os.path.isfile(p):
            continue
        # 保留人工填的字段（url / note / kind …），只重算文件本身的事实。
        e = dict(old.get(name, {}))
        e.pop('missing', None)                   # 本地存在，就不再是丢失状态
        e.update({'file': name,
                  'bytes': os.path.getsize(p),
                  'sha256': _sha256(p)})
        e.setdefault('url', '')                  # 手工补：可重新取得的直链
        e.setdefault('note', '')
        entries.append(e)

    # 清单里有、本地已没有的，保留为 missing 记录而不是悄悄删掉。
    for name, prev in old.items():
        if name not in {e['file'] for e in entries}:
            prev = dict(prev)
            prev['missing'] = True
            entries.append(prev)

    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8') as f:
        json.dump({'board': board,
                   'archive_dir': src.replace('\\', '/'),
                   '_comment': MANIFEST_COMMENT,
                   'files': sorted(entries, key=lambda e: e['file'])},
                  f, indent=1, ensure_ascii=False)
    print('%s ← %d 项' % (out, len(entries)))
    blank = [e['file'] for e in entries if not e.get('url') and not e.get('missing')]
    if blank:
        print('⚠️ 以下条目还没填 url，请补上，否则原件丢了就重建不了：')
        for b in blank:
            print('   ' + b)
    return 0


def verify(board):
    """校验 archive/<board>/ 与被跟踪的清单是否一致。"""
    out = _manifest_path(board)
    if not os.path.exists(out):
        print('没有清单 %s' % out)
        return 1
    with open(out, encoding='utf-8') as f:
        data = json.load(f)
    src = data.get('archive_dir', os.path.join(ARCHIVE_ROOT, board))

    bad = 0
    for e in data['files']:
        p = os.path.join(src, e['file'])
        if not os.path.exists(p):
            state = '缺失（清单已标记为丢失）' if e.get('missing') else '缺失'
            if not e.get('missing'):
                bad += 1
            print('  %-34s %s' % (e['file'], state))
            continue
        if e.get('missing'):
            print('  %-34s 清单说丢了，本地却存在 —— 跑 --manifest 更新' % e['file'])
            bad += 1
            continue
        if _sha256(p) != e['sha256']:
            print('  %-34s **sha256 不符**，不是同一份文件' % e['file'])
            bad += 1
            continue
        print('  %-34s ok' % e['file'])

    extra = {x for x in (set(os.listdir(src)) - {e['file'] for e in data['files']}) if os.path.isfile(os.path.join(src, x))} if os.path.isdir(src) else set()
    for x in sorted(extra):
        print('  %-34s 未登记，跑 --manifest 收进清单' % x)

    print('verify %s: %s' % (board, 'PASS' if not bad and not extra else 'FAIL'))
    return 1 if (bad or extra) else 0


def fetch(board):
    """按清单里的 url 重新下载缺失的原件。没有 url 的报告出来，不猜。"""
    import urllib.request

    out = _manifest_path(board)
    with open(out, encoding='utf-8') as f:
        data = json.load(f)
    src = data.get('archive_dir', os.path.join(ARCHIVE_ROOT, board))
    os.makedirs(src, exist_ok=True)

    failed = 0
    for e in data['files']:
        p = os.path.join(src, e['file'])
        if os.path.exists(p):
            continue
        if not e.get('url'):
            print('  %-34s 无 url，无法重建。%s' % (e['file'], e.get('note', '')))
            failed += 1
            continue
        # kind=print 的 url 指向网页而不是文件，只能人工重新打印。
        if e.get('kind') == 'print':
            print('  %-34s 需人工重新打印：%s' % (e['file'], e['url']))
            print('     %s' % e.get('note', ''))
            continue
        print('  %-34s ← %s' % (e['file'], e['url']))
        try:
            req = urllib.request.Request(
                e['url'], headers={'User-Agent': 'Mozilla/5.0 (harvest_pdf.py)'})
            with urllib.request.urlopen(req, timeout=180) as r, open(p, 'wb') as f:
                f.write(r.read())
        except Exception as ex:                  # 网络问题不该让整批失败
            print('     ✗ 下载失败：%s' % ex)
            if os.path.exists(p):
                os.remove(p)
            failed += 1
            continue
        got = _sha256(p)
        if e.get('sha256') and got != e['sha256']:
            print('     ⚠️ sha256 与清单不符（上游可能已更新）：%s' % got[:16])
    return 1 if failed else 0


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 1
    if args[0] == '--ingest':
        if len(args) != 3:
            print('用法: python tools/harvest_pdf.py --ingest <board_id> <下载目录>')
            return 1
        return ingest(args[1], args[2])
    if args[0] in ('--manifest', '--verify', '--fetch'):
        if len(args) < 2:
            print('用法: python tools/harvest_pdf.py %s <board_id>' % args[0])
            return 1
        fn = {'--manifest': manifest, '--verify': verify, '--fetch': fetch}[args[0]]
        return max(fn(b) for b in args[1:])
    if args[0] == '--pairs':
        for f in args[1:]:
            pairs(f)
        return 0
    if args[0] == '--crop':
        if len(args) < 7:
            print('用法: python tools/harvest_pdf.py --crop <pdf> <out.png> '
                  '<x0> <y0> <x1> <y1> [page] [dpi] [zoom]')
            return 1
        pdf, out = args[1], args[2]
        x0, y0, x1, y1 = (float(v) for v in args[3:7])
        page, dpi, zoom = (int(v) for v in (args[7:10] + ['1', '300', '3'][len(args) - 7:]))
        crop(pdf, out, x0, y0, x1, y1, page, dpi, zoom)
        return 0
    outdir, files = args[0], args[1:]
    if not files:
        print('用法: python tools/harvest_pdf.py <输出目录> <a.pdf> [b.pdf ...]')
        return 1
    for f in files:
        harvest(f, outdir)
    return 0


if __name__ == '__main__':
    sys.exit(main())
