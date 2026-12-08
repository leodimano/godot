@tool
extends RefCounted

const PEER = preload("res://autoload.gd")
const MARKER = preload("res://marker.tres")

static func _static_init():
	push_error("The export compiler must not run project static initializers.")

static func answer() -> int:
	return 42

static func get_autoload() -> Node:
	return MustNotRun
