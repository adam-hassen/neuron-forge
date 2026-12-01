"""Neuron Forge - construction du niveau L_Lab : le grand hall de la Forge.

Plan (vue de dessus, cm). Le joueur entre côté -X et regarde vers +X (sa gauche = -Y).

  Y=+1500 ┌────────────── passerelle + baies de serveurs ──────────────┐
          │  [Mode d'emploi]                  [Levier]                 ├──────── SERRE ────────┐
          │                   [Bouton sol] [FORGE]   [HOLOGRAMME]      │   lumière 10  ...     │
  spawn ● │                                                     Porte  [Bilan] plantes 6x6 Sortie
          │       ATELIER : [modules] [orbes] [cristaux]               │   lumière 0   ...     │
          │                                          [Écran d'état]    ├── eau 0 ... eau 10 ───┘
  Y=-1500 └────────────── passerelle + baies de serveurs ──────────────┘
        X=-2250                                                    X=2250                 X=4600

Le niveau est entièrement recréé à chaque exécution.
"""
import math

import unreal

LEVEL_PATH = "/Game/NeuronForge/Maps/L_Lab"
CUBE = "/Engine/BasicShapes/Cube.Cube"
SPHERE = "/Engine/BasicShapes/Sphere.Sphere"
CONE = "/Engine/BasicShapes/Cone.Cone"
PLANE = "/Engine/BasicShapes/Plane.Plane"

HALL_MIN_X, HALL_MAX_X = -2250.0, 2250.0
HALL_HALF_Y = 1500.0
HALL_HEIGHT = 1000.0
WALL = 30.0

DOOR_WIDTH, DOOR_HEIGHT, DOOR_FRAME = 240.0, 300.0, 25.0
# Serre derrière la porte : 36 plantes, eau croissante le long de X, lumière croissante le long de Y
GREENHOUSE_MAX_X, GREENHOUSE_HALF_Y, GREENHOUSE_HEIGHT = 4600.0, 950.0, 650.0
GREENHOUSE_VALUES = (0, 2, 4, 6, 8, 10)
GRID_X0, GRID_Y0, GRID_STEP = 3000.0, -575.0, 230.0
GREENHOUSE_ENTRANCE_X = 2420.0
BOARD_X = 2800.0
EXIT_X = 4420.0

# Salle des données avant le hall : nuage de capsules, eau sur X et lumière sur Y (1 unité = 1 m)
DATA_MIN_X, DATA_HALF_Y, DATA_HEIGHT = -5000.0, 1300.0, 700.0
CLOUD_ORIGIN_X, CLOUD_ORIGIN_Y, CLOUD_CELL = -4250.0, -500.0, 100.0
BOARD_DATA_X = -2600.0
RECYCLER_X, RECYCLER_Y = -3650.0, 1000.0
SCANNER_X, SCANNER_Y = -4600.0, -950.0
PLAYER_START_X = -4800.0
SPLIT_X, SPLIT_Y = -2800.0, -800.0
SPLIT_LEVER_X, SPLIT_LEVER_Y = -3150.0, -1150.0

CURVES_X, CURVES_Y, CURVES_Z, CURVES_SCALE = 1700.0, -700.0, 320.0, 0.8

FORGE_X = 0.0
HOLO_X = 950.0
HOLO_SCALE = 3.5
CATWALK_Z = 520.0
CATWALK_DEPTH = 260.0

# Les acteurs du labo sont conçus pour être regardés depuis leur axe +X :
# yaw 180 les tourne vers l'entrée du hall (-X).
FACE_PLAYER = 180.0

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eal = unreal.EditorAssetLibrary


# --- Utilitaires -------------------------------------------------------------

def _vec(x, y, z):
    return unreal.Vector(x, y, z)


def _rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def _spawn(actor_class, location, yaw=0.0, label=None, folder=None, pitch=0.0):
    actor = eas.spawn_actor_from_class(actor_class, _vec(*location), _rot(yaw, pitch))
    if actor is None:
        raise RuntimeError("Impossible de créer l'acteur {}".format(label or actor_class))
    if label:
        actor.set_actor_label(label)
    if folder:
        actor.set_folder_path(folder)
    return actor


