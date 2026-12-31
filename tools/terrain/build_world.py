"""Creator source compiler used by package_game and independent map authors.
Cache hydrology separately so road, surface and forest edits reuse the costly
watershed solve. Only complete outputs replace cache entries.
"""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS.parent))
from build_package import read_package, stage_files


def survey_inputs(folder):
    """Share the public package view between cache checks and material bakes."""
    manifest = read_package(folder)
    definitions = manifest['definitions']
    name = definitions['survey']['path']
    if Path(name).name != name or not name.endswith('.map'):
        raise ValueError('Expected a local .map filename')
    labels = {key[8:].upper() for d in definitions.values() for key in d if key.startswith('habitat.')}
    return manifest, name, labels


def digest(files, extra):
    h = hashlib.sha256(json.dumps(extra, sort_keys=True).encode())
    for p in files:
        h.update(p.name.encode())
        h.update(hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()


def source_keys(folder):
    """Allow tools such as atlas to reject stale bakes without compiling.
    Cartographic annotations have no effect on terrain or the cache.
    """
    _, name, labels = survey_inputs(folder)
    data = folder/'layers.json'
    layers = json.loads(data.read_text(encoding='utf8')) if data.exists() else {'version':1,'features':[]}
    terrain = [f for f in layers['features'] if f['kind'] in ('level','erosion','rock','sculpt','protect')]
    design = json.loads((folder/'design.json').read_text(encoding='utf8'))
    inland = 'geology' in design
    source = [folder/'design.json',TOOLS/'geology.py' if inland else folder/'shore.png',TOOLS/'author.py',TOOLS/'grid.py',TOOLS/'layers.py']
    if inland and 'ridges' in design['geology']:
        source.append(TOOLS/'ridges.py')
    if inland and 'networks' in design['geology']:
        source.extend([TOOLS/'networks.py',TOOLS/'strata.py'])
    erosion = folder/'erosion.json'
    if erosion.exists():
        if not inland:
            raise ValueError('Historical erosion requires a geological survey')
        source.extend([erosion,TOOLS/'erosion.py'])
    base = digest(source, [layers['version'],terrain])
    files = [folder/'ground.json',TOOLS/'materials.py',TOOLS/'roads.py',TOOLS/'terrain_error.py',TOOLS/'build_world.py']
    files.extend(p for p in (folder/'routes.json',folder/'habitats.json',data) if p.exists())
    if (folder/'airfields.json').exists() or (folder/'settlements.json').exists():
        files.append(TOOLS/'airfields.py')
    if (folder/'airfields.json').exists():
        files.append(folder/'airfields.json')
    if (folder/'settlements.json').exists():
        files.extend([folder/'settlements.json',TOOLS/'settlements.py'])
    if (folder/'formations.json').exists():
        files.extend([folder/'formations.json',TOOLS/'formations.py'])
    if (folder/'cliff.json').exists() and not (folder/'strata.json').exists():
        raise ValueError('Cliff requires strata.json')
    if (folder/'strata.json').exists():
        files.append(TOOLS/'formations.py')
        import strata
        files.extend(strata.inputs(folder))
        files.extend([TOOLS/'mountains.py',TOOLS/'relief.py'])
        if (folder/"cliff.json").exists():
            files.extend([folder/"cliff.json",Path(__file__).with_name("cliff.py")])
    # Painted labels and snow retention must still validate on a cache hit.
    # Density, scripts and other live settings never affect the watershed.
    key = digest(files,[name,base,sorted(labels) if (folder/'habitats.json').is_file() else []])
    return name,design,base,key


def compile_world(folder, out, cache, env=None):
    if len({path.resolve() for path in (folder,out,cache)}) != 3:
        raise ValueError('Use separate source, output and cache directories')
    name,design,base,key = source_keys(folder)
    cache.mkdir(parents=True, exist_ok=True)
    stamp = cache/'digest'
    result = cache/'survey.map'
    profiles = cache/'profiles'
    if not (result.exists() and profiles.exists() and stamp.exists() and stamp.read_text()==key):
        print('Baking terrain',folder.name,flush=True)
        with tempfile.TemporaryDirectory(dir=cache) as path:
            scratch = Path(path)
            bed = cache/'watershed'
            required = ['Bed.npy','Water.npy','Runoff.png','survey.map']
            if 'geology' in design:
                required.extend(['Rock.npy','flow.npz','relief.jpg'])
            if (folder/'erosion.json').exists():
                required.append('Loose.npy')
            if not (all((bed/file).exists() for file in required+['digest']) and (bed/'digest').read_text()==base):
                tmp = scratch/'survey'
                subprocess.run([sys.executable,TOOLS/'author.py',folder,tmp],env=env,check=True)
                (tmp/'digest').write_text(base)
                bed.mkdir(exist_ok=True)
                (bed/'digest').unlink(missing_ok=True)
                for file in required+['digest']:
                    (tmp/file).replace(bed/file)
            else:
                print('Reusing watershed',folder.name)
            subprocess.run([sys.executable,TOOLS/'materials.py',folder,bed,scratch/'out'],env=env,check=True)
            stamp.unlink(missing_ok=True)
            (scratch/'out'/name).replace(result)
            (scratch/'out'/'profiles').replace(profiles)
            stamp.write_text(key)
    else:
        print('Reusing terrain',folder.name)
    # Stage scripts and other declared resources even when terrain is cached.
    stage_files(folder, out, generated=[name])
    shutil.copyfile(result,out/name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('source','out','cache'):
        parser.add_argument(name,type=Path)
    args = parser.parse_args()
    compile_world(args.source,args.out,args.cache)
