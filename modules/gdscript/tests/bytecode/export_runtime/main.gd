extends Control

const Peer = preload("res://peer.gd")
const FIRST_DATA = Peer.DATA
const DATA = preload("res://data.tres")
const WIDE_INTEGER: int = 0x123456789abcdef
static var peer_limit: int = Peer.limit
var failures: Array[String] = []
var async_check_completed := false
var early_startup: Node = Startup

func check(condition: bool, message: String):
	if not condition:
		failures.append(message)

@rpc("any_peer", "call_local")
func echo(value: int) -> int:
	return value

func check_portable_values():
	var wide: int = WIDE_INTEGER
	check((wide >> 32) == 0x1234567, "64-bit integer on target")
	var packed := PackedInt64Array([wide, -wide])
	check(packed[0] == wide and packed[1] == -wide, "packed 64-bit values")
	var lookup: Dictionary[int, Vector2] = {wide: Vector2(3.0, 4.0)}
	check(lookup[wide].length() == 5.0, "typed dictionary and builtin call")
	position = lookup[wide]
	check(position == Vector2(3.0, 4.0), "native property binding")
	var dynamic: Variant = 0
	for index in 3:
		dynamic += wide
	check(dynamic == wide * 3, "runtime operator cache")
	var transform := Transform2D(0.0, position)
	var point := Vector2(float(packed.size()), 1.0)
	check(transform * point == Vector2(5.0, 5.0), "runtime math constructor and operator")
	# Runtime operands keep the exporter from folding native formatting checks.
	var format_values: Array = ["value", packed.size()]
	check("%s/layer_%d" % format_values == "value/layer_2", "sequential format indices")
	check("%2$d %1$s" % format_values == "2 value", "positional format indices")
	check("%2$d %s %d" % format_values == "2 value 2", "mixed format indices")
	var width_values: Array = [6, packed.size(), position.x - 0.75]
	check("%*.*f" % width_values == "  2.25", "dynamic format width and precision")

func check_async_override(subject: Peer.AsyncBase) -> void:
	@warning_ignore("redundant_await")
	var value := await subject.value()
	var next := echo(value) + 1
	var bound := echo.bind(next)
	check(bound.call() == 42, "typed temporary after async override")
	async_check_completed = true

