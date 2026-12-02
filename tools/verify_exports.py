"""Independent STL / STEP verification. Open CASCADE is a test-only dependency."""
import argparse
import json
from pathlib import Path
import struct
import sys

import numpy as np
import trimesh

parser = argparse.ArgumentParser()
parser.add_argument('source_glb', type=Path)
parser.add_argument('directory', type=Path)
parser.add_argument('--stem', default='model')
parser.add_argument('--size-mm', type=float, default=100)
parser.add_argument('--ocp-path', type=Path, default=Path('build/cad-verify'))
args = parser.parse_args()
sys.path.insert(0, str(args.ocp_path.resolve()))
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepBndLib import BRepBndLib
from OCP.Bnd import Bnd_Box
from OCP.BRepGProp import BRepGProp
from OCP.GProp import GProp_GProps
from OCP.STEPControl import STEPControl_Reader
from OCP.IFSelect import IFSelect_RetDone
from OCP.TopExp import TopExp_Explorer
from OCP.TopAbs import TopAbs_FACE, TopAbs_SOLID

source = trimesh.load(args.source_glb, force='mesh', process=False)
lo, hi = source.bounds
scale = args.size_mm / max(hi-lo)
points = source.vertices.copy()
points[:, 0] = (source.vertices[:, 0] - (lo[0]+hi[0])/2) * scale
points[:, 1] = -(source.vertices[:, 2] - (lo[2]+hi[2])/2) * scale
points[:, 2] = (source.vertices[:, 1] - lo[1]) * scale
expected = trimesh.Trimesh(vertices=points, faces=source.faces, process=False)
result = {'triangles': len(source.faces), 'longestSideMm': args.size_mm, 'bounds': expected.bounds.tolist()}

stl = args.directory / (args.stem + '.stl')
if stl.exists():
    data = stl.read_bytes()
    count = struct.unpack_from('<I', data, 80)[0]
    assert count == len(source.faces) and len(data) == 84 + 50 * count
    records = np.frombuffer(data, offset=84, count=count, dtype=np.dtype([('normal', '<f4', (3,)), ('points', '<f4', (3, 3)), ('attribute', '<u2')]))
    assert np.allclose(records['points'], expected.triangles, atol=2e-5)
    assert np.allclose(records['normal'], expected.face_normals, atol=1e-5)
    mesh = trimesh.load(stl, force='mesh')
    assert mesh.is_watertight and mesh.is_winding_consistent
    assert np.isclose(mesh.volume, expected.volume, rtol=1e-5)
    result['stl'] = {'coordinatesMatch': True, 'normalsMatch': True, 'closed': True, 'volumeMm3': mesh.volume}

step = args.directory / (args.stem + '.step')
if step.exists():
    reader = STEPControl_Reader()
    assert reader.ReadFile(str(step.resolve())) == IFSelect_RetDone
    assert reader.TransferRoots() > 0
    shape = reader.OneShape()
    assert not shape.IsNull() and BRepCheck_Analyzer(shape).IsValid()
    counts = {}
    for name, kind in (('faces', TopAbs_FACE), ('solids', TopAbs_SOLID)):
        explorer, count = TopExp_Explorer(shape, kind), 0
        while explorer.More():
            count += 1
            explorer.Next()
        counts[name] = count
    assert counts['faces'] == len(source.faces) and counts['solids'] >= 1
    box = Bnd_Box()
    BRepBndLib.AddOptimal_s(shape, box, False, False)
    assert np.allclose(np.array(box.Get()).reshape(2, 3), expected.bounds, atol=1e-5)
    properties = GProp_GProps()
    BRepGProp.VolumeProperties_s(shape, properties)
    assert np.isclose(properties.Mass(), expected.volume, rtol=1e-5)
    result['step'] = {**counts, 'validCadShape': True, 'boundsMatch': True, 'volumeMm3': properties.Mass()}
assert 'stl' in result or 'step' in result
(args.directory / 'export-verification.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print(json.dumps(result, indent=2))
