# Generates Docs/Design/course_plan.html: the 3-district course plan (top-down map + height profile).
# Units: metres. x = east, y = north. Edit the tables below and re-run:  python gen_course_plan.py
#
# v2 (2026-12-01): each district follows a different real NYC street form so they read differently:
#   1 Harlem   - long east-west row-house blocks (two house rows back to back, backyard between),
#                a park that blocks the middle, an elevated railway running north-south on an avenue.
#   2 Shopping - grid cut by a Broadway-style diagonal: triangular blocks and two plazas.
#   3 High-rise - few big lots, tall setback towers.
import math, os

HERE = os.path.dirname(__file__)
OUT = os.path.join(HERE, '..', '..', '..', 'Docs', 'Design', 'course_plan.html')
MAP_W, MAP_H = 690, 330
HOUSE_DEPTH = 12

# ---- blocks -------------------------------------------------------------------------------------
# kind: row (row houses + backyard), shop, tower, park, pcg.  label shown on the map for playable blocks.
BLOCKS = []
def add(d, x0, x1, y0, y1, kind, label=''):
    BLOCKS.append(dict(d=d, x0=x0, x1=x1, y0=y0, y1=y1, kind=kind, label=label))

# District 1 - Harlem (v3, matches Tools/LevelKit/build_course01.py): 3 columns of 64m (10m avenue, then the 14m
# avenue carrying the elevated railway), 6 rows of 29m blocks (12m house rows + 5m backyard) with 7m streets.
D1_COLS = [(0, 64), (74, 138), (152, 216)]
D1_ROWS = [(0, 29), (36, 65), (72, 101), (108, 137), (144, 173), (180, 209)]
D1_PCG = {(2, 0), (0, 5), (1, 5)}
d1_names = iter('ABCDEFGHIJKLMNOP')
for r, (y0, y1) in enumerate(D1_ROWS):
    for c, (x0, x1) in enumerate(D1_COLS):
        if c == 1 and r in (2, 3):
            continue  # park
        if (c, r) in D1_PCG:
            add(1, x0, x1, y0, y1, 'pcg')
        else:
            add(1, x0, x1, y0, y1, 'row', next(d1_names))
add(1, 74, 138, 72, 137, 'park', '공원')
D1_VIADUCT = (138, 152)          # avenue carrying the elevated railway (top at 16m)
CHURCH_XY = (52, 150)

# District 2 - Shopping (v2 build, matches Tools/LevelKit/build_course01.py): 3 columns of 64m (10m avenues),
# 5 rows of 42m blocks (three attached 14m rows) with 7m streets, Broadway diagonal 12m. Lots the diagonal touches are
# trimmed, so the open triangles at the two avenue crossings are the plazas.
D2_COLS = [(236, 300), (310, 374), (384, 448)]
D2_ROWS = [(0, 42), (49, 91), (98, 140), (147, 189), (196, 238)]
D2_PLAY = {(0, 1), (0, 2), (0, 3), (1, 1), (1, 2), (1, 3), (1, 4), (2, 2), (2, 3), (2, 4)}
d2_names = iter('PQRSTUVWXYZ')
for r, (y0, y1) in enumerate(D2_ROWS):
    for c, (x0, x1) in enumerate(D2_COLS):
        if (c, r) in D2_PLAY:
            add(2, x0, x1, y0, y1, 'shop', next(d2_names))
        else:
            add(2, x0, x1, y0, y1, 'pcg')
BROADWAY = ((226, 40), (458, 230), 12)   # centreline start, end, width
def bw_y(x):
    (ax, ay), (bx, by), _ = BROADWAY
    return ay + (x - ax) * (by - ay) / (bx - ax)
PLAZAS = [(305, bw_y(305), '헤럴드 광장'), (379, bw_y(379), '타임스 광장')]
STATION_RECT = (216, 236, 106, 122)

# District 3 - High-rise: 2 columns of 100m lots (old coordinates, moved west by SHIFT3 below; not built yet).
D3_COLS = [(640, 740), (752, 860)]
D3_ROWS = [(20, 110), (122, 212), (224, 320)]
D3_KIND = {(0, 2): ('tower', '1'), (1, 2): ('tower', '2'), (0, 1): ('tower', '3'), (1, 1): ('tower', '목표'), (0, 0): ('pcg', ''), (1, 0): ('pcg', '')}
for r, (y0, y1) in enumerate(D3_ROWS):
    for c, (x0, x1) in enumerate(D3_COLS):
        k, lab = D3_KIND[(c, r)]
        add(3, x0, x1, y0, y1, k, lab)

