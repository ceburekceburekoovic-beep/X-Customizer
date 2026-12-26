extends Node3D

# Lightweight procedural 3D scene prototype for the X-Customizer wallpaper engine.
# Uses primitive geometry and Compatibility renderer to keep the first test modest.

const TREE_COUNT := 38
const ROAD_START_Z := 18.0
const ROAD_END_Z := -158.0
const CAMERA_LOOP_Z := -58.0
const CAMERA_SPEED := 0.72

var _camera: Camera3D
var _foliage: Array[Node3D] = []
var _elapsed := 0.0
var _scene_name := "Forest Road"


func _ready() -> void:
    var user_args := OS.get_cmdline_user_args()
    if user_args.size() > 0 and user_args[0] in ["Forest Road", "Aurora Forest", "Moonlit Ridge"]:
        _scene_name = user_args[0]
    randomize()
    _build_environment()
    _build_ground_and_road()
    _build_mountains()
    _build_forest()
    _build_camera()


func _process(delta: float) -> void:
    _elapsed += delta

    if is_instance_valid(_camera):
        _camera.position.z -= CAMERA_SPEED * delta
        if _camera.position.z < CAMERA_LOOP_Z:
            _camera.position.z = ROAD_START_Z
        _camera.position.x = sin(_elapsed * 0.16) * 0.32
        _camera.position.y = 3.35 + sin(_elapsed * 0.22) * 0.045
        _camera.look_at(Vector3(0.0, 3.0, -48.0), Vector3.UP)

    for index in range(_foliage.size()):
        var crown := _foliage[index]
        var phase := float(index) * 0.71
        crown.rotation.z = sin(_elapsed * 0.62 + phase) * 0.035
        crown.rotation.x = cos(_elapsed * 0.48 + phase) * 0.018


func _build_environment() -> void:
    var world := WorldEnvironment.new()
    var environment := Environment.new()
    environment.background_mode = Environment.BG_COLOR
    match _scene_name:
        "Aurora Forest":
            environment.background_color = Color(0.018, 0.055, 0.11)
            environment.ambient_light_color = Color(0.28, 0.48, 0.60)
            environment.fog_light_color = Color(0.08, 0.34, 0.38)
        "Moonlit Ridge":
            environment.background_color = Color(0.012, 0.022, 0.065)
            environment.ambient_light_color = Color(0.38, 0.46, 0.66)
            environment.fog_light_color = Color(0.20, 0.29, 0.48)
        _:
            environment.background_color = Color(0.43, 0.61, 0.72)
            environment.ambient_light_color = Color(0.72, 0.79, 0.86)
            environment.fog_light_color = Color(0.54, 0.67, 0.73)
    environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
    environment.ambient_light_energy = 0.55 if _scene_name == "Forest Road" else 0.42
    environment.fog_enabled = true
    environment.fog_density = 0.006
    world.environment = environment
    add_child(world)

    var sun := DirectionalLight3D.new()
    sun.rotation_degrees = Vector3(-43.0, -28.0, 0.0)
    sun.light_color = Color(0.56, 0.72, 1.0) if _scene_name == "Moonlit Ridge" else Color(0.52, 0.90, 0.82) if _scene_name == "Aurora Forest" else Color(1.0, 0.91, 0.78)
    sun.light_energy = 0.62 if _scene_name != "Forest Road" else 0.85
    sun.shadow_enabled = false
    add_child(sun)


func _build_ground_and_road() -> void:
    var ground_mesh := PlaneMesh.new()
    ground_mesh.size = Vector2(180.0, 220.0)
    var ground_color := Color(0.055, 0.10, 0.13) if _scene_name == "Aurora Forest" else Color(0.075, 0.095, 0.15) if _scene_name == "Moonlit Ridge" else Color(0.12, 0.20, 0.16)
    _add_mesh(self, ground_mesh, _material(ground_color), Vector3(0.0, -0.12, -68.0))

    var road_mesh := PlaneMesh.new()
    road_mesh.size = Vector2(7.5, 190.0)
    var road_color := Color(0.035, 0.065, 0.085) if _scene_name == "Aurora Forest" else Color(0.055, 0.065, 0.105) if _scene_name == "Moonlit Ridge" else Color(0.105, 0.12, 0.14)
    _add_mesh(self, road_mesh, _material(road_color), Vector3(0.0, 0.015, -70.0))

    var shoulder_mesh := BoxMesh.new()
    shoulder_mesh.size = Vector3(0.18, 0.035, 190.0)
    _add_mesh(self, shoulder_mesh, _material(Color(0.37, 0.36, 0.29)), Vector3(-3.85, 0.02, -70.0))
    _add_mesh(self, shoulder_mesh, _material(Color(0.37, 0.36, 0.29)), Vector3(3.85, 0.02, -70.0))

    var dash_mesh := BoxMesh.new()
    dash_mesh.size = Vector3(0.12, 0.025, 3.2)
    var dash_material := _material(Color(0.78, 0.75, 0.61))
    for z in range(14, -156, -9):
        _add_mesh(self, dash_mesh, dash_material, Vector3(0.0, 0.04, float(z)))