def _box(label, center, size, material, folder="Hall"):
    """Bloc de décor : cube de 100 cm mis à l'échelle (pivot au centre)."""
    actor = _spawn(unreal.StaticMeshActor, center, label=label, folder=folder)
    component = actor.static_mesh_component
    component.set_static_mesh(eal.load_asset(CUBE))
    component.set_material(0, material)
    actor.set_actor_scale3d(_vec(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return actor


def _text(label, location, text, size, color=(200, 235, 255), yaw=FACE_PLAYER, folder="Textes",
          align=unreal.HorizTextAligment.EHTA_CENTER):
    actor = _spawn(unreal.TextRenderActor, location, yaw=yaw, label=label, folder=folder)
    component = actor.text_render
    component.set_text(text)
    component.set_world_size(size)
    component.set_horizontal_alignment(align)
    component.set_vertical_alignment(unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    component.set_text_render_color(unreal.Color(r=color[0], g=color[1], b=color[2], a=255))
    return actor


def _mood_tag(actor):
    """Les lumières taguées NFMood suivent l'ambiance (ANFLabAmbience)."""
    actor.set_editor_property("tags", [unreal.Name("NFMood")])


def _point_light(label, location, intensity, radius, color=(0.8, 0.9, 1.0), shadows=True, mood=True):
    actor = _spawn(unreal.PointLight, location, label=label, folder="Lumières")
    light = actor.point_light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    light.set_intensity(intensity)
    light.set_attenuation_radius(radius)
    light.set_light_color(unreal.LinearColor(*color, 1.0))
    light.set_cast_shadows(shadows)
    if mood:
        _mood_tag(actor)
    return actor


def _spot_light(label, location, pitch, intensity, radius, inner, outer, color=(1.0, 1.0, 1.0), mood=False, yaw=0.0):
    actor = _spawn(unreal.SpotLight, location, yaw=yaw, pitch=pitch, label=label, folder="Lumières")
    light = actor.spot_light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    light.set_intensity(intensity)
    light.set_attenuation_radius(radius)
    light.set_inner_cone_angle(inner)
    light.set_outer_cone_angle(outer)
    light.set_light_color(unreal.LinearColor(*color, 1.0))
    light.set_cast_shadows(True)
    if mood:
        _mood_tag(actor)
    return actor


def _trim(label, center, size, mats, soft=False, folder="Décor/Liserés"):
    return _box(label, center, size, mats["TrimSoft" if soft else "Trim"], folder)


def _frame(label, center_x, center_y, center_z, width, height, mats, thickness=3.0):
    """Cadre lumineux autour d'un panneau vertical orienté vers -X."""
    x = center_x - 8
    _trim(label + "_Haut", (x, center_y, center_z + height / 2), (2, width, thickness), mats)
    _trim(label + "_Bas", (x, center_y, center_z - height / 2), (2, width, thickness), mats)
    _trim(label + "_G", (x, center_y - width / 2, center_z), (2, thickness, height), mats)
    _trim(label + "_D", (x, center_y + width / 2, center_z), (2, thickness, height), mats)


def _holo_prop(label, location, mesh_path, material, scale, yaw_rate=0.0, bob=0.0, builder=None):
    prop = _spawn(unreal.NFAnimatedProp, location, 0.0, label, "Décor/Hologrammes")
    prop.set_editor_property("rotation_rate", unreal.Rotator(roll=0, pitch=0, yaw=yaw_rate))
    prop.set_editor_property("bob_amplitude", bob)
    if builder:
        prop.set_editor_property("builder", builder)
    mesh = prop.get_editor_property("mesh")
    mesh.set_static_mesh(eal.load_asset(mesh_path))
    mesh.set_material(0, material)
    mesh.set_relative_scale3d(_vec(*scale))
    return prop


# --- Structure du hall -------------------------------------------------------

def build_hall(mats):
    wall, floor, ceiling = mats["Wall"], mats["FloorGrid"], mats["Ceiling"]
    length = HALL_MAX_X - HALL_MIN_X
    cx = (HALL_MIN_X + HALL_MAX_X) / 2.0
    width = 2 * HALL_HALF_Y

    _box("Sol", (cx, 0, -WALL / 2), (length + 2 * WALL, width + 2 * WALL, WALL), floor)
    _box("Plafond", (cx, 0, HALL_HEIGHT + WALL / 2), (length + 2 * WALL, width + 2 * WALL, WALL), ceiling)
    entry_x = HALL_MIN_X - WALL / 2
    opening_in = DOOR_WIDTH / 2 + DOOR_FRAME
    seg = HALL_HALF_Y + WALL - opening_in
    _box("Mur_Entree_Gauche", (entry_x, opening_in + seg / 2, HALL_HEIGHT / 2), (WALL, seg, HALL_HEIGHT), wall)
    _box("Mur_Entree_Droite", (entry_x, -opening_in - seg / 2, HALL_HEIGHT / 2), (WALL, seg, HALL_HEIGHT), wall)
    lintel_in = HALL_HEIGHT - (DOOR_HEIGHT + DOOR_FRAME)
    _box("Mur_Entree_Linteau", (entry_x, 0, HALL_HEIGHT - lintel_in / 2), (WALL, 2 * opening_in, lintel_in), wall)
    _box("Mur_Nord", (cx, HALL_HALF_Y + WALL / 2, HALL_HEIGHT / 2), (length, WALL, HALL_HEIGHT), wall)
    _box("Mur_Sud", (cx, -HALL_HALF_Y - WALL / 2, HALL_HEIGHT / 2), (length, WALL, HALL_HEIGHT), wall)

    # Mur du fond percé pour la porte
    opening = DOOR_WIDTH / 2 + DOOR_FRAME
    segment = HALL_HALF_Y + WALL - opening
    wall_x = HALL_MAX_X + WALL / 2
    _box("Mur_Porte_Gauche", (wall_x, opening + segment / 2, HALL_HEIGHT / 2), (WALL, segment, HALL_HEIGHT), wall)
    _box("Mur_Porte_Droite", (wall_x, -opening - segment / 2, HALL_HEIGHT / 2), (WALL, segment, HALL_HEIGHT), wall)
    lintel = HALL_HEIGHT - (DOOR_HEIGHT + DOOR_FRAME)
    _box("Mur_Porte_Linteau", (wall_x, 0, HALL_HEIGHT - lintel / 2), (WALL, 2 * opening, lintel), wall)

    # Bandeaux lumineux au plafond
    for i, x in enumerate((-1700, -850, 0, 850, 1700)):
        for j, y in enumerate((-900, 0, 900)):
            _box("Bandeau_{}_{}".format(i, j), (x, y, HALL_HEIGHT - 4), (500, 30, 8), mats["Light"], "Lumières")


def build_architecture(mats):
    """Piliers, passerelles, liserés et baies de serveurs."""
    length = HALL_MAX_X - HALL_MIN_X
    cx = (HALL_MIN_X + HALL_MAX_X) / 2.0

    for tag, z, soft in (("Plinthe", 8.0, False), ("Corniche", HALL_HEIGHT - 12.0, True)):
        _trim(tag + "_Nord", (cx, HALL_HALF_Y - 3, z), (length, 5, 5), mats, soft)
        _trim(tag + "_Sud", (cx, -HALL_HALF_Y + 3, z), (length, 5, 5), mats, soft)
        _trim(tag + "_Entree", (HALL_MIN_X + 3, 0, z), (5, 2 * HALL_HALF_Y, 5), mats, soft)

    for side, sign in (("Nord", 1), ("Sud", -1)):
        # Passerelle en hauteur avec garde-corps lumineux
        y_catwalk = sign * (HALL_HALF_Y - CATWALK_DEPTH / 2)
        _box("Passerelle_" + side, (cx, y_catwalk, CATWALK_Z), (length, CATWALK_DEPTH, 20), mats["Pillar"], "Décor/Passerelles")
        edge = sign * (HALL_HALF_Y - CATWALK_DEPTH)
        _trim("Passerelle_{}_Bord".format(side), (cx, edge, CATWALK_Z - 12), (length, 4, 4), mats, folder="Décor/Passerelles")
        _trim("Passerelle_{}_Rambarde".format(side), (cx, edge, CATWALK_Z + 105), (length, 5, 5), mats, True, "Décor/Passerelles")
        for k in range(18):
            x = HALL_MIN_X + 125 + k * 250
            _box("Passerelle_{}_Poteau{}".format(side, k), (x, edge, CATWALK_Z + 55), (6, 6, 100), mats["Pillar"], "Décor/Passerelles")

        # Piliers porteurs avec liseré vertical
        for i, x in enumerate((-1875, -1125, -375, 375, 1125, 1875)):
            y = sign * (HALL_HALF_Y - 35)
            _box("Pilier_{}_{}".format(side, i), (x, y, HALL_HEIGHT / 2), (70, 70, HALL_HEIGHT), mats["Pillar"], "Décor/Piliers")
            _trim("Pilier_{}_{}_Lumiere".format(side, i), (x, y - sign * 36, HALL_HEIGHT / 2), (8, 2, HALL_HEIGHT - 80), mats)

        # Baies de serveurs sous les passerelles
        for g, start in enumerate((-1750, -950, 600, 1350)):
            for i in range(5):
                x = start + i * 85
                y = sign * (HALL_HALF_Y - 60)
                _box("Baie_{}_{}_{}".format(side, g, i), (x, y, 120), (76, 90, 240), mats["Rack"], "Décor/Serveurs")
                _box("Baie_{}_{}_{}_LED".format(side, g, i), (x, y - sign * 46, 125), (66, 2, 210), mats["ServerLEDs"], "Décor/Serveurs")
                _trim("Baie_{}_{}_{}_Haut".format(side, g, i), (x, y - sign * 46, 236), (76, 3, 3), mats, True, "Décor/Serveurs")

    # Encadrement lumineux de la porte
    door_x = HALL_MAX_X - 1
    half = DOOR_WIDTH / 2 + DOOR_FRAME + 10
    height = DOOR_HEIGHT + DOOR_FRAME
    _trim("Porte_Lisere_G", (door_x, half, height / 2), (2, 6, height), mats, folder="Décor/Porte")
    _trim("Porte_Lisere_D", (door_x, -half, height / 2), (2, 6, height), mats, folder="Décor/Porte")
    _trim("Porte_Lisere_Haut", (door_x, 0, height + 8), (2, 2 * half, 6), mats, folder="Décor/Porte")


def build_lighting():
    for i, x in enumerate((-1700, -850, 0, 850, 1700)):
        for j, y in enumerate((-900, 900)):
            _point_light("Lumiere_{}_{}".format(i, j), (x, y, HALL_HEIGHT - 60), 2600.0, 1700.0, shadows=(i % 2 == 0))

    _spot_light("Spot_Forge", (FORGE_X - 150, 0, HALL_HEIGHT - 10), -80.0, 4000.0, 1500.0, 30.0, 48.0, (0.85, 0.95, 1.0))
    _spot_light("Spot_Hologramme", (HOLO_X, 0, HALL_HEIGHT - 10), -90.0, 5000.0, 1500.0, 25.0, 40.0, (0.6, 0.85, 1.0), mood=True)
    _spot_light("Spot_Atelier", (-850, -1000, HALL_HEIGHT - 10), -90.0, 3500.0, 1400.0, 32.0, 50.0, (1.0, 0.95, 0.85))
    _spot_light("Spot_Levier", (-150, 900, HALL_HEIGHT - 10), -80.0, 1500.0, 1300.0, 15.0, 28.0, (1.0, 0.85, 0.6))
    _spot_light("Spot_Porte", (1800, 0, HALL_HEIGHT - 300), -25.0, 2000.0, 1200.0, 18.0, 35.0, (0.8, 0.9, 1.0), mood=True)

    sky = _spawn(unreal.SkyLight, (0, 0, 500), label="SkyLight", folder="Lumières")
    sky.light_component.set_intensity(0.15)

    fog = _spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Brume", folder="Lumières")
    fog_component = fog.get_editor_property("component")
    fog_component.set_editor_property("fog_density", 0.01)
    fog_component.set_editor_property("fog_height_falloff", 0.3)
    fog_component.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.005, 0.01, 0.02, 1.0))
    fog_component.set_editor_property("enable_volumetric_fog", True)
    fog_component.set_editor_property("volumetric_fog_extinction_scale", 0.6)

    ppv = _spawn(unreal.PostProcessVolume, (0, 0, 300), label="PostProcess", folder="Lumières")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", 1.1)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_max_brightness", 1.5)
    settings.set_editor_property("override_bloom_intensity", True)
    settings.set_editor_property("bloom_intensity", 1.3)
    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.5)
    ppv.set_editor_property("settings", settings)


