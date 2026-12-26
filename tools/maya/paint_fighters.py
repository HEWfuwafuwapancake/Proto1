"""4体の待機FBXに塗装と材質の頂点カラーを追加する。Python 3・外部依存なし。"""
from pathlib import Path
from struct import pack, unpack_from
import zlib


def children(data, start=27):
    while True:
        end, count, size, length = unpack_from('<QQQB', data, start)
        if not end:
            return
        prop = start + 25 + length
        yield data[start+25:prop], prop, prop+size, end
        start = end


def array(data, prop):
    count, encoding, size = unpack_from('<III', data, prop+1)
    raw = data[prop+13:prop+13+size]
    return unpack_from('<%d%s' % (count, chr(data[prop])), zlib.decompress(raw) if encoding else raw)


def meshes(data):
    for key, _, root, _ in children(data):
        if key != b'Objects':
            continue
        for kind, prop, start, end in children(data, root):
            if kind == b'Geometry' and data[prop:start].endswith(b'Mesh'):
                yield start, end, {k: (p, s) for k, p, s, _ in children(data, start)}

def polygons(indices):
    face = []
    for v in indices:
        face.append(v if v >= 0 else ~v)
        if v < 0:
            yield face
            face = []


def islands(points, faces):
    # 離れた装甲を別の部品として扱う。
    parent = list(range(len(points)))

    def root(v):
        while parent[v] != v:
            parent[v] = parent[parent[v]]
            v = parent[v]
        return v

    for face in faces:
        for v in face:
            parent[root(v)] = root(face[0])
    groups = {}
    for i in range(len(points)):
        groups.setdefault(root(i), []).append(i)
    return list(groups.values())

# 0: 塗装、1: 金属、2: プレイヤー色、3: 発光、4: 肌。色はゲームの表示値。
STEEL = ('8794ae', 1)
JOINT = ('263049', 1)
RUBBER = ('16182b', 0)
IVORY = ('fff3df', 0)
PLAYER = ('ff4058', 2)
GOLD = ('ffb343', 1)


def iris(x, y):
    # 目の曲面に沿う楕円。上まぶた側を深い藍にし、下半分に水色の光を入れる。
    u = (x - 2.76) / 0.81
    v = (y - 98.45) / 1.04
    r = (u*u + v*v)**0.5
    if (u + 0.36)**2 + (v - 0.36)**2 < 0.048:
        return ('fffdf4', 3)
    if r > 0.89 or r < 0.32:
        return ('10203b', 0)
    if 0.71 < r < 0.81 and v < 0.25:
        return ('65ece2', 3)
    if v > 0.25:
        return ('18476b', 0)
    return ('158793', 0) if v > -0.28 else ('48cbc5', 0)


def mio(i, x, y, z):
    # Mk.Girl の接続部品。顔、ヘッドホン、前髪は別の色。
    navy = ('23334b', 0)
    pearl = ('f4f5f2', 0)
    trim = ('dba86d', 1)
    skin = ('ffdbc6', 4)
    if i >= 44:
        if y < 95:
            return ('81a6bd', 0)
        return ('b2cedc', 0) if y < 101 else ('dbe9f0', 0)
    if i == 1:
        if 97.35 < y < 99.56 and 1.42 < x < 4.5 and z < 3.74 and z > 1.8:
            return ('fff7f1', 4)
        if 94.62 < y < 95.16 and x < 0.80 and z > 3.6:
            return ('e6978d', 4)
        if 95.8 < y < 97.3 and 2.15 < x < 4.0 and z > 3:
            return ('ffc5b4', 4)
        return skin
    if i in (6, 28):
        return iris(x, y)
    if i in (7, 15, 29, 35):
        return ('262238', 0)
    if i in (21, 42):
        return ('62565a', 0)
    if i == 2:
        if x > 7.5:
            return ('55ccc8', 3) if 99.4 < y < 101.3 else trim
        return navy if y < 105 else pearl
    if i in (19, 39):
        return trim
    if i in (20, 41):
        return pearl if y > 61 else navy
    if i == 0:
        if y > 91:
            return skin
        if y > 81:
            return PLAYER if z < -2 or x > 4.5 else pearl
        if 73 < y < 78:
            return skin
        return navy
    if i == 24:
        return trim if y < 90 else navy
    if i in (23, 40):
        if y > 56:
            return navy
        return skin if y > 47 else pearl
    if i in (22, 43):
        return PLAYER if 21 < y < 30 else pearl
    if i in (14, 34, 9, 31):
        return navy
    if i in (16, 17, 18, 36, 37, 38):
        return RUBBER if 5 < x < 7 else trim
    return STEEL if i in (5, 27, 8, 30) else JOINT


