extends RefCounted

static var limit: int = Startup.max_items

static func _static_init():
	Engine.set_meta("compiled_deferred_count", int(Engine.get_meta("compiled_deferred_count", 0)) + 1)

static func scene_entry():
	const ENTRIES = [{"entry": SceneStartup.ENTRY}]
	var read_entry := func(): return ENTRIES[0].entry
	if ENTRIES.is_read_only() and ENTRIES[0].is_read_only():
		return read_entry.call()
	return null
