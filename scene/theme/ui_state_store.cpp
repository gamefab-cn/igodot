/**************************************************************************/
/*  ui_state_store.cpp                                                    */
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

#include "ui_state_store.h"

#include "core/object/class_db.h"

void UIStateStore::_apply_binding(const PropertyBinding &p_binding, const Variant &p_value) {
	Object *target = ObjectDB::get_instance(p_binding.target_id);
	if (!target) {
		return;
	}
	Variant final_val = p_value;
	if (p_binding.transform.is_valid()) {
		final_val = p_binding.transform.call(p_value);
	}
	const NodePath prop_path = p_binding.property.get_as_property_path();
	const Vector<StringName> &subnames = prop_path.get_subnames();
	if (subnames.size() == 1) {
		target->set(subnames[0], final_val);
	} else if (subnames.size() > 1) {
		target->set_indexed(subnames, final_val);
	}
}

void UIStateStore::_recompute_key(const StringName &p_key) {
	if (!computed_entries.has(p_key) || active_recomputations.has(p_key)) {
		return;
	}
	const ComputedEntry entry = computed_entries[p_key];
	if (!entry.computer.is_valid()) {
		return;
	}
	active_recomputations.insert(p_key);
	Variant new_val = entry.computer.call(this);
	active_recomputations.erase(p_key);

	const Variant old_val = state_map.has(p_key) ? state_map[p_key] : Variant();
	if (state_map.has(p_key) && old_val == new_val) {
		return;
	}
	state_map[p_key] = new_val;
	_notify_key_changed(p_key, new_val, old_val);
}

void UIStateStore::_notify_key_changed(const StringName &p_key, const Variant &p_new_value, const Variant &p_old_value) {
	if (batch_depth > 0) {
		for (int i = 0; i < pending_changes.size(); i++) {
			if (pending_changes[i].key == p_key) {
				pending_changes.write[i].new_value = p_new_value;
				return;
			}
		}
		PendingChange pc;
		pc.key = p_key;
		pc.old_value = p_old_value;
		pc.new_value = p_new_value;
		pending_changes.push_back(pc);
		return;
	}

	// Update bound object properties and prune freed instances.
	if (property_bindings.has(p_key)) {
		Vector<PropertyBinding> &list = property_bindings[p_key];
		for (int i = list.size() - 1; i >= 0; i--) {
			if (!ObjectDB::get_instance(list[i].target_id)) {
				list.remove_at(i);
			}
		}
		const Vector<PropertyBinding> snapshot = list;
		for (int i = 0; i < snapshot.size(); i++) {
			_apply_binding(snapshot[i], p_new_value);
		}
	}

	emit_signal(SNAME("state_changed"), p_key, p_new_value, p_old_value);

	// Cascade to dependent computed keys.
	if (dependency_subscribers.has(p_key)) {
		const Vector<StringName> subs = dependency_subscribers[p_key];
		for (int i = 0; i < subs.size(); i++) {
			_recompute_key(subs[i]);
		}
	}
}

void UIStateStore::_flush_pending_changes() {
	if (pending_changes.is_empty()) {
		return;
	}
	const Vector<PendingChange> changes = pending_changes;
	pending_changes.clear();
	for (int i = 0; i < changes.size(); i++) {
		if (changes[i].old_value != changes[i].new_value) {
			_notify_key_changed(changes[i].key, changes[i].new_value, changes[i].old_value);
		}
	}
}

void UIStateStore::set_state(const StringName &p_key, const Variant &p_value) {
	ERR_FAIL_COND(p_key == StringName());
	const bool had_key = state_map.has(p_key);
	const Variant old_val = had_key ? state_map[p_key] : Variant();
	if (had_key && old_val == p_value) {
		return;
	}
	state_map[p_key] = p_value;
	_notify_key_changed(p_key, p_value, old_val);
}

Variant UIStateStore::get_state(const StringName &p_key, const Variant &p_default) const {
	if (state_map.has(p_key)) {
		return state_map[p_key];
	}
	return p_default;
}

bool UIStateStore::has_state(const StringName &p_key) const {
	return state_map.has(p_key);
}

void UIStateStore::remove_state(const StringName &p_key) {
	if (!state_map.has(p_key)) {
		return;
	}
	const Variant old_val = state_map[p_key];
	state_map.erase(p_key);
	_notify_key_changed(p_key, Variant(), old_val);
}

void UIStateStore::clear_state() {
	Vector<StringName> keys;
	for (const KeyValue<StringName, Variant> &E : state_map) {
		keys.push_back(E.key);
	}
	begin_batch();
	for (int i = 0; i < keys.size(); i++) {
		remove_state(keys[i]);
	}
	end_batch();
}

PackedStringArray UIStateStore::get_keys() const {
	PackedStringArray result;
	result.resize(state_map.size());
	int idx = 0;
	for (const KeyValue<StringName, Variant> &E : state_map) {
		result.write[idx++] = String(E.key);
	}
	return result;
}

