# -*- coding: utf-8 -*-
"""最強アームの腕・輪・巨大拳と、体のクリップを書き出す（No.318）。

使い方（Maya の画面は要らない。元のシーンは書き換えない）:
  mayapy tools/maya/export_strongest.py <strongest.ma> <gotsurobo_rig_motion.mb> <assets/models>

- 腕3種・巨大拳・輪は、部品の親子の動きを assets/models/strongest/<名前>.rig.bin に書く。
  読む側は src/render/rigcalc.cpp（並びを変えたら両方直す）。
- 体は 60fps の骨だけの FBX を書く。ミオとノヴァは同じ骨、ガンテツは build_gotsurobo_clips.py で移し替える。
  左手は右手を左右反転する。腕の骨は、シーンの最強アームの向きに合わせる（反対の手の腕がつられて動く）。
- シーンの時間の割り当ては CAST、クリップの長さは LENGTH（フレーム）。
"""
import math
import os
import struct
import sys
import maya.standalone
if __name__ == '__main__':
    maya.standalone.initialize(name='python')
import maya.cmds as cmds
import maya.mel as mel
import maya.api.OpenMaya as om
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_gotsurobo_clips as gotsurobo

NS = 'MioRef:'
CAST = {'mio': dict(tap=0, air=600, charge=1200, slam=1300, idle=1430, equip=1560),
        'gantetsu': dict(tap=2000, air=2100, charge=2200, slam=2300, idle=2430, equip=2560),
        'nova': dict(tap=3000, air=3100, charge=3200, slam=3300, idle=3430, equip=3560)}
LENGTH = dict(tap=54, air=54, charge=44, slam=120, idle=120, equip=24)
RIGS = {'mio': 'Mio_Rig', 'gantetsu': 'Gan_RigR', 'nova': 'Nov_RigR'}
BODY_KINDS = ('tap', 'air', 'charge', 'slam')
BODY_FILES = {'mio': 'mekagirl', 'gantetsu': 'gotsurobo', 'nova': 'rg123'}
FPS = 60.0
# 材質 → 金属の強さ。書いていないものは 0。
METAL = {'Gold': 1, 'Pale': 1, 'Honey': 1, 'Bronze': 1, 'Gunmetal': 0.8, 'Steel': 0.9, 'Ink': 0.5, 'Joint': 0.4, 'Core': 0.6, 'Porcelain': 0.12}
# 手元・輪・拳の合図の光（ゲームで明るさを動かす）。0.8 はその印。
SIGNAL = 0.8
SKIP = ('Membrane', 'Rift', 'Rift_Old_Opaque')


def original(name):
    """ステージ用に置いた複製ではない、元のノードのパス。"""
    paths = cmds.ls(name, long=True, allPaths=True)
    plain = [p for p in paths if '|Stage317|' not in p]
    return (plain or paths)[0]


def srgb(v):
    v = max(0.0, min(1.0, v))
    return v * 12.92 if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055


def material(engine):
    name = engine[:-2].split(':')[-1]
    shader = cmds.listConnections(engine + '.surfaceShader')[0]
    attribute = next(a for a in ('baseColor', 'color', 'outColor') if cmds.attributeQuery(a, node=shader, exists=True))
    color = [srgb(v) for v in cmds.getAttr(shader + '.' + attribute)[0]]
    metal = 1.0 if name.startswith('Titan_') else METAL.get(name, 0.0)
    glow = 0.0
    if name.startswith('Sig_'):
        glow = SIGNAL
    elif not name.startswith('Titan_') and max(cmds.getAttr(shader + '.outColor')[0]) > 0.3:
        glow = 1.0
    return tuple(color), (metal, 0.0, glow)


def animated(node):
    return any(cmds.listConnections('%s.%s%s' % (node, a, x), type='animCurve') for a in 'trs' for x in 'xyz')