# --- Gameplay ----------------------------------------------------------------

def build_gameplay(blueprints, mats, sounds):
    """Hologramme, Forge, levier, bouton au sol, écran, porte, sortie. Renvoie l'holotable."""
    builder = _spawn(blueprints["NetworkBuilder"].generated_class(), (HOLO_X, 0, 0), FACE_PLAYER, "Hologramme", "Gameplay")
    builder.set_actor_scale3d(_vec(HOLO_SCALE, HOLO_SCALE, HOLO_SCALE))
    # Le niveau jouable utilise la serre (XOR reste pour les tests)
    builder.set_editor_property("problem", unreal.NFProblem.GREENHOUSE)
    builder.set_editor_property("learning_rate_index", 2)

    forge = _spawn(unreal.NFForge, (FORGE_X, 0, 0), FACE_PLAYER, "Forge", "Gameplay")
    forge.set_editor_property("builder", builder)
    forge.set_editor_property("platform_material", mats["Platform"])
    forge.set_editor_property("rail_material", mats["TrimSoft"])
    forge.set_editor_property("pylon_material", mats["Pillar"])
    _text("Forge_Titre", (FORGE_X - 10, 0, 340), "LA FORGE", 34, (140, 220, 255), folder="Gameplay")
    _text("Forge_SousTitre", (FORGE_X - 10, 0, 300), "Construisez le modèle qui prédit si une plante survit", 12, (170, 195, 220), folder="Gameplay")

    lever = _spawn(unreal.NFLever, (FORGE_X, 900, 50), FACE_PLAYER, "Levier", "Gameplay")
    lever.set_editor_property("builder", builder)
    lever.set_editor_property("body_material", mats["Pillar"])
    lever.set_editor_property("handle_material", mats["Module"])
    if "S_NF_Click" in sounds:
        lever.set_editor_property("pull_sound", sounds["S_NF_Click"])

    floor_button = _spawn(blueprints["FloorButton"].generated_class(), (FORGE_X - 450, 0, 0), FACE_PLAYER, "BoutonSol", "Gameplay")
    floor_button.set_editor_property("builder", builder)
    for k in range(24):
        angle = 2 * math.pi * k / 24
        _box("Anneau_Sol_{}".format(k), (FORGE_X - 450 + 95 * math.cos(angle), 95 * math.sin(angle), 1.5), (24, 3, 1),
             mats["TrimSoft"], "Décor/Bouton")

    display = _spawn(blueprints["StatusDisplay"].generated_class(), (HOLO_X - 200, -1050, 330), FACE_PLAYER, "EcranEtat", "Gameplay")
    display.set_actor_scale3d(_vec(1.8, 1.8, 1.8))
    display.set_editor_property("builder", builder)
    display.set_editor_property("mission_title", "MISSION : LA SERRE DU LABO")

    # Carnet du labo : en face de l'écran d'état, de l'autre côté de l'hologramme
    notebook = _spawn(unreal.NFLabNotebook, (HOLO_X - 200, 1080, 380), FACE_PLAYER, "CarnetDuLabo", "Gameplay")
    notebook.set_editor_property("builder", builder)
    notebook.set_editor_property("chart_material", mats["Chart"])
    notebook.set_editor_property("board_material", mats["Console"])
    _frame("Cadre_Carnet", HOLO_X - 200 + 4, 1080, 380, 860, 520, mats)

    # Courbes d'apprentissage : entraînement et validation en direct
    curves = _spawn(unreal.NFLearningCurves, (CURVES_X, CURVES_Y, CURVES_Z), FACE_PLAYER, "CourbesApprentissage", "Gameplay")
    curves.set_actor_scale3d(_vec(CURVES_SCALE, CURVES_SCALE, CURVES_SCALE))
    curves.set_editor_property("builder", builder)
    curves.set_editor_property("chart_material", mats["Chart"])
    curves.set_editor_property("board_material", mats["Console"])
    _frame("Cadre_Courbes", CURVES_X + 4, CURVES_Y, CURVES_Z, 900 * CURVES_SCALE + 20, 560 * CURVES_SCALE + 20, mats)

    # Phase de test : pot de plante et ses deux commandes, entre l'hologramme et la porte
    pot_x, pot_y = 1750.0, 520.0
    pot = _spawn(unreal.NFPlantPot, (pot_x, pot_y, 0), FACE_PLAYER, "PotDePlante", "Gameplay/Test")
    pot.set_editor_property("builder", builder)
    pot.set_editor_property("plant_material", mats["Plant"])
    pot.set_editor_property("pot_material", mats["PotBody"])
    pot.set_editor_property("pedestal_material", mats["Pillar"])
    for setting, dy, label in ((unreal.NFPlantSetting.WATER, -170, "Commande_Arrosage"), (unreal.NFPlantSetting.LIGHT, 170, "Commande_Lampe")):
        control = _spawn(unreal.NFPlantControl, (pot_x - 160, pot_y + dy, 55), FACE_PLAYER, label, "Gameplay/Test")
        control.set_editor_property("pot", pot)
        control.set_editor_property("setting", setting)
        control.set_editor_property("body_material", mats["Pillar"])
        control.set_editor_property("knob_material", mats["Module"])
        if "S_NF_Click" in sounds:
            control.set_editor_property("click_sound", sounds["S_NF_Click"])
    _spot_light("Spot_Pot", (pot_x - 250, pot_y, HALL_HEIGHT - 300), -60.0, 1800.0, 900.0, 22.0, 40.0, (1.0, 0.95, 0.85))
    for k in range(20):
        angle = 2 * math.pi * k / 20
        _box("Anneau_Pot_{}".format(k), (pot_x + 150 * math.cos(angle), pot_y + 150 * math.sin(angle), 1.5), (36, 3, 1),
             mats["TrimSoft"], "Gameplay/Test")

    door = _spawn(blueprints["LabDoor"].generated_class(), (HALL_MAX_X + WALL / 2, 0, 0), FACE_PLAYER, "PorteLabo", "Gameplay")
    door.set_editor_property("builder", builder)

    exit_trigger = _spawn(blueprints["ExitTrigger"].generated_class(), (EXIT_X, 0, 150), FACE_PLAYER, "Sortie", "Gameplay")
    # Sortie au fond de la serre, sur toute la largeur
    exit_trigger.get_editor_property("trigger").set_box_extent(_vec(100, GREENHOUSE_HALF_Y - 30, 150), True)
    _spawn(unreal.PlayerStart, (PLAYER_START_X, 0, 100), 0.0, "PlayerStart", "Gameplay")

    _text("Titre", (HALL_MAX_X - 3, 0, 495), "NEURON FORGE", 60, (140, 220, 255))
    _text("Titre_Sous", (HALL_MAX_X - 3, 0, 435), "Laboratoire de deep learning", 20, (170, 200, 230))
    return builder