void UIStateStore::bind_property(const StringName &p_key, Object *p_target, const NodePath &p_property, const Callable &p_transform) {
	ERR_FAIL_COND(p_key == StringName());
	ERR_FAIL_NULL(p_target);
	ERR_FAIL_COND(p_property.is_empty());

	PropertyBinding binding;
	binding.target_id = p_target->get_instance_id();
	binding.property = p_property;
	binding.transform = p_transform;

	Vector<PropertyBinding> &list = property_bindings[p_key];
	for (int i = 0; i < list.size(); i++) {
		if (list[i].target_id == binding.target_id && list[i].property == binding.property) {
			list.write[i].transform = binding.transform;
			if (state_map.has(p_key)) {
				_apply_binding(list[i], state_map[p_key]);
			}
			return;
		}
	}

	list.push_back(binding);
	if (state_map.has(p_key)) {
		_apply_binding(binding, state_map[p_key]);
	}
}

void UIStateStore::unbind_property(const StringName &p_key, Object *p_target, const NodePath &p_property) {
	ERR_FAIL_NULL(p_target);
	if (!property_bindings.has(p_key)) {
		return;
	}
	const ObjectID id = p_target->get_instance_id();
	Vector<PropertyBinding> &list = property_bindings[p_key];
	for (int i = list.size() - 1; i >= 0; i--) {
		if (list[i].target_id == id && (p_property.is_empty() || list[i].property == p_property)) {
			list.remove_at(i);
		}
	}
}

void UIStateStore::unbind_object(Object *p_target) {
	ERR_FAIL_NULL(p_target);
	const ObjectID id = p_target->get_instance_id();
	for (KeyValue<StringName, Vector<PropertyBinding>> &E : property_bindings) {
		Vector<PropertyBinding> &list = E.value;
		for (int i = list.size() - 1; i >= 0; i--) {
			if (list[i].target_id == id) {
				list.remove_at(i);
			}
		}
	}
}

void UIStateStore::define_computed(const StringName &p_key, const PackedStringArray &p_dependencies, const Callable &p_computer) {
	ERR_FAIL_COND(p_key == StringName());
	ERR_FAIL_COND(!p_computer.is_valid());

	remove_computed(p_key);

	ComputedEntry entry;
	entry.computer = p_computer;
	for (int i = 0; i < p_dependencies.size(); i++) {
		const StringName dep(p_dependencies[i]);
		if (dep == p_key || dep == StringName()) {
			continue;
		}
		entry.dependencies.push_back(dep);
		Vector<StringName> &subs = dependency_subscribers[dep];
		if (!subs.has(p_key)) {
			subs.push_back(p_key);
		}
	}
	computed_entries[p_key] = entry;
	_recompute_key(p_key);
}

void UIStateStore::remove_computed(const StringName &p_key) {
	if (!computed_entries.has(p_key)) {
		return;
	}
	const ComputedEntry &entry = computed_entries[p_key];
	for (int i = 0; i < entry.dependencies.size(); i++) {
		const StringName &dep = entry.dependencies[i];
		if (dependency_subscribers.has(dep)) {
			dependency_subscribers[dep].erase(p_key);
		}
	}
	computed_entries.erase(p_key);
}

void UIStateStore::begin_batch() {
	batch_depth++;
}

void UIStateStore::end_batch() {
	ERR_FAIL_COND(batch_depth <= 0);
	batch_depth--;
	if (batch_depth == 0) {
		_flush_pending_changes();
	}
}

bool UIStateStore::is_batching() const {
	return batch_depth > 0;
}

void UIStateStore::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_state", "key", "value"), &UIStateStore::set_state);
	ClassDB::bind_method(D_METHOD("get_state", "key", "default"), &UIStateStore::get_state, DEFVAL(Variant()));
	ClassDB::bind_method(D_METHOD("has_state", "key"), &UIStateStore::has_state);
	ClassDB::bind_method(D_METHOD("remove_state", "key"), &UIStateStore::remove_state);
	ClassDB::bind_method(D_METHOD("clear_state"), &UIStateStore::clear_state);
	ClassDB::bind_method(D_METHOD("get_keys"), &UIStateStore::get_keys);

	ClassDB::bind_method(D_METHOD("bind_property", "key", "target", "property", "transform"), &UIStateStore::bind_property, DEFVAL(Callable()));
	ClassDB::bind_method(D_METHOD("unbind_property", "key", "target", "property"), &UIStateStore::unbind_property, DEFVAL(NodePath()));
	ClassDB::bind_method(D_METHOD("unbind_object", "target"), &UIStateStore::unbind_object);

	ClassDB::bind_method(D_METHOD("define_computed", "key", "dependencies", "computer"), &UIStateStore::define_computed);
	ClassDB::bind_method(D_METHOD("remove_computed", "key"), &UIStateStore::remove_computed);

	ClassDB::bind_method(D_METHOD("begin_batch"), &UIStateStore::begin_batch);
	ClassDB::bind_method(D_METHOD("end_batch"), &UIStateStore::end_batch);
	ClassDB::bind_method(D_METHOD("is_batching"), &UIStateStore::is_batching);

	ADD_SIGNAL(MethodInfo("state_changed", PropertyInfo(Variant::STRING_NAME, "key"), PropertyInfo(Variant::NIL, "new_value"), PropertyInfo(Variant::NIL, "old_value")));
}

UIStateStore::UIStateStore() {
}
