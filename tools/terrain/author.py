"""Bake a review survey for World 2 authors from a coast mask and metric controls.

NumPy and SciPy do offline terrain work, Pillow exchanges unsigned rasters.
The game consumes only grid.write's public map. No gameplay state is baked.
"""
import argparse
import heapq
import json
from pathlib import Path

import numpy as np
from PIL import Image
from scipy import ndimage as nd

import grid
import layers


def ease(t):
    t = np.clip(t, 0, 1)
    return t*t*(3-2*t)


def relief(d, x, y, noise):
    # Displace the broad divides before adding smaller-scale fracture detail.
    u = x + .32*noise(1.6) + .09*noise(.46)
    v = y + .36*noise(1.3) + .09*noise(.4)
    h = 26 + 10*noise(2) + 5*noise(.8)
    for px, py, top, width, length in d["peaks"]:
        a, b = u-px, v-py
        r = ((.82*a-.57*b)/width)**2 + ((.57*a+.82*b)/length)**2
        h = np.maximum(h, 24+(top-24)*np.exp(-.74*r))
    return h + (9*noise(.38) + 4*noise(.15) + 1.7*noise(.064) + .65*noise(.032)) * np.clip(h/78, .27, 1.3)


def erode(h, step, susceptibility=1, runoff=None):
    # A short rain event. Water and entrained sediment follow the steepest face.
    cells = np.arange(h.size, dtype=np.int32).reshape(h.shape)
    water = np.ones_like(h)
    load = np.zeros_like(h)
    for tick in range(16):
        slope = np.zeros_like(h)
        to = cells.copy()
        for axis in (0, 1):
            for sign in (-1, 1):
                grade = (h-np.roll(h, sign, axis))/step
                grade[[0, -1], :] = grade[:, [0, -1]] = 0
                np.copyto(to, np.roll(cells, sign, axis), where=grade > slope)
                np.maximum(grade, slope, out=slope)

        def move(amount):
            return np.bincount(to.ravel(), amount.ravel(), minlength=h.size).reshape(h.shape).astype('f')

        if tick < 12:
            cut = np.minimum(.23, .36*slope*np.sqrt(water)*susceptibility)
            if runoff is not None:
                np.maximum(runoff,water,out=runoff)
            h -= cut
            load = move(load+cut)
            water = 1 + .88*move(water)
        else:
            talus = .23*step*np.maximum(0, slope-.48)*np.minimum(1,susceptibility)
            h += move(talus)-talus
    # Settle the transported load over a small fan around the receiving cells.
    h += nd.gaussian_filter(load, 1.4)
    return h


def sample(line, spacing):
    path = np.array(line)
    return np.vstack([np.linspace(a, b, max(2, int(np.ceil(np.linalg.norm(b-a)/spacing))+1))
                      for a, b in zip(path, path[1:])])


def hydrograph(d, mask, km):
    water = np.full(mask.shape, np.nan, dtype='f')
    water[mask == 0] = 0
    for i, (_, level) in enumerate(d['lakes'], 2):
        water[mask == i] = level
    paths = []
    for r in d['rivers']:
        start, end = r['levels']
        p = np.rint(sample(r['path'], km/3)[:, ::-1]/km).astype(int)
        if end is None:
            parent = paths[r['joins']]
            node = parent[np.argmin(np.sum((parent-p[-1])**2, axis=1))]
            end = water[tuple(node)]
            p = np.vstack([p, np.rint(sample([p[-1], node], .4)).astype(int)])
        kinds = mask[tuple(p.T)]
        if kinds[0] != 1:
            p = p[np.where(kinds == kinds[0])[0][-1]:]
            assert water[tuple(p[0])] == start
        hits = np.flatnonzero((mask[tuple(p.T)] != 1) & (water[tuple(p.T)] == end))
        if len(hits):
            p = p[:hits[0]+1]
        # Remove short raster backtracks at shallow diagonal crossings.
        nodes = {}
        for point in map(tuple, p):
            if point in nodes:
                while next(reversed(nodes)) != point:
                    nodes.popitem()
            nodes[point] = None
        p = np.array(list(nodes))
        distance = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        levels = np.linspace(start, end, len(p))
        if 'profile' in r:
            levels = np.interp(distance*km, [0, *r['profile'][0], distance[-1]], [start, *r['profile'][1], end])
        assert np.all(np.diff(levels) <= 0) and len(p) > 1
        water[tuple(p.T)] = levels
        paths.append(p)
    return water, paths


