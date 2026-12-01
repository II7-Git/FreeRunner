"""
FreeRunner - 파이프 메시(OBJ) 생성 스크립트

X축 방향으로 누운 원통을 만든다. 크기는 LevelBlock 큐브와 같은 0~100cm 박스에 꼭 맞고
기준점은 모서리(최소 좌표)라서, 액터 스케일(X=길이, Y=폭, Z=높이)을 그대로 파이프 치수로 쓸 수 있다.

사용법: python -I make_pipe_obj.py <출력 .obj 경로> [분할 수]
"""
import math
import sys

SIZE = 100.0
RADIUS = SIZE / 2.0
CENTER = SIZE / 2.0
# 언리얼 OBJ 가져오기(Interchange)는 Y축을 뒤집는다. 가져온 뒤 Y가 0~100이 되도록 원본은 -100~0에 만든다.
CENTER_Y = -CENTER


def build(path, segments):
    verts = []
    normals = []
    uvs = []
    faces = []

    # 옆면: 양 끝 고리 정점
    for end_x in (0.0, SIZE):
        for i in range(segments + 1):
            a = 2.0 * math.pi * i / segments
            verts.append((end_x, CENTER_Y + RADIUS * math.cos(a), CENTER + RADIUS * math.sin(a)))
            uvs.append((end_x / SIZE, i / segments))
    for i in range(segments + 1):
        a = 2.0 * math.pi * i / segments
        normals.append((0.0, math.cos(a), math.sin(a)))
    ring = segments + 1
    for i in range(segments):
        a0, a1 = i, i + 1
        b0, b1 = ring + i, ring + i + 1
        # OBJ 인덱스는 1부터. 바깥을 향하도록 감는 순서를 맞춘다.
        faces.append(((a0, a0, a0), (b1, b1, a1), (b0, b0, a0)))
        faces.append(((a0, a0, a0), (a1, a1, a1), (b1, b1, a1)))

    # 양 끝 뚜껑
    cap_normal_base = len(normals)
    normals.append((-1.0, 0.0, 0.0))
    normals.append((1.0, 0.0, 0.0))
    for cap, end_x in enumerate((0.0, SIZE)):
        center_index = len(verts)
        verts.append((end_x, CENTER_Y, CENTER))
        uvs.append((0.5, 0.5))
        first = len(verts)
        for i in range(segments):
            a = 2.0 * math.pi * i / segments
            verts.append((end_x, CENTER_Y + RADIUS * math.cos(a), CENTER + RADIUS * math.sin(a)))
            uvs.append((0.5 + 0.5 * math.cos(a), 0.5 + 0.5 * math.sin(a)))
        n = cap_normal_base + cap
        for i in range(segments):
            p0 = first + i
            p1 = first + (i + 1) % segments
            if cap == 0:
                faces.append(((center_index, center_index, n), (p0, p0, n), (p1, p1, n)))
            else:
                faces.append(((center_index, center_index, n), (p1, p1, n), (p0, p0, n)))

    with open(path, "w", encoding="ascii") as f:
        f.write("# FreeRunner pipe mesh, X-aligned cylinder in a 0..100cm box\n")
        for v in verts:
            f.write("v %.4f %.4f %.4f\n" % v)
        for t in uvs:
            f.write("vt %.4f %.4f\n" % t)
        for nrm in normals:
            f.write("vn %.4f %.4f %.4f\n" % nrm)
        for face in faces:
            f.write("f " + " ".join("%d/%d/%d" % (p + 1, t + 1, nn + 1) for (p, t, nn) in face) + "\n")


if __name__ == "__main__":
    out = sys.argv[1]
    seg = int(sys.argv[2]) if len(sys.argv) > 2 else 24
    build(out, seg)
    print("written", out)
