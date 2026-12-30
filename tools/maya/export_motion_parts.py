"""3本の腕の軸と長さをゲームの取り付け寸法に合わせる。Maya 内で三角形に分割する。"""
import os
import maya.cmds as cmds
import maya.api.OpenMaya as om


def write(directory, name, meshes, transform, paint):
    points, normals, faces = [], [], {}
    for label, mesh in meshes:
        base = len(points) + 1
        positions = [om.MVector(*transform(p.x, p.y, p.z)) for p in mesh.getPoints(om.MSpace.kWorld)]
        points.extend(positions)
        counts, indices = mesh.getTriangles()
        offset = 0
        for face, count in enumerate(counts):
            triangles = [indices[j:j+3] for j in range(offset, offset + count*3, 3)]
            offset += count*3
            # 肩の円柱のふたは Maya が毎回違う頂点から扇状に割る。凸の平面だけ始点を固定する。
            if name == "gauntlet_arm" and count > 10:
                ring = list(mesh.getPolygonVertices(face))
                polygon = om.MItMeshPolygon(mesh.object())
                polygon.setIndex(face)
                if len(ring) == count + 2 and polygon.isConvex() and polygon.isPlanar():
                    first = ring.index(min(ring))
                    ring = ring[first:] + ring[:first]
                    triangles = [(ring[0], ring[j], ring[j+1]) for j in range(1, len(ring)-1)]
            for ids in triangles:
                a, b, c = (positions[j] for j in ids)
                normal = (b-a) ^ (c-a)
                if normal.length() < 1e-8:
                    continue
                normals.append(normal.normal())
                material = paint(label, (a+b+c)/3)
                faces.setdefault(material, []).append("f " + " ".join(
                    "%d//%d" % (base+j, len(normals)) for j in ids))
    if not normals or "armor" not in faces or len(faces) < 2:
        raise ValueError(name)
    lines = ["mtllib arm_palette.mtl"]
    for key, vectors in (("v", points), ("vn", normals)):
        lines.extend("%s %.7f %.7f %.7f" % (key, v.x, v.y, v.z) for v in vectors)
    for material, group in faces.items():
        lines.append("usemtl " + material)
        lines.extend(group)
    with open(os.path.join(directory, name+".obj"), "w", newline="\n") as stream:
        stream.write("\n".join(lines)+"\n")
    print(name, len(normals))


def export_parts(name, directory):
    shapes = cmds.ls(type="mesh", long=True, visible=True, noIntermediate=True)
    if len(shapes) != {"claw": 83, "gauntlet": 13, "rail": 8}[name]:
        raise ValueError("可視部品数が変わりました")
    meshes = []
    for shape in shapes:
        selection = om.MSelectionList()
        selection.add(shape)
        meshes.append((shape.split("|")[-2].replace("pasted__", ""), om.MFnMesh(selection.getDagPath(0))))
    if name == "gauntlet":
        # 拳の後ろの筒が前腕に入る位置を手首にする。羽根は拳と一緒に動く。
        fist = [(n,m) for n,m in meshes if n == "polySurface25"]
        arm = [(n,m) for n,m in meshes if n != "polySurface25"]
        write(directory, "gauntlet_arm", arm,
              lambda x,y,z: ((z-7.3)*.33, (y-94)*19.250364/54, (4-x)*.33),
              lambda n,p: "gold" if n in ("pCylinder13","pCylinder14") else
              "armor" if n in ("polySurface4","polySurface53","polySurface1") else
              "silver" if n in ("polySurface51","polySurface52") else "joint")
        write(directory, "gauntlet_fist", fist,
              lambda x,y,z: ((z-7.3)*.27, (y-40)*11.7/42.5, (4-x)*.27),
              lambda n,p: "gold" if p.y < -11.35 else "silver" if p.y < -8.3 else
              "joint" if p.y > -1.5 and abs(p.x)<3.1 else "armor")
    elif name == "rail":
        # 参照先に付く6点は除く。レールの傾きを戻し、上下の隙間に射線を通す。
        barrel = [(n,m) for n,m in meshes if n in ("polySurface7","pSphere1")]
        write(directory, "rail_barrel", barrel,
              lambda x,y,z: (z*.30, -(.982*x+.19*(y+13))*24/89.1, (.19*x-.982*(y+13)-.4)*.27),
              lambda n,p: "gold" if n == "pSphere1" else "joint" if -1.4 < p.z < 1.4
              else "silver" if p.y > -8 or p.y < -23 else "armor")
    else:
        # 軸は水平から下へ30度。同形の節と3方向の爪は各1個を繰り返す。
        def local(x,y,z):
            return z-.348, .8660254*x-.5*y, .5*x+.8660254*y+.63
        def part(first, scale, length):
            def transform(x,y,z):
                a,b,c = local(x,y,z)
                return a*scale, (first-b)*length, -c*scale
            return transform
        box, link, hub, blade = [], [], [], []
        for n,m in meshes:
            if n == "polySurface32":
                box.append((n,m))
            elif n == "polySurface11":
                link.append((n,m))
            elif n in ("polySurface10","pCylinder10","pCylinder11","pCylinder12","pCylinder13","pCylinder14","pCylinder15"):
                hub.append((n,m))
            elif n.startswith("pCube") or (n.startswith("polySurface") and int(n[11:]) < 10) or n in ("pCylinder4","pCylinder5","pCylinder8"):
                pts = m.getPoints(om.MSpace.kWorld)
                if sum(local(p.x,p.y,p.z)[2] for p in pts)/len(pts) > .1:
                    blade.append((n,m))
        if len(blade) != 13:
            raise ValueError([n for n,m in blade])
        write(directory,"claw_base",box,part(-3.673,8,10.218),
              lambda n,p: "joint" if p.y < -8.6 else "silver" if p.y > -1.2 else "armor")
        write(directory,"claw_link",link,part(-.199,8,46),
              lambda n,p: "joint" if p.y > -.6 else "silver" if p.y < -2.9 else "armor")
        write(directory,"claw_hub",hub,part(-.123,7,7),
              lambda n,p: "armor" if n=="polySurface10" else "gold" if n=="pCylinder10" else "joint")
        write(directory,"claw_finger",blade,part(0,7,7),
              lambda n,p: "gold" if n.startswith("pCylinder") else "silver" if n in ("polySurface1","polySurface9") else
              "joint" if n.startswith("pCube") else "armor")
