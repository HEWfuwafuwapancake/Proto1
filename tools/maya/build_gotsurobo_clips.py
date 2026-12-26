# -*- coding: utf-8 -*-
"""gotsurobo の FBX を書き出す（No.249）。

使い方（Maya の画面は要らない。元のシーンと MekaGirl の FBX は書き換えない）:
  mayapy tools/maya/build_gotsurobo_clips.py <gotsurobo_rig_motion.mb> <assets/models> [書き出すクリップの名前...]

- 待機・走り・左腕・右腕は、元のシーンの動き（OWN_CLIPS のフレーム）をそのまま使う。
- ほかのクリップは mekagirl_〇〇.fbx の骨の回転を移す（骨の名前は JNT_ が付くだけで同じ）。
  脚の長さが違うので、腰の移動を縮め、足の裏の高さが MekaGirl と同じになるように root の高さを直す。
- 肘から先の骨（武器の腕の向きに使う。メッシュは付かない）を MekaGirl と同じ長さで足す。
- マント・髪・前後の垂れの揺れを足す（WIND がクリップごとのなびく強さ）。
"""
import glob
import math
import os
import sys
import maya.standalone
if __name__ == '__main__':
    maya.standalone.initialize(name='python')
import maya.cmds as cmds
import maya.mel as mel
import maya.api.OpenMaya as om

PREFIX = 'JNT_'
FPS = 24.0
OWN_CLIPS = {'idle': (1, 73), 'run': (101, 117), 'armL_forward': (201, 273), 'armR_forward': (301, 373)}
LOOP_CLIPS = set(OWN_CLIPS) | {'run_back', 'fall', 'hit_launched', 'hit_stun', 'hit_held'}
LEG_SCALE = 0.85  # 脚の長さの比（gotsurobo / MekaGirl）
GROUND_FADE = 20.0  # 足がこの高さ（cm）まで浮いたら、足の裏の高さ合わせをやめる
# MekaGirl の足首から見た、ローラーの底の前と後ろ
MEKA_SOLE = ((0.0, -10.2, 8.1), (0.0, -10.1, -3.7))
# 足した骨（親・MekaGirl の同じ骨）
ARM_BONES = [(n + s, p + s) for s in ('_l', '_r') for n, p in
             (('lowerarm', 'upperarm'), ('hand', 'lowerarm'), ('hand_end', 'hand'))]

# クリップの名前の一部 → マントがなびく角度（度。真下が 0、真後ろが 90。上から順に、最初に合ったもの）
WIND = [('run_back', 4), ('air_dash', 78), ('side_dash', 40), ('dash', 72), ('airrush', 72), ('rush', 60), ('assault', 60),
        ('pierce', 40), ('run', 38), ('jump', 6), ('fall', 60), ('land', 30), ('launched', 40), ('hop', 25), ('slam', 20),
        ('flinch', 15), ('atk_', 12), ('guard', 6), ('idle', 4), ('', 5)]
CAPE_SHARE = (0.5, 0.25, 0.15, 0.1)  # なびく角度を、マントの上の骨から分ける割合
SPRING = 13.0  # 揺れが追いつく速さ
DAMPING = 0.65  # 揺れのおさまり方（1 で揺り戻しなし）


def rotation(values):
    return om.MEulerRotation([math.radians(v) for v in values]).asMatrix()


def local_matrix(t, r):
    m = om.MTransformationMatrix(rotation(r))
    m.setTranslation(om.MVector(t), om.MSpace.kTransform)
    return m.asMatrix()


def world_matrix(joint, parents, t, r):
    m = om.MMatrix()
    while joint:
        m = m * local_matrix(t[joint], r.get(joint, (0, 0, 0)))
        joint = parents.get(joint)
    return m


def lowest(points):
    """足の裏の点のうち、いちばん低い高さ。points は (足の行列, 足から見た点)。"""
    return min((om.MPoint(p) * m).y for m, sole in points for p in sole)


def read_tree(root):
    """骨の親子と、親からの位置を読む。"""
    joints = [root] + (cmds.listRelatives(root, allDescendents=True, type='joint') or [])
    parents = {j: (cmds.listRelatives(j, parent=True, type='joint') or [None])[0] for j in joints}
    return joints, parents


