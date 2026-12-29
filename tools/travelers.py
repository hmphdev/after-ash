"""Run from repository root with blender -b --python-exit-code 1 -P tools/travelers.py."""
import bpy
import bmesh
from math import sin, cos, pi
from mathutils import Vector
from pathlib import Path

bpy.ops.wm.read_factory_settings(use_empty=True)
palette = dict(coat='394058', wool='222132', skin='fab08b', hair='351e24',
               hide='8c4931', pack='715041', boot='382129', steel='a4cedd',
               gold='e1a354', silk='cb1528', ivory='fff2dd', ink='160f1c',
               rose='ac4954', ochre='b1783e', slate='466181')
materials = {}
for name, color in palette.items():
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = [pow(c / 255, 2.2) for c in bytes.fromhex(color)] + [1]
    materials[name] = mat

# Author in millimeters, Y up. Export one indexed draw per joint/material.
pivots = dict(body=(0,0,0), scarfTail=(87,1460,25))
for sign, suffix in [(-1,'L'), (1,'R')]:
    for joint, x, y in [('arm',201,1380), ('elbow',216,1115),
                        ('leg',92,880), ('knee',99,460)]:
        pivots[joint+suffix] = (sign*x,y,0)

def loft(material, rings, sides=10, axis='y'):
    """Elliptical cross sections along vertical, lateral or depth axis."""
    verts, faces = groups.setdefault((joint, material), ([], []))
    start = len(verts)
    for i, (x,y,z,a,b) in enumerate(rings):
        for j in range(sides):
            angle = 2*pi*j/sides
            u,v = a*cos(angle), b*sin(angle)
            dx,dy,dz = dict(x=(0,u,v), y=(u,0,v), z=(u,v,0))[axis]
            verts.append(((x+dx)/1000, -(z+dz)/1000, (y+dy)/1000))
            if i:
                k = start + i*sides
                q = (j+1)%sides
                faces.append((k+j-sides,k+q-sides,k+q,k+j))
    faces.append(tuple(range(start,start+sides)))
    faces.append(tuple(range(len(verts)-sides,len(verts))))

def oval(m,x,y,z,w,h,d,n=10):
    loft(m, [(x,y+h*t,z,w*r,d*r) for t,r in
             [(-.98,.2),(-.65,.76),(0,1),(.65,.76),(.98,.2)]], n)

def section(m,x,rings,n=12):
    loft(m,[(x,y,z,w,d) for y,w,d,z in rings],n)

