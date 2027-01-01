"""
Apex Horizon — Blender 4.x Realistic 3D World & Ranked Hypercar Scene Generator
Run headless inside Blender to produce an AgX PBR .blend scene and game-ready .glb exports:
  blender --background --python Blender/build_apex_world.py
"""
import math
import os
import bpy

EXPORT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "WebHost", "assets", "models")
os.makedirs(EXPORT_DIR, exist_ok=True)

RANKED_CARS = [
    {"id": "bugatti_chiron_ss", "name": "Bugatti Chiron SS 300+", "rank": 1, "tier": "S+", "hp": 1600, "top_speed": 490, "length": 4.54, "width": 2.04, "height": 1.21, "color": (0.04, 0.06, 0.11, 1.0), "pos": (-16.0, 12.0, 0.0)},
    {"id": "koenigsegg_jesko", "name": "Koenigsegg Jesko Absolut", "rank": 2, "tier": "S+", "hp": 1600, "top_speed": 482, "length": 4.71, "width": 2.03, "height": 1.21, "color": (0.85, 0.88, 0.92, 1.0), "pos": (-8.0, 12.0, 0.0)},
    {"id": "pagani_huayra_r", "name": "Pagani Huayra R", "rank": 3, "tier": "S+", "hp": 850, "top_speed": 370, "length": 4.78, "width": 2.05, "height": 1.16, "color": (0.08, 0.12, 0.22, 1.0), "pos": (0.0, 12.0, 0.0)},
    {"id": "lambo_revuelto", "name": "Lamborghini Revuelto V12", "rank": 4, "tier": "S+", "hp": 1001, "top_speed": 355, "length": 4.95, "width": 2.03, "height": 1.16, "color": (0.96, 0.34, 0.03, 1.0), "pos": (8.0, 12.0, 0.0)},
    {"id": "ferrari_sf90_xx", "name": "Ferrari SF90 XX Stradale", "rank": 5, "tier": "S", "hp": 1016, "top_speed": 340, "length": 4.85, "width": 2.01, "height": 1.22, "color": (0.86, 0.05, 0.07, 1.0), "pos": (16.0, 12.0, 0.0)},
    {"id": "nissan_gtr_nismo", "name": "Nissan GT-R Nismo R35", "rank": 10, "tier": "A", "hp": 600, "top_speed": 315, "length": 4.69, "width": 1.90, "height": 1.37, "color": (0.78, 0.80, 0.84, 1.0), "pos": (-4.0, 22.0, 0.0)},
    {"id": "chevy_corvette_z06", "name": "Chevrolet Corvette C8 Z06", "rank": 9, "tier": "A", "hp": 670, "top_speed": 314, "length": 4.69, "width": 2.02, "height": 1.23, "color": (0.94, 0.76, 0.08, 1.0), "pos": (4.0, 22.0, 0.0)},
]


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def make_pbr_material(name, base_color, metallic=0.0, roughness=0.4, coat_weight=0.0, emission=None):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = base_color
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = coat_weight
        bsdf.inputs["Coat Roughness"].default_value = 0.04
    if emission and "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = (*emission[:3], 1.0)
        bsdf.inputs["Emission Strength"].default_value = emission[3]
    return mat


def setup_world_atmosphere():
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.view_settings.view_transform = "AgX"
    world = bpy.data.worlds.new("ApexAtmosphere")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    sky = nt.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "NISHITA"
    sky.sun_elevation = math.radians(18.0)
    sky.sun_rotation = math.radians(42.0)
    nt.links.new(sky.outputs["Color"], bg.inputs["Color"])
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])


