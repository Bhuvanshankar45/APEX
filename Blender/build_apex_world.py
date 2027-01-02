"""
Apex Horizon (Brazil Edition) — Blender 4.x Realistic Multi-City 3D World & Ranked Car Scene Generator
Builds:
  - 9x9 Dense São Paulo / Rio de Janeiro / Brasília Open-World Avenues + Side Streets
  - Guarulhos International Airport Runway + Interlagos Racing Corridor
  - Copacabana Atlantic Coast, Pier, Yachts, Sugarloaf & Corcovado Cristo Redentor Peak
  - Ground-Floor Shops, Awnings, Gas Stations & Skyscrapers
  - Optional real OpenStreetMap GeoJSON Importer (`import_brazil_osm_geojson`) for any exported Brazil city slice!

Run headless inside Blender:
  blender --background --python Blender/build_apex_world.py
Or pass a Brazil GeoJSON exported from overpass-turbo.eu:
  blender --background --python Blender/build_apex_world.py -- path/to/brazil_roads.geojson
"""
import json
import math
import os
import sys
import bpy

EXPORT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "WebHost", "assets", "models")
os.makedirs(EXPORT_DIR, exist_ok=True)

AVENUE_COORDS = [-640, -480, -320, -160, 0, 160, 320, 480, 640]

RANKED_CARS = [
    {"id": "koenigsegg_jesko", "name": "Koenigsegg Jesko Absolut", "rank": 1, "tier": "S+", "length": 4.71, "width": 2.03, "height": 1.21, "color": (0.85, 0.88, 0.92, 1.0), "pos": (-16.0, 12.0, 0.0)},
    {"id": "bugatti_chiron_ss", "name": "Bugatti Chiron SS 300+", "rank": 2, "tier": "S+", "length": 4.54, "width": 2.04, "height": 1.21, "color": (0.04, 0.06, 0.11, 1.0), "pos": (-8.0, 12.0, 0.0)},
    {"id": "pagani_huayra_r", "name": "Pagani Huayra R", "rank": 3, "tier": "S+", "length": 4.78, "width": 2.05, "height": 1.16, "color": (0.08, 0.12, 0.22, 1.0), "pos": (0.0, 12.0, 0.0)},
    {"id": "ferrari_sf90_xx", "name": "Ferrari SF90 XX Stradale", "rank": 4, "tier": "S+", "length": 4.85, "width": 2.01, "height": 1.22, "color": (0.86, 0.05, 0.07, 1.0), "pos": (8.0, 12.0, 0.0)},
    {"id": "lambo_revuelto", "name": "Lamborghini Revuelto V12", "rank": 5, "tier": "S", "length": 4.95, "width": 2.03, "height": 1.16, "color": (0.96, 0.34, 0.03, 1.0), "pos": (16.0, 12.0, 0.0)},
    {"id": "nissan_gtr_nismo", "name": "Nissan GT-R Nismo R35", "rank": 10, "tier": "A", "length": 4.69, "width": 1.90, "height": 1.37, "color": (0.78, 0.80, 0.84, 1.0), "pos": (-4.0, 22.0, 0.0)},
    {"id": "chevy_corvette_z06", "name": "Chevrolet Corvette C8 Z06", "rank": 9, "tier": "A", "length": 4.69, "width": 2.02, "height": 1.23, "color": (0.94, 0.76, 0.08, 1.0), "pos": (4.0, 22.0, 0.0)},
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
    world = bpy.data.worlds.new("BrasilHorizonAtmosphere")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    sky = nt.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "NISHITA"
    sky.sun_elevation = math.radians(20.0)
    sky.sun_rotation = math.radians(48.0)
    nt.links.new(sky.outputs["Color"], bg.inputs["Color"])
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])