def local(node):
    m = om.MMatrix(cmds.getAttr(node + '.matrix'))
    r = om.MEulerRotation([math.radians(v) for v in cmds.getAttr(node + '.r')[0]], cmds.getAttr(node + '.rotateOrder')).asQuaternion()
    return (m[12], m[13], m[14], r.x, r.y, r.z, r.w) + tuple(cmds.getAttr(node + '.s')[0])


def read_rig(root):
    nodes, parents, meshes = [], [], []

    def walk(path, owner, offset):
        short = path.split('|')[-1]
        if short in SKIP:
            return
        if not nodes or animated(path):
            parents.append(owner)
            nodes.append(path)
            if owner >= 0 and offset != om.MMatrix():
                # 動かない親をはさむときは、その親も節にする（下で足す）ので、ここには来ない。
                raise RuntimeError('動かない親の下に動く部品: ' + path)
            owner, offset = len(nodes) - 1, om.MMatrix()
        else:
            if not cmds.getAttr(path + '.v'):
                return
            below = cmds.listRelatives(path, allDescendents=True, fullPath=True, type='transform') or []
            if any(animated(n) for n in below):
                parents.append(owner)
                nodes.append(path)
                owner, offset = len(nodes) - 1, om.MMatrix()
            else:
                offset = om.MMatrix(cmds.getAttr(path + '.matrix')) * offset
        for shape in cmds.listRelatives(path, shapes=True, fullPath=True, type='mesh', noIntermediate=True) or []:
            meshes.append((shape, owner, offset))
        for child in cmds.listRelatives(path, children=True, fullPath=True, type='transform') or []:
            walk(child, owner, offset)

    walk(root, -1, om.MMatrix())
    return nodes, parents, meshes


def read_mesh(shape, owner, offset, vertices, index_of, indices):
    fn = om.MFnMesh(om.MSelectionList().add(shape).getDagPath(0))
    points = fn.getPoints(om.MSpace.kObject)
    engines, assigned = fn.getConnectedShaders(0)
    names = [om.MFnDependencyNode(e).name() for e in engines]
    looks = [material(n) for n in names]
    inverse = offset.inverse().transpose()
    flip = offset.det4x4() < 0
    counts, corners = fn.getTriangles()
    normals = fn.getNormals(om.MSpace.kObject)
    sizes, normal_ids = fn.getNormalIds()
    at = first = 0
    for face, count in enumerate(counts):
        paint, surface = looks[assigned[face]]
        ids = list(fn.getPolygonVertices(face))
        for _ in range(count):
            triangle = []
            for k in range(3):
                v = corners[at + k]
                p = points[v] * offset
                n = (om.MVector(normals[normal_ids[first + ids.index(v)]]) * inverse).normal()
                key = tuple(round(x, 4) for x in (p.x, p.y, p.z, n.x, n.y, n.z)) + (owner,) + tuple(round(x, 4) for x in paint + surface)
                if key not in index_of:
                    index_of[key] = len(vertices)
                    vertices.append(key)
                triangle.append(index_of[key])
            at += 3
            indices.extend(reversed(triangle) if flip else triangle)
        first += sizes[face]


