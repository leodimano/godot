/**************************************************************************/
/*  test_gdscript_bytecode_reader.h                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#ifdef TOOLS_ENABLED

#include "../editor/gdscript_bytecode_image_writer.h"
#include "../editor/gdscript_bytecode_writer.h"
#include "../gdscript_bytecode_reader.h"
#include "../gdscript_cache.h"
#include "../gdscript_compilation_context.h"

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/os/os.h"
#include "tests/test_macros.h"
#include "tests/test_utils.h"

struct TestGDScriptBytecodeReaderInternalsAccessor {
	static bool has_graph(const String &p_bundle) {
		return GDScriptBytecodeReader::pending_graphs.has(p_bundle);
	}

	static void check_image(const String &p_bundle, bool p_loaded) {
		const auto &graph = *GDScriptBytecodeReader::pending_graphs.get(p_bundle).ptr();
		CHECK((graph.image.buffer.ptr() != nullptr) == p_loaded);
		CHECK((graph.image.atoms.ptr() != nullptr) == p_loaded);
		if (!p_loaded) {
			CHECK(graph.containers.is_empty());
			CHECK(graph.container_states.is_empty());
			CHECK(graph.container_data.get_type() == Variant::NIL);
		}
	}

	static void check_request_scope(const String &p_bundle, const String &p_root) {
		auto &graph = *GDScriptBytecodeReader::pending_graphs.get(p_bundle).ptr();
		const bool previous = graph.valid;
		CHECK(previous);
		graph.valid = false; // An enclosing load has already failed.
		CHECK(GDScriptBytecodeReader::request_script(graph.roots[p_root], graph) == OK);
		CHECK_FALSE(graph.valid);
		graph.valid = previous;
	}
};

namespace GDScriptTests {

class BytecodeReaderFixture {
public:
	String source_path;
	String output_path;
	String resource_path;
	Ref<GDScript> source;

	BytecodeReaderFixture() {
		static uint64_t sequence = 0;
		const String stem = "gdscript_reader_" + uitos(++sequence);
		source_path = TestUtils::get_temp_path(stem + ".gd");
		output_path = TestUtils::get_temp_path(stem + ".gdbc");
	}

	bool compile(const String &p_code) {
		GDScriptLanguage::get_singleton()->init();
		Ref<FileAccess> file = FileAccess::open(source_path, FileAccess::WRITE);
		if (file.is_null()) {
			return false;
		}
		file->store_string(p_code);
		file.unref();
		source = ResourceLoader::load(source_path);
		if (source.is_valid()) {
			resource_path = source->get_script_path();
		}
		return source.is_valid() && source->is_valid();
	}

	Error save() const {
		TypedArray<GDScript> scripts;
		scripts.push_back(source);
		return GDScriptBytecodeWriter::save_scripts(scripts, output_path);
	}

	~BytecodeReaderFixture() {
		if (!resource_path.is_empty()) {
			GDScriptCache::remove_script(resource_path);
		}
		if (FileAccess::exists(source_path + ".remap")) {
			DirAccess::remove_absolute(source_path + ".remap");
		}
		if (FileAccess::exists(source_path)) {
			DirAccess::remove_absolute(source_path);
		}
		if (FileAccess::exists(output_path)) {
			DirAccess::remove_absolute(output_path);
		}
	}
};

TEST_CASE("[GDScript][Bytecode] Reader executes restored functions without source compilation") {
	BytecodeReaderFixture fixture;
	REQUIRE(fixture.compile(R"(@static_unload
extends RefCounted
const ITEMS: Array[int] = [1, 2, 3]
const PAIR = {"left": ITEMS, "right": ITEMS}
static var generation: int = 7
class Child extends RefCounted:
	var score: int = 4
static func compute(offset: int) -> int:
	var operation = func(value: int) -> int: return value + offset
	return operation.call(3)
static func tick() -> int:
	return Engine.get_process_frames()
static func vector_x(value: Vector2) -> float:
	value.x += 2.0
	return value.x
)"));
	fixture.source->set("generation", 99);
	REQUIRE(fixture.save() == OK);
	const uint64_t before = GDScriptCompilationContext::get_source_pipeline_entries();
	Ref<GDScript> restored = GDScriptBytecodeReader::load(fixture.output_path);
	REQUIRE(restored.is_valid());
	if (restored.is_null()) {
		return;
	}
	CHECK(restored->is_valid());
	CHECK(restored != fixture.source);
	CHECK(restored->get("generation") == Variant(7));
	CHECK(fixture.source->get("generation") == Variant(99));
	CHECK(restored->call("compute", 10) == Variant(13));
	CHECK(restored->call("tick") == fixture.source->call("tick"));
	CHECK(restored->call("vector_x", Vector2(3, 4)) == Variant(5.0));
	const Array items = restored->get("ITEMS");
	const Dictionary pair = restored->get("PAIR");
	CHECK(items.is_read_only());
	CHECK(items.get_typed_builtin() == Variant::INT);
	CHECK(items.is_same_instance(pair["left"]));
	CHECK(items.is_same_instance(pair["right"]));
	Ref<GDScript> child = restored->get("Child");
	REQUIRE(child.is_valid());
	Ref<RefCounted> instance = child->call("new");
	REQUIRE(instance.is_valid());
	CHECK(instance->get("score") == Variant(4));
	CHECK(GDScriptCompilationContext::get_source_pipeline_entries() == before);
}

TEST_CASE("[GDScript][Bytecode] Reader preserves script and function RPC dictionaries") {
	BytecodeReaderFixture fixture;
	REQUIRE(fixture.compile("extends Node\n@rpc(\"any_peer\", \"call_local\", \"reliable\", 2)\nfunc announce(value: int):\n\tpass\n"));
	const Variant expected = fixture.source->get_rpc_config();
	REQUIRE(Dictionary(expected).size() == 1);
	REQUIRE(fixture.save() == OK);
	Ref<GDScript> restored = GDScriptBytecodeReader::load(fixture.output_path);
	REQUIRE(restored.is_valid());
	if (restored.is_null()) {
		return;
	}
	CHECK(restored->get_rpc_config() == expected);
	const Variant function_config = restored->get_member_functions()["announce"]->get_rpc_config();
	CHECK(function_config == fixture.source->get_member_functions()["announce"]->get_rpc_config());
	CHECK(Dictionary(function_config)["channel"] == Variant(2));
}

struct BytecodeResourcePathScope {
	String previous = TestProjectSettingsInternalsAccessor::resource_path();
	BytecodeResourcePathScope() {
		TestProjectSettingsInternalsAccessor::resource_path() = TestUtils::get_temp_path("").trim_suffix("/");
	}
	~BytecodeResourcePathScope() {
		TestProjectSettingsInternalsAccessor::resource_path() = previous;
	}
};

#ifdef THREADS_ENABLED
TEST_CASE("[GDScript][Bytecode] Reader publishes one graph through concurrent export remaps") {
	BytecodeResourcePathScope resource_path_scope;
	BytecodeReaderFixture peer;
	BytecodeReaderFixture root;
	REQUIRE(peer.compile("@static_unload\nextends RefCounted\nstatic func value() -> int:\n\treturn 11\n"));
	REQUIRE(root.compile("@static_unload\nextends RefCounted\nconst Peer = preload(\"" + peer.resource_path + "\")\nstatic func value() -> int:\n\treturn Peer.value() + 1\n"));
	REQUIRE(root.resource_path.begins_with("res://"));
	REQUIRE(peer.resource_path.begins_with("res://"));
	REQUIRE(root.save() == OK);
	for (const String &path : { root.source_path, peer.source_path }) {
		Ref<FileAccess> file = FileAccess::open(path + ".remap", FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("[remap]\npath=\"res://" + root.output_path.get_file() + "\"\n");
	}
	// Model separate compiler/runtime processes: do not leave writer-owned
	// resources in the shared ResourceCache. The language runner can already
	// have shut down GDScriptCache, making remove_script() alone a no-op.
	root.source->Resource::set_path(String());
	peer.source->Resource::set_path(String());
	GDScriptCache::remove_script(root.resource_path);
	GDScriptCache::remove_script(peer.resource_path);
	root.source.unref();
	peer.source.unref();
	REQUIRE_FALSE(ResourceCache::has(root.resource_path));
	REQUIRE_FALSE(ResourceCache::has(peer.resource_path));
	if (ResourceCache::has(root.resource_path) || ResourceCache::has(peer.resource_path)) {
		return; // Never let cached source scripts make this test pass vacuously.
	}
	CHECK(DirAccess::remove_absolute(root.source_path) == OK);
	CHECK(DirAccess::remove_absolute(peer.source_path) == OK);
	const uint64_t before = GDScriptCompilationContext::get_source_pipeline_entries();
	REQUIRE(ResourceLoader::load_threaded_request(root.resource_path, "GDScript", true) == OK);
	REQUIRE(ResourceLoader::load_threaded_request(peer.resource_path, "GDScript", true) == OK);
	Ref<GDScript> loaded_root = ResourceLoader::load_threaded_get(root.resource_path);
	Ref<GDScript> loaded_peer = ResourceLoader::load_threaded_get(peer.resource_path);
	REQUIRE(loaded_root.is_valid());
	REQUIRE(loaded_peer.is_valid());
	if (loaded_root.is_null() || loaded_peer.is_null()) {
		return;
	}
	CHECK(loaded_root->call("value") == Variant(12));
	CHECK(Ref<GDScript>(loaded_root->get("Peer")) == loaded_peer);
	CHECK(loaded_root->get_source_code().is_empty());
	CHECK(loaded_peer->get_source_code().is_empty());
	CHECK(ResourceLoader::load(root.resource_path) == loaded_root);
	CHECK(ResourceLoader::load(peer.resource_path) == loaded_peer);
	CHECK(GDScriptCompilationContext::get_source_pipeline_entries() == before);
}
#endif // THREADS_ENABLED

// Mutations need a small owning copy in tests only. The runtime reader never
// materializes the whole metadata document into Array/Dictionary objects.
static Variant copy_bytecode_test_metadata(const GDScriptBytecodeView &p_view) {
	if (p_view.get_type() == Variant::ARRAY) {
		Array result;
		for (const GDScriptBytecodeView &element : p_view) {
			result.push_back(copy_bytecode_test_metadata(element));
		}
		return result;
	}
	if (p_view.get_type() == Variant::DICTIONARY) {
		Dictionary result;
		for (const Variant &key : p_view.keys()) {
			result[key] = copy_bytecode_test_metadata(p_view[key]);
		}
		return result;
	}
	return p_view.scalar();
}

static bool write_reader_test_image(const Dictionary &p_data, const String &p_path) {
	GDScriptBytecodeImageWriter writer;
	Vector<uint8_t> bytes;
	if (writer.encode(p_data, bytes) != OK) {
		return false;
	}
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
	return file.is_valid() && file->store_buffer(bytes);
}

#ifdef THREADS_ENABLED
TEST_CASE("[GDScript][Bytecode] A waiting root checks whether the other load still owns the bundle") {
	struct Loader : ResourceFormatLoader {
		String bundle;
		String owner;
		String peer;
		String missing;
		Ref<ResourceLoader::LoadToken> owner_token;
		CacheMode owner_mode = CACHE_MODE_REUSE;
		SafeFlag in_preload;
		SafeFlag peer_returned;
		bool observed_waiter = false;
		Ref<Resource> owner_result;

		bool recognize_path(const String &p_path, const String &p_type) const override {
			return p_path == owner || p_path == peer || p_path == missing;
		}
		Ref<Resource> load(const String &p_path, const String &, Error *r_error, bool, float *, CacheMode p_mode) override {
			if (p_path == missing) {
				const int refs = owner_token->get_reference_count();
				// A registered task waits for the owner. An unregistered task
				// returns immediately, so hold its owner until the peer returns.
				auto waiter_observed = [&]() {
					return owner_token->task_if_unregistered ? peer_returned.is_set() : owner_token->get_reference_count() > refs;
				};
				in_preload.set();
				const uint64_t deadline = OS::get_singleton()->get_ticks_msec() + 5000;
				while (!waiter_observed() && OS::get_singleton()->get_ticks_msec() < deadline) {
					Thread::yield();
				}
				observed_waiter = waiter_observed();
				*r_error = ERR_FILE_NOT_FOUND;
				return Ref<Resource>();
			}
			if (p_path == owner) {
				owner_token = ResourceLoader::_get_current_load_token();
			}
			Ref<GDScript> result = GDScriptBytecodeReader::load_resource(bundle, p_path, p_mode == CACHE_MODE_REUSE);
			if (p_path == peer) {
				peer_returned.set();
			}
			*r_error = result.is_valid() ? OK : ERR_FILE_CORRUPT;
			return result;
		}
	};
	BytecodeReaderFixture fixture;
	REQUIRE(fixture.compile("extends RefCounted\nstatic func value(): return 11\n"));
	REQUIRE(fixture.save() == OK);
	GDScriptBytecodeImage image;
	REQUIRE(image.open(FileAccess::get_file_as_bytes(fixture.output_path)) == OK);
	Dictionary data = copy_bytecode_test_metadata(image.root());
	Ref<Loader> loader;
	loader.instantiate();
	loader->bundle = fixture.output_path;
	const String prefix = "res://" + fixture.source_path.get_file().get_basename();
	loader->owner = prefix + "_owner.reader_test";
	loader->peer = prefix + "_peer.reader_test";
	loader->missing = prefix + "_missing.reader_test";
	Array scripts = data["scripts"];
	Dictionary owner = scripts[0];
	Dictionary peer = owner.duplicate(true);
	peer["path"] = loader->peer;
	scripts.push_back(peer);
	owner["path"] = loader->owner;
	Dictionary missing;
	missing["kind"] = "resource";
	missing["class"] = SNAME("Resource");
	missing["path"] = loader->missing;
	owner["loads"] = Array{ missing };
	REQUIRE(write_reader_test_image(data, fixture.output_path));

	Ref<ResourceLoader::LoadToken> registered;
	SUBCASE("Wait for a registered task") {
		loader->owner_mode = ResourceLoader::CACHE_MODE_REUSE;
	}
	SUBCASE("Return while an unregistered task still owns the bundle") {
		// Retain the cached load's task entry so IGNORE_DEEP gets a private task.
		Ref<Resource> cached;
		cached.instantiate();
		cached->set_path(loader->owner);
		registered = ResourceLoader::_load_start(loader->owner, "", ResourceLoader::LOAD_THREAD_FROM_CURRENT, ResourceLoader::CACHE_MODE_REUSE);
		REQUIRE(registered.is_valid());
		cached->set_path(String());
		loader->owner_mode = ResourceLoader::CACHE_MODE_IGNORE_DEEP;
	}
	ResourceLoader::add_resource_format_loader(loader, true);
	Thread owner_thread;
	ERR_PRINT_OFF;
	owner_thread.start([](void *p_loader) {
		Loader *l = static_cast<Loader *>(p_loader);
		l->owner_result = ResourceLoader::load(l->owner, "", l->owner_mode);
	}, loader.ptr());
	const uint64_t deadline = OS::get_singleton()->get_ticks_msec() + 5000;
	while (!loader->in_preload.is_set() && OS::get_singleton()->get_ticks_msec() < deadline) {
		Thread::yield();
	}
	Ref<GDScript> loaded = ResourceLoader::load(loader->peer);
	owner_thread.wait_to_finish();
	ERR_PRINT_ON;
	ResourceLoader::remove_resource_format_loader(loader);
	CHECK(loader->observed_waiter);
	CHECK(loader->owner_result.is_null());
	if (registered.is_valid()) {
		CHECK(loader->owner_token->task_if_unregistered != nullptr);
		CHECK(loaded.is_null());
		return;
	}
	REQUIRE(loaded.is_valid());
	if (loaded.is_valid()) {
		CHECK(loaded->call("value") == Variant(11));
	}
	Ref<Resource> available;
	available.instantiate();
	available->set_path(loader->missing);
	CHECK(GDScriptBytecodeReader::load_resource(fixture.output_path, loader->owner, true).is_valid());
}
#endif // THREADS_ENABLED

TEST_CASE("[GDScript][Bytecode] Retrying a failed dependency preserves the ready peer's write") {
	BytecodeReaderFixture owner;
	BytecodeReaderFixture peer;
	REQUIRE(owner.compile("@static_unload\nextends RefCounted\nstatic var written: int\n"));
	REQUIRE(peer.compile(vformat("@static_unload\nextends RefCounted\nconst Owner = preload(\"%s\")\nstatic func _static_init():\n\tOwner.written = 73\n", owner.source_path.replace("\\", "/"))));
	TypedArray<GDScript> roots;
	roots.push_back(owner.source);
	roots.push_back(peer.source);
	REQUIRE(GDScriptBytecodeWriter::save_scripts(roots, owner.output_path) == OK);
	GDScriptBytecodeImage image;
	REQUIRE(image.open(FileAccess::get_file_as_bytes(owner.output_path)) == OK);
	Dictionary data = copy_bytecode_test_metadata(image.root());
	Array scripts = data["scripts"];
	REQUIRE(scripts.size() == 2);
	Dictionary first = scripts[0];
	Dictionary second = scripts[1];
	const String owner_path = "res://bytecode_retry_owner.gd";
	const String missing_path = "res://bytecode_retry_resource.tres";
	first["path"] = owner_path;
	second["path"] = "res://bytecode_retry_peer.gd";
	Dictionary last = first.duplicate(true);
	last["path"] = "res://bytecode_retry_last.gd";
	Dictionary resource;
	resource["kind"] = "resource";
	resource["class"] = SNAME("Resource");
	resource["path"] = missing_path;
	last["loads"] = Array{ resource };
	Dictionary constants = last["constants"];
	constants["ResourceConstant"] = resource;
	scripts.push_back(last);
	Dictionary last_script;
	last_script["kind"] = "script";
	last_script["id"] = 2;
	Dictionary owner_constants = first["constants"];
	owner_constants["Last"] = last_script;
	// The missing preload fails first. The peer must still run its initializer.
	first["loads"] = Array{ Array{ 0, 2 }, Array{ 0, 1 } };
	second["loads"] = Array{ Array{ 1, 0 } };
	Dictionary unused = first.duplicate(true);
	unused["path"] = "res://bytecode_retry_unused.gd";
	unused["loads"] = Array();
	scripts.push_back(unused);
	REQUIRE(write_reader_test_image(data, owner.output_path));
	ERR_PRINT_OFF;
	Ref<GDScript> failed = GDScriptBytecodeReader::load_resource(owner.output_path, owner_path, true);
	ERR_PRINT_ON;
	CHECK(failed.is_null());
	Ref<GDScript> ready_peer = ResourceCache::get_ref("res://bytecode_retry_peer.gd");
	REQUIRE(ready_peer.is_valid());
	if (ready_peer.is_null()) {
		return;
	}
	Ref<GDScript> pending_owner = ready_peer->get("Owner");
	REQUIRE(pending_owner.is_valid());
	REQUIRE(TestGDScriptBytecodeReaderInternalsAccessor::has_graph(owner.output_path));
	TestGDScriptBytecodeReaderInternalsAccessor::check_image(owner.output_path, true);
	TestGDScriptBytecodeReaderInternalsAccessor::check_request_scope(owner.output_path, "res://bytecode_retry_peer.gd");
	Ref<GDScript> pending_last = pending_owner->get("Last");
	REQUIRE(pending_last.is_valid());
	const Error reload_error = pending_last->reload(true);
	REQUIRE(reload_error == ERR_UNAVAILABLE);
	if (reload_error != ERR_UNAVAILABLE) {
		return;
	}
	CHECK(pending_owner->get("written") == Variant(73));
	ERR_PRINT_OFF;
	failed = GDScriptBytecodeReader::load_resource(owner.output_path, owner_path, true);
	ERR_PRINT_ON;
	CHECK(failed.is_null());
	CHECK(pending_owner->get("written") == Variant(73));
	Ref<Resource> resource_now_available;
	resource_now_available.instantiate();
	resource_now_available->set_path(missing_path);
	Ref<GDScript> restored = GDScriptBytecodeReader::load_resource(owner.output_path, owner_path, true);
	REQUIRE(restored.is_valid());
	CHECK(restored == pending_owner);
#ifdef DEBUG_ENABLED
	Vector<String> messages;
	PrintHandlerList handler;
	handler.userdata = &messages;
	handler.printfunc = [](void *p_data, const String &p_message, bool, bool) {
		static_cast<Vector<String> *>(p_data)->push_back(p_message);
	};
	add_print_handler(&handler);
	GDScriptLanguage::get_singleton()->reload_scripts(Array{ restored, ready_peer }, false);
	remove_print_handler(&handler);
	CHECK(messages.count(vformat("Cannot reload precompiled GDScript '%s' from source.", owner_path)) == 1);
	CHECK_FALSE(messages.has(vformat("Cannot reload precompiled GDScript '%s' from source.", ready_peer->get_script_path())));
#endif
	CHECK(Ref<Resource>(pending_last->get("ResourceConstant")) == resource_now_available);
	// The owner now runs its own typed static initialization.
	CHECK(restored->get("written") == Variant(0));
	REQUIRE(TestGDScriptBytecodeReaderInternalsAccessor::has_graph(owner.output_path));
	TestGDScriptBytecodeReaderInternalsAccessor::check_image(owner.output_path, false);
	REQUIRE(GDScriptBytecodeReader::load_resource(owner.output_path, unused["path"], true).is_valid());
	CHECK_FALSE(TestGDScriptBytecodeReaderInternalsAccessor::has_graph(owner.output_path));
}

TEST_CASE("[GDScript][Bytecode] A static initializer call error still returns the compiled script") {
	BytecodeResourcePathScope resource_path_scope;
	BytecodeReaderFixture fixture;
	BytecodeReaderFixture remapped;
	REQUIRE(fixture.compile("@static_unload\nextends RefCounted\nstatic var initialized: int = 41\n"));
	REQUIRE(fixture.save() == OK);
	GDScriptBytecodeImage image;
	REQUIRE(image.open(FileAccess::get_file_as_bytes(fixture.output_path)) == OK);
	Dictionary data = copy_bytecode_test_metadata(image.root());
	const String path = "res://" + remapped.source_path.get_file();
	const String bundle = "res://" + fixture.output_path.get_file();
	Dictionary root = Array(data["scripts"])[0];
	root["path"] = path;
	// The VM rejects this call before running the initializer body.
	Dictionary initializer = root["static_initializer"];
	initializer["argument_count"] = 1;
	String requested_path;
	const String outer_path = "res://bytecode_nested_load.gd";
	SUBCASE("First request") {
		requested_path = path;
	}
	SUBCASE("A preload requests the script while the bundle is being loaded") {
		requested_path = outer_path;
		Ref<FileAccess> file = FileAccess::open(remapped.source_path + ".remap", FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("[remap]\npath=\"" + bundle + "\"\n");
		Dictionary resource;
		resource["kind"] = "resource";
		resource["class"] = SNAME("GDScript");
		resource["path"] = path;
		Dictionary outer = root.duplicate(true);
		outer["path"] = outer_path;
		outer["static_initializer"] = Dictionary();
		outer["loads"] = Array{ resource };
		Array(data["scripts"]).push_back(outer);
	}
	REQUIRE(write_reader_test_image(data, fixture.output_path));
	ERR_PRINT_OFF;
	Ref<GDScript> loaded = GDScriptBytecodeReader::load_resource(bundle, requested_path, true);
	ERR_PRINT_ON;
	REQUIRE(loaded.is_valid());
	Ref<GDScript> script = ResourceCache::get_ref(path);
	REQUIRE(script.is_valid());
	if (script.is_null()) {
		return;
	}
	CHECK(script->is_valid());
	CHECK(script->get("initialized") == Variant(0));
	CHECK_FALSE(TestGDScriptBytecodeReaderInternalsAccessor::has_graph(bundle));
	CHECK(ResourceCache::get_ref(requested_path) == loaded);
	CHECK(GDScriptBytecodeReader::load_resource(bundle, path, true) == script);
}

TEST_CASE("[GDScript][Bytecode] Reader checks image compatibility, instructions and global names") {
	BytecodeReaderFixture fixture;
	REQUIRE(fixture.compile("extends RefCounted\nstatic func tick() -> int:\n\treturn Engine.get_process_frames()\n"));
	REQUIRE(fixture.save() == OK);
	GDScriptBytecodeImage image;
	REQUIRE(image.open(FileAccess::get_file_as_bytes(fixture.output_path)) == OK);
	Dictionary data = copy_bytecode_test_metadata(image.root());
	String expected_error;
	bool check_named_read = false;
	SUBCASE("Legacy pointer-dependent schema") {
		data["abi"] = "godot-gdscript-bytecode-v1";
		data["pointer_size"] = int(sizeof(void *));
	}
	SUBCASE("Schema 3 initializer list with no per-script loads") {
		data["abi"] = "godot-gdscript-bytecode-v3";
		data["initializers"] = Array{ 0 };
		expected_error = vformat("Cannot load precompiled GDScript '%s': incompatible bytecode. Export again with an editor and template built from matching sources, with the same build profile and precision.", fixture.output_path);
		Dictionary root = Array(data["scripts"])[0];
		root.erase("loads");
		CHECK_FALSE(Dictionary(Array(data["scripts"])[0]).has("loads"));
	}
	SUBCASE("Current schema requires loads") {
		expected_error = "Precompiled GDScript requires a loads array for each script.";
		Dictionary root = Array(data["scripts"])[0];
		root.erase("loads");
	}
	SUBCASE("Load dependency has an invalid target") {
		Array scripts = data["scripts"];
		Dictionary unused = Dictionary(scripts[0]).duplicate(true);
		unused["path"] = "res://unused.gd";
		unused["loads"] = Array{ Array{ 0, -1 } };
		scripts.push_back(unused);
	}
	SUBCASE("Unused root has a malformed resource load") {
		Array scripts = data["scripts"];
		Dictionary unused = Dictionary(scripts[0]).duplicate(true);
		unused["path"] = "res://unused.gd";
		Dictionary resource;
		resource["kind"] = "resource";
		resource["class"] = SNAME("PackedScene");
		resource["path"] = 42;
		unused["loads"] = Array{ resource };
		scripts.push_back(unused);
	}
	SUBCASE("Real-number precision differs") {
		data["real_size"] = sizeof(real_t) == 4 ? 8 : 4;
	}
	SUBCASE("Source identity differs") {
		data["vm_source_sha256"] = "different-build";
	}
	SUBCASE("Build profile differs") {
		data["debug"] = !bool(data["debug"]);
	}
	SUBCASE("Native method signature differs") {
		Array bindings = data["native_bindings"];
		Array binding = bindings[0];
		binding[2] = int64_t(binding[2]) ^ 1;
	}
	SUBCASE("Inheritance is cyclic") {
		Dictionary root = Array(data["scripts"])[0];
		root["base"] = 0;
	}
	SUBCASE("Instruction layout is invalid") {
		Dictionary root = Array(data["scripts"])[0];
		Dictionary function = Dictionary(root["functions"])["tick"];
		function["code"] = Vector<int32_t>({ INT32_MAX });
	}
	SUBCASE("Global operand is outside the function name table") {
		expected_error = "Invalid global name index in precompiled GDScript.";
		Dictionary root = Array(data["scripts"])[0];
		Dictionary function = Dictionary(root["functions"])["tick"];
		function["code"] = Vector<int32_t>{ GDScriptFunction::OPCODE_STORE_GLOBAL, 0, INT32_MAX, GDScriptFunction::OPCODE_END };
	}
	SUBCASE("Named global is absent from the target") {
		expected_error = "Unknown GDScript global 'MissingBytecodeTestGlobal' in precompiled function 'tick'.";
		Dictionary root = Array(data["scripts"])[0];
		Dictionary function = Dictionary(root["functions"])["tick"];
		function["global_names"] = Array{ SNAME("MissingBytecodeTestGlobal") };
		function["code"] = Vector<int32_t>{ GDScriptFunction::OPCODE_STORE_NAMED_GLOBAL, 0, 0, GDScriptFunction::OPCODE_END };
	}
	SUBCASE("A native class cannot supply an autoload slot") {
		expected_error = "Unknown GDScript global 'Node' in precompiled function 'tick'.";
		Dictionary root = Array(data["scripts"])[0];
		Dictionary function = Dictionary(root["functions"])["tick"];
		function["global_names"] = Array{ SNAME("Node") };
		function["code"] = Vector<int32_t>{ GDScriptFunction::OPCODE_STORE_GLOBAL, 0, 0, GDScriptFunction::OPCODE_END };
	}
	SUBCASE("A native class cannot supply a named global") {
		expected_error = "Unknown GDScript global 'Node' in precompiled function 'tick'.";
		Dictionary root = Array(data["scripts"])[0];
		Dictionary function = Dictionary(root["functions"])["tick"];
		function["global_names"] = Array{ SNAME("Node") };
		function["code"] = Vector<int32_t>{ GDScriptFunction::OPCODE_STORE_NAMED_GLOBAL, 0, 0, GDScriptFunction::OPCODE_END };
	}
	SUBCASE("A named global read uses the target value") {
		check_named_read = true;
		Dictionary root = Array(data["scripts"])[0];
		Dictionary function = Dictionary(root["functions"])["tick"];
		function["global_names"] = Array{ SNAME("BytecodeTestGlobal") };
		const int slot = function["stack_size"];
		function["stack_size"] = slot + 1;
		function["code"] = Vector<int32_t>{ GDScriptFunction::OPCODE_STORE_NAMED_GLOBAL, slot, 0, GDScriptFunction::OPCODE_RETURN, slot, GDScriptFunction::OPCODE_END };
	}
	GDScriptBytecodeImageWriter writer;
	Vector<uint8_t> bytes;
	REQUIRE(writer.encode(data, bytes) == OK);
	{
		Ref<FileAccess> file = FileAccess::open(fixture.output_path, FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_buffer(bytes);
	}
	const uint64_t before = GDScriptCompilationContext::get_source_pipeline_entries();
	if (check_named_read) {
		GDScriptLanguage *language = GDScriptLanguage::get_singleton();
		language->add_named_global_constant(SNAME("BytecodeTestGlobal"), 41);
		Ref<GDScript> restored = GDScriptBytecodeReader::load(fixture.output_path);
		language->add_named_global_constant(SNAME("BytecodeTestGlobal"), 42);
		CHECK(restored.is_valid());
		if (restored.is_valid()) {
			CHECK(restored->call("tick") == Variant(42));
		}
		language->remove_named_global_constant(SNAME("BytecodeTestGlobal"));
		CHECK(GDScriptCompilationContext::get_source_pipeline_entries() == before);
		return;
	}
	Vector<String> errors;
	ErrorHandlerList handler;
	handler.userdata = &errors;
	handler.errfunc = [](void *p_data, const char *, const char *, int, const char *p_error, const char *p_message, bool, ErrorHandlerType) {
		static_cast<Vector<String> *>(p_data)->push_back(String::utf8(p_message && *p_message ? p_message : p_error));
	};
	add_error_handler(&handler);
	ERR_PRINT_OFF;
	Ref<GDScript> rejected = GDScriptBytecodeReader::load(fixture.output_path);
	ERR_PRINT_ON;
	remove_error_handler(&handler);
	if (!expected_error.is_empty()) {
		CHECK(errors.has(expected_error));
	}
	CHECK(rejected.is_null());
	CHECK(GDScriptCompilationContext::get_source_pipeline_entries() == before);
}

} // namespace GDScriptTests

#endif // TOOLS_ENABLED