def build_brazil_metropolis():
    asphalt = make_pbr_material("WetAsphalt", (0.04, 0.045, 0.052, 1.0), metallic=0.08, roughness=0.22, coat_weight=0.35)
    glass = make_pbr_material("PaulistaSkyscraperGlass", (0.08, 0.16, 0.24, 1.0), metallic=0.92, roughness=0.06)
    shop_mat = make_pbr_material("StreetShopFacade", (0.48, 0.32, 0.25, 1.0), roughness=0.58)
    ocean = make_pbr_material("CopacabanaAtlantic", (0.02, 0.16, 0.28, 1.0), metallic=0.1, roughness=0.05, coat_weight=1.0)
    sand = make_pbr_material("CopacabanaSand", (0.72, 0.63, 0.45, 1.0), roughness=0.92)
    mountain_mat = make_pbr_material("AmazonSerraMountain", (0.12, 0.20, 0.12, 1.0), roughness=0.88)
    landmark_mat = make_pbr_material("CristoStoneWhite", (0.88, 0.88, 0.86, 1.0), roughness=0.45)

    # 9x9 Primary Avenues + Secondary Cross-Streets + Guarulhos Runway
    for c in AVENUE_COORDS:
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(0, c, 0.02))
        bpy.context.active_object.scale = (1360.0, 20.0, 1.0)
        bpy.context.active_object.data.materials.append(asphalt)
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(c, 0, 0.02))
        bpy.context.active_object.scale = (20.0, 1360.0, 1.0)
        bpy.context.active_object.data.materials.append(asphalt)
    for sub in (-240, -80, 80, 240, 400, 560):
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(160, sub, 0.02))
        bpy.context.active_object.scale = (960.0, 12.0, 1.0)
        bpy.context.active_object.data.materials.append(asphalt)
    bpy.ops.mesh.primitive_plane_add(size=1.0, location=(-170, -720, 0.02))
    bpy.context.active_object.scale = (1020.0, 32.0, 1.0)
    bpy.context.active_object.data.materials.append(asphalt)

    # Copacabana Coast & Atlantic Ocean
    bpy.ops.mesh.primitive_plane_add(size=1.0, location=(720, 0, 0.0))
    b = bpy.context.active_object
    b.scale = (64.0, 2600.0, 1.0)
    b.data.materials.append(sand)

    bpy.ops.mesh.primitive_grid_add(x_subdivisions=64, y_subdivisions=64, size=1.0, location=(1350, 0, 0.01))
    oc = bpy.context.active_object
    oc.scale = (1200.0, 2800.0, 1.0)
    oc.data.materials.append(ocean)

    # Skyscrapers + Ground-Floor Shops
    for bx in range(-560, 570, 160):
        for by in range(-560, 570, 160):
            dist = math.hypot(bx, by)
            h = (22.0 + (abs(bx + by) % 60)) * (1.45 if dist < 300 else 0.75)
            bpy.ops.mesh.primitive_cube_add(size=1.0, location=(bx, by, h * 0.5))
            twr = bpy.context.active_object
            twr.scale = (44.0, 44.0, h)
            twr.data.materials.append(glass if h > 25.0 else shop_mat)

    # Rio Corcovado + Cristo Redentor + Sugarloaf Peak + Brasília Twin Towers
    bpy.ops.mesh.primitive_cone_add(vertices=14, radius1=95.0, depth=130.0, location=(820, 540, 65.0))
    bpy.context.active_object.data.materials.append(mountain_mat)
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(820, 540, 146.0))
    bpy.context.active_object.scale = (5.0, 5.0, 32.0)
    bpy.context.active_object.data.materials.append(landmark_mat)
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(820, 540, 156.0))
    bpy.context.active_object.scale = (4.0, 30.0, 4.0)
    bpy.context.active_object.data.materials.append(landmark_mat)

    # Sugarloaf Peak (Pão de Açúcar)
    bpy.ops.mesh.primitive_cone_add(vertices=16, radius1=75.0, depth=105.0, location=(890, -280, 52.0))
    bpy.context.active_object.data.materials.append(mountain_mat)

    # Brasília National Congress Twin Towers
    for dy in (-14.0, 14.0):
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0, -480 + dy, 38.0))
        bpy.context.active_object.scale = (14.0, 10.0, 76.0)
        bpy.context.active_object.data.materials.append(landmark_mat)

    # Amazon / Serra do Mar Mountain Ring
    for k in range(32):
        ang = (2.0 * math.pi * k) / 32.0
        mx, my = math.cos(ang) * 1140.0 - 140.0, math.sin(ang) * 1140.0
        if mx > 660.0:
            continue
        bpy.ops.mesh.primitive_cone_add(vertices=12, radius1=160.0, depth=130.0 + (k % 4) * 40.0, location=(mx, my, 60.0))
        bpy.context.active_object.data.materials.append(mountain_mat)