def rei(i, x, y, z):
    teal = ('00bba7', 1)
    if y > 92:
        if 94 < y < 99 and z > 4:
            return ('89ffff', 3)
        return teal if x < 1.8 or y > 103 else IVORY
    if y > 78:
        if x > 14:
            return teal
        return PLAYER if y > 81 else JOINT
    if y > 62:
        return teal if x > 4 or z < -5 else JOINT
    if y > 42:
        return IVORY if x > 5 else JOINT
    if y > 32:
        return JOINT
    if y > 18:
        return PLAYER
    return teal if y > 8 else JOINT


def nova(i, x, y, z):
    navy = ('303568', 1)
    lime = ('b7fb39', 0)
    if y > 92:
        if 96 < y < 101 and z > 0:
            return ('dbff55', 3)
        return IVORY if y > 101 else navy
    if x > 15:
        return lime if x > 20 else navy
    if 76 < y < 91 or 19 < y < 31:
        return PLAYER
    if z < -15:
        return lime if y < 56 else STEEL
    if 63 < y < 72 or 34 < y < 40 or y < 6:
        return JOINT
    if x > 9 or 47 < y < 52 or y > 90:
        return lime
    return navy if y > 14 else IVORY


def gantetsu(i, x, y, z):
    copper = ('db7032', 1)
    if i == 1:
        return ('ffda62', 3) if z > 2 and 99 < y < 103 else RUBBER
    if 5 <= i <= 16:
        return GOLD if i % 2 == 0 else JOINT
    if i in (19, 20, 28, 30):
        return PLAYER
    if i in (0, 18, 33, 37, 45):
        return copper
    if i in (34, 35):
        return ('8e2439', 0) if y > 36 else GOLD
    if i in (40, 48):
        return PLAYER if y > 22 else copper
    if i in (38, 46, 41, 49, 17, 31, 32):
        return RUBBER
    if i in (21, 24, 39, 47):
        return STEEL
    return JOINT


# FBX 7.5 バイナリの既存ノードはプロパティを再変換せず、終了位置だけ振り直す。
def node(key, prop=b'', children=None):
    return (key, int(bool(prop)), prop, children)


def string(key, value):
    return node(key, b'S' + pack('<I', len(value)) + value)


def integer(key, value):
    return node(key, b'I' + pack('<i', value))


def numbers(key, fmt, data):
    raw = zlib.compress(pack('<%d%s' % (len(data), fmt), *data))
    return node(key, fmt.encode() + pack('<III', len(data), 1, len(raw)) + raw)


def layer(index, colors, indices):
    name = (b'Paint', b'Surface')[index]
    return (b'LayerElementColor', 1, b'I' + pack('<i', index), [
        integer(b'Version', 101), string(b'Name', name),
        string(b'MappingInformationType', b'ByPolygonVertex'),
        string(b'ReferenceInformationType', b'IndexToDirect'),
        numbers(b'Colors', 'd', colors), numbers(b'ColorIndex', 'i', indices)])


def reference(index):
    return node(b'LayerElement', children=[
        string(b'Type', b'LayerElementColor'), integer(b'TypedIndex', index)])