def _bench(label, x, y, length, mats, title, subtitle):
    """Établi de l'atelier avec rebords (les pièces ne roulent pas par terre) et enseigne."""
    _box(label, (x, y, 45), (120, length, 90), mats["Bench"], "Atelier")
    _trim(label + "_Lisere", (x - 61, y, 88), (2, length, 3), mats, folder="Atelier")
    rims = {"Avant": (-58, 0, 4, length), "Arriere": (58, 0, 4, length),
            "G": (0, -length / 2 + 2, 120, 4), "D": (0, length / 2 - 2, 120, 4)}
    for name, (dx, dy, sx, sy) in rims.items():
        _box("{}_Rebord{}".format(label, name), (x + dx, y + dy, 98), (sx, sy, 16), mats["Bench"], "Atelier")
    _text(label + "_Titre", (x - 40, y, 230), title, 20, (140, 220, 255), folder="Atelier")
    _text(label + "_Detail", (x - 40, y, 200), subtitle, 10, (180, 200, 220), folder="Atelier")


def _piece(actor_class, label, location, mats, material_key, piece_type=None, activation=None, mesh=None, scale=None):
    piece = _spawn(actor_class, location, 0.0, label, "Atelier/Pièces")
    if piece_type is not None:
        piece.set_editor_property("piece_type", piece_type)
    if activation is not None:
        piece.set_editor_property("activation", activation)
    piece.set_editor_property("body_material", mats[material_key])
    component = piece.get_editor_property("mesh")
    if mesh:
        component.set_static_mesh(eal.load_asset(mesh))
    component.set_material(0, mats[material_key])
    if scale:
        piece.set_actor_scale3d(_vec(*scale))
    return piece


def build_workshop(mats):
    """Atelier : établis garnis de modules de couche, d'orbes-neurones et de cristaux d'activation."""
    y = -1050.0
    _bench("Etabli_Modules", -1400, y, 420, mats, "MODULES DE COUCHE", "1 module = 1 couche cachée")
    _bench("Etabli_Orbes", -850, y, 520, mats, "ORBES-NEURONES", "1 orbe posée autour d'un module = 1 neurone")
    _bench("Etabli_Cristaux", -300, y, 420, mats, "CRISTAUX D'ACTIVATION", "Plantez-en un sur un module")

    for i in range(4):
        _piece(unreal.NFLayerModule, "Module_{}".format(i + 1), (-1400, y - 150 + i * 100, 125), mats, "Module")

    orb = unreal.NFPieceType.NEURON_ORB
    for i in range(20):
        row, col = divmod(i, 10)
        _piece(unreal.NFPiece, "Orbe_{:02d}".format(i + 1), (-850 - 20 + row * 40, y - 225 + col * 50, 110), mats, "Orb",
               piece_type=orb, mesh=SPHERE, scale=(0.16, 0.16, 0.16))

    crystal = unreal.NFPieceType.ACTIVATION_CRYSTAL
    activations = [("Linear", unreal.NFActivation.LINEAR, (51, 153, 255)), ("ReLU", unreal.NFActivation.RE_LU, (255, 115, 13)),
                   ("Sigmoid", unreal.NFActivation.SIGMOID, (26, 255, 77)), ("Tanh", unreal.NFActivation.TANH, (191, 51, 255))]
    for i, (name, activation, color) in enumerate(activations):
        for k in range(2):
            _piece(unreal.NFPiece, "Cristal_{}_{}".format(name, k + 1), (-300 - 20 + k * 40, y - 150 + i * 100, 120), mats,
                   "Crystal", piece_type=crystal, activation=activation, mesh=CONE, scale=(0.14, 0.14, 0.28))
        _text("Cristal_{}_Etiquette".format(name), (-362, y - 150 + i * 100, 140), name, 9, color, folder="Atelier")


