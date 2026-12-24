# Vehicle artists run this in Blender to reproduce the carrier source model.
# Blender geometry tools construct named parts for the rigid mesh pipeline.
"""Original BTR-80 source. Run blender -b -t 1 -P tools/btr80.py from the repo root.
Each named part is built about its mount, in metres, +Y up, +Z forward.
The editable Blender file and standard glTF intermediate stay in build/.
"""
import bpy
import sys
from math import cos, sin, pi
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from pack_gltf import pack

bpy.ops.wm.read_factory_settings(use_empty=True)
out=Path("build").resolve()
out.mkdir(exist_ok=True)
olive="32_606344"
rim="32_444937"
edge="32_767859"
dark="33_232627"
black="33_111515"
steel="36_85877c"
glass="37_27424b"
red="36_b33824"
linen="36_a5b4a3"
lamp="36_e4d8b3"
seat="33_4a4638"
parts={}
name="body"


def poly(points,mat=olive):
    parts.setdefault(name,[]).append((points,mat))


def strip(a,b,mat=olive):
    for i in range(len(a)):
        poly([a[i-1],a[i],b[i],b[i-1]],mat)


def box(p,size,mat=olive,angle=0,axis=0):
    def vertex(i,j,k):
        d=[i*size[0]/2,j*size[1]/2,k*size[2]/2]
        a,b=(axis+1)%3,(axis+2)%3
        d[a],d[b]=cos(angle)*d[a]-sin(angle)*d[b],sin(angle)*d[a]+cos(angle)*d[b]
        return tuple(x+y for x,y in zip(p,d))
    a,b=([vertex(i,j,k) for i,j in ((1,1),(-1,1),(-1,-1),(1,-1))] for k in (-1,1))
    strip(a,b,mat)
    poly(a[::-1],mat)
    poly(b,mat)


def tube(p,axis,profile,mat=olive,n=12,cap=True):
    last=None
    for depth,r in profile:
        ring=[]
        for i in range(n):
            a=2*pi*(i+.5)/n
            d=[depth,r*cos(a),r*sin(a)]
            d=d[-axis:]+d[:-axis]
            ring.append(tuple(x+y for x,y in zip(p,d)))
        if last:
            strip(last,ring,mat)
        elif cap:
            poly(ring[::-1],mat)
        last=ring
    if cap:
        poly(last,mat)


def cylinder(p,axis,r,length,mat=olive,n=12):
    tube(p,axis,[(-length/2,r),(length/2,r)],mat,n)


