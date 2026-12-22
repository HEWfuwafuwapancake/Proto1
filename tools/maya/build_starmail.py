# -*- coding: utf-8 -*-
"""郵便局（子供部屋）の Maya のセット StarMail_Set を、ゲームの GLB に書き出す（mayapy で実行。Maya 2024）。

使い方:
  mayapy tools/maya/build_starmail.py            ... assets/models/source/starmail/StarMail.ma を開いて
                                                    assets/models/maps/toyroom/StarMail.glb に書き出す（.ma は変えない）
  mayapy tools/maya/build_starmail.py --rebuild  ... .ma をこのスクリプトの形から作り直して上書きし、書き出す
                                                    （Maya で手を入れた分は消える。先に別名で保存しておく）
書き出すのは StarMail_Set の中のポリゴン・法線・マテリアルの color（頂点の色）だけ（テクスチャ・ライトは書き出さない）。
Maya は Y が上・+Z が前。Assimp がゲーム用に Z を反転する。元はチームの作例 StarMail_Maya 1 の Maya/star_mail.py（No.268）。
"""
import sys, math, json, struct
from pathlib import Path
import maya.standalone
from math import sin, cos, pi
import maya.cmds as mc
import maya.api.OpenMaya as om

ROOT = Path(__file__).resolve().parents[2]
SCENE = ROOT/'assets/models/source/starmail/StarMail.ma'
OUTPUT = ROOT/'assets/models/maps/toyroom/StarMail.glb'
INK, BLUE, SKY, AQUA = '192441','235ab6','53bef1','23b6ac'
RED, PINK, ORANGE, YELLOW = 'ed3843','ff8477','f47426','ffcb39'
WHITE, GOLD, METAL, DARK = 'fff2d5','df8c31','9db8ce','354973'
MINT, GREEN, OAK, WALNUT = '83e2ba','37a967','e9a764','944829'
PALETTE = [RED,YELLOW,AQUA,BLUE,ORANGE,GREEN]
shaders = {}
zero = (0,0,0)

def mat(col):
    if col not in shaders:
        m = mc.shadingNode('blinn', asShader=True, name='Enamel_'+col)
        rgb = [pow(k/255,2.2) for k in bytes.fromhex(col)]
        mc.setAttr(m+'.color', *rgb, type='double3')
        mc.setAttr(m+'.eccentricity',.32)
        sg = mc.sets(renderable=True,noSurfaceShader=True,empty=True,name=m+'SG')
        mc.connectAttr(m+'.outColor',sg+'.surfaceShader')
        shaders[col]=sg
    return shaders[col]

def group(name, pos=zero, yaw=0, parent=None):
    g = mc.group(empty=True, name=name, **({'parent':parent} if parent else {}))
    mc.setAttr(g+'.translate',*pos)
    mc.setAttr(g+'.rotateY',yaw)
    return g

def finish(node,g,p,col,rot=zero):
    node=mc.parent(node,g,relative=True)[0]
    mc.setAttr(node+'.translate',*p)
    mc.setAttr(node+'.rotate',*rot)
    mc.sets(node,e=True,forceElement=mat(col))
    return node

def cube(g,p,sz,col,r=0,rot=zero,name='Body'):
    node=mc.polyCube(w=sz[0],h=sz[1],d=sz[2],ch=False,name=name+'#')[0]
    if r:
        mc.polyBevel3(node,offset=min(r,min(sz)*.47),offsetAsFraction=False,segments=4,
                      autoFit=True,ch=False)
        mc.polySoftEdge(node,a=65,ch=False)
    return finish(node,g,p,col,rot)

