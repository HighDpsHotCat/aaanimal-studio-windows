"""Geometry/colour boundary regressions, independent of GPU/model downloads."""
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import numpy as np
from PIL import Image
import trimesh
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from ai.volumetric import foreground, colour_surface, write_glb


class VolumetricTests(unittest.TestCase):
    def test_empty_foreground_rejected_and_dust_removed(self):
        with self.assertRaises(ValueError):
            foreground(Image.new('RGBA', (100, 100)))
        image = Image.new('RGBA', (100, 100))
        image.paste((200, 120, 60, 255), (20, 20, 80, 80))
        image.putpixel((0, 0), (0, 0, 0, 255))
        self.assertEqual(foreground(image).size, (60, 60))

    def test_front_markings_not_projected_onto_rear_and_shape_unchanged(self):
        mesh = trimesh.creation.icosphere(subdivisions=3)
        image = Image.new('RGBA', (128, 128), (80, 170, 70, 255))
        image.paste((240, 25, 25, 255), (55, 55, 73, 73))
        positions, faces = mesh.vertices.copy(), mesh.faces.copy()
        colour_surface(mesh, image)
        front, back = np.argmin(mesh.vertices[:, 2]), np.argmax(mesh.vertices[:, 2])
        colours = np.asarray(mesh.visual.vertex_colors, dtype=float)
        self.assertGreater(colours[front, 0]-colours[back, 0], 90)
        np.testing.assert_array_equal(mesh.vertices, positions)
        np.testing.assert_array_equal(mesh.faces, faces)

    def test_glb_uses_linear_float_colours_and_preserves_depth(self):
        mesh = trimesh.creation.box(extents=(2, 1, .8))
        mesh.visual.vertex_colors = np.tile([128, 64, 200, 255], (len(mesh.vertices), 1))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)/'test.glb'; write_glb(mesh, path)
            data = path.read_bytes()
            self.assertEqual(struct.unpack_from('<I', data, 8)[0], len(data))
            n = struct.unpack_from('<I', data, 12)[0]
            doc = json.loads(data[20:20+n])
            a = doc['accessors'][2]; view = doc['bufferViews'][a['bufferView']]
            rgba = np.frombuffer(data, '<f4', 4, 28+n+view['byteOffset'])
            np.testing.assert_allclose(rgba[:3], ((np.array([128,64,200])/255+.055)/1.055)**2.4, atol=1e-7)
            loaded = trimesh.load(path, force='mesh')
            np.testing.assert_allclose(loaded.extents, mesh.extents, atol=1e-6)
            self.assertTrue(loaded.is_watertight)


if __name__ == '__main__':
    unittest.main()