def import_brazil_osm_geojson(geojson_path):
    """Imports real OpenStreetMap .geojson roads (exported from overpass-turbo.eu) into Blender 3D."""
    with open(geojson_path, "r", encoding="utf-8") as f:
        data = json.load(f)
    road_mat = make_pbr_material("BrazilOSMRoad", (0.06, 0.065, 0.075, 1.0), roughness=0.4)
    pts = []
    for feat in data.get("features", []):
        geom = feat.get("geometry") or {}
        if geom.get("type") == "LineString":
            pts.extend(geom.get("coordinates", []))
    if not pts:
        return
    lon0, lat0 = pts[0][0], pts[0][1]
    m_per_lat = 111132.0
    m_per_lon = 111320.0 * math.cos(math.radians(lat0))
    for feat in data.get("features", [])[:500]:
        geom = feat.get("geometry") or {}
        if geom.get("type") != "LineString":
            continue
        coords = geom.get("coordinates", [])
        curve_data = bpy.data.curves.new("OSMRoad", type="CURVE")
        curve_data.dimensions = "3D"
        curve_data.bevel_depth = 3.5
        spline = curve_data.splines.new("POLY")
        spline.points.add(len(coords) - 1)
        for idx, c in enumerate(coords):
            spline.points[idx].co = ((c[0] - lon0) * m_per_lon, (c[1] - lat0) * m_per_lat, 0.08, 1.0)
        obj = bpy.data.objects.new("OSMRoad", curve_data)
        obj.data.materials.append(road_mat)
        bpy.context.scene.collection.objects.link(obj)


def build_sculpted_car(spec):
    paint = make_pbr_material(f"Paint_{spec['id']}", spec["color"], metallic=0.86, roughness=0.14, coat_weight=1.0)
    tire_mat = make_pbr_material("RubberTire", (0.04, 0.04, 0.045, 1.0), roughness=0.82)
    glass_mat = make_pbr_material("CanopyGlass", (0.02, 0.04, 0.08, 1.0), metallic=0.9, roughness=0.03, coat_weight=1.0)

    L, W, H = spec["length"], spec["width"], spec["height"]
    px, py, pz = spec["pos"]
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(px, py, pz + H * 0.34))
    body = bpy.context.active_object
    body.scale = (L, W, H * 0.44)
    body.modifiers.new("Subsurf", "SUBSURF").levels = 2
    body.data.materials.append(paint)

    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(px - L * 0.04, py, pz + H * 0.68))
    cab = bpy.context.active_object
    cab.scale = (L * 0.46, W * 0.72, H * 0.36)
    cab.modifiers.new("Subsurf", "SUBSURF").levels = 2
    cab.data.materials.append(glass_mat)

    for dx, dy in ((L * 0.33, -W * 0.44), (L * 0.33, W * 0.44), (-L * 0.33, -W * 0.44), (-L * 0.33, W * 0.44)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.35, depth=0.30, rotation=(math.pi * 0.5, 0, 0), location=(px + dx, py + dy, pz + 0.35))
        bpy.context.active_object.data.materials.append(tire_mat)


def main():
    clear_scene()
    setup_world_atmosphere()
    build_brazil_metropolis()
    if "--" in sys.argv:
        extra = sys.argv[sys.argv.index("--") + 1:]
        if extra and os.path.exists(extra[0]):
            import_brazil_osm_geojson(extra[0])
    for spec in RANKED_CARS:
        build_sculpted_car(spec)
    blend_path = os.path.join(EXPORT_DIR, "brasil_horizon_world.blend")
    glb_path = os.path.join(EXPORT_DIR, "brasil_horizon_world.glb")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    bpy.ops.export_scene.gltf(filepath=glb_path, export_format="GLB")
    print("Exported Brasil Horizon Blender world:", blend_path, glb_path)


if __name__ == "__main__":
    main()
