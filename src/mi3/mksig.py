# 検索式フックのパターンを scummvm.exe から作り、src/sigs.h に書く
#   python tools/mksig.py [写しのパス]
# 各パターンは「伏せ字付きバイト列」「一致位置からの距離」「種類」。実行時は DLL が .text を検索して位置を得る。
#   種類 0: 一致位置+距離がその関数
#   種類 1: 一致位置+距離にある 4 バイトの値（命令の即値＝データのアドレス）
#   種類 2: 一致位置+距離にある call（e8 rel32）の行き先
#   伏せる: イメージ内を指す 4 バイト値（この exe には再配置表がないので値で判断）、call/jmp/jcc の rel32
import os, struct, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
EXE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, '../ScummVM/scummvm.exe')

import pefile
_pe = pefile.PE(EXE, fast_load=True); D = bytes(_pe.get_memory_mapped_image())
_p = struct.unpack_from('<I', D, 60)[0]; BASE = struct.unpack_from('<I', D, _p + 52)[0]; IEND = BASE + len(D)
_so = _p + 24 + struct.unpack_from('<H', D, _p + 20)[0]; _vs, _va = struct.unpack_from('<2I', D, _so + 8)
FULL = D[_va:_va + _vs]; TVA = BASE + _va
def region(start, size):
    """この範囲だけ伏せ字を計算する（一意かどうかは .text 全体で確かめる）"""
    global CVA, CODE, MASKED
    CVA = start; CODE = FULL[start - TVA:start - TVA + size]; MASKED = mask()

def mask():
    M = bytearray(len(CODE))
    for i in range(len(CODE) - 3):
        v = struct.unpack_from('<I', CODE, i)[0]
        if BASE + 0x1000 <= v < IEND:
            for k in range(4): M[i + k] = 1
    for i in range(len(CODE) - 5):
        b = CODE[i]
        if b in (0xe8, 0xe9):
            t = CVA + i + 5 + struct.unpack_from('<i', CODE, i + 1)[0]
            if TVA <= t < TVA + _vs:
                for k in range(1, 5): M[i + k] = 1
        if b == 0x0f and 0x80 <= CODE[i + 1] <= 0x8f and i + 6 <= len(CODE):
            t = CVA + i + 6 + struct.unpack_from('<i', CODE, i + 2)[0]
            if TVA <= t < TVA + _vs:
                for k in range(2, 6): M[i + k] = 1
    return M
region(TVA, 0x120000)      # 文字処理は .text の先頭側にある

def hits(lo, hi, limit=2):
    pat = CODE[lo:hi]; m = [not MASKED[j] for j in range(lo, hi)]
    k = next((j for j in range(len(m) - 3) if all(m[j:j + 4])), None)
    if k is None: return None
    key = pat[k:k + 4]; out = []; i = FULL.find(key)
    while i >= 0:
        s = i - k
        if s >= 0 and s + len(pat) <= len(FULL) and all(not mm or FULL[s + j] == pat[j] for j, mm in enumerate(m)):
            out.append(s)
            if len(out) >= limit: break
        i = FULL.find(key, i + 1)
    return out

def make(va, pres=(0, 8, 16, 24, 32), minpost=16):
    t = va - CVA
    for post in range(minpost, 129, 4):
        for pre in pres:
            lo, hi = t - pre, t + post
            if lo < 0 or hi > len(CODE): continue
            if sum(1 for j in range(lo, hi) if not MASKED[j]) < 10: continue
            if hits(lo, hi) == [lo + CVA - TVA]:
                s = ' '.join('??' if MASKED[j] else '%02x' % CODE[j] for j in range(lo, hi))
                return s, pre
    return None

def calls_to(target):
    out = []
    for i in range(len(CODE) - 5):
        if CODE[i] == 0xe8 and CVA + i + 5 + struct.unpack_from('<i', CODE, i + 1)[0] == target: out.append(CVA + i)
    return out

def imm_refs(value):
    """value を即値／変位に持つ命令の、その 4 バイトの位置"""
    key = struct.pack('<I', value); out = []; i = CODE.find(key)
    while i >= 0:
        out.append(CVA + i); i = CODE.find(key, i + 1)
    return out