# Sloped upper plates, recessed wheel wells, bow and engine deck.
for s in (-1,1):
    def panel(z0,z1,lo,hi,mat=olive):
        poly([(s*lo[0],lo[1],z0),(s*hi[0],hi[1],z0),
              (s*hi[0],hi[1],z1),(s*lo[0],lo[1],z1)],mat)
    for a,b in ((-3.25,-.19),(.61,2.54)):
        panel(a,b,(1.44,.54),(1.07,1.18))
        panel(a,b,(1.44,.54),(1.45,.48),edge)
        panel(a,b,(1.45,.48),(.88,.46),rim)
        panel(a,b,(.88,.46),(.88,-.19),rim)
        box((1.09*s,1.18,(a+b)/2),(.045,.035,b-a),edge)
        box((1.435*s,.46,(a+b)/2),(.052,.062,b-a),rim)
    for z in (-1.33,-.85,-.4,1.17,1.82):
        box((1.26*s,.88,z),(.065,.21,.31),rim,.52*s,2)
        box((1.29*s,.90,z),(.055,.145,.25),olive,.52*s,2)
        box((1.19*s,1.073,z),(.08,.072,.19),black,.52*s,2)
        cylinder((s*1.35,.82,z),0,.04,.07,dark,8)
    # End plates, trim vane and split windscreen.
    for z,t,w,y in ((2.54,3.82,1.12,.56),(-3.25,-3.81,1.21,.92)):
        a=[(.88*s,-.19,z),(1.44*s,.54,z),(1.07*s,1.18,z)]
        b=[(s*.96,.23,t),(s*w,.48,t),(s*(w-.18),y,t)]
        for j in range(2):
            poly([a[j],b[j],b[j+1],a[j+1]])
        poly([*b,(0,y,t),(0,.23,t)],rim)
        poly([a[0],b[0],(0,.23,t),(0,-.19,z)],rim)
        if z<0:
            poly([a[2],b[2],(0,y,t),(0,1.18,z)])
    poly([(0,.79,2.87),(1.08*s,.79,2.87),(.94*s,.56,3.82),(0,.56,3.82)])
    for x in (.048,1.025):
        box((s*x,.975,2.708),(.1,.54,.076),olive,-.7)
    box((s*.536,.80,2.876),(1.08,.06,.08),rim)
    box((s*.52,1.18,2.55),(1.05,.067,.08))
    box((s*.54,.68,3.39),(1,.05,.77),edge,.23)
    box((s*1.035,.615,3.52),(.29,.14,.32),rim)
    cylinder((s*1.035,.743,3.58),2,.122,.198,rim)
    cylinder((s*1.035,.743,3.686),2,.09,.025,lamp)
    for i in range(-2,3):
        box((s*1.035+i*.048,.743,3.71),(.009,.20,.012),rim)
    box((s*1.16,.66,-3.78),(.17,.11,.09),red)
    for z in (-3.,-2.4,-1.84):
        box((s*.96,1.217,z),(.12,.064,.21),rim)
    cylinder((s*1.27,1,-2.69),2,.115,1.14,rim)
    cylinder((s*1.27,1,-3.28),2,.09,.06,black)
    for z in (-3.07,-2.35):
        cylinder((s*1.27,1,z),2,.126,.06,edge)
    for z in (-2.55,-1.26,-.3,.72,1.74,2.98):
        box((s*1.01,.27,z),(.14,.41,.08),rim)
    for z in (-2.64, .47,1.71):
        box((s*1.216,.14,z),(.42,.62,.05),dark)
    for z in (-1.6,-.8,.89,1.47):
        cylinder((s*1.02,1.242,z),1,.015,.13,rim,6)
    cylinder((s*1.02,1.31,-1.2),2,.015,.83,rim,6)
    cylinder((s*1.02,1.31,1.18),2,.015,.61,rim,6)

box((0,-.11,-.354),(1.76,.2,5.79),rim)
box((0,.59,-3.21),(2.08,1.13,.1),rim)
cylinder((0,.56,-3.818),2,.33,.07,rim,24)
for i in range(-4,5):
    box((0,.56+i*.066,-3.865),(.62-abs(i)*.052,.036,.05),olive)
box((0,1.15,-2.43),(2.14,.06,1.64))
for side in (-1,1):
    box((side*.48,1.186,-2.45),(.86,.032,1.27),black)
    for i in range(17):
        box((side*.48,1.221,-3.04+.074*i),(.826,.03,.055),rim,.26)
    box((side*.52,1.16,-.66),(.96,.04,1.46))
    box((side*.52,1.205,-.66),(.896,.055,1.38),rim)
    box((side*.52,1.24,-.66),(.865,.023,1.34))
    for z in (-1.17,-.28):
        box((side*.86,1.254,z),(.15,.036,.066),edge)
    cylinder((side*.91,1.27,.56),1,.07,.18,rim)
    cylinder((side*.91,1.99,.56),1,.007,1.31,dark,6)
    box((side*.94,1.15,1.995),(.26,.06,1.11))
    box((side*.71,1.225,1.52),(.18,.097,.16),rim)
    box((side*.71,1.244,1.60),(.151,.051,.023),glass)
box((0,1.15,-1.50),(2.14,.06,.22))
box((0,1.15,.147),(2.14,.06,.24))
box((0,1.15,1.48),(2.14,.06,.4))
for s in (-1,1):
    box((s*.81,1.15,.775),(.52,.06,1.03))
