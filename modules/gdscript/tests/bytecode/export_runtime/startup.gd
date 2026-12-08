extends Node

var visualize := false
var max_items := 17

func later_scene() -> Node:
	return SceneStartup

func later_scene_method():
	return SceneStartup.item_count()

func later_scene_resource():
	return SceneStartup.ENTRY

func later_scene_default(resource = SceneStartup.ENTRY):
	return resource

func _init():
	if not Engine.has_meta("compiled_autoload_ready"):
		Engine.set_meta("compiled_scene_was_early", Engine.has_meta("compiled_scene_initialized") or Engine.has_meta("compiled_data_initialized"))
	Engine.set_meta("compiled_autoload_ready", true)

func is_visible_in_test() -> bool:
	return visualize
