# Maya 2024 mayapy。添付の Maya 2026 メッシュとスキンを共通モーション用の骨へ移す。
import tempfile
from pathlib import Path
import maya.standalone as ms
ms.initialize(name='python')
import maya.cmds as c
import maya.api.OpenMaya as om
import maya.api.OpenMayaAnim as oma
import maya.mel as mel

c.loadPlugin('fbxmaya')
models = Path('assets/models').resolve()


def selection(name):
    return om.MSelectionList().add(name)


def skin_data(cluster, mesh):
    skin = oma.MFnSkinCluster(selection(cluster).getDependNode(0))
    path = selection(mesh).getDagPath(0)
    comp = om.MFnSingleIndexedComponent()
    vertices = comp.create(om.MFn.kMeshVertComponent)
    comp.setCompleteData(om.MFnMesh(path).numVertices)
    return skin, path, vertices


def match(path, first):
    # 脚の子は左右で同名なので、親を含むフルパスで区別する。
    chain = path.fullPathName().split('|')[1:]
    if len(chain) > 1 and chain[1] in ('joint13', 'joint23', 'joint8', 'joint18'):
        if (first and chain[1] in ('joint13', 'joint23')) or (not first and chain[1] in ('joint8','joint18')):
            side = '_l' if chain[1] in ('joint13','joint8') else '_r'
            return ['thigh','knee_upper','knee_lower','foot','foot'][len(chain)-2] + side
    return ['pelvis','spine_01','spine_02','chest','neck','head','head'][len(chain)-1]


def build(name, source):
    first = name == 'rg11'
    with tempfile.TemporaryDirectory() as work:
        # Maya 2024 には polyBoolean の gav 属性がない。変換用コピーだけで除く。
        copy = Path(work) / 'input.ma'
        copy.write_bytes((models/'source'/source).read_bytes().replace(b'setAttr ".gav" 13;', b''))
        c.file(copy.as_posix(), o=True, f=True, iv=True, esn=False, prompt=False)
        cluster, = c.ls(type='skinCluster')
        mesh, = c.skinCluster(cluster, q=True, geometry=True)
        skin, path, comp = skin_data(cluster, mesh)
        old, count = skin.getWeights(path, comp)
        targets = [match(j, first) for j in skin.influenceObjects()]
        fn = om.MFnMesh(path)
        points = fn.getPoints(om.MSpace.kWorld)
        counts, indices = fn.getVertices()
        print('SOURCE', name, mesh, len(points), targets, flush=True)
        assert len(points) > 4000
        low = min(p.y for p in points)
        high = max(p.y for p in points)
        cx = (min(p.x for p in points) + max(p.x for p in points)) / 2
        scale = 110.76 / (high - low)
        for index in range(len(points)):
            p = points[index]
            p.x = (p.x-cx)*scale
            p.y = (p.y-low)*scale
            p.z *= scale
            points[index] = p
        # Maya の元リグから待機姿勢と全身・腕の骨を取得。既存の攻撃クリップと同名の骨を残す。
        c.file((models/'source/mekagirl_motion.mb').as_posix(), o=True, f=True, esn=False, prompt=False)
        c.currentTime(1)
        joints = ['root'] + c.listRelatives('root', ad=True, type='joint')
        print('RIG', c.currentUnit(q=True,time=True), c.keyframe('pelvis', q=True, tc=True)[:8], flush=True)
        obj = om.MFnMesh().create(points, counts, indices)
        body = c.rename(om.MFnDagNode(obj).fullPathName(), name+'_body')
        c.sets(body, e=True, forceElement='initialShadingGroup')
        c.polySoftEdge(body, a=50, ch=False)
        cluster = c.skinCluster(list(dict.fromkeys(targets)), body, tsb=True, mi=4, omi=False)[0]
        shape, = c.skinCluster(cluster, q=True, geometry=True)
        skin, path, comp = skin_data(cluster, shape)
        names = [j.partialPathName() for j in skin.influenceObjects()]
        mapping = [names.index(target) for target in targets]
        data = om.MDoubleArray([0.]*(len(points)*len(names)))
        for i in range(len(points)):
            for j, dest in enumerate(mapping):
                data[i*len(names)+dest] += old[i*count+j]
        skin.setWeights(path, comp, om.MIntArray(range(len(names))), data, True)
        print('BOUNDS', name, c.exactWorldBoundingBox(body), flush=True)
        # 待機は同じリグの先頭を往復させ、末尾と先頭を一致させる。
        poses = []
        for frame in range(1, 17):
            c.currentTime(frame)
            poses.append({j: (c.getAttr(j+'.translate')[0], c.getAttr(j+'.rotate')[0]) for j in joints})
        c.cutKey(joints, clear=True)
        c.currentUnit(time='ntsc')
        for f, pose in enumerate(poses + poses[-2::-1]):
            for j, (t,r) in pose.items():
                for attr, value in zip(['tx','ty','tz','rx','ry','rz'], t+r):
                    c.setKeyframe(j, at=attr, t=f, v=value)
        c.playbackOptions(min=0, max=30, ast=0, aet=30)
        c.currentTime(0)
        c.select([body]+joints, r=True)
        for cmd in ['FBXResetExport','FBXExportFileVersion -v FBX201800','FBXExportBakeComplexAnimation -v true',
                    'FBXExportBakeComplexStart -v 0','FBXExportBakeComplexEnd -v 30','FBXExportBakeComplexStep -v 1',
                    'FBXExportSkins -v true','FBXExportShapes -v false','FBXExportConstraints -v false',
                    'FBXExportInputConnections -v false','FBXExportCameras -v false','FBXExportLights -v false']:
            mel.eval(cmd)
        mel.eval('FBXExport -f "%s/%s_idle.fbx" -s' % (models.as_posix(),name))
        print('EXPORTED', name, flush=True)


build('rg11','meka2_rg11.ma')
build('rg123','meka2_rg123ma.ma')
ms.uninitialize()
