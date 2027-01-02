"""Compile editable village layouts into World 2 survey records for the public map builder.
Use the same fitted route profiles as Creator, and sample the immutable watershed.
All map positions in source are east/south km. All local dimensions are metres.
"""
import json
import hashlib
import math
import re
from pathlib import Path

import numpy as np
import airfields

from airfields import _keys, _number, _check, _polygon, _sample, _distance, _sites, _box, _segments

# Public slots in the world's terrain atlas. Only the first eight layers
# contain photographs. Masks and relief channels have different semantics.
_PHOTOS = ('terrain.plaster','terrain.grit','terrain.pebbles','terrain.meadow',
           'terrain.dirt','terrain.mud','terrain.silt','terrain.wet_rock')
_ROLES = ('wall_finish','trim_finish','roof_finish')


def _unique(pairs):
    obj = {}
    for key,value in pairs:
        if key in obj:
            raise ValueError(f'settlements.json repeats {key}')
        obj[key] = value
    return obj


def _id(value, where):
    if not isinstance(value,str) or not re.fullmatch('[a-z0-9][a-z0-9_-]{0,31}',value):
        raise ValueError(f'{where} needs a 1–32 character local ID (a–z, 0–9, _ or -)')
    return value


def _rows(items, where, limit=1024):
    if not isinstance(items,list) or len(items)>limit:
        raise ValueError(f'{where} must be a list with at most {limit} entries')
    seen = set()
    for item in items:
        if not isinstance(item,dict):
            raise ValueError(f'{where} needs objects')
        key = _id(item.get('id'),where)
        if key in seen:
            raise ValueError(f'{where} repeats {key}')
        seen.add(key)
        yield key,item


def _pair(point, bound, where, low=0):
    if not isinstance(point,list) or len(point)!=2:
        raise ValueError(f'{where} needs two coordinates')
    for v in point:
        _number(v,low,bound,where)
    return np.array(point,dtype=float)


def _turn(value,where):
    if type(value) is not int or value not in range(4):
        raise ValueError(f'{where} needs 0, 1, 2 or 3 clockwise quarter turns')
    return value


def read(folder):
    path = Path(folder)/'settlements.json'
    if not path.exists():
        return None
    data = json.loads(path.read_text(encoding='utf8'), object_pairs_hook=_unique)
    _keys(data,{'version','finishes','buildings','properties','settlements'},'settlements.json')
    if type(data.get('version')) is not int or data['version']!=1:
        raise ValueError('Expected settlements.json version 1')
    finishes=data.get('finishes',{})
    if not isinstance(finishes,dict):
        raise ValueError('Expected a finishes preset table')
    for name,f in finishes.items():
        _id(name,'finishes')
        _keys(f,{'texture','detail','repeat_m','roughness','tint'},name)
        if f.get('texture') not in _PHOTOS or ('detail' in f and f['detail'] not in _PHOTOS):
            raise ValueError(f'{name} needs an RGB texture from the terrain atlas')
        _number(f.get('repeat_m'),.05,64,f'{name} repeat_m')
        _number(f.get('roughness',.8),0,1,f'{name} roughness')
        if type(f.get('tint',0xffffff)) is not int or not 0<=f.get('tint',0xffffff)<=0xffffff:
            raise ValueError(f'{name} tint must be unsigned RGB24')
    for table in ('buildings','properties'):
        if not isinstance(data.get(table),dict):
            raise ValueError(f'Expected a {table} preset table')
        for name,record in data[table].items():
            _id(name,table)
            if table=='buildings':
                _building(name,record,finishes)
            else:
                _property(name,record,data['buildings'])
    list(_rows(data.get('settlements'),'settlements'))
    return data


def _building(name,b,finishes):
    _keys(b,{'width_m','depth_m','height_m','door_m','door_height_m','wall_m',
             'windows','colour','roof_colour',*_ROLES},name)
    for key in _ROLES:
        if key in b and _id(b[key],key) not in finishes:
            raise ValueError(f'{name} needs a known {key}')
    for k,lo,hi in [('width_m',5,30),('depth_m',5,30),('height_m',2.6,6)]:
        _number(b.get(k),lo,hi,f'{name} {k}')
    _number(b.get('door_m',2),2,min(5,b['width_m']-2+1e-9),f'{name} door_m')
    _number(b.get('door_height_m',2.2),2.1,b['height_m']-.3+1e-9,f'{name} door_height_m')
    _number(b.get('wall_m',.22),.15,.5,f'{name} wall_m')
    if type(b.get('windows',True)) is not bool:
        raise ValueError(f'{name} windows must be true or false')
    _check(b,name,{})


