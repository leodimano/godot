extends RefCounted

static var owner_id: int

static func _static_init():
	var path := "res://order/base.gd"
	var owner = load(path)
	owner_id = owner.get_instance_id() if owner else 0
	Engine.set_meta("compiled_inheritance_order", ["base"])

class Inner:
	static func _static_init():
		Engine.get_meta("compiled_inheritance_order").append("base inner")
