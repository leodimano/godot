extends RefCounted

static var results: Array[bool] = []

static func _static_init():
	for attempt in 2:
		var path := "res://order/global_user.gd"
		var script = load(path)
		results.append(script != null)
		results.append(script != null and script.can_instantiate())
	var missing := "res://order/absent.gd"
	results.append(load(missing) == null)