def sample(joints, start, end, moving):
    """start〜end の1フレームごとに、骨の回転と、moving の骨の移動を読む。"""
    frames = []
    for f in range(start, end + 1):
        cmds.currentTime(f)
        r = {j: cmds.getAttr(j + '.rotate')[0] for j in joints}
        t = {j: cmds.getAttr(j + '.translate')[0] for j in moving}
        frames.append((r, t))
    return frames


def read_meka(path):
    """MekaGirl のクリップを読む。"""
    cmds.file(new=True, force=True)
    cmds.currentUnit(time='film')
    for command in ('FBXResetImport', 'FBXImportMode -v add', 'FBXRead -f "%s"' % path):
        mel.eval(command)
    take = mel.eval('FBXGetTakeCount')  # 名前の付いたテイクは最後にある
    start, end = [int(round(v)) for v in mel.eval('FBXGetTakeLocalTimeSpan %d' % take)]
    mel.eval('FBXImport -f "%s" -t %d' % (path, take))
    joints, parents = read_tree('root')
    rest = {j: cmds.getAttr(j + '.translate', time=start)[0] for j in joints}
    return sample(joints, start, end, ('root', 'pelvis')), parents, rest


def retarget(frames, meka_parents, meka_t, meka_pelvis, rig):
    """MekaGirl の動きを gotsurobo の骨の動きにする。"""
    result = []
    names = {j[len(PREFIX):]: j for j in rig['joints']}
    names['hair_back'] = PREFIX + 'hair_all'
    for r, t in frames:
        rot = {names[j]: v for j, v in r.items() if j in names}
        source_t = dict(meka_t)
        source_t.update(t)
        base = rig['t'][PREFIX + 'pelvis']
        pelvis = tuple(base[i] + (t['pelvis'][i] - meka_pelvis[i]) * LEG_SCALE for i in range(3))
        target_t = dict(rig['t'])
        target_t[PREFIX + 'pelvis'] = pelvis
        target_t[PREFIX + 'root'] = t['root']
        source = lowest([(world_matrix('foot_' + s, meka_parents, source_t, r), MEKA_SOLE) for s in 'lr'])
        target = lowest([(world_matrix(PREFIX + 'sole_' + s, rig['parents'], target_t, rot), rig['sole'][s]) for s in 'lr'])
        weight = max(0.0, min(1.0, 1.0 - source / GROUND_FADE))
        root = (t['root'][0], t['root'][1] + (source - target) * weight, t['root'][2])
        result.append((rot, {PREFIX + 'root': root, PREFIX + 'pelvis': pelvis}))
    return result


class Spring:
    """目標を少し遅れて追いかける値。"""

    def __init__(self, value):
        self.value = value
        self.speed = 0.0

    def step(self, target):
        steps = 8
        dt = 1.0 / FPS / steps
        for _ in range(steps):
            self.speed += ((target - self.value) * SPRING * SPRING - self.speed * 2.0 * DAMPING * SPRING) * dt
            self.value += self.speed * dt
        return self.value


