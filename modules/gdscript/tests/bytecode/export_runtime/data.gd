class_name CompiledExportData
extends Resource

static func _static_init():
	Engine.set_meta("compiled_data_initialized", true)

@export var value: int:
	set(new_value):
		value = new_value
		var order: Array = Engine.get_meta("compiled_resource_order", [])
		order.append(value)
		Engine.set_meta("compiled_resource_order", order)