def fill(surface, basin=None, runoff=None, edges=None):
    # Priority flood from the ocean. Each newly reached cell spills to a
    # previously visited neighbour, including across a flat floodplain.
    surface = np.pad(surface, 1)
    if basin is not None:
        labels = np.pad(basin, 1).ravel()
    seen = surface == 0
    rim = seen & nd.binary_dilation(~seen, np.ones((3, 3)))
    if runoff is not None:
        rim = np.zeros_like(seen)
        rim[1:-1,1:-1] = True
        rim[2:-2,2:-2] = False
        seen |= rim
    h = surface.copy().ravel()
    n = len(surface)
    queue = [(float(h[i]), int(i)) for i in np.flatnonzero(rim)]
    heapq.heapify(queue)
    seen = seen.ravel()
    offsets = (-n-1, -n, -n+1, -1, 1, n-1, n, n+1)
    if runoff is not None:
        if edges is None:
            edges = []
        area = np.pad(runoff,1).ravel()
    while queue:
        z, i = heapq.heappop(queue)
        for off in offsets:
            j = i+off
            if not seen[j]:
                seen[j] = True
                if basin is not None and not labels[j]:
                    labels[j] = labels[i]
                if runoff is not None:
                    edges.append((j,i))
                h[j] = max(z, h[j])
                heapq.heappush(queue, (float(h[j]), j))
    if basin is not None:
        basin[:] = labels.reshape(surface.shape)[1:-1, 1:-1]
    if runoff is not None:
        for j,i in reversed(edges):
            area[i] += area[j]
        runoff[:] = area.reshape(surface.shape)[1:-1,1:-1]
    return h.reshape(surface.shape)[1:-1, 1:-1]


def grade_runways(d, h, x, y, dist=None):
    """Cut and fill the platform after erosion. Coastal maps retain protected water edges."""
    for name, u, v, length, degrees in d['airports']:
        if (not isinstance(name,str) or not name or not all(type(a) in (float,int)
                and np.isfinite(a) for a in (u,v,length,degrees)) or length<=0):
            raise ValueError('Runway needs a name, a positive length and finite coordinates')
        angle = np.radians(degrees)
        s, c = np.sin(angle), np.cos(angle)
        half = d['half_extent']/1000
        if abs(u-half)+abs(c)*length/2>half or abs(v-half)+abs(s)*length/2>half:
            raise ValueError("Runway outside the survey at "+name)
        # Limit cut/fill work to the runway and its full transition margin.
        km = d['step']/1000
        def region(centre, direction):
            reach = abs(direction)*length/2+.34+1.5*km
            return slice(max(0,int((centre-reach)/km)),int((centre+reach)/km)+1)
        rows, cols = region(v,s),region(u,c)
        patch = h[rows,cols]
        dx, dy = x[rows,cols]-u,y[rows,cols]-v
        along = dx*c+dy*s
        cross = dy*c-dx*s
        radius = np.hypot(np.maximum(0, abs(along)-length/2-.04), np.maximum(0, abs(cross)-.05))
        if not np.any(radius==0):
            raise ValueError("Runway outside the survey at "+name)
        level = np.median(patch[radius == 0])
        if dist is None:
            # Keep neighbouring interpolation nodes level under the shoulders.
            radius = np.maximum(0, radius - 1.5*km)
            patch += (level-patch)*(1-ease(radius/.23))
        else:
            patch += (level-patch)*(1-ease(radius/.23))*ease(dist[rows,cols]/.07)