def color_layers(data, mesh, paint, number):
    a = array(data, mesh[b'Vertices'][0])
    points = list(zip(a[::3], a[1::3], a[2::3]))
    faces = list(polygons(array(data, mesh[b'PolygonVertexIndex'][0])))
    ids = {}
    if paint == mio:
        groups = islands(points, faces)
        if len(groups) != 78:
            raise ValueError('Mk.Girl parts changed')
        ids = {v: i for i, group in enumerate(groups) for v in group}
    palette, indices = {}, []
    for face in faces:
        x, y, z = [sum(axis)/len(face) for axis in zip(*(points[v] for v in face))]
        color = paint(ids.get(face[0], number), abs(x), y, z)
        indices.extend([palette.setdefault(color, len(palette))] * len(face))
    rgb, masks = [], []
    for color, kind in palette:
        rgb.extend([v/255 for v in bytes.fromhex(color)] + [1.])
        masks.extend([float(kind == 1), float(kind == 2), 0.25 if kind == 4 else float(kind == 3), 1.])
    return layer(0, rgb, indices), layer(1, masks, indices)


def read_nodes(data, start, edits):
    items = []
    for key, p, s, end in children(data, start):
        count = unpack_from('<Q', data, p - len(key) - 17)[0]
        sub = read_nodes(data, s, edits) if s < end else []
        if s in edits:
            # 既存の法線・マテリアルの参照を残す。再実行時は自分の色だけを置換。
            layers = [n for n in sub if n[0] == b'Layer']
            colors = [n for n in sub if n[0] == b'LayerElementColor']
            # ガンテツの造形用のマスクは3・4番目に退避する。
            names = [n[3][1][2][5:] for n in colors]
            if names[:2] == [b'Paint', b'Surface']:
                colors = colors[2:]
                names = names[2:]
            if names and names != [b'SculptFreezeColorTemp', b'SculptMaskColorTemp']:
                raise ValueError('Unrecognized color sets')
            for extra in layers[1:]:
                for n in extra[3]:
                    if n[0] != b'Version' and (n[0] != b'LayerElement' or not n[3][0][2].endswith(b'LayerElementColor')):
                        raise ValueError('Unexpected additional FBX layer')
            base = layers[0][3]
            base[:] = [n for n in base if n[0] != b'LayerElement' or not n[3][0][2].endswith(b'LayerElementColor')]
            base.append(reference(0))
            sub = [n for n in sub if n[0] not in (b'LayerElementColor', b'Layer')]
            sub.extend(edits[s])
            for i, color in enumerate(colors, 2):
                sub.append((color[0], 1, b'I' + pack('<i', i), color[3]))
            sub.append(layers[0])
            for i in range(1, 2 + len(colors)):
                sub.append((b'Layer', 1, b'I' + pack('<i', i), [integer(b'Version', 100), reference(i)]))
        items.append((key, count, data[p:s], sub if s < end else None))
    return items


def write_nodes(out, items):
    for key, count, props, sub in items:
        start = len(out)
        out.extend(pack('<QQQB', 0, count, len(props), len(key)) + key + props)
        if sub is not None:
            write_nodes(out, sub)
        out[start:start+8] = pack('<Q', len(out))
    out.extend(bytes(25))


def export(path, paint):
    data = path.read_bytes()
    if data[:18] != b'Kaydara FBX Binary' or unpack_from('<I', data, 23)[0] != 7500:
        raise ValueError('Expected binary FBX 7.5')
    edits = {s: color_layers(data, m, paint, i) for i, (s, _, m) in enumerate(meshes(data))}
    if len(edits) != (52 if paint == gantetsu else 1):
        raise ValueError('Unexpected mesh count')
    out = bytearray(data[:27])
    write_nodes(out, read_nodes(data, 27, edits))
    footer = list(children(data))[-1][3] + 25
    out.extend(data[footer:footer+16])
    out.extend(bytes(16 - len(out) % 16))
    out.extend(data[-144:])
    if data != out:
        path.write_bytes(out)
    print(path.name, len(edits), 'meshes')


if __name__ == '__main__':
    models = Path(__file__).resolve().parents[2] / 'assets/models'
    for name, paint in [('mekagirl', mio), ('rg11', rei), ('rg123', nova), ('gotsurobo', gantetsu)]:
        export(models / (name + '_idle.fbx'), paint)