# ---- routes ---------------------------------------------------------------------------------------
# style: main (district colour, thick), alt (district colour, thin), hard (purple dashed)
# MAIN points carry heights for the profile: (x, y, h, note); a repeated point with a new height = elevator.
MAIN = [
    # 1 Harlem - south row, plank over the avenue, backyard jump, scaffold over the street, down onto the railway, fire escape
    (10, 6, 20, '출발'), (60, 6, 20.5, ''), (69, 6, 20.5, ''), (85, 6, 21, ''), (85, 23, 21, ''), (95, 32, 21, ''),
    (110, 42, 21.5, ''), (110, 59, 21.5, ''), (136, 59, 22, ''), (145, 62, 16, '철도 위로'), (145, 99, 16, ''),
    (145, 109, 18.5, ''), (154, 114, 22, ''), (212, 114, 24, ''),
    # station roof over the boundary avenue
    (226, 114, 25.5, ''), (238, 105, 27, ''),
    # 2 Shopping - south over Broadway on sign bridge 1, east along the south-east side, north over sign bridge 2
    (285, 105, 29, ''), (285, 77, 29, ''), (299, 70, 29, ''), (311, 70, 29, ''), (368, 84, 33, ''), (368, 99, 35.5, ''),
    (373, 119, 35.5, ''), (385, 119, 35.5, ''), (392, 140, 38, ''), (392, 147, 38, ''), (421, 185, 40, ''),
    (421, 210, 40, ''), (436, 231, 42, ''),
    # crossing to 3 (old coordinates, shifted below)
    # (built 2026-12-01: steel beam at 42m, hoist 42 -> 60m; old coordinates = built x + SHIFT3)
    (648, 231, 42, ''), (676, 243, 42, ''), (676, 243, 60, '호이스트'),
    # 3 High-rise - tower 1 setbacks, skybridge, tower 2 setbacks, scaffold bridge, goal tower setbacks
    (700, 250, 60, ''), (706, 270, 63.5, ''), (722, 264, 67, ''), (732, 272, 70, ''), (754, 272, 70, ''),
    (774, 240, 70, ''), (778, 240, 71.5, ''), (796, 234, 74, ''), (803, 212, 74, ''), (792, 206, 74, ''),
    (792, 202, 77.5, ''), (792, 194, 80, ''), (784, 170, 83.5, ''), (800, 165, 85, ''), (815, 151, 85, ''),
    (815, 151, 97, '곤돌라'), (818, 134, 100, '도착'),
]
ROUTES = [
    # Harlem: northern "row-house roofs" route - long and safe, past the church, around the park
    ('alt', 1, [(10, 6), (24, 6), (24, 167), (69, 167), (145, 167), (160, 167), (160, 150), (175, 140), (190, 131),
                (190, 114), (212, 114)]),
    # Harlem: east-block links (wall run and plank between block rows)
    ('alt', 1, [(200, 59), (200, 78), (180, 95), (180, 114)]),
    # Harlem: hard - water-tank launch over the 10m avenue (bonus over the gap), then down onto the railway (bonus)
    ('hard', 1, [(24, 59), (52, 59), (69, 59), (110, 59)]),
    ('hard', 1, [(145, 62), (145, 85), (145, 99)]),
    # Shopping: north grid north-west of Broadway
    ('alt', 2, [(238, 105), (280, 133), (280, 150), (299, 168), (311, 168), (368, 182), (368, 200), (373, 203),
                (385, 203), (400, 215), (436, 231)]),
    # Shopping: hard - water-tank launch over an avenue, wall run over a street
    ('hard', 2, [(280, 150), (288, 154), (300, 154), (311, 154), (330, 165)]),
    ('hard', 2, [(334, 84), (334, 99), (345, 108)]),
    # High-rise: wall run to tower 3, its setbacks and a plank to the goal tower; crane jib from tower 2
    ('alt', 3, [(712, 228), (712, 213), (692, 200), (674, 178), (704, 160), (720, 162), (752, 165), (792, 206)]),
    ('hard', 3, [(770, 266), (770, 197)]),
]
# Features: (id, x, y, kind, title, detail)  kind: cross, bonus, mark, move, lift
FEATURES = [
    ('1', 69, 6, 'cross', '판자 다리', '애비뉴(10m)를 판자로 건넘'),
    ('2', 95, 32, 'cross', '비계 다리', '옆길(7m)을 난간 달린 비계로 건넘 (질주 점프로도 건널 수 있음)'),
    ('3', 145, 80, 'move', '고가 철도 달리기', '철도 위(16m)로 내려서서 북쪽으로 질주, 비상계단(경사로 + 데크 18.5m + 벽 오르기 3.5m)으로 다시 지붕'),
    ('4', 24, 104, 'cross', '뒷마당·옆길 건너기', '뒷마당(5m)은 그냥 점프, 옆길(7m)은 판자·비계·가벽 벽 달리기'),
    ('5', 52, 150, 'mark', '교회 첨탑', '할렘 랜드마크(29m + 첨탑), 북쪽 길의 방향 기준'),
    ('6', 58, 59, 'bonus', '물탱크 발판 점프', '어려운 길: 경사로 → 데크 → 물탱크 꼭대기(+5m)에서 애비뉴(10m)를 건넘, 공중 보너스'),
    ('7', 106, 104, 'mark', '공원', '가운데를 막는 공원, 북쪽으로 돌거나 철도로 돌아감'),
    ('8', 226, 114, 'cross', '철도역 지붕', '구역 경계 대로(20m) 위 역 지붕: 할렘 지붕 → 역 → 상점 지붕을 맨틀(1.5m)로 두 번'),
    ('9', 285, 90, 'cross', '브로드웨이 표지 다리 1', '브로드웨이(약 21m)를 난간 달린 표지 다리로 건넘, 옆 간판은 벽 달리기 가능'),
    ('10', 305, 70, 'cross', '판자·비계 다리', '애비뉴(10m)·옆길(7m)을 판자·비계로 건너며 남동쪽 상점가를 따라감'),
    ('11', 421, 199, 'cross', '브로드웨이 표지 다리 2', '타임스 광장 북쪽에서 브로드웨이를 다시 건너 출구로'),
    ('12', 300, 154, 'bonus', '물탱크 발판 점프', '어려운 길: 북쪽 길에서 애비뉴(10m)를 물탱크 꼭대기에서 건넘, 공중 보너스'),
    ('13', 455, 231, 'cross', '철골 빔 다리', '상점 출구(42m)에서 브로드웨이·경계 대로(약 28m) 위 철골 빔을 걸어 공사 중인 타워 포디움으로'),
    ('14', 676, 243, 'lift', '공사용 호이스트', '엘리베이터: 42m → 60m, 약 6초 (가운데 버튼, 정류장 호출 버튼)'),
    ('15', 745, 272, 'cross', '스카이브리지', '타워 1 셋백(60 → 70m: 오르기·경사로·오르기) → 유리 통로 지붕 위를 달려 타워 2'),
    ('16', 770, 230, 'bonus', '크레인 팔 건너기', '어려운 길: 타워 2 옥상 크레인(오르기 세 번, 80m)의 팔 위를 걸어 목표 타워 80m 테라스로'),
    ('17', 815, 151, 'lift', '창문 청소 곤돌라', '목표 타워 셋백(74 → 85m) 뒤 엘리베이터 85m → 97m, 헬기장(100m)은 벽 오르기'),
    ('18', 712, 220, 'cross', '타워 3 우회길', '옆길(7m) 벽 달리기 → 타워 3 셋백(60 → 74m) → 판자로 애비뉴를 건너 목표 타워'),
]
BONUS = [(69, 59), (145, 85), (305, 154), (334, 94), (770, 214), (712, 220)]