def _rotate(xz,turn):
    x,z=xz
    return np.array(((x,z),(-z,x),(-x,-z),(z,-x))[turn])


def _property(name,p,buildings):
    _keys(p,{'width_m','depth_m','setback_m','drive_m','drive_to','surface','grade','max_relief_m',
             'fence_m','fence_colour','buildings'},name)
    for k in ('width_m','depth_m'):
        _number(p.get(k),10,120,f'{name} {k}')
    _number(p.get('setback_m',3),0,60,f'{name} setback_m')
    _number(p.get('drive_m',3.5),1,8,f'{name} drive_m')
    _number(p.get('grade',.14),.01,.35,f'{name} grade')
    _number(p.get('max_relief_m',1),.05,5,f'{name} max_relief_m')
    if p.get('fence_m',0)!=0 or isinstance(p.get('fence_m'),bool):
        _number(p['fence_m'],.5,2.5,f'{name} fence_m')
    _check(p,name,{})
    if not p.get('buildings'):
        raise ValueError(f'{name} needs at least one building')
    bounds = []
    for key,entry in _rows(p['buildings'],name,32):
        what = f'{name}.{key}'
        _keys(entry,{'id','preset','offset','turn'},what)
        preset=_id(entry.get('preset'),what)
        if preset not in buildings:
            raise ValueError(f'{what} unknown building {preset}')
        b=buildings[preset]
        centre=_pair(entry.get('offset'),60,what,-60)
        turn=_turn(entry.get('turn',0),what)
        size=abs(_rotate([b['width_m'],b['depth_m']],turn))/2
        if np.any(abs(centre)+size+4>np.array([p['width_m'],p['depth_m']])/2):
            raise ValueError(f'{what} needs 4 m clearance from property edges')
        for c,s in bounds:
            if np.all(abs(centre-c)<size+s+7):
                raise ValueError(f'{what} needs 7 m between buildings')
        bounds.append((centre,size))
    if 'drive_to' in p:
        target=_id(p['drive_to'],f'{name} drive_to')
        if not any(part['id']==target for part in p['buildings']):
            raise ValueError(f'{name} drive_to needs a local building ID, cannot find {target}')


def _outline(s, limit):
    name = s['id']
    _keys(s,{'id','points','seed','frontages','lots','omit'},name)
    if type(s.get('seed',0)) is not int or not 0<=s.get('seed',0)<2**32:
        raise ValueError(f'{name} needs an unsigned 32-bit seed')
    points=s.get('points')
    if not isinstance(points,list) or not 3<=len(points)<=512:
        raise ValueError(f'{name} needs a 3–512 corner boundary')
    outline=np.array([_pair(p,limit/1000,name) for p in points])*1000
    _polygon(outline,name,'settlement')
    return outline


class Road:
    """One fitted profile shared by all frontages, including its real outer grading line."""
    def __init__(self,profile):
        self.name=profile['id']
        points=np.array(profile['points'])
        self.xy=points[:,:2]*1000
        self.h=points[:,3]
        self.style=profile
        self.reach=profile['width_m']/2+profile['shoulder_m']+profile['blend_m']
        self.delta=np.diff(self.xy,axis=0)
        self.length=np.linalg.norm(self.delta,axis=1)
        self.stations=np.r_[0.,np.cumsum(self.length)]

    def station(self,distance):
        i=max(0,min(len(self.length)-1,int(np.searchsorted(self.stations,distance))-1))
        along=self.delta[i]/self.length[i]
        return self.xy[i]+(distance-self.stations[i])*along,along

    def project(self,point):
        t=np.clip(np.einsum('ij,ij->i',point-self.xy[:-1],self.delta)/self.length**2,0,1)
        pts=self.xy[:-1]+t[:,None]*self.delta
        i=np.argmin(np.sum((pts-point)**2,axis=1))
        return pts[i],self.h[i]+t[i]*(self.h[i+1]-self.h[i])


