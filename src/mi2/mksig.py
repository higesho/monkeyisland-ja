# 検索式フックのパターンを 復号後の Monkey2.exe の写し から作り、src/sigs.h に書く
#   python tools/mksig.py [写しのパス]
# 各パターンは「伏せ字付きバイト列」「一致位置からの距離」「種類」。実行時は DLL が .text を検索して位置を得る。
#   種類 0: 一致位置+距離がその関数
#   種類 1: 一致位置+距離にある 4 バイトの値（命令の即値＝データのアドレス）
#   種類 2: 一致位置+距離にある call（e8 rel32）の行き先
#   伏せる: イメージ内を指す 4 バイト値（この exe には再配置表がないので値で判断）、call/jmp/jcc の rel32
import os, struct, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
EXE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'work/mi2_mem.bin')

D = open(EXE, 'rb').read()          # 復号後のイメージの写し（番地＝位置）
_p = struct.unpack_from('<I', D, 60)[0]; BASE = struct.unpack_from('<I', D, _p + 52)[0]; IEND = BASE + len(D)
_so = _p + 24 + struct.unpack_from('<H', D, _p + 20)[0]; _vs, _va = struct.unpack_from('<2I', D, _so + 8)
CVA = BASE + _va; CODE = D[_va:_va + _vs]

MASKED = bytearray(len(CODE))
for i in range(len(CODE) - 3):
    v = struct.unpack_from('<I', CODE, i)[0]
    if BASE + 0x1000 <= v < IEND:
        for k in range(4): MASKED[i + k] = 1
for i in range(len(CODE) - 5):
    b = CODE[i]
    if b in (0xe8, 0xe9):
        t = CVA + i + 5 + struct.unpack_from('<i', CODE, i + 1)[0]
        if CVA <= t < CVA + len(CODE):
            for k in range(1, 5): MASKED[i + k] = 1
    if b == 0x0f and 0x80 <= CODE[i + 1] <= 0x8f and i + 6 <= len(CODE):
        t = CVA + i + 6 + struct.unpack_from('<i', CODE, i + 2)[0]
        if CVA <= t < CVA + len(CODE):
            for k in range(2, 6): MASKED[i + k] = 1

def hits(lo, hi, limit=2):
    pat = CODE[lo:hi]; m = [not MASKED[j] for j in range(lo, hi)]
    k = next((j for j in range(len(m) - 3) if all(m[j:j + 4])), None)
    if k is None: return None
    key = pat[k:k + 4]; out = []; i = CODE.find(key)
    while i >= 0:
        s = i - k
        if s >= 0 and s + len(pat) <= len(CODE) and all(not mm or CODE[s + j] == pat[j] for j, mm in enumerate(m)):
            out.append(s)
            if len(out) >= limit: break
        i = CODE.find(key, i + 1)
    return out

def make(va, pres=(0, 8, 16, 24, 32), minpost=16):
    t = va - CVA
    for post in range(minpost, 129, 4):
        for pre in pres:
            lo, hi = t - pre, t + post
            if lo < 0 or hi > len(CODE): continue
            if sum(1 for j in range(lo, hi) if not MASKED[j]) < 10: continue
            if hits(lo, hi) == [lo]:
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
    ('LOADUI',  0x482610, 0),    # 画面の文の読み込み（ecx=管理, stdcall 2 引数）
    ('LOADSP',  0x4826f0, 0),    # 台詞の読み込み（ecx=管理）
    ('WIDTH',   0x4dc880, 0),    # 幅（edi=字形, stdcall: 出力, 文, 長さ）
    ('DRAW',    0x4dbfa0, 0),    # 1 続きの描画（stdcall 12 引数）
    ('WRAP',    0x4dd390, 0),    # 行分け（cdecl: 結果, 文, 字形, 枠）
    ('PUSHLINE',0x4dd970, 0),    # 行の記録を足す（eax=表, edi=記録）
    ('QUAD',    0x4dac60, 0),    # 矩形を積む（ecx=束, xmm2, xmm4, stdcall 12 引数）
    ('UNZ',     0x4d5371, 0),    # 画像の展開の終わり（edi=読み込み中の画像）
    ('DEV',     0x4d9f5e, 'W'),  # IDirect3DDevice9* の置き場所（mov ecx,[…] の即値）
]

if __name__ == '__main__':
    out = []
    for name, va, kind in SIGS:
        r = None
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
    hdr = ('/* 検索式フックのパターン（tools/mksig.py が 復号後の Monkey2.exe の .text から作る。手で直さない）\n'
           '   pat: 伏せ字付きバイト列、off: 一致位置から目的の位置までの距離\n'
           '   kind 0: その位置、1: その位置の 4 バイト値（即値のアドレス）、2: その位置の call の行き先 */\n'
           '#pragma once\n'
           'typedef struct { const char *name, *pat; int off, kind; } Sig;\n'
           'enum { ' + ', '.join('S_' + e[0] for e in SIGS) + ', S_COUNT };\n'
           '#ifdef MIJP_SIGS_TABLE\n'
           'static const Sig g_sigs[S_COUNT] = {\n' + '\n'.join(lines) + '\n};\n'
           '#endif\n')
    p = os.path.join(ROOT, 'src', 'sigs.h')
    open(p, 'w', encoding='utf-8', newline='\r\n').write(hdr)
    print(p)