def add_sway(name, frames, rig):
    """マント・髪・前後の垂れの揺れを足す。"""
    count = len(frames)
    loop = name in LOOP_CLIPS
    wind = next(v for key, v in WIND if key in name)
    period = max(1, count - 1)
    waves = max(1, int(round(period / FPS / (0.45 if wind > 20 else 1.5))))
    chest = []
    for rot, t in frames:
        target_t = dict(rig['t'])
        target_t.update(t)
        m = world_matrix(PREFIX + 'chest', rig['parents'], target_t, rot)
        back = om.MVector(0, 0, 1) * m
        up = om.MVector(0, 1, 0) * m
        chest.append((math.degrees(math.atan2(back.x, back.z)), math.degrees(math.atan2(up.z, up.y)), m[13]))

    def motion(i):
        """胸の（左右の回る速さ 度/秒、前への倒れ 度、上下の速さ cm/秒）。"""
        a = chest[(i - 1) % period if loop else max(0, i - 1)]
        b = chest[i]
        yaw = (b[0] - a[0] + 180.0) % 360.0 - 180.0
        return yaw * FPS, b[1], (b[2] - a[2]) * FPS

    springs = {}

    def follow(key, target):
        if key not in springs:
            springs[key] = Spring(target)
        return springs[key].step(target)

    clamp = lambda v, a, b: max(a, min(b, v))
    # ループするクリップは、揺れがくり返しになじむまで回してから使う。
    for lap in range(5 if loop else 1):
        for i in range(count - 1 if loop else count):
            rot = frames[i][0]
            yaw, lean, rise = motion(i)
            phase = 2.0 * math.pi * waves * i / period
            wave = 1.5 + wind * 0.07
            lift = wind - clamp(rise * 0.12, -15.0, 15.0)
            side = clamp(yaw * 0.06, -25.0, 25.0)
            for n, strand in enumerate(('L', 'C', 'R')):
                x, z = lift, side
                for k, share in enumerate(CAPE_SHARE):
                    x = follow(('x', strand, k), x)
                    z = follow(('z', strand, k), z)
                    # なびく角度は地面から見た向きなので、前へ倒れた分は遅れなしで引く（背中には食い込ませない）。
                    rx = max(2.0 - max(0.0, lean - 75.0), x - lean * 0.9) * share + wave * math.sin(phase - k * 0.9 - n * 0.5)
                    rot['%scape_%s_0%d' % (PREFIX, strand, k + 1)] = (rx, 0.0, z * share)
            for h in range(1, 7):
                y, x = -side * 0.6, wind * 0.12 - clamp(rise * 0.1, -14.0, 14.0)
                for k, part in enumerate(('base', 'mid', 'bend')):
                    y = follow(('hy', h, k), y)
                    x = follow(('hx', h, k), x)
                    sway = (0.8 + wind * 0.04) * math.sin(phase - k * 0.8 - h * 0.7)
                    rot['%shair%d_%s' % (PREFIX, h, part)] = (x * 0.5 + sway, y * 0.5, 0.0)
            # 前の垂れは前に出た腿に、後ろの垂れは後ろの腿とマントの風に押される（足が突き抜けない）。
            thighs = [rot[PREFIX + 'thigh_' + s][0] for s in 'lr']
            front = follow('front', clamp(min(thighs) + 14.0, -75.0, 0.0))
            rear = follow('rear', clamp(max(max(thighs) * 0.9, wind * 0.3), 0.0, 60.0))
            rot[PREFIX + 'armor4'] = (front, 0.0, 0.0)
            rot[PREFIX + 'armor5'] = (rear, 0.0, 0.0)
    if loop:
        for joint in list(frames[0][0]):
            if any(key in joint for key in ('cape_', 'hair', 'armor')) and joint != PREFIX + 'hair_all':
                frames[-1][0][joint] = frames[0][0][joint]


def open_rig(path, meka_t):
    """gotsurobo のシーンを開き、自分の動きを読んでから、骨だけで動く形にする。"""
    cmds.file(path, open=True, force=True, executeScriptNodes=False, prompt=False)
    root = PREFIX + 'root'
    joints, parents = read_tree(root)
    own = {name: sample(joints, a, b, (root, PREFIX + 'pelvis')) for name, (a, b) in OWN_CLIPS.items()}
    bind = {}
    for cluster in cmds.ls(type='skinCluster'):
        for plug in cmds.listConnections(cluster + '.matrix', s=True, d=False, c=True, p=True)[0::2]:
            index = plug.split('[')[-1].rstrip(']')
            bind[cmds.listConnections(plug)[0]] = om.MMatrix(cmds.getAttr('%s.bindPreMatrix[%s]' % (cluster, index)))
    sole = {}
    for side in 'lr':
        cluster = cmds.listConnections(PREFIX + 'sole_' + side, type='skinCluster')[0]
        skinned = cmds.ls(cmds.skinCluster(cluster, q=True, geometry=True)[0], long=True)[0]
        mesh = cmds.listRelatives(skinned, parent=True, fullPath=True)[0]
        # スキンで動く前の形（中間オブジェクト）の点を読む。
        shape = next(n for n in cmds.listRelatives(mesh, shapes=True, fullPath=True) if cmds.getAttr(n + '.intermediateObject'))
        selection = om.MSelectionList()
        selection.add(shape)
        points = om.MFnMesh(selection.getDagPath(0)).getPoints()
        points = [p * bind[PREFIX + 'sole_' + side] for p in points]
        bottom = min(p.y for p in points)
        flat = [p for p in points if p.y < bottom + 1.0]
        sole[side] = [(0, bottom, max(p.z for p in flat)), (0, bottom, min(p.z for p in flat))]
    cmds.currentTime(1)
    cmds.delete(cmds.ls(type='constraint'))
    for joint, parent in ARM_BONES:
        cmds.createNode('joint', name=PREFIX + joint, parent=PREFIX + parent)
        cmds.setAttr(PREFIX + joint + '.translate', *meka_t[joint])
    joints, parents = read_tree(root)
    for j in joints:
        for attribute in ('tx', 'ty', 'tz', 'rx', 'ry', 'rz'):
            for plug in cmds.listConnections('%s.%s' % (j, attribute), s=True, d=False, p=True) or []:
                cmds.disconnectAttr(plug, '%s.%s' % (j, attribute))
    return {'joints': joints, 'parents': parents, 'sole': sole, 'own': own,
            't': {j: cmds.getAttr(j + '.translate')[0] for j in joints}}