func _ready():
	for attempt in 2:
		var game = load("res://order/game.gd")
		check(game != null and game.PLAYER != null, "scene preload with owner type")
		if game and game.PLAYER:
			var player = game.PLAYER.instantiate()
			check(player.get_script() != null and player.get_script().can_instantiate(), "scene root script with owner type")
			player.free()
	check(load("res://order/derived.gd") != null, "load derived class")
	var base = load("res://order/base.gd")
	check(base.owner_id == base.get_instance_id(), "static initializer loads its own script")
	check(Engine.get_meta("compiled_inheritance_order", []) == ["base", "base inner", "derived", "child", "grandchild"], "base and inner class initialization order")
	check(Engine.has_meta("compiled_loader_created"), "custom loader before autoloads")
	check(FIRST_DATA.value == 41 and Engine.get_meta("compiled_resource_order") == [41, 40], "external and local resource preload order")
	if "--right-first" in OS.get_cmdline_user_args():
		check(load("res://order/consumer.gd") != null, "load consumer")
		check(Engine.get_meta("compiled_sibling_order") == ["right", "left"], "consumer requests right first")
	else:
		check(load("res://order/library.gd") != null, "load library")
		check(Engine.get_meta("compiled_sibling_order") == ["left", "right"], "library requests left first")
	check(peer_limit == 17, "static preload dependency before main")
	check(not Engine.has_meta("compiled_deferred_count"), "unused script has not initialized")
	var deferred_script = load("res://deferred.gd")
	check(deferred_script.scene_entry() == SceneStartup.ENTRY, "scene constant in a local constant and closure")
	check(deferred_script.limit == 17, "dynamic load sees the autoload")
	check(deferred_script == load("res://deferred.gd") and Engine.get_meta("compiled_deferred_count") == 1, "one static initialization")
	check(not Engine.get_meta("compiled_scene_was_early") and Engine.has_meta("compiled_scene_initialized"), "scene type lookup does not start a later autoload")
	check(Startup.later_scene_method() == 17, "call the later scene after startup")
	check(Startup.later_scene_resource() == SceneStartup.ENTRY and Startup.later_scene_default() == SceneStartup.ENTRY, "scene resource in an early script and its method default")
	check(SceneStartup == get_node("/root/SceneStartup"), "scene autoload")
	check(Startup == get_node("/root/Startup") and early_startup == Startup, "script autoload before ready")
	check(get_node("/root/LocalScene") != SceneStartup, "separate scene instances")
	if "--extra-singleton" in OS.get_cmdline_user_args():
		check(ProjectSettings.get_setting("autoload/LocalScene") == "*res://startup.tscn", "extra runtime singleton")
		check(get_node("/root/LocalScene").get_index() < Startup.get_index(), "extra singleton starts first")
	else:
		check(ProjectSettings.get_setting("autoload/LocalScene") == "res://startup.tscn", "original autoload settings")
	Startup.visualize = true
	check(Startup.is_visible_in_test() and Peer.can_visualize(), "autoload method and static peer read")
	var scene_flag := SceneStartup.is_visible_in_test()
	check(not scene_flag, "typed scene autoload method")
	var native_class = Node
	var node: Node = native_class.new()
	check(node.get_class() == "Node" and DATA.get_script() == CompiledExportData and OK == 0, "global classes and constant")
	node.free()
	@warning_ignore("missing_await")
	check_async_override(Peer.AsyncBase.new())
	check(async_check_completed, "synchronous typed base call")
	async_check_completed = false
	var async_subject := Peer.AsyncDerived.new()
	@warning_ignore("missing_await")
	check_async_override(async_subject)
	check(not async_check_completed, "async override suspends")
	async_subject.released.emit()
	check(async_check_completed, "async override resumes")
	check_portable_values()
	check(Engine.get_meta("compiled_autoload_ready", false), "autoload")
	check(Engine.get_meta("compiled_static_ready", false), "static initializer")
	check(Peer.initial_value == 7, "fresh static value")
	check(Peer.answer() == 42, "closure")
	check(Peer.Inner.new().value() == 3, "inner class")
	check(Peer.VALUES.is_typed() and Peer.VALUES.is_read_only(), "typed constant")
	check(DATA.value == 40, "scripted resource")
	check(load("res://peer.gd") == Peer, "logical remap identity")
	check(echo(42) == 42, "RPC function")
	var compiled: bool = get_script().get_source_code().is_empty()
	if "--verify-source" in OS.get_cmdline_user_args():
		check(not compiled, "source project")
		print("SOURCE_EXPORT_CHECK ", JSON.stringify(failures))
		get_tree().quit(0 if failures.is_empty() else 1)
	if "--verify" in OS.get_cmdline_user_args() or OS.has_feature("web"):
		check(compiled, "main script still contains source")
		var peer_script: Script = Peer
		check(peer_script.get_source_code().is_empty(), "peer script still contains source")
		check(DATA.get_script().get_source_code().is_empty(), "resource script still contains source")
		print("COMPILED_EXPORT_RESULT ", JSON.stringify({"failures": failures, "compiled": compiled, "architecture": Engine.get_architecture_name()}))
		if not OS.has_feature("web"):
			get_tree().quit(0 if failures.is_empty() else 1)
	$Title.text = "Precompiled GDScript"
	$Details.text = "Runtime checks: " + ("passed" if failures.is_empty() else str(failures))
	$Details.text += "\n" + ("Running precompiled VM code" if compiled else "Editor source preview")
	$Details.text += "\n\nProject > Export > Script > Precompiled GDScript"
