extends "res://startup.gd"

const ENTRY = preload("res://scene_data.tres")

static func _static_init():
	Engine.set_meta("compiled_scene_initialized", true)

func item_count(_resource = preload("res://scene_data.tres")) -> int:
	return max_items