def write_clip(frames, rig, out, meshes):
    """1クリップを骨にキーとして打ち、FBX に書き出す。"""
    joints = rig['joints']
    cmds.cutKey(joints, clear=True)
    length = len(frames) - 1
    for j in joints:
        for i, (rot, t) in enumerate(frames):
            for axis, v in zip('XYZ', rot.get(j, (0, 0, 0))):
                cmds.setKeyframe(j, attribute='rotate' + axis, t=i, v=v)
            if j in t:
                for axis, v in zip('XYZ', t[j]):
                    cmds.setKeyframe(j, attribute='translate' + axis, t=i, v=v)
    cmds.filterCurve([c for c in cmds.listConnections(joints, type='animCurveTA') or []])
    cmds.currentTime(0)
    cmds.playbackOptions(min=0, max=length, animationStartTime=0, animationEndTime=length)
    cmds.select(PREFIX + 'root', hierarchy=True, replace=True)
    if meshes:
        # 張り出した左右の肩装甲だけを出力から外す。親の球関節と腕の骨は残す。
        for side in ('L', 'R'):
            cmds.delete('|group1|Body|{0}_ShoulderJoint|{0}_Shoulder'.format(side))
        cmds.select('group1', add=True)
    for command in ('FBXResetExport', 'FBXExportInAscii -v false', 'FBXExportFileVersion -v FBX201800',
                    'FBXExportUpAxis y', 'FBXExportBakeComplexAnimation -v true',
                    'FBXExportBakeComplexStart -v 0', 'FBXExportBakeComplexEnd -v %d' % length,
                    'FBXExportBakeComplexStep -v 1', 'FBXExportBakeResampleAnimation -v false',
                    'FBXExportSkins -v %s' % ('true' if meshes else 'false'), 'FBXExportShapes -v false',
                    'FBXExportConstraints -v false', 'FBXExportCameras -v false', 'FBXExportLights -v false',
                    'FBXExportInputConnections -v false'):
        mel.eval(command)
    mel.eval('FBXExport -f "%s" -s' % out)
    print('exported', os.path.basename(out), length)


def export(path, models, only):
    cmds.loadPlugin('fbxmaya', quiet=True)
    models = os.path.abspath(models).replace('\\', '/')
    idle, _, meka_t = read_meka(models + '/mekagirl_idle.fbx')
    meka_pelvis = idle[0][1]['pelvis']
    sources = {}
    for file in sorted(glob.glob(models + '/mekagirl_*.fbx')):
        name = os.path.basename(file)[len('mekagirl_'):-len('.fbx')]
        if not only or name in only:
            sources[name] = read_meka(file.replace('\\', '/'))
    rig = open_rig(path, meka_t)
    clips = {name: frames for name, frames in rig['own'].items() if not only or name in only}
    for name, (frames, parents, rest) in sources.items():
        if name not in OWN_CLIPS:
            clips[name] = retarget(frames, parents, rest, meka_pelvis, rig)
            continue
        # 元のシーンにない肘から先の回転だけ、MekaGirl の同じ動きからもらう。
        if len(frames) != len(clips[name]):
            raise RuntimeError('クリップの長さがちがいます: ' + name)
        for (rot, _), (meka, _) in zip(clips[name], frames):
            for joint, _ in ARM_BONES:
                rot[PREFIX + joint] = meka[joint]
    for name, frames in clips.items():
        add_sway(name, frames, rig)
        write_clip(frames, rig, '%s/gotsurobo_%s.fbx' % (models, name), name == 'idle')


if __name__ == '__main__':
    try:
        export(sys.argv[1], sys.argv[2], set(sys.argv[3:]))
    finally:
        maya.standalone.uninitialize()