box((0,1.15,2.46),(2.14,.06,.18))
box((0,1.15,2.03),(.38,.06,.7))
# Turret shell with open base and sight.
name="turret"
tube((0,0,0),1,[(0,.701),(.083,.701),(.09,.654),(.539,.409),(.57,.409)],olive,24,False)
cylinder((0,.571,0),1,.409,.031,rim,24)
tube((0,0,0),1,[(.03,.712),(.055,.712)],rim,24,False)
for x in (-.265,.265):
    box((x,.339,.458),(.19,.16,.132),rim)
    box((x,.345,.53),(.149,.076,.012),glass)
box((0,.25,.602),(.299,.277,.193),rim)
for x,r,l in ((0,.043,1.42),(-.15,.021,.82)):
    cylinder((x,.263,.66+l/2),2,r,l,dark)
    cylinder((x,.263,.889),2,r*1.44,.46,rim)
    cylinder((x,.263,.66+l),2,r*1.29,.098,black)
    cylinder((x,.263,.714+l),2,r*.74,.012,black)
cylinder((0,.637,0),1,.197,.115,olive)
box((0,.651,.186),(.17,.064,.05),glass)
# One wheel, reused at every live suspension mount.
name="wheel"
tube((0,0,0),0,[(-.166,.248),(-.181,.383),(-.142,.515),(-.097,.539),(.097,.539),
                (.142,.515),(.181,.383),(.166,.248)],dark,28)
for s in (-1,1):
    cylinder((s*.177,0,0),0,.277,.045,rim,24)
    cylinder((s*.206,0,0),0,.227,.047,olive,20)
    cylinder((s*.242,0,0),0,.112,.08,rim)
    for i in range(8):
        a=pi*i/4
        cylinder((s*.234,.161*cos(a),.161*sin(a)),0,.022,.038,steel,6)
    for i in range(27):
        a=2*pi*(i+.14*s)/27
        box((s*.079,.532*cos(a),.532*sin(a)),(.158,.044,.073),"33_32332f",a)
# Parts mirrored on the right by their mount. Upper door swings on its
# forward edge. The lower part hinges at the floor and serves as a step.
name="upper"
box((-.182,.32,-.4),(.049,.739,.79),olive,.522,2)
for z in (-.68,-.13):
    box((-.10,.24,z),(.06,.054,.052),edge)
box((-.067,.24,-.404),(.036,.041,.58),rim)
box((-.21,.19,-.593),(.047,.025,.226),steel)
for y in (.095,.487):
    cylinder((-.547*y,y,0),1,.039,.125,rim,8)
name="step"
box((.12,.26,0),(.055,.572,.789),rim,-.43,2)
for z in (-.29,.29):
    box((.085,.25,z),(.049,.45,.064),steel,-.43,2)
box((.15,.461,0),(.069,.056,.63),edge)
name="hatch"
box((0,.025,.35),(.643,.059,.716),rim)
cylinder((0,.063,.35),1,.298,.06,olive,24)
box((0,.134,.45),(.199,.025,.028),rim)
for x in (-.09,.09):
    box((x,.105,.45),(.021,.066,.026),rim)
    cylinder((x,0,0),0,.048,.134,rim)
