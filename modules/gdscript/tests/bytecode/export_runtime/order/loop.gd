class_name CompiledExportLoop extends MainLoop

func _initialize():
	var path := "res://order/recover.gd"
	var error := ResourceLoader.load_threaded_request(path)
	var script = ResourceLoader.load_threaded_get(path) if error == OK else null
	if script and script.can_instantiate():
		print("CUSTOM_LOOP ", script.results)

func _process(_delta: float) -> bool:
	return true
