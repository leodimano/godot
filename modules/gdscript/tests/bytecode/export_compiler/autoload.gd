extends Node

func _init():
	push_error("The export compiler must not instantiate game autoloads.")

func item_count() -> int:
	return 17
