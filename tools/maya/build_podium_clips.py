# Maya 2024 mayapy。元の mb で演技をつけ、ゲーム用の骨だけを書き出す。
import maya.standalone as ms
ms.initialize(name='python')
import maya.cmds as c
import maya.mel as mel
import maya.api.OpenMaya as om
import os
import math

c.loadPlugin('fbxmaya')
models = os.path.abspath('assets/models').replace('\\', '/')
offsets = {}


def pos(j):
    return om.MVector(c.xform(j, q=True, ws=True, t=True))


def aim(j, child, target):
    # 骨の軸はモデルによって異なる。子へのベクトルを目標へ向ける。
    delta = (pos(child) - pos(j)).rotateTo(om.MVector(target))
    rotate_world(j, delta)


def rotate_world(j, delta):
    angles = delta.asEulerRotation()
    c.rotate(*[math.degrees(v) for v in angles], j, relative=True, worldSpace=True)


def export(joints, filename):
    c.select(joints, replace=True)
    c.playbackOptions(min=0, max=32, ast=0, aet=32)
    for cmd in ['FBXResetExport', 'FBXExportFileVersion -v FBX201800',
                'FBXExportBakeComplexAnimation -v true', 'FBXExportBakeComplexStart -v 0',
                'FBXExportBakeComplexEnd -v 32', 'FBXExportBakeComplexStep -v 1',
                'FBXExportInputConnections -v false', 'FBXExportConstraints -v false',
                'FBXExportSkins -v false', 'FBXExportShapes -v false']:
        mel.eval(cmd)
    mel.eval('FBXExport -f "%s/%s.fbx" -s' % (models, filename))
    print('EXPORTED', filename, flush=True)


for name, source in [('mekagirl', 'mekagirl_motion'), ('gotsurobo', 'gotsurobo_rig_motion'),
                     ('rg11', 'mekagirl_motion'), ('rg123', 'mekagirl_motion')]:
    for win in [True, False]:
        c.file(models + '/source/' + source + '.mb', open=True, force=True, executeScriptNodes=False, prompt=False)
        c.currentTime(1)
        c.currentUnit(time='ntsc')
        robot = name == 'gotsurobo'
        prefix = 'JNT_' if robot else ''
        root = prefix + 'root'
        spine = prefix + 'spine_01'
        head = prefix + 'head'
        if robot:
            c.delete(c.ls(type='constraint'))
        # GOTSUROBO は既存の書き出し手順と同じく MEKAGIRL の前腕の長さを使う。
        for side in ['_l', '_r']:
            for bone, parent in [('lowerarm', 'upperarm'), ('hand', 'lowerarm'), ('hand_end', 'hand')]:
                key = bone + side
                if name == 'mekagirl':
                    offsets[key] = c.getAttr(key + '.translate')[0]
                elif robot:
                    c.createNode('joint', name=prefix + key, parent=prefix + parent + side)
                    c.setAttr(prefix + key + '.translate', *offsets[key])
        joints = [root] + c.listRelatives(root, ad=True, type='joint')
        base = {j: [c.getAttr(j + '.' + a)[0] for a in ['translate', 'rotate']] for j in joints}
        c.cutKey(joints, clear=True)
        # 構え、ため、伸び上がり、着地、静止。足元はジャンプの間だけ移動。
        beats = [(0,0,0,0,0), (6,18,8,0,0), (9,0,-2,.55,8), (12,-12,-4,1,15), (17,5,2,.87,0),
                 (23,-9,5,1,0), (32,-9,5,1,0)] if win else [
                     (0,0,0,0,0), (9,24,17,0,0), (15,21,12,0,0),
                     (25,9,-14,0,0), (32,9,-14,0,0)]
        for frame, bend, nod, lift, jump in beats:
            c.currentTime(frame)
            for j in joints:
                for a, v in zip(['translate','rotate'], base[j]):
                    c.setAttr(j + '.' + a, *v)
            c.rotate(bend, 0, -6*lift if name == 'mekagirl' else 0, spine, r=True, ws=True)
            c.rotate(nod, 0, 0, head, r=True, ws=True)
            if name == 'mekagirl':
                c.move(0, jump, 0, root, r=True, ws=True)
            for side, sign in [('_l',1),('_r',-1)]:
                up = lift if robot or sign < 0 else lift * .24
                if name == 'rg11':
                    up = lift * .62  # 両腕を左右に大きく開く
                elif name == 'rg123':
                    up = lift if sign > 0 else lift * .4  # 左を掲げて右は横へ
                # 外側を通って上げる。腕の軌道の途中でも顔を隠さない。
                ang = math.radians(19 + (126 if robot else 139)*up)
                for bone, child in [('upperarm','lowerarm'),('lowerarm','hand'),('hand','hand_end')]:
                    aim(prefix+bone+side, prefix+child+side,
                        (sign*math.sin(ang), -math.cos(ang), .17 if bone=='upperarm' else .32))
            print('POSE', name, frame, list(pos(prefix+'foot_r')), list(pos(prefix+'hand_r')), flush=True)
            c.setKeyframe(joints, at=['translate','rotate'], t=frame)
        c.filterCurve(c.ls(type='animCurveTA'))
        c.keyTangent(joints, itt='auto', ott='auto')
        export(joints, name + ('_victory' if win else '_runnerup'))
ms.uninitialize()