def build_help_panel(mats):
    """Panneau « mode d'emploi » près de l'entrée."""
    x, y, z = -1650.0, 700.0, 200.0
    _box("Panneau_Aide", (x, y, z), (12, 520, 300), mats["Console"], "Gameplay/Aide")
    _frame("Cadre_Aide", x, y, z, 520, 300, mats)
    text_x = x - 8
    left = y - 240
    _text("Aide_Titre", (text_x, y, z + 125), "2. LA FORGE : MODE D'EMPLOI", 16, folder="Gameplay/Aide")
    lines = [
        ("1. À l'atelier, visez une pièce et appuyez sur E pour la prendre", (220, 235, 255)),
        ("2. Insérez un module de couche dans une fente de la Forge", (220, 235, 255)),
        ("3. Posez des orbes autour du module : 1 orbe = 1 neurone", (220, 235, 255)),
        ("4. Plantez un cristal sur le module pour choisir l'activation", (220, 235, 255)),
        ("5. Marchez sur le bouton au sol : l'entraînement démarre", (220, 235, 255)),
        ("6. Suivez les deux courbes : entraînement (bleu), validation (orange)", (220, 235, 255)),
        ("7. Visez un neurone de l'hologramme : sa ligne s'affiche au carnet", (220, 235, 255)),
        ("8. À 88 % sur la validation, testez une plante puis entrez dans la serre", (220, 235, 255)),
        ("Le modèle n'apprend que sur le bac Entraînement.", (170, 190, 210)),
        ("Le levier règle le taux d'apprentissage. Sans cristal : ligne droite.", (170, 190, 210)),
        ("H : revoir le briefing", (170, 190, 210)),
    ]
    for i, (line, color) in enumerate(lines):
        if line:
            _text("Aide_Ligne{}".format(i), (text_x, left, z + 88 - i * 21), line, 8.5, color, folder="Gameplay/Aide",
                  align=unreal.HorizTextAligment.EHTA_LEFT)


def build_holograms(mats, builder):
    s = HOLO_SCALE
    _holo_prop("Holo_Socle", (HOLO_X, 0, 81 * s), PLANE, mats["Holo"], (1.15 * s, 3.1 * s, 1.0))
    _holo_prop("Holo_Anneau", (HOLO_X, 0, 935), PLANE, mats["HoloRing"], (9.5, 9.5, 1.0), yaw_rate=10.0, bob=12.0, builder=builder)
    _holo_prop("Holo_Anneau_Forge", (FORGE_X, 0, 900), PLANE, mats["HoloRing"], (11.0, 11.0, 1.0), yaw_rate=-6.0, bob=8.0, builder=builder)

    orbit = _spawn(unreal.NFAnimatedProp, (HOLO_X, 0, 180 * s), 0.0, "Holo_Donnees", "Décor/Hologrammes")
    orbit.set_editor_property("rotation_rate", unreal.Rotator(roll=0, pitch=0, yaw=0))
    orbit.set_editor_property("orbit_count", 30)
    orbit.set_editor_property("orbit_radius", 680.0)
    orbit.set_editor_property("orbit_speed", 10.0)
    orbit.set_editor_property("orbit_wave", 60.0)
    orbit.set_editor_property("orbit_item_size", 13.0)
    orbit.set_editor_property("builder", builder)
    orbit_mesh = orbit.get_editor_property("orbit")
    orbit_mesh.set_static_mesh(eal.load_asset(CUBE))
    orbit_mesh.set_material(0, mats["Trim"])

    ambience = _spawn(unreal.NFLabAmbience, (0, 0, 600), 0.0, "Ambiance", "Gameplay")
    ambience.set_editor_property("builder", builder)
    ambience.set_editor_property("mood_collection", mats["MoodCollection"])


# --- La serre ----------------------------------------------------------------

def _grid_x(i):
    return GRID_X0 + i * GRID_STEP


def _grid_y(j):
    return GRID_Y0 + j * GRID_STEP


def _sign(label, location, text, size, mats, width, height=34.0):
    """Petit panneau en bois sur un piquet, lisible depuis l'entrée."""
    x, y, z = location
    _box(label + "_Panneau", (x + 4, y, z), (4, width, height), mats["GreenhouseSign"], "Serre/Panneaux")
    _box(label + "_Piquet", (x + 6, y, z / 2), (5, 5, z), mats["GreenhouseFrame"], "Serre/Panneaux")
    _text(label, (x, y, z), text, size, (255, 240, 205), folder="Serre/Panneaux")


def build_greenhouse_structure(mats):
    """Sol, verrière et armature blanche de la serre, derrière la porte du labo."""
    glass, frame = mats["GreenhouseGlass"], mats["GreenhouseFrame"]
    start = HALL_MAX_X + WALL
    length = GREENHOUSE_MAX_X - start
    cx = start + length / 2
    half, height = GREENHOUSE_HALF_Y, GREENHOUSE_HEIGHT
    folder = "Serre/Structure"

    _box("Serre_Sol", (cx, 0, -WALL / 2), (length, 2 * half + 2 * WALL, WALL), mats["GreenhouseFloor"], folder)
    _box("Serre_Verriere", (cx, 0, height + WALL / 2), (length, 2 * half + 2 * WALL, WALL), glass, folder)
    _box("Serre_Mur_Nord", (cx, half + WALL / 2, height / 2), (length, WALL, height), glass, folder)
    _box("Serre_Mur_Sud", (cx, -half - WALL / 2, height / 2), (length, WALL, height), glass, folder)
    _box("Serre_Mur_Fond", (GREENHOUSE_MAX_X + WALL / 2, 0, height / 2), (WALL, 2 * half + 2 * WALL, height), glass, folder)

    k = 0
    x = start + 120
    while x < GREENHOUSE_MAX_X:
        for side in (1, -1):
            _box("Montant_{}_{}".format(k, side), (x, side * (half - 7), height / 2), (12, 12, height), frame, folder)
        _box("Poutre_{}".format(k), (x, 0, height - 8), (12, 2 * half, 14), frame, folder)
        x += 290
        k += 1
    for y in (-570, -190, 190, 570):
        _box("Montant_Fond_{}".format(int(y)), (GREENHOUSE_MAX_X - 7, y, height / 2), (12, 12, height), frame, folder)
    for z in (300, height - 8):
        for side in (1, -1):
            _box("Traverse_{}_{}".format(int(z), side), (cx, side * (half - 7), z), (length, 10, 10), frame, folder)
        _box("Traverse_Fond_{}".format(int(z)), (GREENHOUSE_MAX_X - 7, 0, z), (10, 2 * half, 10), frame, folder)
    _box("Faitage", (cx, 0, height - 8), (length, 14, 14), frame, folder)