func _build_mountains() -> void:
    var rock_a := _material(Color(0.15, 0.25, 0.34) if _scene_name == "Moonlit Ridge" else Color(0.10, 0.24, 0.28) if _scene_name == "Aurora Forest" else Color(0.25, 0.34, 0.40))
    var rock_b := _material(Color(0.22, 0.32, 0.48) if _scene_name == "Moonlit Ridge" else Color(0.16, 0.35, 0.36) if _scene_name == "Aurora Forest" else Color(0.32, 0.40, 0.44))
    var snow := _material(Color(0.54, 0.64, 0.82) if _scene_name == "Moonlit Ridge" else Color(0.45, 0.78, 0.72) if _scene_name == "Aurora Forest" else Color(0.72, 0.77, 0.76))

    for index in range(9):
        var side := -1.0 if index % 2 == 0 else 1.0
        var mountain := CylinderMesh.new()
        mountain.top_radius = 0.12
        mountain.bottom_radius = randf_range(11.0, 18.0)
        mountain.height = randf_range(25.0, 38.0)
        mountain.radial_segments = 7
        mountain.rings = 1
        var x := side * randf_range(25.0, 48.0)
        var z := randf_range(-118.0, -38.0)
        _add_mesh(self, mountain, rock_a if index % 2 == 0 else rock_b, Vector3(x, mountain.height * 0.46, z))

        var peak := CylinderMesh.new()
        peak.top_radius = 0.0
        peak.bottom_radius = mountain.bottom_radius * 0.36
        peak.height = mountain.height * 0.32
        peak.radial_segments = 7
        peak.rings = 1
        _add_mesh(self, peak, snow, Vector3(x, mountain.height * 0.78, z))


func _build_forest() -> void:
    for index in range(TREE_COUNT):
        var side := -1.0 if index % 2 == 0 else 1.0
        var tree := Node3D.new()
        tree.position = Vector3(side * randf_range(6.0, 20.0), 0.0, randf_range(ROAD_END_Z, ROAD_START_Z))
        var tree_scale := randf_range(0.78, 1.28)
        tree.scale = Vector3.ONE * tree_scale
        add_child(tree)

        var trunk := CylinderMesh.new()
        trunk.top_radius = 0.13
        trunk.bottom_radius = 0.25
        trunk.height = 3.2
        trunk.radial_segments = 6
        _add_mesh(tree, trunk, _material(Color(0.24, 0.17, 0.12)), Vector3(0.0, 1.6, 0.0))

        var crown := Node3D.new()
        crown.position = Vector3(0.0, 3.0, 0.0)
        tree.add_child(crown)
        _foliage.append(crown)

        var leaf_material := _material(Color(0.035 + randf() * 0.025, 0.20 + randf() * 0.10, 0.23 + randf() * 0.08) if _scene_name == "Aurora Forest" else Color(0.045 + randf() * 0.025, 0.08 + randf() * 0.07, 0.17 + randf() * 0.10) if _scene_name == "Moonlit Ridge" else Color(0.12 + randf() * 0.07, 0.25 + randf() * 0.12, 0.16 + randf() * 0.06))
        for clump in range(3):
            var leaves := SphereMesh.new()
            leaves.radius = randf_range(0.9, 1.35)
            leaves.height = leaves.radius * 2.0
            leaves.radial_segments = 8
            leaves.rings = 5
            var offset := Vector3(randf_range(-0.65, 0.65), randf_range(-0.25, 0.8), randf_range(-0.45, 0.45))
            _add_mesh(crown, leaves, leaf_material, offset)


func _build_camera() -> void:
    _camera = Camera3D.new()
    _camera.position = Vector3(0.0, 3.35, ROAD_START_Z)
    _camera.fov = 72.0
    add_child(_camera)
    _camera.current = true
    _camera.look_at(Vector3(0.0, 3.0, -48.0), Vector3.UP)


func _add_mesh(parent: Node3D, mesh: Mesh, material: Material, position: Vector3) -> MeshInstance3D:
    var instance := MeshInstance3D.new()
    instance.mesh = mesh
    instance.material_override = material
    instance.position = position
    parent.add_child(instance)
    return instance


func _material(color: Color) -> StandardMaterial3D:
    var result := StandardMaterial3D.new()
    result.albedo_color = color
    result.roughness = 1.0
    return result