def _road(ref,roads,where):
    if not isinstance(ref,str) or ref not in roads:
        raise ValueError(f'{where} needs a fitted road, cannot find {ref}')
    return roads[ref]


def _candidates(s,properties,roads,limit):
    # A stable slot ID survives rejected neighbours. A saved override is tried
    # first, so a procedural suggestion never silently moves a locked plot.
    name=s['id']
    omit=s.get('omit',[])
    if not isinstance(omit,list) or len(omit)>16384:
        raise ValueError(f'{name} needs a list of omitted plot IDs')
    reserved={_id(v,name) for v in omit}
    if len(omit)!=len(reserved):
        raise ValueError(f'{name} duplicate omitted lot')
    for key,lot in _rows(s.get('lots',[]),name,16384):
        _keys(lot,{'id','point','turn','road','preset'},key)
        if key in reserved:
            raise ValueError(f'{name}.{key} is both locked and omitted')
        reserved.add(key)
        preset=_id(lot.get('preset'),key)
        if preset not in properties:
            raise ValueError(f'{key} unknown property {preset}')
        yield key,preset,_pair(lot.get('point'),limit/1000,key)*1000,_turn(lot.get('turn',0),key),_road(lot.get('road'),roads,key),True

    for row,f in _rows(s.get('frontages',[]),name):
        _keys(f,{'id','road','start_m','end_m','spacing_m','side','choices'},row)
        road=_road(f.get('road'),roads,row)
        if f.get('side') not in ('left','right') or len(row)>24:
            raise ValueError(f'{row} needs a side and an ID up to 24 characters')
        choices=f.get('choices')
        if not isinstance(choices,list) or not 1<=len(choices)<=64:
            raise ValueError(f'{row} needs 1–64 property choices')
        for preset in choices:
            if _id(preset,row) not in properties:
                raise ValueError(f'{row} unknown property {preset}')
        _number(f.get('spacing_m'),10,500,row+' spacing_m')
        _number(f.get('start_m'),0,road.stations[-1]+.001,row+' start_m')
        _number(f.get('end_m'),f['start_m'],road.stations[-1]+.001,row+' end_m')
        n=1+int((f['end_m']-f['start_m']+.000001)/f['spacing_m'])
        if n>16384:
            raise ValueError(f'{row} exceeds 16384 candidate plots')
        for i in range(n):
            key=f'{row}_{i}'
            if key in reserved:
                continue
            seed=f"{s.get('seed',0)}/{name}/{key}".encode('ascii')
            value=int.from_bytes(hashlib.blake2s(seed,digest_size=4).digest(),'little')
            preset=choices[value%len(choices)]
            p=properties[preset]
            centre,along=road.station(f['start_m']+i*f['spacing_m'])
            normal=_rotate(along,1 if f['side']=='right' else 3)
            turn=int(np.argmax([normal[1],-normal[0],-normal[1],normal[0]]))
            size=abs(_rotate([p['width_m'],p['depth_m']],turn))
            reach=road.reach+p.get('setback_m',3)+abs(normal)@size/2
            yield key,preset,np.round(centre+normal*reach,3),turn,road,False


def _crosses(a,b,c,half):
    # Separating axes for a road segment and an axis-aligned plot.
    offset=(a+b)*.5-c
    delta=(b-a)*.5
    cross=abs(offset[...,0]*delta[...,1]-offset[...,1]*delta[...,0])
    return (np.abs(offset)<=half+abs(delta)).all(axis=-1) & (cross<=np.sum(abs(delta[...,::-1])*half,axis=-1))


def _boundary(outline,c,half):
    # A concave edge can enter a plot even if every corner is inside.
    return (_distance(*c,outline,True)<0 and
            not np.any(_crosses(outline,np.roll(outline,-1,axis=0),c,half)))


class Rejected(ValueError):
    """Omit an unsuitable suggested plot, but never silently drop an authored one."""


def _cells(lo,hi):
    x,z=np.floor(lo/128).astype(int)
    u,v=np.floor(hi/128).astype(int)
    for i in range(x,u+1):
        for j in range(z,v+1):
            yield i,j


