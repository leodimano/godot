extends "res://order/base.gd"

static func _static_init():
	Engine.get_meta("compiled_inheritance_order").append("derived")

class Child:
	static func _static_init():
		Engine.get_meta("compiled_inheritance_order").append("child")

	class Grandchild:
		static func _static_init():
			Engine.get_meta("compiled_inheritance_order").append("grandchild")