def build_greenhouse_beds(mats):
    """36 plantes en grille 6 x 6, rampes d'arrosage, lampes de culture et panneaux. Renvoie les plantes."""
    plants = []
    grid_len = (len(GREENHOUSE_VALUES) - 1) * GRID_STEP
    grid_cx = GRID_X0 + grid_len / 2

    for i, water in enumerate(GREENHOUSE_VALUES):
        x = _grid_x(i)
        # Bac de la rangée et rampe d'arrosage : d'autant plus de gouttes que l'eau est forte
        _box("Bac_Eau_{}".format(water), (x, 0, 3), (110, grid_len + 150, 6), mats["GreenhouseBed"], "Serre/Bacs")
        sprinkler = _spawn(unreal.NFSprinklerRow, (x, 0, 250), 0.0, "Arrosage_Eau_{}".format(water), "Serre/Arrosage")
        sprinkler.set_editor_property("water", float(water))
        sprinkler.set_editor_property("length", grid_len + 150)
        sprinkler.set_editor_property("drop_height", 205.0)
        sprinkler.set_editor_property("pipe_material", mats["GreenhouseFrame"])
        sprinkler.set_editor_property("drop_material", mats["WaterDrop"])
        for side in (1, -1):
            _sign("Panneau_Eau_{}_{}".format(water, side), (x - 30, side * (GRID_STEP * 3 + 100), 95),
                  "Eau {}".format(water), 16, mats, 80)

        for j, light in enumerate(GREENHOUSE_VALUES):
            plant = _spawn(unreal.NFGreenhousePlant, (x, _grid_y(j), 6), (i * 37 + j * 53) % 360,
                           "Plante_Eau{}_Lumiere{}".format(water, light), "Serre/Plantes")
            plant.set_editor_property("water", float(water))
            plant.set_editor_property("light", float(light))
            plant.set_editor_property("plant_material", mats["Plant"])
            plant.set_editor_property("pot_material", mats["PotBody"])
            plants.append(plant)

    for j, light in enumerate(GREENHOUSE_VALUES):
        y = _grid_y(j)
        # Lampe de culture de la colonne : d'autant plus brillante que la lumière est forte
        _box("Lampe_Lumiere_{}".format(light), (grid_cx, y, 360), (grid_len + 150, 26, 8),
             mats["GrowLamp{}".format(light)], "Serre/Lampes")
        _box("Lampe_Boitier_{}".format(light), (grid_cx, y, 368), (grid_len + 160, 34, 8), mats["GreenhouseFrame"], "Serre/Lampes")
        for side in (1, -1):
            _box("Lampe_Suspente_{}_{}".format(light, side), (grid_cx + side * grid_len / 2, y, (372 + GREENHOUSE_HEIGHT) / 2),
                 (3, 3, GREENHOUSE_HEIGHT - 372), mats["GreenhouseFrame"], "Serre/Lampes")
        if light > 0:
            for k, lx in enumerate((grid_cx - grid_len / 3, grid_cx + grid_len / 3)):
                _point_light("Lumiere_Culture_{}_{}".format(light, k), (lx, y, 330), 110.0 * light, 480.0,
                             (1.0, 0.8, 0.55), shadows=False, mood=False)
        _sign("Panneau_Lumiere_{}".format(light), (GRID_X0 - 140, y, 60), "Lumière {}".format(light), 13, mats, 105)

    _text("Legende_Eau", (GRID_X0 - 150, 0, 140), "Arrosage : de 0 (devant) à 10 (au fond)", 15, (190, 225, 255),
          folder="Serre/Panneaux")
    _text("Legende_Lumiere", (GRID_X0 - 150, 0, 118), "Lumière : de 0 (à gauche) à 10 (à droite)", 15, (255, 225, 150),
          folder="Serre/Panneaux")
    return plants


def build_greenhouse(mats, sounds, builder):
    """La serre : le modèle entraîné décide du sort des 36 plantes quand le joueur entre."""
    build_greenhouse_structure(mats)
    plants = build_greenhouse_beds(mats)

    # Gestionnaire à l'entrée : trigger dans l'embrasure, panneau du bilan suspendu devant les plantes
    greenhouse = _spawn(unreal.NFGreenhouse, (GREENHOUSE_ENTRANCE_X, 0, 0), FACE_PLAYER, "Serre", "Serre")
    greenhouse.set_editor_property("builder", builder)
    greenhouse.set_editor_property("plants", plants)
    if "S_NF_Greenhouse" in sounds:
        greenhouse.set_editor_property("ambient_sound", sounds["S_NF_Greenhouse"])
    if "S_NF_Grow" in sounds:
        greenhouse.set_editor_property("grow_sound", sounds["S_NF_Grow"])
    offset = -(BOARD_X - GREENHOUSE_ENTRANCE_X)  # yaw 180 : le -X local pointe vers le fond
    # Tableau noir suspendu, bas du tableau à 2,4 m : lisible depuis la porte sans lever la tête
    greenhouse.get_editor_property("board_title").set_relative_location(_vec(offset, 0, 350), False, False)
    greenhouse.get_editor_property("board_text").set_relative_location(_vec(offset, 0, 290), False, False)
    _box("Panneau_Bilan", (BOARD_X + 6, 0, 310), (4, 560, 140), mats["GreenhouseBoard"], "Serre")
    _box("Panneau_Bilan_Cadre", (BOARD_X + 9, 0, 310), (2, 580, 156), mats["GreenhouseSign"], "Serre")
    for side in (1, -1):
        _box("Panneau_Bilan_Chaine_{}".format(side), (BOARD_X + 6, side * 250, (380 + GREENHOUSE_HEIGHT) / 2),
             (3, 3, GREENHOUSE_HEIGHT - 380), mats["GreenhouseFrame"], "Serre")

    fireflies = _spawn(unreal.NFFireflies, (3550, 0, 210), 0.0, "Lucioles", "Serre")
    fireflies.set_editor_property("count", 70)
    fireflies.set_editor_property("extent", _vec(950, 800, 140))
    fireflies.set_editor_property("glow_material", mats["Firefly"])

    # Lumière chaude du soir (indépendante de l'ambiance du labo)
    for i, x in enumerate((2700, 3450, 4200)):
        for j, y in enumerate((-480, 480)):
            _point_light("Lumiere_Serre_{}_{}".format(i, j), (x, y, GREENHOUSE_HEIGHT - 70), 1500.0, 1500.0,
                         (1.0, 0.76, 0.5), shadows=(i == 1), mood=False)
    _spot_light("Spot_Bilan", (2450, 0, 600), -30.0, 500.0, 900.0, 20.0, 35.0, (1.0, 0.85, 0.65))
    _text("Sortie_Fond", (EXIT_X + 150, 0, 330), "Fin de la visite", 22, (150, 255, 170), folder="Serre/Panneaux")
    return greenhouse


# --- La salle des données ------------------------------------------------------

def _floor_strip(label, x0, x1, y0, y1, material, folder="Données/Axes", z=1.0):
    _box(label, ((x0 + x1) / 2, (y0 + y1) / 2, z), (abs(x1 - x0), abs(y1 - y0), 2), material, folder)


def _cloud(u, v):
    """Coordonnées (eau u, lumière v) du nuage -> position monde (X, Y)."""
    return CLOUD_ORIGIN_X + u * CLOUD_CELL, CLOUD_ORIGIN_Y + v * CLOUD_CELL


