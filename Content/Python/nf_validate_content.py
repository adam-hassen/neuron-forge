"""Neuron Forge - vérifie le contenu généré par nf_build_all.py (à lancer dans un nouveau processus).

Contrôle que les réglages ont bien été enregistrés : materials et sons des Blueprints,
acteurs du niveau L_Lab et leurs références à l'holotable, GameMode du niveau.
Rapport : Saved/nf_validate_report.txt (dernière ligne : RÉSULTAT OK / ÉCHEC).
"""
import os

import unreal

eal = unreal.EditorAssetLibrary
BP = "/Game/NeuronForge/Blueprints/"
lines = []
failures = []


def check(label, condition, detail=""):
    lines.append("[{}] {}{}".format("OK" if condition else "ÉCHEC", label, (" : " + str(detail)) if detail else ""))
    if not condition:
        failures.append(label)


def cdo_of(name):
    bp = eal.load_asset(BP + name)
    check("Blueprint " + name + " existe", bp is not None)
    return unreal.get_default_object(bp.generated_class()) if bp else None


def material_name(cdo, component_property):
    component = cdo.get_editor_property(component_property)
    material = component.get_material(0)
    return material.get_name() if material else None


def asset_name(obj):
    return obj.get_name() if obj else None


# --- Blueprints ------------------------------------------------------------

expected_materials = {
    "BP_NF_NetworkBuilder": {"table_mesh": "MI_NF_Table", "neuron_instances": "MI_NF_Neuron", "connection_instances": "MI_NF_Connection"},
    "BP_NF_ConfigButton": {"mesh": "MI_NF_Button"},
    "BP_NF_FloorButton": {"base_mesh": "MI_NF_FloorBase", "plate_mesh": "MI_NF_FloorPlate"},
    "BP_NF_StatusDisplay": {"screen_mesh": "MI_NF_Screen"},
    "BP_NF_LabDoor": {"frame_left": "MI_NF_DoorFrame", "frame_top": "MI_NF_DoorFrame", "panel_left": "MI_NF_DoorPanel", "panel_right": "MI_NF_DoorPanel"},
}
expected_sounds = {
    "BP_NF_NetworkBuilder": {"training_start_sound": "S_NF_TrainingStart", "training_failed_sound": "S_NF_Failure"},
    "BP_NF_ConfigButton": {"click_sound": "S_NF_Click"},
    "BP_NF_FloorButton": {"press_sound": "S_NF_FloorPress"},
    "BP_NF_LabDoor": {"validation_sound": "S_NF_Validation", "door_move_sound": "S_NF_DoorMove"},
    "BP_NF_ExitTrigger": {"completion_sound": "S_NF_LevelComplete"},
}

for bp_name, components in expected_materials.items():
    cdo = cdo_of(bp_name)
    if cdo:
        for component, expected in components.items():
            actual = material_name(cdo, component)
            check("{}.{} -> {}".format(bp_name, component, expected), actual == expected, actual)

for bp_name, props in expected_sounds.items():
    cdo = cdo_of(bp_name)
    if cdo:
        for prop, expected in props.items():
            actual = asset_name(cdo.get_editor_property(prop))
            check("{}.{} -> {}".format(bp_name, prop, expected), actual == expected, actual)

character = cdo_of("BP_NF_Character")
if character:
    arms = character.get_editor_property("researcher_arms")
    names = [arms.get_material(i).get_name() if arms.get_material(i) else None for i in range(2)]
    check("Bras du personnage : mains de chercheur sur les 2 slots", names == ["MI_NF_ResearcherArms"] * 2, names)
    gloves = unreal.MaterialEditingLibrary.get_material_instance_scalar_parameter_value(
        eal.load_asset("/Game/NeuronForge/Materials/MI_NF_ResearcherArms"), "GloveAmount")
    check("Gants désactivés par défaut", gloves == 0.0, gloves)
    template = eal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    check("Material d'origine du template intact",
          template.get_editor_property("materials")[0].get_editor_property("material_interface").get_name() == "MI_Manny_01_New")

gm = cdo_of("BP_NF_GameMode")
if gm:
    pawn = gm.get_editor_property("default_pawn_class")
    check("BP_NF_GameMode.default_pawn_class -> BP_NF_Character", pawn is not None and pawn.get_name() == "BP_NF_Character_C", pawn)

for sound in ["S_NF_Validation", "S_NF_Click", "S_NF_DoorMove"]:
    wave = eal.load_asset("/Game/NeuronForge/Audio/" + sound)
    check("Son {} importé".format(sound), wave is not None and wave.get_editor_property("duration") > 0,
          wave.get_editor_property("duration") if wave else None)

# --- Niveau ----------------------------------------------------------------

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
check("Chargement de L_Lab", les.load_level("/Game/NeuronForge/Maps/L_Lab"))

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()


def of_class(class_name):
    return [a for a in actors if a.get_class().get_name() == class_name]


builders = of_class("BP_NF_NetworkBuilder_C")
check("1 holotable", len(builders) == 1, len(builders))
builder = builders[0] if builders else None

forges = of_class("NFForge")
check("1 Forge", len(forges) == 1, len(forges))
if forges:
    check("La Forge pointe vers l'holotable", forges[0].get_editor_property("builder") == builder)
curves = of_class("NFLearningCurves")
check("1 panneau de courbes d'apprentissage relié à l'holotable", len(curves) == 1 and curves[0].get_editor_property("builder") == builder)
if curves:
    check("Les courbes ont leur material de graphique", curves[0].get_editor_property("chart_material") is not None)
notebooks = of_class("NFLabNotebook")
check("1 carnet du labo", len(notebooks) == 1, len(notebooks))
if notebooks:
    check("Le carnet a son material de graphique", notebooks[0].get_editor_property("chart_material") is not None)