# (名前, 今の Steam 版での位置, 種類)。種類 0 は関数の先頭で探し、見つからなければその関数を呼ぶ call の位置で探す（種類 2）
SIGS = [
    ('CJK',    0x48d604, 0),    # ScummEngine::loadCJKFont()
    ('XLAT',   0x424d04, 0),    # ScummEngine_v7::translateText(文, 出力)
    ('CONV',   0x4244b0, 0),    # ScummEngine::convertMessageToString(文, 出力, 大きさ)
    ('VERB',   0x429abc, 0),    # ScummEngine_v7::drawVerb(番号, 状態)
    ('WIDTH',  0x48c180, 0),    # CharsetRenderer::getStringWidth(種類, 文)
    ('BREAK',  0x48c3f0, 0),    # CharsetRenderer::addLinebreaks(種類, 文, 位置, 幅)
    ('PRINT',  0x48b8a0, 0),    # CharsetRendererNut::printChar(字, 印)
    ('NW',     0x4ed432, 0),    # NutRenderer::getCharWidth(字)
    ('NH',     0x4ed484, 0),    # NutRenderer::getCharHeight(字)
    ('NDRAW',  0x4ed7ee, 0),    # NutRenderer::draw2byte(面, 字, x, y, 色)
    ('SCHAR',  0x449128, 0),    # SmushFont::drawChar(面, 幅, x, y, 字)
    ('SSTR',   0x44951e, 0),    # SmushFont::drawString(文, 面, 幅, 高さ, x, y, 中央)
    ('SWRAP',  0x449632, 0),    # SmushFont::drawStringWrap(文, 面, 幅, 高さ, x, y, 左, 右, 中央)
    ('STRIP',  0x49d004, 0),    # Gdi::drawStrip(先, 面, x, y, 幅, 高さ, 帯の番号, SMAP)
    ('GUI',    0x11b80a4, 0),   # Graphics::Font::drawString(面, 文, x, y, 幅, 色, 寄せ, ずれ, 省略)
]

if __name__ == '__main__':
    out = []
    for name, va, kind in SIGS:
        r = None
        if not CVA <= va < CVA + len(CODE): region(va - 0x1000, 0x3000)
        if kind == 'P':
            r = make(va, (2, 6, 10, 14, 20, 28, 36))
            if r: s, pre = r; out.append((name, s, pre, 0, va))
        elif kind == 'V':
            r = make(va + 1, (1, 2, 4, 8, 12, 16, 23, 27, 31))
            if r: s, pre = r; out.append((name, s, pre, 1, va + 1))
        elif kind == 'W':
            r = make(va + 2, (2, 3, 6, 10, 14, 20, 27, 31, 40, 48))
            if r: s, pre = r; out.append((name, s, pre, 1, va + 2))
        elif kind == 0:
            r = make(va, (0,))
            if r: s, pre = r; out.append((name, s, pre, 0, va))
            else:
                for site in calls_to(va):
                    r = make(site)
                    if r: s, pre = r; out.append((name, s, pre, 2, site)); break
        else:
            for site in imm_refs(va):
                r = make(site, (0, 1, 2, 3, 6, 8, 12, 16, 23, 27, 31))
                if r: s, pre = r; out.append((name, s, pre, 1, site)); break
        if not r: raise SystemExit('not unique: %s %08x' % (name, va))
        print('%-11s kind=%d site=%08x pre=%2d len=%d' % (name, out[-1][3], out[-1][4], out[-1][2], len(out[-1][1].split())))
    lines = ['    { "%s", "%s", %d, %d },   /* %08x */' % (n, s, pre, k, site) for n, s, pre, k, site in out]
    hdr = ('/* 検索式フックのパターン（tools/mksig.py が scummvm.exe の .text から作る。手で直さない）\n'
           '   pat: 伏せ字付きバイト列、off: 一致位置から目的の位置までの距離\n'
           '   kind 0: その位置、1: その位置の 4 バイト値（即値のアドレス）、2: その位置の call の行き先 */\n'
           '#pragma once\n'
           'typedef struct { const char *name, *pat; int off, kind; } Sig;\n'
           'enum { ' + ', '.join('S_' + e[0] for e in SIGS) + ', S_COUNT };\n'
           '#ifdef CMJP_SIGS_TABLE\n'
           'static const Sig g_sigs[S_COUNT] = {\n' + '\n'.join(lines) + '\n};\n'
           '#endif\n')
    p = os.path.join(ROOT, 'src', 'sigs.h')
    open(p, 'w', encoding='utf-8', newline='\r\n').write(hdr)
    print(p)