# ---- move district 3 west by SHIFT3 (its tables still use the first drawing's coordinates) -----------
SHIFT3, SHIFT3_FROM = 172, 600
def sh(x):
    return x - SHIFT3 if x >= SHIFT3_FROM else x
for b in BLOCKS:
    if b['d'] == 3:
        b['x0'], b['x1'] = sh(b['x0']), sh(b['x1'])
MAIN = [(sh(x), y, h, n) for x, y, h, n in MAIN]
ROUTES = [(s, d, [(sh(x), y) for x, y in pts]) for s, d, pts in ROUTES]
FEATURES = [(i, sh(x), y, k, t, dd) for i, x, y, k, t, dd in FEATURES]
BONUS = [(sh(x), y) for x, y in BONUS]
D_START = {1: 0, 2: 236, 3: 468}            # district west edges
BOUNDARY_AVENUES = [(216, 236), (448, 468)]

DCOL = {1: 'var(--d1)', 2: 'var(--d2)', 3: 'var(--d3)'}

# ---- drawing helpers ----------------------------------------------------------------------------
S = 1.0; OX, OY = 30, 34
def mx(x): return OX + x * S
def my(y): return OY + (MAP_H - y) * S
VBW, VBH = int(OX * 2 + MAP_W * S), int(OY + MAP_H * S + 70)
def rect(x0, x1, y0, y1, attrs):
    return f'<rect x="{mx(x0):.1f}" y="{my(y1):.1f}" width="{(x1-x0)*S:.1f}" height="{(y1-y0)*S:.1f}" {attrs}/>'