def build_realistic_environment():
    asphalt = make_pbr_material("WetAsphalt", (0.04, 0.045, 0.052, 1.0), metallic=0.08, roughness=0.22, coat_weight=0.35)
    glass = make_pbr_material("SkyscraperGlass", (0.08, 0.16, 0.24, 1.0), metallic=0.92, roughness=0.06)
    ocean = make_pbr_material("BayfrontOcean", (0.02, 0.14, 0.24, 1.0), metallic=0.1, roughness=0.05, coat_weight=1.0)
    sand = make_pbr_material("BeachSand", (0.62, 0.54, 0.38, 1.0), roughness=0.92)
    mountain_mat = make_pbr_material("CoastalRock", (0.14, 0.16, 0.14, 1.0), roughness=0.88)

    # Wet Boulevard Grid
    for c in (-320, -160, 0, 160, 320):
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(0, c, 0.02))
        obj = bpy.context.active_object
        obj.scale = (920.0, 20.0, 1.0)
        obj.data.materials.append(asphalt)
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(c, 0, 0.02))
        obj2 = bpy.context.active_object
        obj2.scale = (20.0, 920.0, 1.0)
        obj2.data.materials.append(asphalt)

    # Bayfront Beach & Ocean
    bpy.ops.mesh.primitive_plane_add(size=1.0, location=(465, 0, 0.0))
    b = bpy.context.active_object
    b.scale = (52.0, 2000.0, 1.0)
    b.data.materials.append(sand)

    bpy.ops.mesh.primitive_grid_add(x_subdivisions=48, y_subdivisions=48, size=1.0, location=(820, 0, 0.01))
    oc = bpy.context.active_object
    oc.scale = (680.0, 2200.0, 1.0)
    oc.data.materials.append(ocean)

    # Skyscrapers
    for bx in (-240, -80, 80, 240):
        for by in (-240, -80, 80, 240):
            h = 36.0 + abs(bx * 0.12 + by * 0.09)
            bpy.ops.mesh.primitive_cube_add(size=1.0, location=(bx, by, h * 0.5))
            twr = bpy.context.active_object
            twr.scale = (44.0, 44.0, h)
            bpy.ops.object.modifier_add(type="BEVEL")
            twr.modifiers["Bevel"].width = 0.8
            twr.data.materials.append(glass)

    # Distant Mountain Horizon Ring
    for k in range(24):
        ang = (2.0 * math.pi * k) / 24.0
        mx, my = math.cos(ang) * 760.0 - 140.0, math.sin(ang) * 760.0
        if mx > 430.0:
            continue
        bpy.ops.mesh.primitive_cone_add(vertices=12, radius1=145.0, depth=130.0 + (k % 3) * 45.0, location=(mx, my, 55.0))
        bpy.context.active_object.data.materials.append(mountain_mat)


def build_sculpted_car(spec):
    col = bpy.data.collections.new(f"Rank{spec['rank']}_{spec['id']}")
    bpy.context.scene.collection.children.link(col)
    paint = make_pbr_material(f"Paint_{spec['id']}", spec["color"], metallic=0.86, roughness=0.14, coat_weight=1.0)
    tire_mat = make_pbr_material("RubberTire", (0.04, 0.04, 0.045, 1.0), roughness=0.82)
    glass_mat = make_pbr_material("CanopyGlass", (0.02, 0.04, 0.08, 1.0), metallic=0.9, roughness=0.03, coat_weight=1.0)
    head_mat = make_pbr_material("HeadlightLED", (1, 1, 1, 1), emission=(1.0, 0.96, 0.88, 6.0))

    L, W, H = spec["length"], spec["width"], spec["height"]
    px, py, pz = spec["pos"]
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(px, py, pz + H * 0.34))
    body = bpy.context.active_object
    body.scale = (L, W, H * 0.44)
    mod_sub = body.modifiers.new("Subsurf", "SUBSURF")
    mod_sub.levels = 2
    body.data.materials.append(paint)

    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(px - L * 0.04, py, pz + H * 0.68))
    cab = bpy.context.active_object
    cab.scale = (L * 0.46, W * 0.72, H * 0.36)
    cab.modifiers.new("Subsurf", "SUBSURF").levels = 2
    cab.data.materials.append(glass_mat)

    for dx, dy in ((L * 0.33, -W * 0.44), (L * 0.33, W * 0.44), (-L * 0.33, -W * 0.44), (-L * 0.33, W * 0.44)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.35, depth=0.30, rotation=(math.pi * 0.5, 0, 0), location=(px + dx, py + dy, pz + 0.35))
        bpy.context.active_object.data.materials.append(tire_mat)

    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(px + L * 0.49, py, pz + H * 0.30))
    hl = bpy.context.active_object
    hl.scale = (0.08, W * 0.62, 0.06)
    hl.data.materials.append(head_mat)


def main():
    clear_scene()
    setup_world_atmosphere()
    build_realistic_environment()
    for spec in RANKED_CARS:
        build_sculpted_car(spec)
    blend_path = os.path.join(EXPORT_DIR, "apex_horizon_world.blend")
    glb_path = os.path.join(EXPORT_DIR, "apex_horizon_world.glb")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    bpy.ops.export_scene.gltf(filepath=glb_path, export_format="GLB")
    print("Exported Blender world + ranked cars:", blend_path, glb_path)


if __name__ == "__main__":
    main()