class Survey:
    def __init__(self,design,bed,water,profiles,sites):
        from scipy.spatial import cKDTree
        self.bed,self.water=bed,water
        self.step=design['step']
        self.limit=design['half_extent']*2
        self.roads={k:Road(v) for k,v in profiles.items()}
        self.reserved=[]
        self.strips=[]
        self.approaches=[]
        self.design=design
        self.drives={}
        for field in sites:
            for style,xy,closed in _sites(design,field):
                pad=style.get('blend_m',0)+style.get('width_m',0)/2+style.get('shoulder_m',0)
                if style is field['runway']:
                    self.strips.append((xy[0],xy[1],max(pad,style['clearance_m'])))
                    if style['approach_m']:
                        direction=xy[1]-xy[0]
                        extension=direction*(style['approach_m']/np.linalg.norm(direction))
                        self.approaches.append((field,_sample(bed,xy.mean(axis=0),self.step)[0],
                                                xy[0]-extension,xy[1]+extension,max(pad,style['clearance_m'])))
                    continue
                self.reserved.append((xy.min(axis=0)-pad,xy.max(axis=0)+pad))
            for box in field['buildings']:
                xy=_box(box)
                self.reserved.append((xy.min(axis=0),xy.max(axis=0)))
        self.occupied={}
        if self.roads:
            self.start=np.vstack([r.xy[:-1] for r in self.roads.values()])
            self.end=np.vstack([r.xy[1:] for r in self.roads.values()])
            self.margin=np.concatenate([np.full(len(r.delta),r.reach) for r in self.roads.values()])
            self.tree=cKDTree((self.start+self.end)*.5)
            self.radius=max(np.linalg.norm(self.start-self.end,axis=1)/2+self.margin)

    def check(self,outline,c,half):
        if not _boundary(outline,c,half):
            raise Rejected('outside settlement boundary')
        if any(np.all(c+half>=lo) and np.all(c-half<=hi) for lo,hi in self.reserved):
            raise Rejected('inside an airfield reservation')
        if any(_crosses(a,b,c,half+pad) for a,b,pad in self.strips):
            raise Rejected('inside runway clearance')
        cells = list(_cells(c-half,c+half))
        for key in cells:
            for centre,size,name in self.occupied.get(key,()):
                if np.all(abs(c-centre)<size+half+.5):
                    raise Rejected(f'conflicts with {name}')
        for key in cells:
            if any(_crosses(a,b,c,half+r) for a,b,r in self.drives.get(key,())):
                raise Rejected('blocks an existing driveway')
        ids=self.tree.query_ball_point(c,self.radius+np.linalg.norm(half))
        if ids:
            # Project the plot's half-width on each segment normal. Also
            # check the segment ends so a nearby bend cannot clip a corner.
            a,b=self.start[ids]-c,self.end[ids]-c
            reach=self.margin[ids]
            direction=b-a
            norm=np.linalg.norm(direction,axis=1)
            sep=abs(a[:,0]*b[:,1]-a[:,1]*b[:,0])
            crosses=sep<abs(direction[:,::-1])@half+reach*norm
            bounds=np.abs((a+b)*.5)<half+abs(direction)*.5+reach[:,None]
            if np.any(crosses & bounds.all(axis=1)):
                raise Rejected('road corridor enters property')
        lo=np.floor((c-half)/self.step).astype(int)
        hi=np.ceil((c+half)/self.step).astype(int)
        if np.any(self.water[lo[1]:hi[1]+1,lo[0]:hi[0]+1]>-200):
            raise Rejected('wet or submerged survey cells')

    def reserve(self,c,half,name):
        # Include both sides of the half-metre separation at cell borders.
        for key in _cells(c-half-.5,c+half+.5):
            self.occupied.setdefault(key,[]).append((c,half,name))

    def relief(self,c,half):
        # Extrema of each bilinear cell occur at corners of its clipped area.
        def axis(a,b):
            step=self.step
            return np.r_[a,np.arange(math.floor(a/step)+1,math.ceil(b/step))*step,b]
        x,z=(axis(a,b) for a,b in zip(c-half,c+half))
        points=np.stack(np.meshgrid(x,z),axis=-1)
        heights=_sample(self.bed,points,self.step)
        return float(np.ptp(heights)),round(float((heights.max()+heights.min())*.5),3)


