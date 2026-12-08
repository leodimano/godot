class_name CompiledExportLoader extends ResourceFormatLoader

func _init():
	Engine.set_meta("compiled_loader_created", true)
	if "--verify-loader" in OS.get_cmdline_user_args():
		print("INDEPENDENT_LOADER_READY")
