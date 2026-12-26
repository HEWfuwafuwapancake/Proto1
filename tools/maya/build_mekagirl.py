"""Maya 2024 mayapy で Mk.Girl の形状と従来の待機モーションを結合する。"""
from pathlib import Path

import maya.standalone as ms
import maya.api.OpenMaya as om
import maya.api.OpenMayaAnim as oma
import maya.cmds as c
import maya.mel as mel

MODELS = Path(__file__).resolve().parents[2] / 'assets/models'
LEG = {
    'HipJoint': 'thigh', 'HipJoint1': 'thigh', 'Thigh': 'thigh',
    'KneeJoint1': 'knee_upper', 'Knee': 'knee_upper',
    'KneeJoint2': 'knee_lower', 'shin': 'knee_lower', 'AnkleJoint1': 'knee_lower',
    'AnkleJoint2': 'foot', 'Ankle': 'foot', 'Foot1': 'foot', 'Foot2': 'foot',
    'Roller1': 'wheel_front', 'Roller2': 'wheel_mid', 'Roller3': 'wheel_back',
}


def weights(name, side, y):
    if name == 'Body':
        # 腰、背骨、胸の高さの間を補間する。
        spine = ['pelvis', 'spine_01', 'spine_02', 'chest']
        t = max(0., min(3., (y - 63.) / 7.))
        i = min(2, int(t))
        return {spine[i]: 1 - (t-i), spine[i+1]: t-i}
    if name.startswith('hair'):
        # 001〜019 は前髪と横髪。後ろ髪はヘッドホンより下で徐々に揺らす。
        tip = max(0., min(1., (102. - y) / 10.)) if int(name[4:]) >= 20 else 0.
        return {'head': 1-tip, 'hair_back': tip}
    part = name.split('_')[-1]
    if part in ('Head', 'Hwadphone', 'Eye', 'Eyelash', 'LowerEyelash', 'eyebrow'):
        return {'head': 1.}
    if part in ('NeckArmor', 'Shoulderjoint'):
        return {'chest': 1.}
    if part == 'WaistArmor':
        return {'pelvis': 1.}
    return {LEG[part] + side: 1.}


def read_model():
    c.file((MODELS/'source/mekagirl/Mk.Girl.mb').as_posix(), o=True, f=True,
           esn=False, prompt=False, loadReferenceDepth='none')
    points, counts, indices, normals, skin = [], [], [], [], []
    for shape in c.ls(type='mesh', ni=True, visible=True, long=True):
        path = om.MSelectionList().add(shape).getDagPath(0)
        mesh = om.MFnMesh(path)
        name = shape.split('|')[-2]
        vertices = mesh.getPoints(om.MSpace.kWorld)
        # 左右とも L_HipJoint で始まるため、座標で左右を決める。
        side = '_l' if sum(p.x for p in vertices) > 0 else '_r'
        offset = len(points)
        for p in vertices:
            # 靴の接地と膝の高さを保ち、股関節・肩・頭頂を旧リグに合わせる。
            p.y = (p.y + 0.0174) * 110.76 / 106.95
            p.z += 0.5 + min(1., max(0., (p.y-65.) / 20.))
            points.append(om.MPoint(p))  # 元の MPointArray が解放されても保持する
            skin.append(weights(name, side, p.y))
        # 鏡像の部品も元の表面の向きと頂点法線を保つ。
        mirror = path.inclusiveMatrix().det3x3() < 0
        for face in range(mesh.numPolygons):
            ids = mesh.getPolygonVertices(face)
            counts.append(len(ids))
            for v in reversed(ids) if mirror else ids:
                indices.append(offset + v)
                normals.append(mesh.getFaceVertexNormal(face, v, om.MSpace.kWorld))
    if len(points) != 14910:
        raise ValueError('Unexpected Mk.Girl vertex count: %d' % len(points))
    return points, counts, indices, normals, skin


def bind(points, counts, indices, normals, weights_by_vertex):
    # 待機の先頭は既に膝が曲がっている。旧スキンの逆バインド行列を再利用する。
    inverse = {}
    for cluster in c.ls(type='skinCluster'):
        for i, joint in enumerate(c.skinCluster(cluster, q=True, inf=True)):
            inverse[joint] = c.getAttr('%s.bindPreMatrix[%d]' % (cluster, i))
    obj = om.MFnMesh().create(points, counts, indices)
    body = c.rename(om.MFnDagNode(obj).fullPathName(), 'MioBody')
    path = om.MSelectionList().add(body).getDagPath(0)
    path.extendToShape()
    faces = [i for i, count in enumerate(counts) for _ in range(count)]
    om.MFnMesh(path).setFaceVertexNormals(normals, faces, indices)
    c.sets(body, e=True, forceElement='initialShadingGroup')
    bones = sorted({j for row in weights_by_vertex for j in row})
    cluster = c.skinCluster(bones, body, tsb=True, mi=4, omi=False)[0]
    skin = oma.MFnSkinCluster(om.MSelectionList().add(cluster).getDependNode(0))
    names = [j.partialPathName() for j in skin.influenceObjects()]
    for i, name in enumerate(names):
        c.setAttr('%s.bindPreMatrix[%d]' % (cluster, i), *inverse[name], type='matrix')
    comp = om.MFnSingleIndexedComponent()
    vertices = comp.create(om.MFn.kMeshVertComponent)
    comp.setCompleteData(len(points))
    values = om.MDoubleArray([row.get(j, 0.) for row in weights_by_vertex for j in names])
    skin.setWeights(skin.getPathAtIndex(0), vertices, om.MIntArray(range(len(names))), values, True)
    return body


def build():
    c.loadPlugin('fbxmaya')
    model = read_model()
    c.file((MODELS/'source/mekagirl_motion.mb').as_posix(), o=True, f=True, esn=False, prompt=False)
    joints = ['root'] + c.listRelatives('root', ad=True, type='joint')
    if len(joints) != 34 or c.currentUnit(q=True, time=True) != 'film':
        raise ValueError('Expected 34 joints at 24 fps')
    c.currentTime(1)
    body = bind(*model)
    c.cutKey(joints, time=(74, 100000), clear=True)
    c.cutKey(joints, time=(-100000, 0), clear=True)
    c.keyframe(joints, edit=True, relative=True, timeChange=-1)
    c.playbackOptions(min=0, max=72, ast=0, aet=72)
    c.currentTime(0)
    print('Bounds:', c.exactWorldBoundingBox(body), flush=True)
    c.select([body] + joints, r=True)
    for cmd in ('FBXResetExport', 'FBXExportFileVersion -v FBX201800',
                'FBXExportBakeComplexAnimation -v true', 'FBXExportBakeComplexStart -v 0',
                'FBXExportBakeComplexEnd -v 72', 'FBXExportBakeComplexStep -v 1',
                'FBXExportSkins -v true', 'FBXExportShapes -v false',
                'FBXExportConstraints -v false', 'FBXExportInputConnections -v false',
                'FBXExportCameras -v false', 'FBXExportLights -v false'):
        mel.eval(cmd)
    mel.eval('FBXExport -f "%s/mekagirl_idle.fbx" -s' % MODELS.as_posix())


if __name__ == '__main__':
    ms.initialize(name='python')
    try:
        build()
    finally:
        ms.uninitialize()
