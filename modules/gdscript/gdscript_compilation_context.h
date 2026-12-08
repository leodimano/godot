/**************************************************************************/
/*  gdscript_compilation_context.h                                        */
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

#include "core/templates/safe_refcount.h"

#ifdef TOOLS_ENABLED
#include "core/string/string_name.h"
#include "core/templates/vector.h"

struct GDScriptLoadEvent {
	String path;
	// A resource preload has a native type. A script dependency has an owner path.
	StringName resource_type;
	String owner;

	bool operator==(const GDScriptLoadEvent &p_other) const {
		return path == p_other.path && resource_type == p_other.resource_type && owner == p_other.owner;
	}
};
using GDScriptLoadEvents = Vector<GDScriptLoadEvent>;

// The analyzer can resolve a member in another parser or reuse its cached result.
// Keep the ordered load events with that result so both routes record the same dependencies.
class GDScriptLoadEventScope {
	static SafeFlag worker_active;
	static thread_local GDScriptLoadEvents *current;
	GDScriptLoadEvents *previous = nullptr;
	bool propagate = true;
	bool enabled = false;
	void enter(GDScriptLoadEvents &r_events);

public:
	enum Stage {
		INHERITANCE,
		INTERFACE,
		BODY,
		STAGE_COUNT,
	};
	class Worker {
	public:
		Worker() { worker_active.set(); }
		~Worker() { worker_active.clear(); }
	};
	static bool in_worker() { return worker_active.is_set(); }

	// A type obtained from a live scene autoload already has a loaded script.
	class IgnoreSceneType {
		GDScriptLoadEvents *previous = nullptr;

	public:
		explicit IgnoreSceneType(bool p_scene_type) {
			if (p_scene_type && current) {
				previous = current;
				current = nullptr;
			}
		}
		~IgnoreSceneType() {
			if (previous) {
				current = previous;
			}
		}
	};
	explicit GDScriptLoadEventScope(GDScriptLoadEvents &r_events, bool p_propagate = true);
	GDScriptLoadEventScope(Vector<GDScriptLoadEvents> &r_stages, Stage p_stage);
	GDScriptLoadEventScope(const GDScriptLoadEventScope &) = delete;
	GDScriptLoadEventScope &operator=(const GDScriptLoadEventScope &) = delete;
	~GDScriptLoadEventScope();
	static bool is_recording() { return current != nullptr; }
	static void record(const GDScriptLoadEvent &p_event);
	static void include(const GDScriptLoadEvents &p_events);
};
#endif

// Target policy for an isolated export compiler process. Never execute project
// static initializers while constructing an exported script graph.
class GDScriptCompilationContext {
	static SafeNumeric<uint64_t> source_pipeline_entries;

public:
	static bool is_compile_only();
	static bool is_debug_compilation();
	static void record_source_pipeline_entry();
	static uint64_t get_source_pipeline_entries();
};