def check_runways(d, h, km, water=None):
    """Check the finished survey. Route clearance and loaded aircraft checks remain separate."""
    for name, u, v, length, degrees in d['airports']:
        axis = np.array([np.cos(np.radians(degrees)), np.sin(np.radians(degrees))])
        pts = sample([[u,v]-axis*length/2, [u,v]+axis*length/2], km/2)
        if np.any(pts < 0) or np.any(pts > (len(h)-1)*km):
            raise ValueError("Runway outside the survey at "+name)
        if water is not None:
            across = np.array([-axis[1], axis[0]])*.05
            sweep = pts[:,None,:]+np.linspace(-across,across,1+int(np.ceil(.2/km)))
            wet = nd.map_coordinates(water, np.moveaxis(sweep[..., ::-1],-1,0)/km, order=1)
            if np.any(wet > -200):
                raise ValueError("Flooded runway at "+name)
        z = nd.map_coordinates(h, pts[:, ::-1].T/km, order=1)
        if np.ptp(z) > .01:
            raise ValueError("Uneven runway at "+name)
        for sign in (-1, 1):
            t = np.arange(0, 2001, 8)
            approach = [u, v]+axis*sign*(length/2+t[:, None]/1000)
            ground = nd.map_coordinates(h, approach[:, ::-1].T/km, order=1)
            if np.any(ground > z[0]+t*np.tan(np.radians(3))+.01):
                raise ValueError("Obstructed approach at "+name)
        print(name, round(z[0], 2))


