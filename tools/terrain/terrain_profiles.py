"""Terrain authoring review for public survey bakes and independent alpine windows.
NumPy measures slope and displacement on matched 32 m areas. SciPy separates
long ridges from local relief. Optional GDAL reprojects local comparison data
only. No external data is read by the game or added to any generated terrain.
"""
from pathlib import Path
import argparse
import csv
import hashlib
import sys

import numpy as np
from scipy.ndimage import gaussian_filter

# Independent WGS84 windows, degrees latitude then longitude. No optimisation
# or fitting against the synthetic terrain was used to select these locations.
CENTRES = [(45.8326,6.8652), (45.9764,7.6586), (46.5000,8.0440), (46.5367,7.9625),
           (45.9540,6.8350), (46.1010,7.7160), (46.5904,8.1179), (45.9400,7.2950)]
DIGESTS = {
    'N45_00_E006':'c33ccb8ac9641eaeefe65585f8ae715bba023ed350ceeea4d198712ddab44bce',
    'N45_00_E007':'638c155dd9a5f0b7ee818146def740093da33cee4606071b2bbf7ce3fa00ab95',
    'N46_00_E007':'426e3d1492d94e4f23d444843f852ff5be675da5c4c14e661b5642006864047d',
    'N46_00_E008':'47769664394ee1ff3b51f5c1b43a3441d7f7bce8d086d0ed2f3a892b895fae3e'
}
COLUMNS = ['relief_95_05_m','slope_median_deg','slope_p90_deg','steep_fraction_pct',
           'turn_128m_deg','crest_p95_m','hollow_p95_m']


def references(folder):
    """Read the AWS 2021 GLO-30 public DSM as metre-spaced UTM 32N areas."""
    try:
        from osgeo import gdal, osr
    except ImportError as exc:
        raise SystemExit('Install GDAL Python bindings for --source or omit that option') from exc
    gdal.UseExceptions()
    src, dest = osr.SpatialReference(), osr.SpatialReference()
    src.ImportFromEPSG(4326)
    src.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    dest.ImportFromEPSG(32632)
    tr = osr.CoordinateTransformation(src,dest)
    for tile, digest in DIGESTS.items():
        with (folder/(tile+'.tif')).open('rb') as file:
            check=hashlib.sha256()
            for chunk in iter(lambda: file.read(1024*1024),b''):
                check.update(chunk)
            if check.hexdigest()!=digest:
                raise ValueError('Expected the verified AWS 2021 release of '+tile)
    for lat,lon in CENTRES:
        x,y,_ = tr.TransformPoint(lon,lat)
        tile=f'N{int(lat):02}_00_E{int(lon):03}'
        file=folder/(tile+'.tif')
        grid=gdal.Warp('',str(file),format='MEM',dstSRS='EPSG:32632',
            outputBounds=(x-2048,y-2048,x+2048,y+2048),width=128,height=128,
            outputType=gdal.GDT_Float64,resampleAlg='average',dstNodata=np.nan,
            overviewLevel='NONE',errorThreshold=0.0)
        h=grid.ReadAsArray()
        if np.min(h)<=0 or np.max(h)>5000:
            raise ValueError(f'Outside alpine elevation range {file}')
        yield h


def windows(h,step):
    """Convert a survey to 4.096 km windows in row-major order.

    Area-average each cell from its four vertices, then combine into 32 m
    cells. Adjacent windows share boundary samples and no cell interiors.
    """
    if step not in (1,2,4,8,16,32):
        raise ValueError('Survey spacing must divide 32 metres')
    stride=32//step
    width=128*stride
    if h.ndim!=2 or any(n<width+1 or (n-1)%width for n in h.shape):
        raise ValueError('Survey extent must be a multiple of 4096 metres')
    for z in range(0,len(h)-1,width):
        for x in range(0,h.shape[1]-1,width):
            block=np.asarray(h[z:z+width+1,x:x+width+1],dtype=float)
            cells=(block[:-1,:-1]+block[:-1,1:]+block[1:,:-1]+block[1:,1:])*.25
            yield cells.reshape(128,stride,128,stride).mean(axis=(1,3))


def metrics(h):
    """Height, face orientation, and coarse positive/negative local relief."""
    if h.shape != (128,128) or not np.isfinite(h).all():
        raise ValueError('Expected a finite 128 by 128 grid')
    z,x=np.gradient(h,32.)
    slope=np.degrees(np.arctan(np.hypot(x,z)))
    n=np.stack((-x,-z,np.ones_like(h)),axis=2)
    n/=np.linalg.norm(n,axis=2,keepdims=True)
    angles=[]
    for axis in [0,1]:
        a=n.swapaxes(axis,0)[1:-1,1:-1]
        s=slope.swapaxes(axis,0)[1:-1,1:-1]
        use=(s[4:]>25)&(s[:-4]>25)
        dot=(a[4:]*a[:-4]).sum(axis=2)
        angles.append(np.degrees(np.arccos(np.clip(dot[use],-1,1))))
    angles=np.concatenate(angles)
    s=slope[1:-1,1:-1]
    # The interior excludes two standard deviations at each edge.
    r=(h-gaussian_filter(h,sigma=8))[16:-16,16:-16]
    return np.array([np.percentile(h,95)-np.percentile(h,5),np.median(s),np.percentile(s,90),
        100*np.mean(s>45),np.median(angles) if angles.size else np.nan,np.percentile(r,95),
        np.percentile(-r,95)])


def report(writer,group,grids,quadrants=False):
    values=[]
    for i,h in enumerate(grids):
        v=metrics(h)
        values.append(v)
        sample=('00','01','10','11')[i] if quadrants else i+1
        writer.writerow([group,sample,*np.round(v,3)])
    if len(values)>1:
        writer.writerow([group,'median',*np.round(np.median(values,axis=0),3)])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',type=Path,help='Optional reference GeoTIFF directory')
    p.add_argument('--step',type=int,default=8,help='Survey vertex spacing in metres')
    p.add_argument('--quadrants',action='store_true',
                   help='Require one 8192 m square and label each window by row and column')
    p.add_argument('--label',default='study')
    p.add_argument('surveys',nargs='*',type=Path)
    args=p.parse_args()
    if not args.surveys and not args.source:
        p.error('Give survey Bed.npy files or --source')
    if args.quadrants and len(args.surveys)!=1:
        p.error('--quadrants requires one survey')
    out=csv.writer(sys.stdout,lineterminator='\n')
    out.writerow(['group','sample',*COLUMNS])
    if args.source:
        report(out,'alpine',references(args.source))
    if args.surveys:
        if args.quadrants:
            h=np.load(args.surveys[0],mmap_mode='r')
            if h.ndim!=2 or any((n-1)*args.step!=8192 for n in h.shape):
                p.error('--quadrants requires an 8192 m square survey')
            report(out,args.label,windows(h,args.step),quadrants=True)
        else:
            grids=(window for path in args.surveys
                   for window in windows(np.load(path,mmap_mode='r'),args.step))
            report(out,args.label,grids)