def build_data_room_structure(mats):
    """Murs, sol, plafond de la salle des données (avant le grand hall, côté -X)."""
    wall, floor, ceiling = mats["Wall"], mats["FloorGrid"], mats["Ceiling"]
    start, end = DATA_MIN_X, HALL_MIN_X - WALL
    length = end - start
    cx = (start + end) / 2
    half, height = DATA_HALF_Y, DATA_HEIGHT
    folder = "Données/Structure"
    _box("Donnees_Sol", (cx, 0, -WALL / 2), (length, 2 * half + 2 * WALL, WALL), floor, folder)
    _box("Donnees_Plafond", (cx, 0, height + WALL / 2), (length, 2 * half + 2 * WALL, WALL), ceiling, folder)
    _box("Donnees_Mur_Nord", (cx, half + WALL / 2, height / 2), (length, WALL, height), wall, folder)
    _box("Donnees_Mur_Sud", (cx, -half - WALL / 2, height / 2), (length, WALL, height), wall, folder)
    _box("Donnees_Mur_Fond", (start - WALL / 2, 0, height / 2), (WALL, 2 * half + 2 * WALL, height), wall, folder)
    for tag, z, soft in (("Plinthe", 8.0, False), ("Corniche", height - 12.0, True)):
        _trim("Donnees_" + tag + "_Nord", (cx, half - 3, z), (length, 5, 5), mats, soft, "Données/Liserés")
        _trim("Donnees_" + tag + "_Sud", (cx, -half + 3, z), (length, 5, 5), mats, soft, "Données/Liserés")
    for i, x in enumerate((start + 450, cx, end - 450)):
        for j, y in enumerate((-700, 700)):
            _box("Donnees_Bandeau_{}_{}".format(i, j), (x, y, height - 4), (500, 30, 8), mats["Light"], "Données/Lumières")


def build_data_cloud_axes(mats):
    """Le « graphique » au sol : quadrillage, axes gradués, zones hors échelle et rangées « ? »."""
    x0, y0 = _cloud(0, 0)
    x10, y10 = _cloud(10, 10)
    _floor_strip("Nuage_Fond", x0, x10, y0, y10, mats["DataPlot"], z=0.6)
    for k in range(0, 11, 2):
        x, y = _cloud(k, k)
        _box("Nuage_Grille_Eau_{}".format(k), (x, (y0 + y10) / 2, 2), (3, y10 - y0, 2), mats["TrimSoft"], "Données/Axes")
        _box("Nuage_Grille_Lumiere_{}".format(k), ((x0 + x10) / 2, y, 2), (x10 - x0, 3, 2), mats["TrimSoft"], "Données/Axes")
        _text("Graduation_Eau_{}".format(k), (x, y0 - 45, 22), str(k), 20, (190, 225, 255), folder="Données/Axes")
        _text("Graduation_Lumiere_{}".format(k), (x0 - 45, y, 22), str(k), 20, (255, 225, 150), folder="Données/Axes")
    _text("Axe_Eau", ((x0 + x10) / 2, y0 - 110, 30), "EAU (de 0 à 10)", 24, (190, 225, 255), folder="Données/Axes")
    _text("Axe_Lumiere", (x0 - 120, (y0 + y10) / 2, 60), "LUMIÈRE (de 0 à 10)", 24, (255, 225, 150), folder="Données/Axes")

    # Hors échelle : au-delà de 10 et en dessous de 0
    hx0, _ = _cloud(10.45, 0)
    hx1, _ = _cloud(12.0, 0)
    _floor_strip("HorsEchelle_Eau_Haut", hx0, hx1, y0 - 260, y10 + 160, mats["OutOfScale"])
    lx0, _ = _cloud(-0.45, 0)
    lx1, _ = _cloud(-1.95, 0)
    _floor_strip("HorsEchelle_Eau_Bas", lx1, lx0, y0 - 260, y10 + 160, mats["OutOfScale"])
    _, hy0 = _cloud(0, 10.45)
    _, hy1 = _cloud(0, 12.0)
    _floor_strip("HorsEchelle_Lumiere_Haut", x0 - 200, x10 + 200, hy0, hy1, mats["OutOfScale"])
    _, ly1 = _cloud(0, -1.95)
    _, ly0 = _cloud(0, -0.45)
    _floor_strip("HorsEchelle_Lumiere_Bas", x0 - 200, x10 + 200, ly1, ly0, mats["OutOfScale"])
    _text("HorsEchelle_Texte", (hx0, y10 + 230, 60), "HORS ÉCHELLE (valeurs impossibles)", 18, (255, 140, 110),
          folder="Données/Axes")

    # Rangées des valeurs manquantes
    mx, _ = _cloud(-2.4, 0)
    _floor_strip("Manquantes_Eau", mx - 30, mx + 30, y0 - 100, y10 + 100, mats["MissingRow"])
    _, my = _cloud(0, -2.4)
    _floor_strip("Manquantes_Lumiere", x0 - 100, x10 + 100, my - 30, my + 30, mats["MissingRow"])
    _text("Manquantes_Texte", (mx - 20, y10 + 100, 50), "« ? » eau manquante", 16, (255, 200, 90), folder="Données/Axes")
    _text("Manquantes_Texte_Lumiere", (x0 - 160, my, 50), "« ? » lumière manquante", 16, (255, 200, 90), folder="Données/Axes")


def build_split_machine(blueprints, mats, sounds, room, builder):
    """Machine de découpage, son levier, et la porte vers la Forge (dans le mur d'entrée du hall)."""
    door = _spawn(blueprints["LabDoor"].generated_class(), (HALL_MIN_X - WALL / 2, 0, 0), FACE_PLAYER, "PorteForge", "Données")
    door.set_editor_property("builder", builder)
    door.set_editor_property("open_on_training_success", False)

    machine = _spawn(unreal.NFSplitMachine, (SPLIT_X, SPLIT_Y, 0), FACE_PLAYER, "MachineDecoupage", "Données")
    machine.set_editor_property("data_room", room)
    machine.set_editor_property("builder", builder)
    machine.set_editor_property("forge_door", door)
    machine.set_editor_property("body_material", mats["Pillar"])
    machine.set_editor_property("belt_material", mats["Console"])
    machine.set_editor_property("item_material", mats["Neuron"])
    if "S_NF_DoorMove" in sounds:
        machine.set_editor_property("start_sound", sounds["S_NF_DoorMove"])
    if "S_NF_Validation" in sounds:
        machine.set_editor_property("done_sound", sounds["S_NF_Validation"])

    lever = _spawn(unreal.NFSplitLever, (SPLIT_LEVER_X, SPLIT_LEVER_Y, 0), FACE_PLAYER, "LevierDecoupage", "Données")
    lever.set_editor_property("machine", machine)
    lever.set_editor_property("body_material", mats["Pillar"])
    lever.set_editor_property("handle_material", mats["Module"])
    if "S_NF_Click" in sounds:
        lever.set_editor_property("pull_sound", sounds["S_NF_Click"])

    for k in range(24):
        angle = 2 * math.pi * k / 24
        _box("Anneau_Decoupage_{}".format(k), (SPLIT_X + 260 * math.cos(angle) * 0.6, SPLIT_Y + 520 * math.sin(angle), 1.5),
             (30, 3, 1), mats["TrimSoft"], "Données")
    _spot_light("Spot_Decoupage", (SPLIT_X - 350, SPLIT_Y, DATA_HEIGHT - 30), -60.0, 2200.0, 1100.0, 25.0, 45.0, (0.9, 0.95, 1.0))
    _text("Porte_Forge_Titre", (HALL_MIN_X - WALL - 3, 0, 380), "VERS LA FORGE", 26, (140, 220, 255), folder="Données")
    _text("Porte_Forge_Sous", (HALL_MIN_X - WALL - 3, 0, 345), "S'ouvre quand les données sont propres et découpées", 12,
          (190, 210, 230), folder="Données")
    return machine


