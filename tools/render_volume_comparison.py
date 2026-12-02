"""Blender QA: actual GLBs, identical views/light, unit longest-side scale."""
from pathlib import Path
import sys
import bpy
from mathutils import Vector

before, after, output = map(Path, sys.argv[sys.argv.index('--')+1:][:3])
output.mkdir(parents=True, exist_ok=True)
for label, path in [('before', before), ('after', after)]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(path.resolve()))
    objects = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    points = [o.matrix_world @ Vector(p) for o in objects for p in o.bound_box]
    low = Vector(tuple(min(p[k] for p in points) for k in range(3)))
    high = Vector(tuple(max(p[k] for p in points) for k in range(3)))
    size = max(high-low)
    origin = Vector(((low.x+high.x)/2, (low.y+high.y)/2, low.z))
    for obj in objects:
        matrix = obj.matrix_world.copy()
        for vertex in obj.data.vertices:
            vertex.co = (matrix @ vertex.co-origin)/size
        obj.matrix_world.identity()
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'; scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 560; scene.render.resolution_y = 500
    scene.render.resolution_percentage = 100
    scene.world = bpy.data.worlds.new('Comparison world'); scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs['Color'].default_value = (.62,.65,.68,1)
    scene.world.node_tree.nodes['Background'].inputs['Strength'].default_value = .55
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0,0,-.008))
    ground = bpy.data.materials.new('Ground'); ground.diffuse_color = (.32,.35,.38,1)
    bpy.context.object.data.materials.append(ground)
    center = Vector((0,0,.40))
    for direction, energy, scale in [((-2,3,5),350,3),((3,-2,2),80,4)]:
        bpy.ops.object.light_add(type='AREA', location=Vector(direction))
        lamp = bpy.context.object; lamp.data.energy = energy; lamp.data.size = scale
        lamp.rotation_euler = (center-lamp.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add(); camera = bpy.context.object
    camera.data.type = 'ORTHO'; camera.data.ortho_scale = 1.22; scene.camera = camera
    scene.view_settings.view_transform = 'Standard'
    for view, direction in [('oblique',(1.5,3,.5)), ('side',(3,0,.2)), ('top',(0,.001,3))]:
        camera.location = center+Vector(direction)
        camera.rotation_euler = (center-camera.location).to_track_quat('-Z','Y').to_euler()
        scene.render.filepath = str((output/f'{label}-{view}.png').resolve())
        bpy.ops.render.render(write_still=True)
