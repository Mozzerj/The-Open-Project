"""World 2 compiler bounds for the existing 16x16 triangle grid.
Measure full survey ridges and sparse refinement against the actual A-C
diagonal. Work in strips so peak authoring memory stays independent of area.
"""
import numpy as np
from scipy import ndimage as nd


def measure(h,stride):
    # Each row of the result holds all pages at this scale in the strip.
    width=stride*16
    coarse=h[::stride,::stride]
    a,b,c,d=coarse[:-1,:-1],coarse[:-1,1:],coarse[1:,1:],coarse[1:,:-1]
    lo=np.minimum(np.minimum(a,b),np.minimum(c,d))
    hi=np.maximum(np.maximum(a,b),np.maximum(c,d))
    err=np.zeros_like(a,dtype=np.float32)
    for j in range(stride+1):
        for i in range(stride+1):
            u,v=i/stride,j/stride
            fine=h[j::stride,i::stride][:len(a),:a.shape[1]]
            diff=abs(fine-(a*(1-max(u,v))+b*max(0,u-v)+c*min(u,v)+d*max(0,v-u)))
            np.maximum(err,diff,out=err)
            np.minimum(lo,fine,out=lo)
            np.maximum(hi,fine,out=hi)
    def pages(field,reduce):
        return reduce(field.reshape((len(h)-1)//width,16,(h.shape[1]-1)//width,16),axis=(1,3))
    return pages(err,np.max),pages(lo,np.min),pages(hi,np.max)


def write(record,bed,tiles,quantum,start,stop,local):
    # Reconstruct 2 m terrain one 256 m strip at a time, including the
    # shared outer samples. Sparse 4 m deltas use the runtime diagonal.
    size=(len(bed)-1)*8
    survey=bed.copy()
    for base in range(0,size,128):
        z,x=np.ogrid[base:base+129,:size+1]
        h=nd.map_coordinates(bed,np.broadcast_arrays(z/8,x/8),order=1)
        delta=np.zeros_like(h)
        for j in range(9):
            for i in range(size//16):
                a=tiles.get((i,base//16+j))
                if a is None: continue
                pitch=16//len(a)
                v=delta[16*j:16*j+16:pitch,16*i:16*i+16:pitch]
                v[:]=(a[:len(v)].astype('f')-128)*quantum
        for j in range(8):
            for i in range(size//16):
                a=tiles.get((i,base//16+j))
                if a is None or len(a)!=8: continue
                d=delta[16*j:16*j+17,16*i:16*i+17]
                d[1::2,1::2]=.5*(d[:-1:2,:-1:2]+d[2::2,2::2])
                d[1::2,:-1:2]=.5*(d[:-1:2,:-1:2]+d[2::2,:-1:2])
                d[:-1:2,1::2]=.5*(d[:-1:2,:-1:2]+d[:-1:2,2::2])
        left,top=start//2
        if top<=base<=stop[1]//2:
            part=local[base-top:base-top+129]
            delta[:len(part),left:left+part.shape[1]]=part
        elif base+128==top:
            delta[-1,left:left+local.shape[1]]=local[0]
        h+=delta
        survey[base//8:base//8+17]=h[::8,::8]
        for w in (64,128,256):
            error,lo,hi=measure(h,w//32)
            for j,i in zip(*np.nonzero(error>.01)):
                x,z=int(i)*w,base*2+int(j)*w
                if start[0]<=x<stop[0] and start[1]<=z<stop[1]: continue
                record('bed_lod',x,z,w,round(float(error[j,i])+.005,2),
                       int(np.floor(lo[j,i]))-1,int(np.ceil(hi[j,i]))+1)
    for w in (512,1024,2048,4096):
        if w>size*2: break
        error,lo,hi=measure(survey,w//256)
        for j,i in np.ndindex(error.shape):
            record('bed_lod',int(i)*w,int(j)*w,w,round(float(error[j,i])+.005,2),
                   int(np.floor(lo[j,i]))-1,int(np.ceil(hi[j,i]))+1)

def survey_levels(target, bed, spacing, local=None):
    """Store projected-error inputs for 16-cell pages on habitat surveys.

    Keep the survey lattice immutable. Road and local detail are sampled
    again when the runtime builds a page. Half-centimetre rounding on each
    side of the serialized heights can add 1 cm of residual.
    """
    extent = (len(bed)-1)*spacing
    if spacing not in (2, 4, 8, 16, 32, 64) or int(extent) & (int(extent)-1):
        raise ValueError('survey_lod needs a power-of-two extent and 2–64 m power-of-two pitch')
    # Merge overlapping levels once. Local detail can extend outside the
    # coarse survey's vertical range even when no coarse node samples it.
    local = local or {}
    for (x,z,w),(error,lo,hi) in local.items():
        if w < 32*spacing:
            target.write(f'bed_lod {x} {z} {w} {error} {lo} {hi}\n'.encode('ascii'))
    stride = 2
    while (width := int(16*stride*spacing)) <= min(4096, extent):
        errors, lows, highs = measure(bed, stride)
        for (x,z,w),(error,lo,hi) in local.items():
            if w > width: continue
            k = z//width,x//width
            errors[k] = max(errors[k], error)
            lows[k] = min(lows[k], lo+1)
            highs[k] = max(highs[k], hi-1)
        for z, x in np.ndindex(errors.shape):
            error = np.ceil(float(errors[z,x])*100+1)/100
            lo, hi = int(np.floor(lows[z,x]))-1, int(np.ceil(highs[z,x]))+1
            target.write(f'bed_lod {x*width} {z*width} {width} {error} {lo} {hi}\n'.encode('ascii'))
        stride *= 2
