# Makes scene.zip's scene, in Blender (owl-stl, scripts/blender.md), and zips it:
# blender -b --factory-startup -P make_scene.py -- <folder>, and then zip -r
# scene.zip of what is in the folder. A red box, a ball in pictures of its own,
# a pane of glass, a text (which the app can't read) and a camera.
import bpy, os, sys, math
out = sys.argv[sys.argv.index('--') + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
os.makedirs(out + '/textures', exist_ok=True)
def picture(name, kind, texel):
    image = bpy.data.images.new(name, 32, 32)
    image.pixels = [c for y in range(32) for x in range(32) for c in (*texel(x, y), 1)]
    image.filepath_raw = f'{out}/textures/{name}.{kind}'
    image.file_format = {'png': 'PNG', 'jpg': 'JPEG'}[kind]
    image.save()
    bpy.data.images.remove(image)
    return bpy.data.images.load(f'{out}/textures/{name}.{kind}')
def material(name, color):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    nodes = made.node_tree.nodes
    shader = next((n for n in nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if shader is None:
        shader = nodes.new('ShaderNodeBsdfPrincipled')
        made.node_tree.links.new(shader.outputs[0], nodes.new('ShaderNodeOutputMaterial').inputs[0])
    shader.inputs['Base Color'].default_value = (*color, 1)
    return made, shader
def wear(thing, made): thing.data.materials.append(made)
scene = bpy.context.scene
red, _ = material('red', (0.8, 0.02, 0.02))
bpy.ops.mesh.primitive_cube_add(size=2, location=(-2, 0, 1)); box = bpy.context.object; box.name = 'box'; wear(box, red)
checked, shader = material('checked', (1, 1, 1))
def read(image, socket, data):
    node = checked.node_tree.nodes.new('ShaderNodeTexImage'); node.image = image
    if data: image.colorspace_settings.name = 'Non-Color'
    checked.node_tree.links.new(node.outputs[0], shader.inputs[socket])
read(picture('checks', 'png', lambda x, y: (0.9, 0.9, 0.1) if (x // 8 + y // 8) % 2 else (0.05, 0.2, 0.8)), 'Base Color', False)
read(picture('rough', 'jpg', lambda x, y: (x / 31,) * 3), 'Roughness', True)
bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=1, location=(2, 0, 1)); ball = bpy.context.object; ball.name = 'ball'
bpy.ops.object.shade_smooth(); wear(ball, checked)
glass, shader = material('glass', (0.2, 0.8, 0.4)); shader.inputs['Transmission Weight'].default_value = 1
bpy.ops.mesh.primitive_plane_add(size=2, location=(0, -1.5, 1), rotation=(math.pi / 2, 0, 0)); pane = bpy.context.object; pane.name = 'pane'; wear(pane, glass)
bpy.ops.object.text_add(location=(0, 0, 3)); bpy.context.object.name = 'words'
camera = bpy.data.objects.new('camera', bpy.data.cameras.new('camera')); camera.location = (0, -8, 2); camera.rotation_euler = (math.pi / 2, 0, 0)
scene.collection.objects.link(camera); scene.camera = camera
bpy.ops.wm.save_as_mainfile(filepath=out + '/scene.blend', compress=True)
bpy.ops.file.make_paths_relative()
bpy.ops.wm.save_as_mainfile(filepath=out + '/scene.blend', compress=True)