def draw_block(b):
    out = []; d = b['d']; col = DCOL[d]; x0, x1, y0, y1 = b['x0'], b['x1'], b['y0'], b['y1']
    k = b['kind']
    if k == 'pcg':
        return [rect(x0, x1, y0, y1, 'fill="url(#pcg)" stroke="var(--line)" stroke-width="0.6"')]
    if k == 'park':
        out.append(rect(x0, x1, y0, y1, 'fill="var(--park)" stroke="var(--line)" stroke-width="0.6"'))
        out.append(f'<path d="M{mx(x0+8)} {my(y0+8)} Q{mx((x0+x1)/2)} {my((y0+y1)/2+30)} {mx(x1-8)} {my(y1-8)}" fill="none" stroke="var(--bg)" stroke-width="2"/>')
        return out
    out.append(rect(x0, x1, y0, y1, f'fill="{col}" fill-opacity="0.10" stroke="{col}" stroke-width="1.2"'))
    if k == 'row':
        # two rows of narrow houses (12m deep) with a 5m backyard strip between
        seed = int(x0 * 7 + y0 * 3)
        for (a, c) in ((y0, y0 + HOUSE_DEPTH), (y1 - HOUSE_DEPTH, y1)):
            x = x0; i = 0
            while x < x1 - 1:
                w = [7, 9, 6, 8, 10, 7][(seed + i) % 6]
                w = min(w, x1 - x)
                op = 0.26 + 0.12 * ((seed + i) % 3)
                out.append(rect(x, x + w - 0.8, a, c, f'fill="{col}" fill-opacity="{op:.2f}"'))
                x += w; i += 1
    elif k == 'shop':
        seed = int(x0 + y0)
        widths = [[30, 25, 35], [22, 40, 28], [35, 30, 25]][seed % 3]
        x = x0
        for i, w in enumerate(widths):
            w = w * (x1 - x0) / 90.0
            out.append(rect(x, x + w - 3, y0 + 3, y1 - 3, f'fill="{col}" fill-opacity="{0.22 + 0.1 * (i % 2):.2f}"'))
            x += w
    elif k == 'tower':
        # nested setbacks
        for i, inset in enumerate((6, 18, 30)):
            out.append(rect(x0 + inset, x1 - inset, y0 + inset * 0.8, y1 - inset * 0.8, f'fill="{col}" fill-opacity="{0.18 + 0.12 * i:.2f}"'))
    if b['label']:
        out.append(f'<text x="{mx(x0)+4:.1f}" y="{my(y1)+12:.1f}" class="blk" fill="{col}">{b["label"]}</text>')
    return out

parts = [f'<rect x="{mx(0)-10}" y="{my(MAP_H)-10}" width="{MAP_W*S+20}" height="{MAP_H*S+20}" fill="var(--street)" rx="4"/>']
for b in BLOCKS:
    parts += draw_block(b)
# Broadway band + plazas (drawn over the blocks they cut)
(ax, ay), (bx, by), w = BROADWAY
nx, ny = -(by - ay), (bx - ax); L = math.hypot(nx, ny); nx, ny = nx / L * w / 2, ny / L * w / 2
poly = [(ax + nx, ay + ny), (bx + nx, by + ny), (bx - nx, by - ny), (ax - nx, ay - ny)]
parts.append('<polygon points="' + ' '.join(f'{mx(x):.1f},{my(y):.1f}' for x, y in poly) + '" fill="var(--street)"/>')
for px_, py_, name in PLAZAS:
    parts.append(rect(px_ - 10, px_ + 10, py_ - 10, py_ + 10, 'fill="var(--plaza)" stroke="var(--line)" stroke-width="0.6"'))
    parts.append(f'<text x="{mx(px_):.1f}" y="{my(py_-10)+12:.1f}" class="dim" text-anchor="middle">{name}</text>')