def bake(folder, out):
    d = json.loads((folder/'design.json').read_text(encoding='utf8'))
    if 'geology' in d:
        import geology
        return geology.bake(folder,out,d,fill)
    mask = np.asarray(Image.open(folder/'shore.png'))
    step = d['step']
    km = step/1000
    n = 1+2*d['half_extent']//step
    assert mask.shape == (n, n) and mask.max() == 1+len(d['lakes'])
    assert not mask[[0, -1]].any() and not mask[:, [0, -1]].any()
    rng = np.random.default_rng(d['seed'])
    y, x = np.indices(mask.shape, dtype='f')*km

    def noise(scale, a=x, b=y):
        size = int(n*km/scale)+5
        lattice = rng.standard_normal((size, size), dtype='f')
        return nd.map_coordinates(lattice, [a/scale, b/scale], mode='reflect', order=3)

    runoff = np.zeros_like(x)
    # Solve across the full watershed before the finer local operations.
    strength = layers.field(folder,d,mask.shape,'erosion',1)
    h = erode(relief(d, x, y, noise), step, strength, runoff)
    del strength
    h *= .87
    grain = .83*x-.56*y+.065*noise(.48)
    along = .56*x+.83*y
    h += (6*noise(.165, grain, along*.21)+2*noise(.06, grain, along*.28))*np.clip(h/65, .28, 1)
    coast = nd.distance_transform_edt(mask > 0).astype('f')*km
    shelf = nd.distance_transform_edt(mask == 0).astype('f')*km
    h = np.maximum(.3, h*(1-np.exp(-coast/.83)))
    seabed = -(1-np.exp(-shelf/2.8))*(72+8*noise(1.4)+3*noise(.38))
    water, paths = hydrograph(d, mask, km)
    dist, nearest = nd.distance_transform_edt(np.isnan(water), return_indices=True)
    bank = water[tuple(nearest)]
    dist = dist.astype('f')*km
    # Reserve valley floors before cutting the last cells of bank.
    # Avoid steps along divides between lakes at different levels.
    # Low-frequency uplift carries inland lake levels across their watersheds.
    # Keep the fine glacial grain over the lowlands as well as the divides.
    regional = nd.gaussian_filter(bank[::8, ::8], 7)
    broad = nd.map_coordinates(regional, [y/(8*km), x/(8*km)], order=3)
    local = nd.gaussian_filter(bank, 8)
    base = local + (broad-local)*ease(dist/1.05)
    plain = h + .86*base - .35*np.minimum(h, 54)
    plain += 4*noise(.31, grain, along*.48)*ease(coast/.5)
    h = bank+.45 + (plain-bank-.45)*(1-np.exp(-dist/.38))
    h += (plain-h)*ease(dist/.64)
    h = np.maximum(h, base + .4 + ease(dist/.45)*(3+noise(.25)))
    h += (nd.gaussian_filter(h, 7)-h)*ease(dist/.26)*.24
    # Broad saddles on the divide, without stamping road widths or surfaces.
    divides = np.ones(mask.shape, dtype=bool)
    for line in d['passes']:
        nodes = np.rint(sample(line, km/2)/km).astype(int)
        divides[tuple(nodes.T[::-1])] = False
    near = nd.distance_transform_edt(divides)*km
    saddle = nd.gaussian_filter(h, 19)
    saddle -= np.maximum(0, saddle-72)*.38
    h += (saddle-h)*(1-ease(near/.68))*ease(dist/.45)*.93
    # Shore-forming rock ribs follow the same glacial strike as the hills.
    # Taper into sheltered tidal flats before drainage and road fitting.
    if 'headlands' in d:
        r = d['headlands']
        width = r['width_m']/1000
        shield = np.clip(nd.uniform_filter((mask == 0).astype('f'), 39)*2, 0, 1)
        ribs = .63*noise(.23, grain, along*.32)+.37*noise(.059, grain, along*.47)
        lift = np.clip(ribs+r['bias'], 0, 1)*r['height_m']*shield*(1-ease(coast/width))
        h += lift*ease(dist/.038)
        h -= (1-shield)*.31*(1-ease(coast/.07))
    # Feather edits in land space before protecting channels and runways.
    h += layers.field(folder,d,mask.shape,'level',0)*ease(dist/.04)
    h = np.maximum(h, .12)
    h[mask == 0] = seabed[mask == 0]
    for i in range(2, mask.max()+1):
        lake = mask == i
        depth = nd.distance_transform_edt(lake)[lake]*step
        h[lake] = water[lake]-1.2-22*(1-np.exp(-depth/290))
    for p in paths:
        h[tuple(p.T)] = water[tuple(p.T)]-1.2

    grade_runways(d,h,x,y,dist)

    h = np.round(h, 2)
    water = np.round(water, 2)
    wet = np.isfinite(water)
    if nd.label(wet, np.ones((3, 3)))[1] != 1 or np.any(h[wet] >= water[wet]):
        raise ValueError("Disconnected water or exposed bed")
    surface = np.where(wet, water, h)
    # Labels identify the first mapped receiving water on each spill path.
    basin = mask.copy()
    basin[mask == 1] = 0
    for i, path in enumerate(paths, len(d['lakes'])+2):
        basin[tuple(path[1:-1].T)] = i
    drained = fill(surface, basin)
    if np.any(drained[wet] > surface[wet]):
        raise ValueError("Blocked drainage")
    print('Flood depth', (drained-surface).max(), 'water rise', (drained-surface)[wet].max())
    h[~wet] = drained[~wet]
    print("pond area", np.count_nonzero(drained-surface>1)*km**2)
    print('Range', h.min(), h.max(), 'dry km²', (~wet).sum()*km**2)
    for p in paths:
        assert np.all(np.diff(water[tuple(p.T)]) <= 0)
    check_runways(d,h,km)
    for kind in ('roads', 'local', 'tracks'):
        crossings = []
        maximum = 0
        for line in d[kind]:
            pts = sample(line, .004)
            nodes = tuple(np.rint(pts[:, ::-1].T/km).astype(int))
            if np.any(mask[nodes] != 1):
                raise ValueError("Route crosses a lake or sea")
            for j in np.flatnonzero(np.diff(wet[nodes].astype(int)) == 1):
                if not crossings or np.linalg.norm(pts[j]-crossings[-1]) > .09:
                    crossings.append(pts[j])
            z = nd.map_coordinates(np.where(wet, water, h), pts[:, ::-1].T/km, order=1)
            distance = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
            along = np.arange(0, distance[-1], .004)
            profile = np.interp(along, distance, z)
            if len(profile) > 25:
                maximum = max(maximum, np.max(abs(profile[25:]-profile[:-25])))
        print(kind, len(crossings), 'crossings, peak grade over 100 m', round(maximum, 2), '%')
    out.mkdir(parents=True, exist_ok=True)
    Image.fromarray(np.rint(255*np.clip(np.log1p(runoff)/5,0,1)).astype('uint8')).save(out/'Runoff.png')
    Image.fromarray(basin).save(out/'Receivers.png')
    grid.write(out/'survey.map', h, d['half_extent'], d['focus'], 'plain')
    # Preserve the old centimetre rounding, including dry water samples.
    for key, values in [('Bed', h), ('Water', water)]:
        codes = np.where(np.isfinite(values), np.rint((values+200)*100), 0)
        np.save(out/(key+'.npy'), codes.astype('f')/100-200, allow_pickle=False)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('design', type=Path)
    cli.add_argument('out', type=Path)
    args = cli.parse_args()
    bake(args.design, args.out)