def write_rig(path, root, clips):
    root = original(root)
    cmds.currentTime(0)
    nodes, parents, meshes = read_rig(root)
    vertices, index_of, indices = [], {}, []
    for mesh in meshes:
        read_mesh(*mesh, vertices, index_of, indices)
    data = bytearray(struct.pack('<4s4I', b'RIG1', len(nodes), len(vertices), len(indices), len(clips)))
    for node, parent in zip(nodes, parents):
        name = node.split('|')[-1].encode('ascii')[:31]
        data += struct.pack('<32si10f', name, parent, *local(node))
    for v in vertices:
        data += struct.pack('<6fI6f', *v)
    data += struct.pack('<%dI' % len(indices), *indices)
    for name, (start, length) in clips.items():
        data += struct.pack('<16sIf', name.encode('ascii'), length + 1, FPS)
        for i in range(length + 1):
            cmds.currentTime(start + i)
            for node in nodes:
                data += struct.pack('<10f', *local(node))
    with open(path, 'wb') as f:
        f.write(data)
    print('exported', os.path.basename(path), 'nodes', len(nodes), 'vertices', len(vertices), 'triangles', len(indices) // 3, 'clips', list(clips))


# ---- 体のクリップ
def euler(m):
    r = om.MTransformationMatrix(m).rotation(asQuaternion=False)
    return tuple(math.degrees(v) for v in (r.x, r.y, r.z))


def arm_points(who, side):
    """最強アームの肩・肘・手首・指の付け根の向きの点（ワールド）。"""
    if who == 'mio':
        top = original('Mio_Rig') if side == 'r' else cmds.ls('St_MioArmL', long=True)[0] + '|Mio_RigL'
        if side == 'r':
            top = [p for p in cmds.ls('Mio_Rig', long=True, allPaths=True) if '|Stage317|' in p][0]
        elbow = top + '|Mio_Elbow'
        wrist = elbow + '|Mio_Wrist'
    else:
        tag = {'gantetsu': 'Gan', 'nova': 'Nov'}[who]
        top, elbow, wrist = ['%s_%s%s' % (tag, n, side.upper()) for n in ('Rig', 'Elbow', 'Wrist')]
    ms = [om.MMatrix(cmds.xform(n, q=True, ws=True, matrix=True)) for n in (top, elbow, wrist)]
    origin = om.MPoint(0, 0, 0)
    return [origin * m for m in ms] + [om.MPoint(0, -10, 0) * ms[2]]


def sample_body(who, kind):
    joints = [j.split(':')[-1] for j in cmds.ls(NS + '*', type='joint')]
    parents = {j: ((cmds.listRelatives(NS + j, parent=True, type='joint') or [''])[0].split(':')[-1] or None) for j in joints}
    order = sorted(joints, key=lambda j: len(cmds.ls(NS + j, long=True)[0].split('|')))
    frames = []
    for i in range(LENGTH[kind] + 1):
        cmds.currentTime(CAST[who][kind] + i)
        locals_ = {j: om.MMatrix(cmds.getAttr(NS + j + '.matrix')) for j in joints}
        inverse = om.MMatrix(cmds.getAttr(NS + 'root.worldInverseMatrix[0]'))
        for side in 'lr':
            points = [p * inverse for p in arm_points(who, side)]
            for k, (joint, child) in enumerate((('upperarm_', 'lowerarm_'), ('lowerarm_', 'hand_'), ('hand_', 'hand_end_'))):
                joint, child = joint + side, child + side
                parent = om.MMatrix()
                p = parents[joint]
                while p and p != 'root':
                    parent = parent * locals_[p]
                    p = parents[p]
                m = locals_[joint]
                current = om.MVector(locals_[child][12], locals_[child][13], locals_[child][14]) * m * parent
                target = om.MVector(points[k + 1] - points[k])
                turn = om.MQuaternion(current.normal(), target.normal()).asMatrix()
                rotation = om.MTransformationMatrix(m * parent * turn * parent.inverse()).rotation(asQuaternion=True).asMatrix()
                for c in range(3):
                    rotation.setElement(3, c, m[12 + c])
                locals_[joint] = rotation
        frames.append(({j: euler(locals_[j]) for j in joints}, {j: tuple(locals_[j][12 + c] for c in range(3)) for j in ('root', 'pelvis')}))
    rest = {j: tuple(cmds.getAttr(NS + j + '.t', time=0)[0]) for j in joints}
    return order, parents, rest, frames


def mirrored(frames):
    swap = lambda j: j[:-2] + {'_l': '_r', '_r': '_l'}[j[-2:]] if j[-2:] in ('_l', '_r') else j
    return [({swap(j): (r[0], -r[1], -r[2]) for j, r in rot.items()}, {j: (-t[0], t[1], t[2]) for j, t in move.items()}) for rot, move in frames]


def fbx(path, root, length):
    cmds.playbackOptions(min=0, max=length, animationStartTime=0, animationEndTime=length)
    cmds.select(root, hierarchy=True, replace=True)
    for command in ('FBXResetExport', 'FBXExportInAscii -v false', 'FBXExportFileVersion -v FBX201800', 'FBXExportUpAxis y',
                    'FBXExportBakeComplexAnimation -v true', 'FBXExportBakeComplexStart -v 0', 'FBXExportBakeComplexEnd -v %d' % length,
                    'FBXExportBakeComplexStep -v 1', 'FBXExportBakeResampleAnimation -v false', 'FBXExportSkins -v false', 'FBXExportShapes -v false',
                    'FBXExportConstraints -v false', 'FBXExportCameras -v false', 'FBXExportLights -v false', 'FBXExportInputConnections -v false'):
        mel.eval(command)
    mel.eval('FBXExport -f "%s" -s' % path)
    print('exported', os.path.basename(path), length)


def write_body(path, order, parents, rest, frames):
    cmds.file(new=True, force=True)
    cmds.currentUnit(time='ntscf')
    for j in order:
        cmds.createNode('joint', name=j, **({'parent': parents[j]} if parents[j] else {}))
        cmds.setAttr(j + '.t', *rest[j])
    for i, (rot, move) in enumerate(frames):
        for j, r in rot.items():
            for axis, v in zip('XYZ', r):
                cmds.setKeyframe(j, attribute='rotate' + axis, t=i, v=v)
        for j, t in move.items():
            for axis, v in zip('XYZ', t):
                cmds.setKeyframe(j, attribute='translate' + axis, t=i, v=v)
    cmds.filterCurve(cmds.ls(type='animCurveTA'))
    fbx(path, 'root', len(frames) - 1)


def main(scene, gantetsu_scene, models):
    models = os.path.abspath(models).replace('\\', '/')
    cmds.loadPlugin('fbxmaya', quiet=True)
    cmds.file(scene, open=True, force=True, executeScriptNodes=False, prompt=False)
    out = models + '/strongest'
    os.makedirs(out, exist_ok=True)
    for who, root in RIGS.items():
        write_rig('%s/%s.rig.bin' % (out, who), root, {k: (CAST[who][k], LENGTH[k]) for k in ('tap', 'charge', 'slam', 'idle', 'equip')})
    write_rig(out + '/fist.rig.bin', 'Big_Rig', {'tap': (0, 54)})
    write_rig(out + '/portal.rig.bin', 'Portal_Act', {'tap': (0, 54)})
    bodies = {(who, kind): sample_body(who, kind) for who in CAST for kind in BODY_KINDS}
    for (who, kind), (order, parents, rest, frames) in bodies.items():
        if who == 'gantetsu':
            continue
        for side, source in (('r', frames), ('l', mirrored(frames))):
            write_body('%s/%s_atk_strong_%s_%s.fbx' % (models, BODY_FILES[who], kind, side), order, parents, rest, source)
    order, parents, rest, _ = bodies['gantetsu', 'tap']
    gotsurobo.FPS = FPS
    rig = gotsurobo.open_rig(gantetsu_scene, rest)
    cmds.currentUnit(time='ntscf', updateAnimation=False)
    pelvis = bodies['mio', 'tap'][3][0][1]['pelvis']
    for (who, kind), (_, _, _, frames) in bodies.items():
        if who != 'gantetsu':
            continue
        for side, source in (('r', frames), ('l', mirrored(frames))):
            name = 'atk_strong_%s_%s' % (kind, side)
            moved = gotsurobo.retarget(source, parents, rest, pelvis, rig)
            gotsurobo.add_sway(name, moved, rig)
            gotsurobo.write_clip(moved, rig, '%s/gotsurobo_%s.fbx' % (models, name), False)


if __name__ == '__main__':
    try:
        main(*sys.argv[1:4])
    finally:
        maya.standalone.uninitialize()
