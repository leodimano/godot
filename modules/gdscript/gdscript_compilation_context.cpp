/**************************************************************************/
/*  gdscript_compilation_context.cpp                                      */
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

#include "gdscript_compilation_context.h"

#include "core/os/os.h"

#ifdef TOOLS_ENABLED
SafeFlag GDScriptLoadEventScope::worker_active;
thread_local GDScriptLoadEvents *GDScriptLoadEventScope::current = nullptr;

GDScriptLoadEventScope::GDScriptLoadEventScope(GDScriptLoadEvents &r_events, bool p_propagate) :
		propagate(p_propagate) {
	if (in_worker()) {
		enter(r_events);
	}
}

GDScriptLoadEventScope::GDScriptLoadEventScope(Vector<GDScriptLoadEvents> &r_stages, Stage p_stage) {
	if (in_worker()) {
		if (r_stages.is_empty()) {
			// A nested stage must not move an active event list.
			r_stages.resize(STAGE_COUNT);
		}
		enter(r_stages.write[p_stage]);
	}
}

void GDScriptLoadEventScope::enter(GDScriptLoadEvents &r_events) {
	previous = current;
	current = &r_events;
	enabled = true;
}

GDScriptLoadEventScope::~GDScriptLoadEventScope() {
	if (!enabled) {
		return;
	}
	const GDScriptLoadEvents &result = *current;
	current = previous;
	if (propagate) {
		include(result);
	}
}

void GDScriptLoadEventScope::record(const GDScriptLoadEvent &p_event) {
	if (current && !current->has(p_event)) {
		current->push_back(p_event);
	}
}

void GDScriptLoadEventScope::include(const GDScriptLoadEvents &p_events) {
	if (current && current != &p_events) {
		for (const GDScriptLoadEvent &event : p_events) {
			record(event);
		}
	}
}
#endif

SafeNumeric<uint64_t> GDScriptCompilationContext::source_pipeline_entries;

bool GDScriptCompilationContext::is_compile_only() {
#ifdef TOOLS_ENABLED
	return OS::get_singleton()->get_cmdline_user_args().find("--gdscript-compile-only") != nullptr;
#else
	return false;
#endif
}

bool GDScriptCompilationContext::is_debug_compilation() {
#ifdef DEBUG_ENABLED
	return !is_compile_only() || OS::get_singleton()->get_cmdline_user_args().find("--gdscript-target-release") == nullptr;
#else
	return false;
#endif
}

void GDScriptCompilationContext::record_source_pipeline_entry() {
	source_pipeline_entries.increment();
}

uint64_t GDScriptCompilationContext::get_source_pipeline_entries() {
	return source_pipeline_entries.get();
}