pots = of_class("NFPlantPot")
check("1 pot de plante", len(pots) == 1, len(pots))
controls = of_class("NFPlantControl")
check("2 commandes du pot (arrosage, lampe)", len(controls) == 2, len(controls))
if pots and controls:
    check("Les commandes pilotent le pot", all(c.get_editor_property("pot") == pots[0] for c in controls))
levers = of_class("NFLever")
check("1 levier", len(levers) == 1, len(levers))
modules = of_class("NFLayerModule")
check("4 modules de couche", len(modules) == 4, len(modules))
pieces = of_class("NFPiece")
orbs = [p for p in pieces if p.get_editor_property("piece_type") == unreal.NFPieceType.NEURON_ORB]
crystals = [p for p in pieces if p.get_editor_property("piece_type") == unreal.NFPieceType.ACTIVATION_CRYSTAL]
check("20 orbes-neurones", len(orbs) == 20, len(orbs))
check("8 cristaux d'activation", len(crystals) == 8, len(crystals))
check("Les 4 activations sont disponibles",
      len(set(str(c.get_editor_property("activation")) for c in crystals)) == 4)
check("Les pièces ont un material", all(p.get_editor_property("body_material") for p in pieces + modules))

for class_name in ["BP_NF_FloorButton_C", "BP_NF_StatusDisplay_C"]:
    found = of_class(class_name)
    check("1 " + class_name, len(found) == 1, len(found))
    if found:
        check(class_name + " pointe vers l'holotable", found[0].get_editor_property("builder") == builder)

check("1 zone de sortie", len(of_class("BP_NF_ExitTrigger_C")) == 1)
exits = of_class("BP_NF_ExitTrigger_C")
if exits:
    check("La sortie est au fond de la serre", exits[0].get_actor_location().x > 4000, exits[0].get_actor_location().x)
greenhouses = of_class("NFGreenhouse")
check("1 serre", len(greenhouses) == 1, len(greenhouses))
plants = of_class("NFGreenhousePlant")
check("36 plantes dans la serre", len(plants) == 36, len(plants))
grid = sorted((p.get_editor_property("water"), p.get_editor_property("light")) for p in plants)
check("Grille eau x lumière 0..10 par pas de 2",
      grid == sorted((float(w), float(l)) for w in range(0, 11, 2) for l in range(0, 11, 2)))
if greenhouses:
    gh = greenhouses[0]
    check("La serre pointe vers l'holotable", gh.get_editor_property("builder") == builder)
    check("La serre connaît ses 36 plantes", len(gh.get_editor_property("plants")) == 36)
    check("Ambiance de la serre en boucle", gh.get_editor_property("ambient_sound") is not None
          and gh.get_editor_property("ambient_sound").get_editor_property("looping"))
    check("Son de pousse", asset_name(gh.get_editor_property("grow_sound")) == "S_NF_Grow")
sprinklers = of_class("NFSprinklerRow")
check("6 rampes d'arrosage", len(sprinklers) == 6, len(sprinklers))
check("1 essaim de lucioles", len(of_class("NFFireflies")) == 1)
check("Plus de couloir", not [a for a in actors if a.get_actor_label().startswith("Couloir")])
check("1 PlayerStart", len(of_class("PlayerStart")) == 1)
starts = of_class("PlayerStart")
if starts:
    check("Le joueur commence dans la salle des données", starts[0].get_actor_location().x < -2300, starts[0].get_actor_location().x)
rooms = of_class("NFDataRoom")
check("1 salle des données", len(rooms) == 1, len(rooms))
if rooms:
    check("Les capsules ont leur material", rooms[0].get_editor_property("capsule_material") is not None)
    check("Seuil de nettoyage : 3 défauts au plus", rooms[0].get_editor_property("max_remaining_defects") == 3)
check("1 recycleur", len(of_class("NFDataRecycler")) == 1)
machines = of_class("NFSplitMachine")
check("1 machine de découpage", len(machines) == 1, len(machines))
doors = of_class("BP_NF_LabDoor_C")
check("2 portes (Forge, serre)", len(doors) == 2, len(doors))
if machines:
    m = machines[0]
    check("La machine connaît la salle, l'holotable et la porte de la Forge",
          m.get_editor_property("data_room") is not None and m.get_editor_property("builder") == builder
          and m.get_editor_property("forge_door") is not None)
    forge_door = m.get_editor_property("forge_door")
    if forge_door:
        check("La porte de la Forge ne s'ouvre pas sur l'entraînement", not forge_door.get_editor_property("open_on_training_success"))
        check("La porte de la Forge est dans le mur d'entrée du hall", forge_door.get_actor_location().x < -2200)
levers = of_class("NFSplitLever")
check("1 levier de découpage relié à la machine", len(levers) == 1 and machines and levers[0].get_editor_property("machine") == machines[0])
scanners = of_class("NFDataScanner")
check("1 scanner", len(scanners) == 1)
if scanners:
    check("Le scanner a son faisceau", scanners[0].get_editor_property("beam_material") is not None)
check("Lumières présentes", len(of_class("PointLight")) >= 8, len(of_class("PointLight")))

game_mode = world.get_world_settings().get_editor_property("default_game_mode")
check("GameMode du niveau -> BP_NF_GameMode", game_mode is not None and game_mode.get_name() == "BP_NF_GameMode_C", game_mode)

lines.append("Total acteurs : {}".format(len(actors)))
lines.append("RÉSULTAT " + ("OK" if not failures else "ÉCHEC ({} problème(s))".format(len(failures))))

with open(os.path.join(unreal.Paths.project_saved_dir(), "nf_validate_report.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
