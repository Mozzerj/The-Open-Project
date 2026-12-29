"""Print a World 2 survey sheet for Creator from the public build cache.
NumPy and SciPy derive shaded relief and contours. Pillow draws the sheet
without a GPU, tile service or edits to the source package.
"""
import argparse
from functools import lru_cache
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageColor, ImageDraw, ImageFont
from scipy import ndimage as nd

from build_world import source_keys

PAPER = '#f8f6ed'
INK = '#182f37'
BLUE = '#084a67'
RAMP = ('#92ad87', '#b2c59c', '#d5d6ae', '#e4d6ae', '#d6c6ad', '#c1b7a8',
        '#c4c2bc', '#dadbd7', '#f5f5ef')


def nice(v):
    unit = 10**math.floor(math.log10(v))
    return unit*min((1, 2, 5, 10), key=lambda x: abs(v/unit-x))


def settings(folder, extent, relief):
    path = folder/'atlas.json'
    cfg = json.loads(path.read_text(encoding='utf8')) if path.exists() else {'version': 1}
    if not isinstance(cfg, dict) or type(cfg.get('version')) is not int or cfg['version'] != 1:
        raise ValueError('Expected atlas.json version 1')
    cfg.setdefault('title', folder.resolve().name.replace('_',' ').title())
    cfg.setdefault('subtitle', 'Topographic survey')
    cfg.setdefault('interval_m', max(1, nice(relief/24)))
    cfg.setdefault('labels', [])
    interval = cfg['interval_m']
    if type(interval) not in (int, float) or not math.isfinite(interval) or interval < 1:
        raise ValueError('Expected contour interval_m of at least one metre')
    if not isinstance(cfg['labels'], list):
        raise ValueError('Expected an atlas labels list')
    for item in cfg['labels']:
        if (not isinstance(item, dict) or item.get('kind') not in ('peak','place','pass','valley','lake')
                or not isinstance(item.get('at'), list) or len(item['at']) != 2
                or not all(type(v) in (int,float) and 0 <= v <= extent/1000 for v in item['at'])):
            raise ValueError('Expected an atlas label kind and [x,z] in km inside the map')
    for value in [cfg['title'], cfg['subtitle']] + [i.get('name') for i in cfg['labels']]:
        if not isinstance(value, str) or not value.strip() or not value.isprintable() or len(value)>84:
            raise ValueError('Atlas names must be printable single lines of 1 to 84 characters')
    return cfg


def palette():
    stops = np.array([ImageColor.getrgb(c) for c in RAMP])
    return np.column_stack([np.interp(np.linspace(0,len(stops)-1,256),np.arange(len(stops)),ch)
                            for ch in stops.T]).astype('uint8')


def relief_image(bed, water, step, side, low, high, interval):
    # Survey rows point south. Light a shared normal from NW, N and W.
    # Compute the lighting once at survey resolution, then shade in strips.
    wet = water > -200
    surface = np.maximum(bed,water)
    south, east = np.gradient(surface,step)
    inv = 1/np.sqrt(1 + east*east + south*south)
    shade = np.zeros_like(bed, dtype='f')
    for azimuth, weight in ((315,.60), (25,.18), (265,.22)):
        angle = math.radians(azimuth)
        dot = .68 + .73*(south*math.cos(angle)-east*math.sin(angle))
        shade += weight*np.clip(dot*inv,0,1)
    shade = .58 + .62*shade
    shape = (side,side)
    shade = np.asarray(Image.fromarray(shade).resize(shape, Image.Resampling.BICUBIC))
    h = np.asarray(Image.fromarray(surface).resize(shape, Image.Resampling.BILINEAR))
    flooded = None
    if wet.any():
        flooded = np.asarray(Image.fromarray(wet.astype('uint8')*255).resize(shape,Image.Resampling.BILINEAR))>=128
        depth = np.asarray(Image.fromarray(np.maximum(water-bed,0)).resize(shape, Image.Resampling.BILINEAR))
    colours = palette()
    rgb = np.empty((side,side,3), 'u1')
    for first in range(0,side,128):
        end = min(side,first+128)
        rows = np.s_[first:end]
        # One-row halo avoids horizontal seams. Fade minor contours when
        # their spacing would drop below three screen pixels.
        pad = max(first-1,0)
        dz,dx = np.gradient(h[pad:end+1])
        grade = np.hypot(dz,dx)[first-pad:end-pad]
        line = np.zeros_like(grade)
        for period, width, strength in ((interval,.85,.22),(5*interval,1.5,.44)):
            level = np.rint(h[rows]/period)*period
            distance = np.abs(h[rows]-level)
            ink = np.clip(.5+width*side/3600-distance/np.maximum(.001,grade),0,1)
            ink *= np.clip(2-5*grade/period,0,1)*(grade>.001)*(level>low)*(level<high)
            np.maximum(line,ink*strength,out=line)
        index = np.clip((h[rows]-low)*255/max(1,high-low),0,255).astype('u1')
        values = colours[index] * shade[rows,:,None]
        values += (np.array([60,50,42],dtype='f')-values)*line[:,:,None]
        if flooded is not None and flooded[rows].any():
            tint = np.sqrt(depth[rows][flooded[rows]]).clip(0,5)/5
            values[flooded[rows]] = [159,219,216]-tint[:,None]*[82,61,31]
        rgb[rows] = np.clip(values,0,255)
    if flooded is not None:
        rgb[flooded & ~nd.binary_erosion(flooded,border_value=1)] = [43,119,138]
    return Image.fromarray(rgb)