def dress(hero):
    global joint
    joint='body'
    coat = 'coat' if hero else 'ochre'
    scarf = 'silk' if hero else 'slate'
    section(coat,0,[(817,185,122,10),(868,178,121,7),(997,129,94,0),
                     (1070,121,85,0),(1160,143,100,0),(1260,168,122,-11),
                     (1320,176,112,-6),(1382,197,91,5),(1432,98,72,5)],16)
    section('wool',0,[(815,187,124,10),(843,185,125,10),(850,181,122,10)])
    section('hide',0,[(983,145,104,0),(1046,136,97,0)])
    section('gold',0,[(991,146,105,0),(998,146,105,0)])
    oval('gold',-23,1018,-105,33,27,9)
    oval('hide',-23,1018,-113,19,15,4)
    oval('hide',145,973,-51,58,66,47)
    oval('gold',150,982,-98,10,10,5)
    # Diagonal baldric wrapping around the chest.
    loft('hide',[(-139,1021,-27,22,18),(-91,1114,-81,23,11),
                 (-22,1210,-130,24,10),(36,1283,-132,23,11),
                 (113,1373,-88,23,11),(145,1411,-33,23,14)])
    oval('gold',48,1299,-140,23,23,6)
    oval('pack',0,1210,132,142,188,77 if hero else 116,12)
    loft('hide',[(-171,1350,156,40,44),(-145,1350,156,55,60),
                 (145,1350,156,55,60),(171,1350,156,40,44)],10,'x')
    for s in (-1,1):
        section('hide',s*83,[(1060,15,25,161),(1250,15,26,192),(1380,16,30,167)],8)
    section('skin',0,[(1390,61,58,0),(1540,60,57,0)])
    section(scarf,0,[(1380,101,103,-13),(1421,158,121,0),(1452,139,112,0),
                     (1471,150,99,4),(1494,108,88,0)],16)
    oval(scarf,111,1445,-59,65,58,56)
    joint='scarfTail'
    loft(scarf,[(93,1450,20,28,21),(196,1460,90,54,23),(302,1510,111,46,15),
                (401,1496,153,41,12),(493,1461,182,32,8),(588,1492,195,3,2)],8,'x')
    loft(scarf,[(106,1443,38,28,15),(231,1410,118,36,18),(352,1423,163,32,11),
                (425,1404,178,19,8),(491,1370,209,2,2)],8,'x')
    joint='body'
    # Tapered jaw, rounded cheeks and a short nose bridge.
    section('skin',0,[(1488,27,33,-55),(1505,54,60,-38),(1546,89,87,-23),
                      (1590,106,108,-10),(1645,110,110,-6),(1697,92,91,0),
                      (1721,45,56,0)],20)
    section('skin',0,[(1544,10,7,-112),(1554,15,13,-115),(1583,7,5,-115)],8)
    oval('rose',0,1529,-110,22,5,4)
    for s in (-1,1):
        oval('ivory',s*43,1580,-109,24,11,7)
        oval('ink',s*42,1581,-115,12,12,5)
        oval('ivory',s*45,1586,-120,4,4,2,6)
        for h in (1590,1610):
            loft('ink',[(s*19,h-3,-118,2,2),(s*48,h+2,-112,5,5),
                        (s*77,h+7,-96,2,2)],6,'x')
        oval('gold',s*106,1534,-21,9,21,10,8)
    if hero:
        section('hair',0,[(1486,78,57,67),(1522,117,78,53),(1611,143,101,23),
                          (1662,141,136,0),(1717,116,117,8),(1750,70,72,9),
                          (1761,21,29,0)],16)
        # Interleaved windblown locks, with shorter ones breaking the cheek contour.
        for s in (-1,1):
            for i in range(5):
                z = i*43-82
                loft('hair',[(s*84,1691,z*.52,39,39),(s*115,1625,z,34,32),
                             (s*123+28,1536+i*11,z+10,29,25),
                             (s*128+73+i*19,1468+i*26,z+31,2,2)],8)
        for i in range(5):
            x=-86+i*37
            loft('hair',[(x-28,1716,-60,32,27),(x,1672,-110,35,27),
                         (x+28,1636,-122,24,18),(x+65,1589+13*(i%3),-132,1,1)],8)
    else:
        section('wool',0,[(1450,132,88,60),(1560,152,119,41),(1650,149,137,19),
                          (1721,126,126,0),(1776,54,54,29)])
        for s in (-1,1):
            loft(coat,[(s*91,1463,-79,38,37),(s*118,1590,-63,41,49),
                       (s*79,1697,-84,57,50)])
        oval(coat,0,1708,-93,119,51,60)
    for s, suffix in [(-1,'L'),(1,'R')]:
        x=s*201
        joint='arm'+suffix
        loft(coat,[(x,1420,0,29,39),(x,1383,0,67,82),(x,1321,0,71,77),
                   (x,1241,0,54,60),(x*1.07,1157,0,59,61),(x*1.07,1095,0,44,48)])
        section('hide',x,[(1301,74,79,0),(1336,74,81,0)],10)
        joint='elbow'+suffix
        x=s*216
        section(coat,x,[(900,41,43,0),(987,56,56,0),(1070,64,64,0),(1149,46,48,0)],10)
        section('hide',x,[(888,45,46,0),(1021,62,64,0)],10)
        for h,r in [(907,50),(995,63)]:
            section('gold',x,[(h,r,r,0),(h+10,r,r,0)],8)
        oval('boot',x,851,-7,44,78,53)
        oval('boot',x-s*29,853,-42,21,43,26,8)
        if hero and s==1:
            loft('hide',[(x,795,39,19,17),(x,939,-79,19,17)],8)
            loft('gold',[(x-96,789,34,10,9),(x,797,38,21,20),(x+96,821,48,9,10)],8,'x')
            loft('steel',[(x,800,37,42,11),(x,758,61,36,9),
                          (x,206,410,21,6),(x,136,447,1,1)],4)
        joint='leg'+suffix
        x=s*92
        section('skin' if hero else 'wool',x,[(445,55,59,0),(600,76,80,0),
                     (760,87,94,0),(875,88,96,0)])
        section('wool',x,[(715,91,99,0),(829,94,103,0),(892,85,92,0)])
        section('boot',x,[(445,64,66,0),(630,79,85,0)])
        section('hide',x,[(593,81,87,0),(628,83,88,0)])
        oval('gold',x+s*48,607,-68,12,13,6,6)
        joint='knee'+suffix
        x=s*99
        section('boot',x,[(34,66,82,0),(119,53,60,6),(174,58,65,3),
                           (330,77,82,16),(426,62,67,5),(492,63,69,0)])
        oval('boot',x,72,-55,73,61,138)
        section('wool',x,[(0,71,138,-54),(37,77,145,-54),(49,72,139,-54)])
        for h,r,z in [(128,66,1),(364,79,12)]:
            section('hide',x,[(h,r,r+6,z),(h+26,r,r+6,z)])
            oval('gold',x+s*r,h+12,z,6,11,15,6)

