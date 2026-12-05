/**************************************************************************/
/*  ui_state_store.h                                                      */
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

#include "core/io/resource.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"

class UIStateStore : public Resource {
	GDCLASS(UIStateStore, Resource);

	struct PropertyBinding {
		ObjectID target_id;
		NodePath property;
		Callable transform;
	};

	struct ComputedEntry {
		Vector<StringName> dependencies;
		Callable computer;
	};

	struct PendingChange {
		StringName key;
		Variant old_value;
		Variant new_value;
	};

	HashMap<StringName, Variant> state_map;
	HashMap<StringName, Vector<PropertyBinding>> property_bindings;
	HashMap<StringName, ComputedEntry> computed_entries;
	HashMap<StringName, Vector<StringName>> dependency_subscribers;
	HashSet<StringName> active_recomputations;

	int batch_depth = 0;
	Vector<PendingChange> pending_changes;

	void _apply_binding(const PropertyBinding &p_binding, const Variant &p_value);
	void _notify_key_changed(const StringName &p_key, const Variant &p_new_value, const Variant &p_old_value);
	void _recompute_key(const StringName &p_key);
	void _flush_pending_changes();

protected:
	static void _bind_methods();

public:
	void set_state(const StringName &p_key, const Variant &p_value);
	Variant get_state(const StringName &p_key, const Variant &p_default = Variant()) const;
	bool has_state(const StringName &p_key) const;
	void remove_state(const StringName &p_key);
	void clear_state();
	PackedStringArray get_keys() const;

	void bind_property(const StringName &p_key, Object *p_target, const NodePath &p_property, const Callable &p_transform = Callable());
	void unbind_property(const StringName &p_key, Object *p_target, const NodePath &p_property = NodePath());
	void unbind_object(Object *p_target);

	void define_computed(const StringName &p_key, const PackedStringArray &p_dependencies, const Callable &p_computer);
	void remove_computed(const StringName &p_key);

	void begin_batch();
	void end_batch();
	bool is_batching() const;

	UIStateStore();
};
