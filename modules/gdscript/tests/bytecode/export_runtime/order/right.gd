extends RefCounted

static func _static_init():
	var order: Array = Engine.get_meta("compiled_sibling_order", [])
	order.append("right")
	Engine.set_meta("compiled_sibling_order", order)