def _place(survey,outline,data,slot):
    key,preset,c,turn,road,manual=slot
    p=data['properties'][preset]
    size=abs(_rotate([p['width_m'],p['depth_m']],turn))
    survey.check(outline,c,size/2)
    approaches=[(field,level) for field,level,a,b,pad in survey.approaches
                if _crosses(a,b,c,size/2+pad+.1)]

    def obstacle(at,half,top,label):
        corners=at+np.array([[-1,-1],[1,-1],[1,1],[-1,1]])*half
        for field,level in approaches:
            try:
                airfields.check_obstacle(field,survey.design,level,corners,top,label)
            except ValueError as error:
                raise Rejected(str(error)) from error

    buildings=[]
    for part in p['buildings']:
        b=data['buildings'][part['preset']]
        at=c+_rotate(part['offset'],turn)
        rotation=(turn+part.get('turn',0))%4
        width,depth=abs(_rotate([b['width_m'],b['depth_m']],rotation)).astype(float)
        relief,y=survey.relief(at,np.array([width,depth])/2)
        if not math.isfinite(y) or abs(y)>10000:
            raise Rejected('floor elevation outside supported range')
        # Reuse the runway's actual slope. A farm far below an approach
        # must remain eligible. Include the full native ridge above the eaves.
        roof=y+b['height_m']+min(2.4,.2*min(width,depth))
        if approaches:
            obstacle(at,[width/2,depth/2],roof,part['id'])
        if relief>p.get('max_relief_m',1):
            raise Rejected(f"{part['id']} foundation relief {relief:.2f} m exceeds limit")
        buildings.append(dict(id=part['id'],preset=part['preset'],point=(at/1000).round(8).tolist(),
                              width_m=width,depth_m=depth,turn=rotation,level_m=y,
                              relief_m=round(relief,3)))
    if approaches and p.get('fence_m',0):
        # Bound the same two-metre ground nodes that support the native panels.
        for a,b in _fences(c,turn,p):
            lo=np.floor((np.minimum(a,b)-.08)/2)*2
            hi=np.ceil((np.maximum(a,b)+.08)/2)*2
            x,z=(np.arange(start,end+1,2) for start,end in zip(lo,hi))
            nodes=np.stack(np.meshgrid(x,z),axis=-1)
            heights=_sample(survey.bed,nodes,survey.step)
            obstacle((a+b)/2,abs(a-b)/2+.08,heights.max()+p['fence_m'],'fence')
    return dict(id=key,preset=preset,point=(c/1000).round(8).tolist(),turn=turn,road=road.name,
                manual=manual,buildings=buildings)


def _approach(plot,prop,centre,end,front):
    # The whole plot has already cleared its neighbours, water, roads and
    # airfields. Keep the extension inside it and check the buildings here.
    key=prop['drive_to']
    home=next(b for b in plot['buildings'] if b['id']==key)
    face=_rotate([0.,-1.],home['turn'])
    half=np.array([home['width_m'],home['depth_m']])/2
    door=np.round(np.array(home['point'])*1000+face*half,3)
    width=prop.get('drive_m',3.5)
    # Meet the doorway head on. Give the last drive width the same
    # elevation as the floor, including when the building faces sideways.
    apron=np.round(door+face*width,3)
    reach=width*.5+.3
    if (end-apron)@front<=0 or np.any(abs(apron-centre)+reach>
                                      abs(_rotate([prop['width_m'],prop['depth_m']],plot['turn']))/2):
        raise Rejected(f'{key} driveway needs more space for the approach inside the plot')
    for b in plot['buildings']:
        at=np.array(b['point'])*1000
        size=np.array([b['width_m'],b['depth_m']])/2+reach
        if _crosses(end,apron,at,size) or (b is not home and _crosses(apron,door,at,size)):
            raise Rejected(f"{key} driveway blocked by {b['id']}")
    return apron,door,home['level_m']