def export(label, offset):
    collection = bpy.data.collections.new(label)
    bpy.context.scene.collection.children.link(collection)
    indices, vertices, batches = [], [], []
    for (bone, material), (verts, faces) in groups.items():
        mesh = bpy.data.meshes.new(bone + '.' + material)
        mesh.from_pydata(verts, [], faces)
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bmesh.ops.triangulate(bm, faces=list(bm.faces))
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        assert not mesh.validate()
        mesh.materials.append(materials[material])
        obj = bpy.data.objects.new(mesh.name, mesh)
        collection.objects.link(obj)
        obj.location.x = offset
        px,py,pz = pivots[bone]
        batches.append(f'{{"{bone}",{material},{{{px},{py},{pz}}},{len(vertices)},{len(mesh.vertices)},{len(indices)},{3*len(mesh.polygons)}}},')
        for v in mesh.vertices:
            x,z,y = v.co*1000
            a,c,b = v.normal*32767
            vertices.append('{' + ','.join(str(round(t)) for t in (x-px,y-py,-z-pz,a,b,-c)) + '},')
        for f in mesh.polygons:
            f.use_smooth = True
            indices.extend(f.vertices)
    assert len(indices) < 3*12000 and len(batches) <= 48
    print(label,len(indices)//3,'triangles',len(batches),'draws')
    for typename, name, data in [('PackedVertex','Vertices',vertices),
                                  ('uint16_t','Indices',[','.join(map(str,indices[i:i+24]))+',' for i in range(0,len(indices),24)]),
                                  ('Batch','Batches',batches)]:
        output.append(f'constexpr {typename} {label}{name}[] = {{')
        output.extend(data)
        output.append('};')

output = ['// Generated with Blender by tools/travelers.py']
for label, offset in [('hero',-.6), ('companion',.6)]:
    groups = {}
    dress(label=='hero')
    export(label, offset)
Path('native/src/scene/travelers.inc').write_text('\n'.join(output)+'\n')
bpy.ops.wm.save_as_mainfile(filepath=str(Path('Travelers.blend').resolve()), compress=True)