parts.append(f'<text x="{mx(262):.1f}" y="{my(bw_y(262))+3:.1f}" class="dim" text-anchor="middle" transform="rotate(-39 {mx(262):.1f} {my(bw_y(262)):.1f})">브로드웨이</text>')
sx0, sx1, sy0, sy1 = STATION_RECT
parts.append(rect(sx0, sx1, sy0, sy1, 'fill="var(--d2)" fill-opacity="0.35" stroke="var(--d2)" stroke-width="1"'))
# elevated railway
va, vb = D1_VIADUCT
parts.append(rect(va + 2, vb - 2, -5, 214, 'fill="var(--rail)"'))
for y in range(-4, 214, 8):
    parts.append(f'<line x1="{mx(va+2):.1f}" y1="{my(y):.1f}" x2="{mx(vb-2):.1f}" y2="{my(y):.1f}" stroke="var(--bg)" stroke-width="1"/>')
parts.append(f'<text x="{mx(vb)+2:.1f}" y="{my(214)+4:.1f}" class="dim">고가 철도 16m</text>')
# church
cx, cy = CHURCH_XY
parts.append(f'<g transform="translate({mx(cx):.1f},{my(cy):.1f})"><rect x="-6" y="-10" width="12" height="20" fill="var(--fg)" opacity="0.75"/><line x1="0" y1="-18" x2="0" y2="-10" stroke="var(--fg)" stroke-width="2"/><line x1="-4" y1="-15" x2="4" y2="-15" stroke="var(--fg)" stroke-width="2"/></g>')
# routes
for style, d, pts in ROUTES:
    p = ' '.join(f'{mx(x):.1f},{my(y):.1f}' for x, y in pts)
    if style == 'hard':
        parts.append(f'<polyline points="{p}" fill="none" stroke="var(--hard)" stroke-width="2.6" stroke-dasharray="6 4" stroke-linecap="round" stroke-linejoin="round"/>')
    else:
        parts.append(f'<polyline points="{p}" fill="none" stroke="{DCOL[d]}" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" opacity="0.9"/>')
dist_of = lambda x: 1 if x < 226 else (2 if x < 458 else 3)
for i in range(len(MAIN) - 1):
    a, b = MAIN[i], MAIN[i + 1]
    if (a[0], a[1]) == (b[0], b[1]):
        continue
    parts.append(f'<line x1="{mx(a[0]):.1f}" y1="{my(a[1]):.1f}" x2="{mx(b[0]):.1f}" y2="{my(b[1]):.1f}" stroke="{DCOL[dist_of(b[0])]}" stroke-width="5" stroke-linecap="round"/>')
for x, y in BONUS:
    parts.append(f'<polygon points="{mx(x):.1f},{my(y)-6:.1f} {mx(x)+6:.1f},{my(y):.1f} {mx(x):.1f},{my(y)+6:.1f} {mx(x)-6:.1f},{my(y):.1f}" fill="var(--hard)"/>')
icon = {'cross': 'var(--fg)', 'bonus': 'var(--hard)', 'mark': 'var(--muted)', 'move': 'var(--fg)', 'lift': 'var(--lift)'}
for fid, x, y, kind, title, _ in FEATURES:
    X, Y = mx(x), my(y)
    if kind == 'lift':
        parts.append(f'<rect x="{X-9:.1f}" y="{Y-9:.1f}" width="18" height="18" rx="3" fill="var(--lift)"/><text x="{X:.1f}" y="{Y+4:.1f}" class="fid inv" text-anchor="middle">{fid}</text>')
    else:
        parts.append(f'<circle cx="{X:.1f}" cy="{Y:.1f}" r="8.5" fill="var(--bg)" stroke="{icon[kind]}" stroke-width="2"/><text x="{X:.1f}" y="{Y+3.8:.1f}" class="fid" text-anchor="middle">{fid}</text>')