def _drive(survey,plot,prop,road):
    # Connect the open front edge to the actual nearest road station. Keep
    # the entry through the fence centred, even when the road bends.
    centre=np.array(plot['point'])*1000
    front=_rotate([0.,-1.],plot['turn'])
    gate=centre+front*prop['depth_m']*.5
    entry,y0=road.project(gate)
    length=np.linalg.norm(entry-gate)
    if length<2 or length>100 or (entry-gate)@front<.60*length:
        raise Rejected('face the entrance towards a road within 100 m')
    radius=prop.get('drive_m',3.5)*.5
    for a,b,pad in survey.strips:
        if _crosses(a,b,(entry+gate)/2,abs(entry-gate)/2+radius+pad):
            raise Rejected('driveway enters runway corridor')
    for lo,hi in survey.reserved:
        if _crosses(entry,gate,(lo+hi)/2,(hi-lo)/2+radius):
            raise Rejected('driveway enters airfield')
    cells=list(_cells(np.minimum(entry,gate)-radius,np.maximum(entry,gate)+radius))
    for cell in cells:
        for c,size,key in survey.occupied.get(cell,()):
            if _crosses(entry,gate,c,size+radius):
                raise Rejected(f'driveway crosses {key}')
    # Preserve the fitted entrance whether or not the author connects a door.
    end=gate-front*min(2.,prop['depth_m']*.1)
    y1=round(float(_sample(survey.bed,[end],survey.step)[0]),3)
    entry=np.round(entry,3)
    y0=round(float(y0),3)
    if not all(math.isfinite(h) and abs(h)<=10000 for h in (y0,y1)):
        raise Rejected('driveway elevation outside supported range')
    drive=[entry,end]
    levels=[y0,y1]
    name='driveway'
    if 'drive_to' in prop:
        apron,door,floor=_approach(plot,prop,centre,end,front)
        # Preserve the loader's 128 m span limit even across a diagonal lot.
        leg=list(_segments((end,apron),120))
        drive.extend(leg[1:]+[door])
        levels.extend(np.linspace(y1,floor,len(leg))[1:].tolist()+[floor])
        name=f"{prop['drive_to']} driveway"
    grade=0
    for a,b,h,k in zip(drive,drive[1:],levels,levels[1:]):
        distance=float(np.linalg.norm(b-a))
        if distance<.04:
            raise Rejected(f'{name} needs more space at the gate')
        grade=max(grade,abs(k-h)/distance)
        if grade>prop.get('grade',.14):
            raise Rejected(f'{name} grade {grade:.1%} exceeds limit')
        t=np.linspace(0,1,2+int(distance/min(4,survey.step)))
        xy=a+(b-a)*t[:,None]
        index=np.rint(xy/survey.step).astype(int)
        if np.any(survey.water[index[:,1],index[:,0]]>-200):
            raise Rejected(f'{name} crosses water')
        if np.max(np.abs(_sample(survey.bed,xy,survey.step)-np.linspace(h,k,len(t))))>prop.get('max_relief_m',1):
            raise Rejected(f'{name} cut or fill exceeds limit')
    plot.update(drive=(np.array(drive)/1000).tolist(),heights=levels,grade=grade)
    for cell in cells:
        survey.drives.setdefault(cell,[]).append((entry,end,radius))


def _fences(centre,turn,prop):
    # One open front, a back and two sides. Use short pieces to stay within
    # the existing coverage radius and follow uneven ground.
    width=prop['width_m']*.5
    depth=prop['depth_m']*.5
    corners=[centre+_rotate(v,turn) for v in ((-width,-depth),(-width,depth),
                                             (width,depth),(width,-depth))]
    for a,b in zip(corners,corners[1:]):
        line=np.linspace(a,b,math.ceil(np.linalg.norm(b-a)/12)+1)
        yield from zip(line,line[1:])


