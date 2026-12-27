"""Build a separate test mod for forest.cpp and compare_world.py.

Pack the same slopes offline from the published RGB photos. Equal pixels
check resource resolution, channel order and the two atlas loading paths.
"""
import json
from pathlib import Path
import sys


def pack(source):
    size = next(n for n in (128,256,512,1024) if len(source)==8*n*n*3)
    result = bytearray(source)
    for layer,mid in ((0,110),(5,72),(4,67)):
        def height(x,y):
            offset = 3*((layer*size+y%size)*size+x%size)
            r,g,b = source[offset:offset+3]
            return (r+2*g+b)//4
        for y in range(size):
            for x in range(size):
                values = (128+height(x-1,y)-height(x+1,y),
                          128+height(x,y-1)-height(x,y+1),
                          128+3*(height(x,y)-mid))
                result.extend(max(0,min(v,255)) for v in values)
    return result


def prepare(root, folder):
    package = json.loads((root/'Packages/bothnia/package.json').read_text())
    definitions = package['definitions']
    target = folder/'verification'
    target.mkdir(parents=True, exist_ok=False)
    (target/'relief.rgb').write_bytes(pack((root/'terrain.rgb').read_bytes()))
    mod = {
        'id':'verification','version':'1','requires':{'core':'1','bothnia':package['version']},
        'definitions':{
            'atlas':{'kind':'resource','path':'relief.rgb'},
            'woods':{'preset':'bothnia.woods','clutter_m':definitions['woods']['clutter_m']},
            'world':{'preset':'bothnia.world','forest':'verification.woods','terrain':'verification.atlas',
                     'wet_darkening':definitions['world']['wet_darkening']},
            'explore':{'preset':'bothnia.explore','world':'verification.world'}
        }
    }
    (target/'package.json').write_text(json.dumps(mod))


if __name__ == '__main__':
    prepare(Path(sys.argv[1]), Path(sys.argv[2]))