sx, sy = mx(MAIN[0][0]), my(MAIN[0][1]); gx, gy = mx(MAIN[-1][0]), my(MAIN[-1][1])
parts.append(f'<rect x="{sx-6:.1f}" y="{sy+10:.1f}" width="44" height="16" rx="8" fill="var(--fg)"/><text x="{sx+16:.1f}" y="{sy+22:.1f}" class="tag" text-anchor="middle">출발</text>')
parts.append(f'<circle cx="{gx:.1f}" cy="{gy:.1f}" r="5" fill="var(--fg)"/><rect x="{gx-58:.1f}" y="{gy+6:.1f}" width="44" height="16" rx="8" fill="var(--fg)"/><text x="{gx-36:.1f}" y="{gy+18:.1f}" class="tag" text-anchor="middle">도착</text>')
# district names, north arrow, scale
for d, (name, sub) in {1: ('할렘', '19.5~24.5m'), 2: ('상점 지구', '27~42.5m'), 3: ('고층 빌딩', '60~100m')}.items():
    xa = D_START[d]
    y = my(0) + 32
    parts.append(f'<circle cx="{mx(xa)+9:.1f}" cy="{y-4:.1f}" r="9" fill="{DCOL[d]}"/><text x="{mx(xa)+9:.1f}" y="{y:.1f}" class="bullet" text-anchor="middle">{d}</text>')
    parts.append(f'<text x="{mx(xa)+24:.1f}" y="{y:.1f}" class="dname">{name}</text><text x="{mx(xa)+24:.1f}" y="{y+15:.1f}" class="dim">옥상 {sub}</text>')
for xa, xb in BOUNDARY_AVENUES:
    parts.append(f'<text x="{mx((xa+xb)/2):.1f}" y="{my(MAP_H)-14:.1f}" class="dim" text-anchor="middle">대로 20m</text>')
nxp, nyp = mx(MAP_W) - 10, my(0) + 30
parts.append(f'<g transform="translate({nxp:.1f},{nyp:.1f})"><polygon points="0,-14 6,4 0,0 -6,4" fill="var(--fg)"/><text x="0" y="17" class="dim" text-anchor="middle">N</text></g>')
bx0, by0 = mx(352), my(0) + 34
parts.append(f'<line x1="{bx0}" y1="{by0}" x2="{bx0+100*S}" y2="{by0}" stroke="var(--fg)" stroke-width="2"/><line x1="{bx0}" y1="{by0-4}" x2="{bx0}" y2="{by0+4}" stroke="var(--fg)"/><line x1="{bx0+100*S}" y1="{by0-4}" x2="{bx0+100*S}" y2="{by0+4}" stroke="var(--fg)"/><text x="{bx0}" y="{by0+16}" class="dim">0</text><text x="{bx0+100*S}" y="{by0+16}" class="dim" text-anchor="end">100m</text>')
MAP_SVG = (f'<svg viewBox="0 0 {VBW} {VBH}" role="img" aria-label="3개 구역의 도시 배치도. 할렘은 줄집 블록과 공원, 고가 철도 사이로 여러 갈래가 얽히고, 상점 지구는 브로드웨이 대각선과 두 광장을 따라가며, 고층 빌딩 구역의 목표 타워에서 끝난다.">'
           '<defs><pattern id="pcg" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
           '<rect width="6" height="6" fill="var(--pcg)"/><line x1="0" y1="0" x2="0" y2="6" stroke="var(--line)" stroke-width="1"/></pattern></defs>'
           + ''.join(parts) + '</svg>')