def oval(g,p,sz,col,rot=zero,name='Bead',steps=24):
    node=mc.polySphere(sx=steps,sy=steps//2,ch=False,name=name+'#')[0]
    mc.polySoftEdge(node,a=180,ch=False)
    mc.setAttr(node+'.scale',*sz)
    return finish(node,g,p,col,rot)

def cyl(g,p,r,h,col,rot=zero,n=36):
    node=mc.polyCylinder(r=r,h=h,sx=n,ch=False,name='Spool#')[0]
    return finish(node,g,p,col,rot)

def torus(g,p,r,t,col,rot=zero):
    node=mc.polyTorus(r=r,sr=t,sx=48,sy=10,ch=False,name='Piping#')[0]
    return finish(node,g,p,col,rot)

def face(g,pts,col,name='Patch'):
    node=mc.polyCreateFacet(p=pts,ch=False,name=name+'#')[0]
    return finish(node,g,zero,col)

def star(g,x,y,z,r,col):
    pts=[(x+sin(i*pi/5)*r*(.46 if i%2 else 1),y+cos(i*pi/5)*r*(.46 if i%2 else 1),z) for i in range(10)]
    face(g,pts[::-1],col,'Star')

def lathe(g,profile,col,name='Hull',n=56):
    verts=[(r*sin(j*2*pi/n),y,r*cos(j*2*pi/n)) for y,r in profile for j in range(n)]
    ids=[]
    for i in range(len(profile)-1):
        for j in range(n):
            a,b=i*n+j,i*n+(j+1)%n
            ids.extend([a,b,b+n,a+n])
    fn=om.MFnMesh()
    fn.create([om.MPoint(*v) for v in verts],[4]*(len(ids)//4),ids)
    node=mc.rename(mc.listRelatives(fn.fullPathName(),parent=True)[0],name+'#')
    mc.polySoftEdge(node,a=58,ch=False)
    return finish(node,g,zero,col)

front=(90,0,0)
side=(0,0,90)
def robot(root):
    g=group('Orbit_Postman',(39,0,-30),-47,root)
    cube(g,(0,2,0),(10.8,11.2,7.3),BLUE,1.55)
    cube(g,(0,2.35,3.52),(8.55,7.7,.7),INK,.34)
    cube(g,(0,2.35,3.9),(8,7.15,.35),AQUA,.17)
    cube(g,(0,3.4,4.11),(6.6,3.8,.32),WHITE,.15)
    # Airmail envelope edged in red and blue.
    for i in [-1,1]:
        cube(g,(i*1.55,4.14,4.3),(3.8,.25,.15),RED,.07,(0,0,32*i))
        cube(g,(i*1.9,2.55,4.3),(2.9,.17,.12),GOLD,.05,(0,0,-34*i))
    cyl(g,(0,3.1,4.45),.98,.35,RED,front)
    star(g,0,3.1,4.65,.82,YELLOW)
    for j,col in enumerate([RED,YELLOW,MINT]):
        cyl(g,(-2+j*2,.34,4.15),.65,.25,INK,front)
        oval(g,(-2+j*2,.34,4.31),(.48,.48,.32),col)
    cyl(g,(0,8,0),2.6,1.7,INK)
    torus(g,(0,7.97,0),2.68,.24,YELLOW)
    cube(g,(0,12,0),(12,8.1,7.8),WHITE,1.95,name='Helmet')
    cube(g,(0,12,3.55),(10.72,6.64,1.34),METAL,.65)
    cube(g,(0,12,3.91),(10.28,6.23,1.36),INK,.66)
    for sign in [-1,1]:
        x=sign*2.45
        oval(g,(x,12.58,4.56),(.85,1.18,.28),SKY)
        oval(g,(x-.16,12.86,4.8),(.45,.61,.1),'ffffff')
        oval(g,(sign*3.6,11.22,4.59),(.63,.28,.1),PINK)
        cyl(g,(sign*6,12,0),2.16,1.09,RED,side)
        cyl(g,(sign*6.6,12,0),1.54,.28,YELLOW,side)
        oval(g,(sign*6.8,12,0),(.23,.82,.82),WHITE)
        oval(g,(sign*6.32,5.55,0),(1.92,1.92,1.92),YELLOW)
        for j in range(5):
            cyl(g,(sign*7.05,4.22-j*.72,.15*j),1.37,.59,DARK)
        cyl(g,(sign*7.05,1,.75),1.64,1.12,WHITE)
        oval(g,(sign*7.05,-.42,1),(1.88,2.02,1.89),RED)
        oval(g,(sign*5.74,-.17,2.24),(.77,1.24,.86),RED)
        cyl(g,(x,-4.43,0),1.67,2.4,DARK)
        cube(g,(x,-6.38,1),(4.3,3.1,7),RED,1.3)
        cube(g,(x,-7.55,1),(4.5,.82,7.18),INK,.35)
        cube(g,(x,-6.28,4.38),(2.4,.53,.32),WHITE,.15)
    for j in range(-6,7):
        oval(g,(j*.18,10.61+j*j*.018,4.62),(.18,.155,.1),WHITE,steps=12)
    cyl(g,(0,16,0),1.27,.56,BLUE)
    cyl(g,(0,17.63,0),.19,3.21,METAL)
    oval(g,(0,19.3,0),(1.16,1.16,1.16),RED)
    torus(g,(0,19.3,0),1.15,.075,YELLOW)

def rocket(root):
    g=group('Comet_Express',(-38,0,22),118,root)
    lathe(g,[(-6.6,.1),(-6.6,3.6),(-6.2,3.64),(-4.5,2.83),(-3,2.8)],DARK)
    lathe(g,[(-4,2.62),(-2.2,3.68),(0,4.5),(3,5.12),(6.2,5.3),(9,5.14),(12.8,4.42),(13.4,4.17)],WHITE)
    lathe(g,[(13,4.44),(14.6,3.94),(16.4,3.11),(18,2.11),(19.5,.84),(19.98,.19),(20,0.01)],RED)
    for y,r,t,col in [(-3,3.1,.26,YELLOW),(-1,4.14,.23,RED),(1.1,4.76,.33,BLUE),
                      (1.83,4.92,.11,AQUA),(12.75,4.43,.22,YELLOW),(13.12,4.36,.16,RED)]:
        torus(g,(0,y,0),r,t,col)
    cyl(g,(0,7.35,4.88),2.91,.8,BLUE,front)
    torus(g,(0,7.35,5.43),2.44,.48,YELLOW,front)
    oval(g,(0,7.35,5.52),(2.09,2.09,.76),INK)
    oval(g,(0,7.35,5.68),(1.85,1.85,.68),SKY)
    oval(g,(-.61,8.1,6.28),(.61,.29,.09),'ffffff',(0,0,32))
    oval(g,(.25,8.69,6.14),(.21,.16,.08),WHITE)
    for j in range(10):
        a=j*pi/5
        oval(g,(2.5*sin(a),7.35+2.5*cos(a),5.87),(.15,.15,.13),GOLD,steps=12)
    star(g,0,3.07,5.35,.92,RED)
    for j in [90,-90,180]:
        fin=group('Stabilizer'+str(j+180),zero,j,g)
        oval(fin,(0,-1.6,5.13),(1.31,6.37,2.07),RED,(-23,0,0))
        cyl(fin,(0,-7.08,7.33),1.32,1.58,BLUE)
        torus(fin,(0,-6.47,7.33),1.18,.22,YELLOW)

def props(root):
    g=group('PencilTin',(-41,0,-21),67,root)
    cyl(g,(0,-4,0),4.36,8,RED)
    for y in (-7.8,-.25):
        torus(g,(0,y,0),4.35,.21,YELLOW)
    cyl(g,(0,.04,0),4.15,.1,INK)
    star(g,0,-4,4.38,2.65,WHITE)
    star(g,0,-4,4.4,1.93,YELLOW)
    for j,col in enumerate([YELLOW,BLUE,GREEN,ORANGE,PINK]):
        pen=group('Pencil'+str(j),((j%3-1)*1.64,-2,1.1 if j<3 else -1.3),0,g)
        mc.setAttr(pen+'.rotateZ',(1-j%3)*9+j-2)
        ht=[14,16,13,11,15][j]
        cyl(pen,(0,ht/2,0),.81,ht,col,n=6)
        lathe(pen,[(ht,.81),(ht+1.9,.29)],OAK,n=6)
        lathe(pen,[(ht+1.9,.29),(ht+2.78,.03)],col,n=6)
    g=group('SunBall',(-34,-1,35),135,root)
    oval(g,zero,(6,6,6),YELLOW,steps=56)
    lathe(g,[(-1,5.94),(0,6.035),(1,5.94)],BLUE)
    for y in [-1,1]: torus(g,(0,y,0),5.95,.08,WHITE)
    oval(g,(0,0,5.81),(2.6,2.6,.35),WHITE)
    star(g,0,0,6.2,2.28,RED)
    g=group('Storybooks',(-36.7,0,0),90,root)
    for row in range(4):
        for k in range(5):
            y,x=.3+row*7,-6+4*k
            col=PALETTE[(row*3+k)%6]
            cube(g,(x,y,-1.18),(3.13,4.35,3.12),col,.18)
            for dy in [-1.6,1.6]:
                cube(g,(x,y+dy,.39),(2.92,.14,.065),YELLOW)
            cube(g,(x,y+.25,.39),(2.34,1.42,.08),WHITE)
            star(g,x,y+.25,.46,.58,col)
        cube(g,(2,y-2.48,-1.3),(20,.53,4.36),OAK,.16)
    for s in [-1,1]:
        cube(g,(2+10.2*s,9.35,-1.3),(.55,29.1,4.36),OAK,.14)
    for j,(x,y,z,size) in enumerate([(-34,-3,35,3.25),(35,-4,35,8),(35,4,35,8)]):
        g=group('Alphabet_'+str(j),(x,y,-z),0,root)
        cube(g,zero,(size,size,size),OAK,.37)
        for turn in range(4):
            f=group('Print_'+str(j)+'_'+str(turn),zero,turn*90,g)
            cube(f,(0,0,size*.5),(size*.84,size*.84,.15),PALETTE[(j+turn)%6],.065)
            star(f,0,0,size*.5+.13,size*.36,WHITE)
    g=group('WindUpTrain',(36,0,34),180,root)
    cube(g,(0,-3,0),(14,3.8,6),RED,.49)
    cube(g,(-2,0,0),(6,4,5),BLUE,.42)
    cube(g,(-2,2,0),(6.65,.68,5.8),YELLOW,.31)
    cyl(g,(3.2,-.45,0),1.32,2,INK)
    for s in (-1,1):
        cube(g,(-2,.18,2.52*s),(4,2.1,.1),SKY)
        for i in [-4,4]:
            cyl(g,(i,-5.45,s*3),1.86,.93,INK,front)
            cyl(g,(i,-5.45,s*3.51),1.28,.17,YELLOW,front)

def room(root):
    for k in range(4):
        wall=group('Wall_'+str(k),zero,k*90,root)
        cube(wall,(0,-2.6,-49.47),(99.3,10.9,.44),WHITE)
        for j in range(-12,13):
            cube(wall,(4*j,-2.6,-49.14),(.19,10.9,.23),'e6cb9e')
        for y,h,d,c in [(2.6,.88,1.08,OAK),(3.12,.49,1.35,WHITE),(3.53,.19,1.15,GOLD),(35.5,1.4,1.22,WHITE),(34.58,.32,.88,OAK)]:
            cube(wall,(0,y,-49.35),(99.45,h,d),c)
        # Scalloped pennants.
        def height(x): return 28.2+4*(x/46)**2
        for i in range(-9,10):
            x=i*5
            y=height(x)
            cube(wall,(x,y,-48.26),(5.09,.12,.14),WALNUT,0,(0,0,x*.215))
            face(wall,[(x-2,height(x-2),-48.15),(x,y-3.15,-48.02),(x+2,height(x+2),-48.15)],PALETTE[(i+k)%6])
        if k%2==0:
            for i in [-1,1]:
                cube(wall,(i*7.43,17,-48.92),(1.23,20,1.07),WHITE,.14)
                cube(wall,(0,17+i*9.52,-48.92),(16,1.28,1.12),WHITE,.12)
                for j in range(4):
                    oval(wall,(i*(8+j*.91),16.52,-47.71+(j%2)*.38),(.77,10.18,.6),BLUE if j%2 else '2976c1')
                cube(wall,(i*9.43,13,-47.14),(4,.81,.76),YELLOW,.29)
            cube(wall,(0,7,-48.43),(18,.68,2.35),OAK,.16)
            cube(wall,(0,17,-48.68),(.39,18,.5),WHITE)
            cube(wall,(0,17,-48.68),(14,.53,.5),WHITE)
            for i in range(7):
                cube(wall,(0,20+.86*i,-48.49),(13.8,.19,.41),WHITE,0,(-15,0,0))
            cyl(wall,(0,26.63,-47.56),.18,24,WALNUT,side)
            for i in [-1,1]:
                oval(wall,(i*12,26.63,-47.56),(.56,.56,.56),YELLOW)
        for i in [-1,1]:
            x=26*i
            cube(wall,(x,18,-49),(12,12,.67),WALNUT,.2)
            cube(wall,(x,18,-48.6),(11,11,.27),WHITE)
            cube(wall,(x,18,-48.38),(9.75,9.75,.22),INK if i<0 else AQUA)
            oval(wall,(x,18,-48.08),(2.68,2.68,.48),ORANGE if i<0 else YELLOW)
            torus(wall,(x,18,-47.82),3.6,.21,WHITE,(18,0,22))
            for a,b in [(-3,3),(3.6,2),(-3.15,-3),(2.5,-3.51)]:
                star(wall,x+a,18+b,-48,.62,WHITE)

def export():
    # Bake Maya triangle corners (including bevel normals) to a single indexed mesh.
    positions, normals, colors, indices = [], [], [], []
    shapes=mc.ls('StarMail_Set',dag=True,shapes=True,noIntermediate=True,long=True,type='mesh')
    for shape in shapes:
        path=om.MSelectionList().add(shape).getDagPath(0)
        fn=om.MFnMesh(path)
        points=fn.getPoints(om.MSpace.kWorld)
        ns=fn.getNormals(om.MSpace.kWorld)
        sgs,assign=fn.getConnectedShaders(0)
        shades=[]
        for sg in sgs:
            m=mc.listConnections(om.MFnDependencyNode(sg).name()+'.surfaceShader',s=True,d=False)[0]
            shades.append(mc.getAttr(m+'.color')[0])
        counts, tri=fn.getTriangles()
        _,normIds=fn.getNormalIds()
        _,poly=fn.getVertices()
        offset=t=0
        local={}
        for f,count in enumerate(counts):
            faceNormals={poly[offset+j]:normIds[offset+j] for j in range(fn.polygonVertexCount(f))}
            offset+=fn.polygonVertexCount(f)
            for vi in tri[t:t+3*count]:
                ni=faceNormals[vi]
                key=(vi,ni,assign[f])
                if key not in local:
                    local[key]=len(positions)
                    p,n=points[vi],ns[ni]
                    positions.append((p.x,p.y,p.z))
                    normals.append((n.x,n.y,n.z))
                    colors.append(shades[assign[f]])
                indices.append(local[key])
            t+=count*3
    blob=bytearray()
    views,accessors=[],[]
    for i,arr in enumerate([positions,normals,colors,indices]):
        start=len(blob)
        if i<3:
            for xyz in arr: blob.extend(struct.pack('<fff',*xyz))
        else:
            blob.extend(struct.pack('<%dI'%len(arr),*arr))
        views.append(dict(buffer=0,byteOffset=start,byteLength=len(blob)-start,target=34963 if i==3 else 34962))
        a=dict(bufferView=i,count=len(arr),type='SCALAR' if i==3 else 'VEC3',componentType=5125 if i==3 else 5126)
        if i==0:
            for tag,func in [('min',min),('max',max)]: a[tag]=[func(axis) for axis in zip(*arr)]
        accessors.append(a)
    data=dict(asset=dict(version='2.0',generator='Star Mail / Maya '+mc.about(v=True)),
              scene=0,scenes=[dict(nodes=[0])],nodes=[dict(mesh=0,name='StarMail')],
              meshes=[dict(primitives=[dict(attributes=dict(POSITION=0,NORMAL=1,COLOR_0=2),indices=3)])],
              accessors=accessors,bufferViews=views,buffers=[dict(byteLength=len(blob))])
    doc=json.dumps(data).encode()
    doc+=b' '*(-len(doc)%4)
    OUTPUT.write_bytes(struct.pack('<4sIIII',b'glTF',2,28+len(doc)+len(blob),len(doc),0x4e4f534a)+doc+struct.pack('<II',len(blob),0x004e4942)+blob)
    print('Maya',mc.about(v=True),len(shapes),'shapes',len(indices)//3,'triangles',OUTPUT,flush=True)

def main():
    maya.standalone.initialize(name='python')
    try:
        if '--rebuild' in sys.argv:
            mc.file(new=True,force=True)
            root=group('StarMail_Set')
            for build in [robot,rocket,props,room]:
                build(root)
                print(build.__name__,flush=True)
            mc.select(clear=True)
            mc.setAttr('persp.translate',6,11,7)
            mc.setAttr('persp.rotate',-6,-42,0)
            mc.file(rename=str(SCENE))
            mc.file(save=True,type='mayaAscii',force=True)
        mc.file(str(SCENE),open=True,force=True)
        export()
    finally:
        maya.standalone.uninitialize()

if __name__=='__main__':
    main()
