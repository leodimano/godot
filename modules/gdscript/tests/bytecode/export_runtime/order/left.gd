extends RefCounted

static func _static_init():
	var order: Array = Engine.get_meta("compiled_sibling_order", [])
	order.append("left")
	Engine.set_meta("compiled_sibling_order", order)