def _layout(data,survey):
    results=[]
    candidates=[]
    # Check all locked lots, including those in later settlements, first.
    count=0
    for name,s in _rows(data['settlements'],'settlements'):
        outline=_outline(s,survey.limit)
        report=dict(id=name,plots=[],skipped=[])
        results.append(report)
        for slot in _candidates(s,data['properties'],survey.roads,survey.limit):
            count+=1
            if count>16384:
                raise ValueError('Too many candidate plots in the survey')
            candidates.append((report,outline,slot))
    for report,outline,slot in sorted(candidates,key=lambda row:not row[2][-1]):
        key,preset,c,turn,road,manual=slot
        full=report['id']+'.'+key
        p=data['properties'][preset]
        try:
            plot=_place(survey,outline,data,slot)
            _drive(survey,plot,p,road)
        except Rejected as error:
            if manual:
                raise ValueError(f'{full}: {error}') from error
            report['skipped'].append(dict(id=key,reason=str(error)))
            continue
        survey.reserve(c,abs(_rotate([p['width_m'],p['depth_m']],turn))/2,full)
        report['plots'].append(plot)
    return results


def write(target,folder,design,bed,water,profiles,sites,sections,spans,columns,corridors,fixtures=0):
    data=read(folder)
    if data is None:
        return []
    survey=Survey(design,bed,water,profiles,sites)
    for key,p in data['properties'].items():
        if 'surface' in p and p['surface'] not in columns:
            raise ValueError(f'{key} unknown driveway surface')
    reports=_layout(data,survey)
    origin=design['half_extent']
    styles={}

    def emit(kind,*values):
        nonlocal fixtures
        fixtures+=1
        if fixtures>16384:
            raise ValueError('Exceeds 16384 site fixtures across airfields and settlements')
        vals=' '.join(f'{v:.5f}' if isinstance(v,(float,np.floating)) else str(v) for v in values)
        target.write(f'{kind} {vals}\n'.encode('ascii'))

    # Emit each referenced finish once. Unused presets and colour-only
    # projects produce byte-identical surveys, including campaign revisions.
    used={}
    def finish(name):
        if not name:
            return 0
        if name not in used:
            f=data['finishes'][name]
            detail=1+_PHOTOS.index(f['detail']) if 'detail' in f else 0
            emit('site_finish',_PHOTOS.index(f['texture']),detail,f['repeat_m'],
                 f.get('tint',0xffffff),f.get('roughness',.8))
            used[name]=len(used)+1
        return used[name]

    for report in reports:
        for plot in report['plots']:
            prop=data['properties'][plot['preset']]
            surface=prop.get('surface',survey.roads[plot['road']].style['surface'])
            width=prop.get('drive_m',3.5)
            style=(width,surface)
            if style not in styles:
                if sections>=64:
                    raise ValueError('More than 64 route sections. Reuse driveway widths and surfaces.')
                styles[style]=sections
                sections+=1
                target.write(f'route_section {width} 0.3 0 3 0 0.6 {surface} {surface} {surface}\n'.encode('ascii'))
                target.write(b'route_margin 2 1 0 0 1\n')
            spans+=len(plot['drive'])-1
            if spans>150000:
                raise ValueError('More than 150000 spans across roads, airfields and drives')
            drive=np.array(plot['drive'])*1000-origin
            station=np.column_stack((drive,plot['heights']))
            for i in range(len(station)-1):
                values=' '.join(f'{v:.3f}' for v in station[i:i+2].flat)
                target.write(f'route_span {styles[style]} {values}\n'.encode('ascii'))
            if corridors is not None:
                corridors.extend((x,z,width/2+.3) for x,z in _segments(drive,12))
            centre=np.array(plot['point'])*1000-origin
            sizes=abs(_rotate([prop['width_m'],prop['depth_m']],plot['turn']))
            emit('site_yard',*centre,*sizes)
            for b in plot['buildings']:
                spec=data['buildings'][b['preset']]
                name=f"{report['id']}.{plot['id']}.{b['id']}"
                bindings=[finish(spec.get(role)) for role in _ROLES]
                emit('site_home',name,*(np.array(b['point'])*1000-origin),b['level_m'],
                     spec['width_m'],spec['depth_m'],spec['height_m'],spec.get('door_m',2),
                     spec.get('door_height_m',2.2),spec.get('wall_m',.22),b['turn'],
                     int(spec.get('windows',True)),spec.get('colour',9713221),spec.get('roof_colour',3553852),
                     *(bindings if any(bindings) else []))
            if prop.get('fence_m',0):
                for a,b in _fences(centre,plot['turn'],prop):
                    emit('site_fence',*a,*b,prop['fence_m'],prop.get('fence_colour',8217940))
    return reports
