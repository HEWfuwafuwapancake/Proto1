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


def squat(prefix, drop):
    # 足首の位置と向きを保ったまま、膝を前へ出して重心を下げる。
    for side in ('_l', '_r'):
        thigh = prefix+'thigh'+side
        foot = prefix+'foot'+side
        knee = c.listRelatives(foot, p=True)[0]
        ankle = pos(foot)
        rot = c.xform(foot, q=True, ws=True, ro=True)
        if side == '_l':
            c.move(0, -drop, 0, prefix+'pelvis', r=True, ws=True)
        else:
            ankle.y += drop
        hip = pos(thigh)
        a = (pos(knee)-hip).length()
        b = (pos(foot)-pos(knee)).length()
        axis = (ankle-hip).normal()
        d = (ankle-hip).length()
        along = (a*a-b*b+d*d)/(2*d)
        front = om.MVector(0,0,1)
        bend = (front-axis*(front*axis)).normal()
        aim(thigh, knee, axis*along+bend*math.sqrt(max(0,a*a-along*along)))
        aim(knee, foot, ankle-pos(knee))
        c.xform(foot, ws=True, ro=rot)
        assert (pos(foot)-ankle).length() < .05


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
        # フレーム、前傾、頭、腕、跳躍、ひねり、しゃがみ。構えから一気に解放して揺り戻す。
        wind = {'mekagirl': 38, 'rg11': -48, 'rg123': -58, 'gotsurobo': 12}[name]
        peak = {'mekagirl': 13, 'rg11': 15, 'rg123': 12, 'gotsurobo': 17}[name]
        height = {'mekagirl': 31, 'rg11': 0, 'rg123': 12, 'gotsurobo': 0}[name]
        beats = [(0,0,0,0,0,0,0), (peak-7,32,-10,.03,0,wind,10 if robot else 7),
                 (peak-4,15,-13,.45,height*.32,wind*.35,1),
                 (peak,-17,3,1,height,-wind*.62,0), (peak+5,6,-8,.73,0,-wind*.14,6),
                 (peak+9,-9,4,.96,0,-wind*.32,2 if robot else 0),
                 (32,-9,4,.96,0,-wind*.32,2 if robot else 0)] if win else [
                     (0,0,0,0,0,0,0), (8,28,19,0,0,0,5), (15,22,12,0,0,0,3),
                     (25,8,-14,0,0,0,1), (32,8,-14,0,0,0,1)]
        for frame, bend, nod, lift, jump, turn, drop in beats:
            c.currentTime(frame)
            for j in joints:
                for a, v in zip(['translate','rotate'], base[j]):
                    c.setAttr(j + '.' + a, *v)
            if drop:
                squat(prefix, drop)
            c.rotate(bend, turn, -12*lift if name == 'mekagirl' else 0, spine, r=True, ws=True)
            c.rotate(nod, -turn*.65, 0, head, r=True, ws=True)
            if jump:
                c.move(0, jump, 0, root, r=True, ws=True)
                c.rotate(-jump*1.5,0,0,'thigh_l',r=True,ws=True)
                c.rotate(jump*2.3,0,0,'knee_lower_l',r=True,ws=True)
                c.rotate(jump*.66,0,0,'thigh_r',r=True,ws=True)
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
                        (sign*math.sin(ang), -math.cos(ang), (.17 if bone=='upperarm' else .32) + sign*turn*.016))
            print('POSE', name, frame, list(pos(prefix+'foot_r')), list(pos(prefix+'hand_r')), flush=True)
            c.setKeyframe(joints, at=['translate','rotate'], t=frame)
        c.filterCurve(c.ls(type='animCurveTA'))
        c.keyTangent(joints, itt='auto', ott='auto')
        export(joints, name + ('_victory' if win else '_runnerup'))
ms.uninitialize()
