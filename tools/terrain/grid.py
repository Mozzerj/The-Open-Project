"""Offline survey interchange for authors and terrain tools.

NumPy holds north-first metric samples. Optional GDAL reads a projected DEM.
Output uses the existing World 2 loader, with no runtime dependencies.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile
import numpy as np


def write(path, grid, half, focus=(0, 0), sector="plain"):
    n = len(grid)
    if not 2 <= n <= 2049 or grid.shape != (n, n) or not np.isfinite(grid).all() or abs(grid).max() > np.finfo(np.float32).max**0.5 / 4:
        raise ValueError("Expected a finite square elevation grid in metres")
    if half < 1024 or half > 131072 or half & (half-1):
        raise ValueError("Invalid half extent")
    if any(abs(a) > half-512 or a % 256 for a in focus) or sector not in ("plain", "forestry"):
        raise ValueError("Invalid focus or sector")
    with open(path, 'w', encoding='ascii', newline='\n') as out:
        out.write(f"World 2\nhalf_extent {half}\nsector {sector}\nfocus {focus[0]} {focus[1]}\nheight_grid {n}\n")
        np.savetxt(out, grid, fmt="%.2f")


def import_dem(path, crs, centre, half, n):
    if n < 2 or n > 2049:
        raise ValueError("Unsupported sample count")
    # GDAL's extent describes outer edges. World 2 stores the two end nodes.
    x, y = centre
    r = half + half/(n-1)
    with tempfile.TemporaryDirectory() as folder:
        dst = Path(folder)/'block.bin'
        subprocess.run(['gdalwarp', '-q', '-of', 'ENVI', '-ot', 'Float32',
                        '-t_srs', crs, '-te', *map(str, (x-r, y-r, x+r, y+r)),
                        '-ts', str(n), str(n), '-r', 'bilinear', '-dstnodata', 'nan',
                        str(Path(path).resolve()), str(dst)], check=True)
        data = np.fromfile(dst, np.float32)
        if data.size != n*n or not np.isfinite(data).all():
            raise ValueError("Need one elevation band covering the entire window")
        return data.reshape(n, n)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("dem")
    p.add_argument("output")
    p.add_argument("--crs", required=True, help="Projected metric CRS, e.g. EPSG:3067")
    p.add_argument("--centre", type=float, nargs=2, required=True, metavar=("E", "N"))
    p.add_argument("--half", type=int, default=16384)
    p.add_argument("--samples", type=int, default=2049)
    a = p.parse_args()
    write(a.output, import_dem(a.dem, a.crs, a.centre, a.half, a.samples), a.half)