# ---- height profile --------------------------------------------------------------------------------
dist = [0.0]
for i in range(1, len(MAIN)):
    a, b = MAIN[i - 1], MAIN[i]
    dist.append(dist[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
TOTAL = dist[-1]
PW, PH, PL, PB, PT = 860, 300, 52, 40, 18
def px(d): return PL + d / TOTAL * (PW - PL - 20)
def py(h): return PT + (1 - h / 110.0) * (PH - PT - PB)
pp = []
bounds = [(0, 1)]
for i in range(1, len(MAIN)):
    if dist_of(MAIN[i][0]) != dist_of(MAIN[i - 1][0]):
        bounds.append((dist[i], dist_of(MAIN[i][0])))
names = {1: '1 할렘', 2: '2 상점 지구', 3: '3 고층 빌딩'}
for j, (d0, dd) in enumerate(bounds):
    d1 = bounds[j + 1][0] if j + 1 < len(bounds) else TOTAL
    pp.append(f'<rect x="{px(d0):.1f}" y="{PT}" width="{px(d1)-px(d0):.1f}" height="{PH-PT-PB}" fill="{DCOL[dd]}" fill-opacity="0.08"/>')
    pp.append(f'<text x="{px(d0)+6:.1f}" y="{PT+14}" class="dname" fill="{DCOL[dd]}">{names[dd]}</text>')
for h in range(0, 101, 20):
    pp.append(f'<line x1="{PL}" y1="{py(h):.1f}" x2="{PW-20}" y2="{py(h):.1f}" stroke="var(--line)" stroke-width="0.6"/><text x="{PL-8}" y="{py(h)+4:.1f}" class="dim" text-anchor="end">{h}m</text>')
for d in range(0, int(TOTAL) + 1, 200):
    pp.append(f'<text x="{px(d):.1f}" y="{PH-PB+16}" class="dim" text-anchor="middle">{d}m</text>')
pp.append(f'<text x="{(PW+PL)/2:.1f}" y="{PH-4}" class="dim" text-anchor="middle">본 경로를 따라 간 거리</text>')
line = ' '.join(f'{px(dist[i]):.1f},{py(MAIN[i][2]):.1f}' for i in range(len(MAIN)))
pp.append(f'<polyline points="{line}" fill="none" stroke="var(--fg)" stroke-width="2.4" stroke-linejoin="round"/>')
for i in range(1, len(MAIN)):
    if dist[i] == dist[i - 1] and MAIN[i][2] != MAIN[i - 1][2]:
        X = px(dist[i])
        pp.append(f'<line x1="{X:.1f}" y1="{py(MAIN[i-1][2]):.1f}" x2="{X:.1f}" y2="{py(MAIN[i][2]):.1f}" stroke="var(--lift)" stroke-width="5"/>')
        pp.append(f'<text x="{X-8:.1f}" y="{py((MAIN[i-1][2]+MAIN[i][2])/2)+4:.1f}" class="dim" fill="var(--lift)" text-anchor="end">{MAIN[i][3]} {MAIN[i-1][2]}→{MAIN[i][2]}m</text>')
    elif MAIN[i][3] in ('철도 위로', '천창 내리막'):
        pp.append(f'<text x="{px(dist[i]):.1f}" y="{py(MAIN[i][2])+16:.1f}" class="dim" text-anchor="middle">{MAIN[i][3]}</text>')
pp.append(f'<circle cx="{px(TOTAL):.1f}" cy="{py(100):.1f}" r="4" fill="var(--fg)"/><text x="{px(TOTAL)-8:.1f}" y="{py(100)-8:.1f}" class="dim" text-anchor="end">도착 100m 헬기장</text>')
PROFILE_SVG = (f'<svg viewBox="0 0 {PW} {PH}" role="img" aria-label="본 경로의 높이 흐름. 할렘 20~24m에서 고가 철도(16m)로 내려갔다 올라오고, 상점 지구에서 42m까지 오른 뒤 호이스트로 60m, 고층 빌딩 셋백을 올라 85m, 곤돌라로 97m, 도착 100m.">' + ''.join(pp) + '</svg>')

# per-district main length
seg = {1: 0.0, 2: 0.0, 3: 0.0}
for i in range(1, len(MAIN)):
    seg[dist_of(MAIN[i][0])] += dist[i] - dist[i - 1]

feat_rows = ''.join(f'<li><span class="fx {k}">{i}</span><div><b>{t}</b><span>{d}</span></div></li>' for i, _, _, k, t, d in FEATURES)
n_play = sum(1 for b in BLOCKS if b['kind'] in ('row', 'shop', 'tower'))
n_pcg = sum(1 for b in BLOCKS if b['kind'] == 'pcg')
html = open(os.path.join(HERE, 'course_plan_template.html'), encoding='utf-8').read()
for k, v in {'{{MAP}}': MAP_SVG, '{{PROFILE}}': PROFILE_SVG, '{{FEATURES}}': feat_rows, '{{TOTAL}}': f'{TOTAL/1000:.2f}',
             '{{D1LEN}}': f'{seg[1]:.0f}', '{{D2LEN}}': f'{seg[2]:.0f}', '{{D3LEN}}': f'{seg[3]:.0f}',
             '{{NPLAY}}': str(n_play), '{{NPCG}}': str(n_pcg)}.items():
    html = html.replace(k, v)
os.makedirs(os.path.dirname(OUT), exist_ok=True)
open(OUT, 'w', encoding='utf-8').write(html)
print('wrote', os.path.abspath(OUT), 'main', round(TOTAL), 'm', {k: round(v) for k, v in seg.items()}, 'playable', n_play, 'pcg', n_pcg)
