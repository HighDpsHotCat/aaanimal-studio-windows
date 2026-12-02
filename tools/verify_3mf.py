"""Independent ZIP/XML, geometry/colour and official Lib3MF read validation.

Lib3MF is a developer-only dependency installed in build/3mf-verify.
"""
import json
from pathlib import Path
import struct
import sys
import zipfile
import xml.etree.ElementTree as ET
import numpy as np
import trimesh

directory = Path(sys.argv[1])
data = (directory / 'model.glb').read_bytes()
size = struct.unpack_from('<I', data, 12)[0]
doc = json.loads(data[20:20+size])
binary = 20+size+8
primitive = doc['meshes'][0]['primitives'][0]
def accessor(index, columns, dtype):
    a = doc['accessors'][index]; view = doc['bufferViews'][a['bufferView']]
    return np.frombuffer(data, dtype=dtype, count=a['count']*columns,
                         offset=binary+view.get('byteOffset', 0)+a.get('byteOffset', 0)).reshape(-1, columns)
points = accessor(primitive['attributes']['POSITION'], 3, '<f4').astype(float)
faces = accessor(primitive['indices'], 1, '<u4').reshape(-1, 3)
linear = accessor(primitive['attributes']['COLOR_0'], 4, '<f4')[:, :3]
srgb = np.where(linear <= .0031308, 12.92*linear, 1.055*linear**(1/2.4)-.055)
colors = np.rint(srgb*255).astype(np.uint8)
lo, hi = points.min(axis=0), points.max(axis=0)
points -= [(lo[0]+hi[0])/2, lo[1], (lo[2]+hi[2])/2]
points = points[:, [0, 2, 1]] * [1, -1, 1] * (100/max(hi-lo))
with zipfile.ZipFile(directory/'model.3mf') as package:
    assert package.testzip() is None
    assert set(package.namelist()) == {'[Content_Types].xml', '_rels/.rels', '3D/3dmodel.model'}
    root = ET.fromstring(package.read('3D/3dmodel.model'))
ns = {'c':'http://schemas.microsoft.com/3dmanufacturing/core/2015/02',
      'm':'http://schemas.microsoft.com/3dmanufacturing/material/2015/02'}
assert root.attrib['unit'] == 'millimeter'
obj = root.find('c:resources/c:object', ns)
vertices = np.array([[float(v.attrib[c]) for c in ('x','y','z')] for v in obj.findall('c:mesh/c:vertices/c:vertex', ns)])
triangles = obj.findall('c:mesh/c:triangles/c:triangle', ns)
indices = np.array([[int(t.attrib[c]) for c in ('v1','v2','v3')] for t in triangles])
properties = np.array([[int(t.attrib[c]) for c in ('p1','p2','p3')] for t in triangles])
palette = np.array([[int(v.attrib['color'][i:i+2], 16) for i in (1,3,5)] for v in root.findall('c:resources/m:colorgroup/m:color', ns)])
assert len(triangles) == len(faces)
assert np.allclose(vertices[indices], points[faces], atol=1e-6)
assert np.max(abs(palette[properties].astype(int)-colors[faces].astype(int))) <= 1
mesh = trimesh.Trimesh(vertices, indices, process=False)
assert mesh.is_watertight and mesh.is_winding_consistent and mesh.volume > 0
sys.path.insert(0, str(Path('build/3mf-verify').resolve()))
import lib3mf
wrapper = lib3mf.get_wrapper(); model = wrapper.CreateModel(); reader = model.QueryReader('3mf')
reader.ReadFromFile(str((directory/'model.3mf').resolve()))
assert reader.GetWarningCount() == 0
objects = model.GetMeshObjects(); count = 0
while objects.MoveNext():
    item = objects.GetCurrentMeshObject()
    assert item.IsValid() and item.IsManifoldAndOriented()
    assert item.GetTriangleCount() == len(faces)
    count += 1
assert count == 1
result = dict(triangles=len(faces), units='millimeter', longestSideMm=100,
              zipCRC=True, coordinatesMatch=True, cornerColorsMatch=True,
              closed=True, officialLib3MFWarnings=0, validMeshObjects=count)
(directory/'3mf-verification.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print(json.dumps(result, indent=2))