def label_contours(page,bed,water,interval,box,occupied,style,pad,route_mask):
    """Place sparse index heights tangentially on the same survey contours.
    Keep local names, shorelines and crowded or steep spots clear.
    """
    left,top,side=box
    ratio=(side-1)/(len(bed)-1)
    period=interval*5
    # Work on a bounded grid of candidates, even at 2049 nodes.
    skip=max(1,(len(bed)-1)//256)
    h=bed[::skip,::skip]
    z,x=np.gradient(h,skip)
    grade=np.hypot(z,x)
    level=np.rint(h/period)*period
    offsets=h-level
    wet=water[::skip,::skip]>-200
    valid=((grade>.01)&(np.abs(offsets)<grade*skip*.6)&(period*ratio>grade*pad)
           & (level>bed.min()) & (level<bed.max()) & ~nd.maximum_filter(wet,7))
    i,j=np.nonzero(valid)
    if not len(i):
        return
    # Prefer balanced slopes, then spread callouts across the sheet.
    occupied=occupied.copy()
    rank=np.abs(grade[i,j]*pad/(period*ratio)-.4)
    for idx in np.argsort(rank):
        r,c=i[idx],j[idx]
        dz,dx=z[r,c],x[r,c]
        shift=offsets[r,c]/grade[r,c]**2
        u=round(left+ratio*(c*skip-shift*dx))
        v=round(top+ratio*(r*skip-shift*dz))
        if not (left+pad<u<left+side-pad and top+pad<v<top+side-pad):
            continue
        if route_mask is not None and route_mask.getpixel((u-left,v-top)):
            continue
        if any(a-pad<u<b+pad and g-pad<v<d+pad for a,g,b,d in occupied):
            continue
        occupied.append((u-4*pad,v-4*pad,u+4*pad,v+4*pad))
        angle=(math.degrees(math.atan2(dx,dz))+90)%180-90
        stamp=Image.new('RGBA',(2*pad,2*pad))
        ImageDraw.Draw(stamp).text((pad,pad),f'{level[r,c]:g}',font=style,anchor='mm',
                                    fill='#514936',stroke_width=max(1,pad//26),stroke_fill=PAPER)
        stamp=stamp.rotate(angle,Image.Resampling.BICUBIC)
        page.paste(stamp,(u-pad,v-pad),stamp)


def routes(path, extent, side):
    """Use the compiler's fitted centreline in metres, including detours."""
    found = False
    with path.open('rb') as stream:
        for row in stream:
            # World 2B may contain large binary detail pages after the routes.
            if row.startswith(b'route_'):
                found = True
            elif found:
                break
            if row.startswith(b'route_span '):
                fields = row.split()
                yield tuple(round((float(fields[i])/extent+.5)*(side-1)) for i in (2,3,5,6))


def sheet(folder, cache, size=2400):
    if not 960 <= size <= 4096:
        raise ValueError('Choose a sheet width between 960 and 4096 pixels')
    _,design,base,key = source_keys(folder)
    for stamp,expected in ((cache/'watershed'/'digest',base),(cache/'digest',key)):
        if not stamp.is_file() or stamp.read_text().strip()!=expected:
            raise ValueError('Missing or stale cache. Rebuild this map with build_world.py first.')
    extent, step = design['half_extent']*2, design['step']
    survey = cache/'watershed'
    bed,water = [np.load(survey/f,mmap_mode='r',allow_pickle=False) for f in ('Bed.npy','Water.npy')]
    if (water.shape != bed.shape or bed.shape != (extent//step+1,)*2
            or not np.isfinite(bed).all() or not np.isfinite(water).all()):
        raise ValueError('Use a matching build_world cache with finite survey grids')
    surface = np.maximum(bed,water)
    low,high = float(surface.min()),float(surface.max())
    del surface
    cfg = settings(folder,extent,high-low)
    interval = cfg['interval_m']
    def px(n):
        return max(1, round(size*n/2000))
    @lru_cache(maxsize=12)
    def font(n, style='regular'):
        names = {'regular':('DejaVuSans.ttf','arial.ttf'), 'bold':('DejaVuSans-Bold.ttf','arialbd.ttf'),
                 'italic':('DejaVuSerif-Italic.ttf','georgiai.ttf')}
        for name in names[style]:
            try:
                return ImageFont.truetype(name,px(n))
            except OSError:
                pass
        return ImageFont.load_default(size=px(n))

    left,top = px(98),px(240)
    side = size-2*left
    right,bottom = left+side-1,top+side-1
    page = Image.new('RGB',(size,bottom+px(232)),PAPER)
    panel = relief_image(bed,water,step,side,low,high,interval)
    track = list(routes(cache/'survey.map',extent,side)) if (folder/'routes.json').exists() else []
    route_mask = None
    if track:
        route_mask = Image.new('1',panel.size)
        block = ImageDraw.Draw(route_mask)
        for points in track:
            block.line(points,fill=1,width=px(72))
    pd = ImageDraw.Draw(panel)
    for width,colour in ((6,'#723f36'),(3,'#ffbc77')):
        for points in track:
            pd.line(points,fill=colour,width=px(width))
    page.paste(panel,(left,top))
    d = ImageDraw.Draw(page)
    tick,small = font(20),font(19,'bold')
    # Paper furniture is outside the mapped extent, even on tiny islands.
    if small.getlength(cfg['subtitle'].upper()) > side*.85:
        raise ValueError('Shorten the atlas subtitle to fit')
    d.text((left,px(33)),cfg['subtitle'].upper(),font=small,fill=BLUE)
    for n in (82,60,40,28):
        title=font(n,'bold')
        if title.getlength(cfg['title']) < side*.85:
            break
    else:
        raise ValueError('Shorten the atlas title to fit')
    d.text((left,px(153)),cfg['title'],font=title,fill=INK,anchor='ls')
    nx=right-px(29)
    d.text((nx,px(45)),'N',anchor='mm',font=font(24,'bold'),fill=INK)
    d.polygon([(nx,px(71)),(nx-px(25),px(158)),(nx,px(140)),(nx+px(25),px(158))],fill=INK)
    d.polygon([(nx,px(88)),(nx,px(138)),(nx+px(19),px(151))],fill=PAPER)
    if track and title.getlength(cfg['title'])<side*.68:
        lx=nx-px(368)
        d.line((lx,px(134),lx+px(75),px(134)),width=px(9),fill='#723f36')
        d.line((lx,px(134),lx+px(75),px(134)),width=px(5),fill='#ffbc77')
        d.text((lx+px(95),px(134)), 'TRACK / ROAD',anchor='lm',font=small,fill=INK)
    km=extent/1000
    unit=nice(km/8)
    d.rectangle((left,top,right,bottom),outline=INK,width=px(2))
    for i in range(1,math.ceil(km/unit)):
        delta = round(i*unit/km*(side-1))
        if delta>side-px(30):
            continue
        x,y=left+delta,top+delta
        for a,b in ((top,-1),(bottom,1)):
            d.line((x,a,x,a+px(10)*b),fill=INK,width=px(2))
            d.text((x,a+px(31)*b),f'{i*unit:g}',fill=INK,anchor='mm',font=tick)
        for a,b in ((left,-1),(right,1)):
            d.line((a,y,a+px(10)*b,y),fill=INK,width=px(2))
            d.text((a+px(43)*b,y),f'{i*unit:g}',fill=INK,anchor='mm',font=tick)
    d.text((left,top-px(31)),'km',font=small,fill=INK,anchor='lm')
    occupied=[]
    for item in cfg['labels']:
        X,Z=[v/km for v in item['at']]
        x,y=round(left+X*(side-1)),round(top+Z*(side-1))
        name,kind=item['name'],item['kind']
        natural=kind in ('lake','valley')
        style=font(34,'italic') if natural else font(27,'bold')
        colour=BLUE if kind=='lake' else INK
        if kind in ('peak','pass'):
            height=nd.map_coordinates(bed,[[Z*(len(bed)-1)],[X*(len(bed)-1)]],order=1)[0]
            name+=f'  {height:.0f} m'
        width=style.getlength(name)
        shifts=[(0,0)] if natural else []
        shifts.extend([(0,-px(33)),(0,px(34)),(width/2+px(22),0),(-width/2-px(22),0)])
        shifts.extend((sign*(width/2+px(22)),dy) for sign in (-1,1) for dy in (-px(33),px(34)))
        for dx,dy in shifts:
            tx,ty=x+dx,y+dy
            l,t,r,b=d.textbbox((tx,ty),name,anchor='mm',font=style,stroke_width=px(5))
            if left<l and r<right and top<t and b<bottom and not any(
                    x0<r and l<x1 and y0<b and t<y1 for x0,y0,x1,y1 in occupied):
                break
        else:
            raise ValueError(f'Cannot fit label {name}. Shorten or move it.')
        occupied.append((l,t,r,b))
        d.text((tx,ty),name,anchor='mm',font=style,fill=colour,stroke_width=px(3),stroke_fill=PAPER)
        if not natural:
            radius=px(10)
            if kind=='peak':
                d.polygon([(x,y-radius),(x+radius,y+radius),(x-radius,y+radius)],fill=INK,outline=PAPER,width=px(2))
            else:
                d.ellipse((x-radius,y-radius,x+radius,y+radius),fill=INK,outline=PAPER,width=px(3))

    label_contours(page,bed,water,interval,(left,top,side),occupied,font(19,'bold'),px(63),route_mask)

    # Draw a measured bar using the same transform as survey points.
    fy=bottom+px(88)
    d.text((left,fy),'ELEVATION  /  m',font=small,fill=INK,anchor='lm')
    ramp_w=px(565)
    band=Image.fromarray(palette()[None,:,:]).resize((ramp_w,px(22)))
    page.paste(band,(left,fy+px(31)))
    d.rectangle((left,fy+px(31),left+ramp_w,fy+px(53)),outline='#829592')
    for j in range(5):
        d.text((left+j*ramp_w/4,fy+px(79)),f'{low+j*(high-low)/4:.0f}',font=tick,fill=INK,anchor='mm')
    mid=left+px(710)
    d.text((mid,fy),f'CONTOURS  /  {interval:g} m',font=small,fill=INK,anchor='lm')
    d.text((mid,fy+px(42)),f'{km:g} km square  ·  {step:g} m survey',font=tick,fill=INK,anchor='lm')
    d.text((mid,fy+px(79)),'Grid in km from north-west',font=tick,fill=INK,anchor='lm')
    bar=nice(km/5)
    start=right-round(bar/km*(side-1))
    d.text((start,fy),'DISTANCE',font=small,fill=INK,anchor='lm')
    for j in range(4):
        x0,x1=(round(start+(right-start)*i/4) for i in (j,j+1))
        d.rectangle((x0,fy+px(31),x1,fy+px(53)),fill=PAPER if j%2 else INK,outline=INK)
    for j in range(3):
        d.text((start+(right-start)*j/2,fy+px(79)),f'{bar*j/2:g} km',font=tick,fill=INK,anchor='mm')
    return page


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('source','cache','output'):
        parser.add_argument(key,type=Path)
    parser.add_argument('--size',type=int,default=2400)
    args=parser.parse_args()
    if args.output.suffix.lower()!='.png' or any(
            path.resolve() in args.output.resolve().parents for path in (args.source,args.cache)):
        parser.error('Choose a PNG outside the source and cache directories')
    try:
        sheet(args.source,args.cache,args.size).save(args.output,'PNG')
    except (ValueError, OSError, KeyError) as error:
        parser.error(str(error))