name="visor"
box((0,-.199,.193),(.945,.054,.556),olive,-.8)
box((0,-.158,.192),(.457,.06,.082),rim,-.8)
box((0,-.14,.215),(.394,.038,.052),glass,-.8)
# Cabin fittings and stations. Seat placement comes from VehicleSpec.
name="seat"
box((0,-.638,.046),(.426,.078,.392),seat)
box((0,-.371,-.147),(.417,.508,.079),seat,-.09)
box((0,-.381,-.194),(.34,.43,.028),rim,-.09)
box((0,-.737,0),(.281,.143,.25),rim)
name="cabin"
for s in (-1,1):
    for z in (-.81,1.48):
        box((s*.60,1.10,z),(.32,.043,.094),rim)
        box((s*.60,1.071,z),(.246,.017,.061),"15_fbe8bb")
    # Stiffeners, sill trim and grab bars around the entry.
    for z in (-.204,.626):
        box((s*1.22,.79,z),(.047,.76,.044),linen,.49*s,2)
        cylinder((s*.97,.745,z),1,.018,.425,steel,8)
        for y in (.54,.95):
            box((s*1.047,y,z),(.17,.034,.044),rim)
    box((s*1.04,.028,.21),(.36,.027,.79),rim)
    for i in range(6):
        box((s*1.04,.047,-.12+i*.13),(.32,.011,.019),steel)
    for z in (-.38,-.89,-1.39):
        box((s*1.17,.924,z),(.089,.12,.214),black,.48*s,2)
        box((s*1.125,.916,z),(.04,.065,.162),glass,.48*s,2)

box((0,.001,.45),(1.83,.036,4.14),rim)
box((0,.59,-1.628),(2.12,1.13,.078),linen)
for i in range(14):
    box((0,.036,-1.43+.285*i),(1.69,.014,.023),steel)
for s in (-1,1):
    box((s*.777,.798,-1.531),(.423,.449,.116),rim)
    box((s*.777,.799,-1.468),(.388,.413,.028),olive)
    for z in (.659,-.249):
        box((s*1.147,.267,z),(.503,.493,.097),linen)
    box((s*.495,.638,2.524),(.938,.225,.146),rim)
    box((s*.495,.643,2.443),(.843,.194,.031),black)
    for i in range(4):
        x=s*(.21+.181*i)
        cylinder((x,.639,2.422),2,.069,.019,steel)
        cylinder((x,.639,2.407),2,.059,.015,dark)
        box((x,.648,2.393),(.005,.079,.006),lamp,.26*i,2)
    box((s*.52,.503,2.474),(.73,.036,.131),edge)
    for i in range(6):
        box((s*(.25+.087*i),.493,2.39),(.028,.044,.048),red if i==1 else black)
for x in (.395,.61):
    box((x,.145,2.414),(.11,.142,.04),dark,-.44)
for x in (-.243,.243):
    box((x,1.162,1.19),(.05,.254,.059),rim)
    box((x,1.39,1.296),(.15,.074,.044),glass)
box((0,1.246,1.189),(.295,.104,.108),black)

# Lower-cost shell and wheels. The silhouette and moving mounts remain separate.
parts["distant"]=[face for face in parts["body"] if max(max(v[i] for v in face[0])-
                      min(v[i] for v in face[0]) for i in range(3))>.4]
name="rolling"
cylinder((0,0,0),0,.548,.347,dark,14)
cylinder((0,0,0),0,.266,.418,rim,10)

for label,faces in parts.items():
    mesh=bpy.data.meshes.new(label)
    verts={}
    polygons=[]
    materials=list(dict.fromkeys(mat for _,mat in faces))
    for mat in materials:
        m=bpy.data.materials.get(mat) or bpy.data.materials.new(mat)
        m.diffuse_color=tuple(c/255 for c in bytes.fromhex(mat[3:]))+(1.,)
        mesh.materials.append(m)
    for face,mat in faces:
        polygons.append([verts.setdefault((x,-z,y),len(verts)) for x,y,z in face])
    mesh.from_pydata(list(verts),[],polygons)
    for p,(_,mat) in zip(mesh.polygons,faces):
        p.material_index=materials.index(mat)
    obj=bpy.data.objects.new(label,mesh)
    bpy.context.collection.objects.link(obj)

bpy.ops.wm.save_as_mainfile(filepath=str(out/"btr80.blend"))
bpy.ops.export_scene.gltf(filepath=str(out/"btr80.gltf"),export_format="GLTF_SEPARATE",
                          export_normals=False,export_texcoords=False,export_yup=True)
pack(out/"btr80.gltf",Path("assets/vehicles/btr80.mesh"))