def build_data_room(mats, sounds):
    """Salle des données : nuage de capsules, recycleur, scanner, panneaux. Renvoie la salle."""
    build_data_room_structure(mats)
    build_data_cloud_axes(mats)

    room = _spawn(unreal.NFDataRoom, (CLOUD_ORIGIN_X, CLOUD_ORIGIN_Y, 0), 0.0, "SalleDesDonnees", "Données")
    room.set_editor_property("cell_size", CLOUD_CELL)
    room.set_editor_property("capsule_material", mats["DataCapsule"])
    if "S_NF_FloorPress" in sounds:
        room.set_editor_property("defect_removed_sound", sounds["S_NF_FloorPress"])
    if "S_NF_Failure" in sounds:
        room.set_editor_property("good_data_thrown_sound", sounds["S_NF_Failure"])
    # Panneau des compteurs : suspendu au-dessus du nuage, face à l'entrée
    board_x = BOARD_DATA_X - CLOUD_ORIGIN_X
    for name, z in (("board_title", 520), ("board_counters", 462), ("board_detail", 405)):
        room.get_editor_property(name).set_relative_location(_vec(board_x, -CLOUD_ORIGIN_Y, z), False, False)
    _box("Panneau_Compteurs", (BOARD_DATA_X + 6, 0, 455), (4, 1050, 200), mats["Console"], "Données")
    _frame("Cadre_Compteurs", BOARD_DATA_X + 4, 0, 455, 1070, 210, mats)

    recycler = _spawn(unreal.NFDataRecycler, (RECYCLER_X, RECYCLER_Y, 0), 90.0, "Recycleur", "Données")
    recycler.set_editor_property("body_material", mats["Pillar"])
    recycler.set_editor_property("glow_material", mats["RecyclerGlow"])
    for k in range(20):
        angle = 2 * math.pi * k / 20
        _box("Anneau_Recycleur_{}".format(k), (RECYCLER_X + 190 * math.cos(angle), RECYCLER_Y + 190 * math.sin(angle), 1.5),
             (40, 3, 1), mats["RecyclerGlow"], "Données")
    _spot_light("Spot_Recycleur", (RECYCLER_X - 200, RECYCLER_Y - 300, DATA_HEIGHT - 30), -70.0, 1500.0, 900.0, 20.0, 38.0,
                (1.0, 0.75, 0.5), yaw=55.0)

    _box("Socle_Scanner", (SCANNER_X, SCANNER_Y, 50), (60, 60, 100), mats["Pillar"], "Données")
    _trim("Socle_Scanner_Lisere", (SCANNER_X, SCANNER_Y, 101), (64, 64, 2), mats, folder="Données")
    scanner = _spawn(unreal.NFDataScanner, (SCANNER_X, SCANNER_Y, 112), 0.0, "Scanner", "Données")
    scanner.set_editor_property("body_material", mats["Module"])
    scanner.set_editor_property("beam_material", mats["ScannerBeam"])
    _text("Scanner_Titre", (SCANNER_X - 40, SCANNER_Y, 175), "SCANNER", 20, (255, 225, 90), folder="Données")
    _text("Scanner_Aide", (SCANNER_X - 40, SCANNER_Y, 150), "Prenez-le (main gauche) et visez le nuage :\nles résultats suspects clignotent", 11,
          (220, 215, 190), folder="Données")
    _spot_light("Spot_Scanner", (SCANNER_X - 150, SCANNER_Y, DATA_HEIGHT - 30), -75.0, 1000.0, 700.0, 15.0, 30.0, (1.0, 0.95, 0.8))

    # Mode d'emploi de la salle, à gauche du joueur, derrière le scanner
    hx, hy = -4300.0, -1000.0
    _box("Aide_Donnees_Panneau", (hx + 6, hy, 285), (4, 560, 430), mats["Console"], "Données/Aide")
    _frame("Aide_Donnees_Cadre", hx + 4, hy, 285, 580, 450, mats)
    lines = [
        ("1. LES DONNÉES DE LA SERRE", 20, (140, 220, 255)),
        ("Chaque capsule est une expérience :", 13, (220, 230, 240)),
        ("vert = la plante a survécu, rouge = elle est morte.", 13, (220, 230, 240)),
        ("Visez une capsule pour lire sa fiche.", 13, (220, 230, 240)),
        ("NETTOYEZ : jetez au recycleur", 16, (255, 200, 120)),
        ("- les capsules hors des axes (valeurs impossibles)", 12, (230, 220, 200)),
        ("- les capsules grises « ? » (valeurs manquantes)", 12, (230, 220, 200)),
        ("- une capsule de chaque doublon (deux superposées)", 12, (230, 220, 200)),
        ("- les étiquettes fausses (le scanner les fait clignoter)", 12, (230, 220, 200)),
        ("Scanner dans la main gauche (clic droit / F pour le reposer),", 12, (255, 225, 120)),
        ("capsule dans la main droite (E pour la jeter).", 12, (255, 225, 120)),
        ("Attention : ne jetez pas les bonnes données !", 13, (255, 150, 120)),
        ("DÉCOUPEZ : la machine, près de la porte de la Forge", 16, (255, 200, 120)),
    ]
    z = 475
    for i, (text, size, color) in enumerate(lines):
        _text("Aide_Donnees_{}".format(i), (hx, hy, z), text, size, color, folder="Données/Aide")
        z -= 30 if size < 16 else 36

    for i, x in enumerate((DATA_MIN_X + 500, (DATA_MIN_X + HALL_MIN_X) / 2, HALL_MIN_X - 400)):
        for j, y in enumerate((-750, 750)):
            _point_light("Lumiere_Donnees_{}_{}".format(i, j), (x, y, DATA_HEIGHT - 60), 2200.0, 1500.0, (0.75, 0.85, 1.0),
                         shadows=False)
    _spot_light("Spot_Nuage", (CLOUD_ORIGIN_X + 500, CLOUD_ORIGIN_Y + 500 - 700, DATA_HEIGHT - 20), -65.0, 3000.0, 1600.0, 35.0, 55.0,
                (0.8, 0.9, 1.0), yaw=90.0)
    return room


def build_level(blueprints, mats, sounds=None):
    """Recrée L_Lab, construit tout le hall et l'enregistre."""
    if eal.does_asset_exist(LEVEL_PATH):
        eal.delete_asset(LEVEL_PATH)
    if not les.new_level(LEVEL_PATH):
        raise RuntimeError("Création du niveau impossible : " + LEVEL_PATH)

    build_hall(mats)
    build_architecture(mats)
    build_lighting()
    builder = build_gameplay(blueprints, mats, sounds or {})
    build_workshop(mats)
    build_help_panel(mats)
    build_holograms(mats, builder)
    build_greenhouse(mats, sounds or {}, builder)
    room = build_data_room(mats, sounds or {})
    build_split_machine(blueprints, mats, sounds or {}, room, builder)

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", blueprints["GameMode"].generated_class())

    if not les.save_current_level():
        raise RuntimeError("Enregistrement du niveau impossible")
    return builder
