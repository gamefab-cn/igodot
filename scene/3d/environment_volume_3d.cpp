/**************************************************************************/
/*  environment_volume_3d.cpp                                             */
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

#include "environment_volume_3d.h"

#include "core/object/class_db.h"
#include "core/templates/local_vector.h"
#include "core/templates/sort_array.h"
#include "scene/3d/camera_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/viewport.h"
#include "scene/resources/3d/world_3d.h"
#include "servers/rendering/rendering_server.h"

#include <cfloat>

namespace {

struct VolumeBlendEntry {
	const EnvironmentVolume3D *volume = nullptr;
	int priority = 0;
	int order = 0;
	float weight = 0.0f;

	bool operator<(const VolumeBlendEntry &p_other) const {
		if (priority != p_other.priority) {
			return priority < p_other.priority;
		}
		return order < p_other.order;
	}
};

static bool _blend_volume_entries(
		const Ref<Environment> &p_base_environment,
		LocalVector<VolumeBlendEntry> &p_entries,
		Ref<Environment> &r_target_environment) {
	if (p_entries.is_empty()) {
		return false;
	}

	SortArray<VolumeBlendEntry> sorter;
	sorter.sort(p_entries.ptr(), p_entries.size());

	if (r_target_environment.is_null()) {
		r_target_environment.instantiate();
	}

	uint32_t start_idx = 0;
	if (p_base_environment.is_valid()) {
		r_target_environment->copy_from(p_base_environment);
	} else if (p_entries[0].weight >= 1.0f - CMP_EPSILON) {
		r_target_environment->copy_from(p_entries[0].volume->get_environment());
		start_idx = 1;
	} else {
		Ref<Environment> default_env;
		default_env.instantiate();
		r_target_environment->copy_from(default_env);
	}

	for (uint32_t i = start_idx; i < p_entries.size(); i++) {
		r_target_environment->blend_from(p_entries[i].volume->get_environment(), p_entries[i].weight);
	}

	return true;
}

} // namespace

void EnvironmentVolume3D::_enter_volume_group() {
	if (!is_inside_tree()) {
		return;
	}
	Viewport *vp = get_viewport();
	if (!vp) {
		return;
	}
	Ref<World3D> world = vp->find_world_3d();
	if (world.is_null()) {
		return;
	}

	StringName new_group = StringName("_environment_volume_" + itos(world->get_scenario().get_id()));
	if (volume_group_name != new_group) {
		if (volume_group_name != StringName()) {
			remove_from_group(volume_group_name);
		}
		volume_group_name = new_group;
		add_to_group(volume_group_name);
	}
	set_process_internal(true);
}

void EnvironmentVolume3D::_restore_base_environment() {
	if (!override_active) {
		return;
	}
	override_active = false;

	Viewport *vp = is_inside_tree() ? get_viewport() : nullptr;
	if (!vp) {
		return;
	}
	Ref<World3D> world = vp->find_world_3d();
	if (world.is_null()) {
		return;
	}
	Ref<Environment> base_env = world->get_environment();
	RS::get_singleton()->scenario_set_environment(
			world->get_scenario(),
			base_env.is_valid() ? base_env->get_rid() : RID());
}

void EnvironmentVolume3D::_exit_volume_group() {
	set_process_internal(false);
	_restore_base_environment();

	if (volume_group_name != StringName()) {
		StringName old_group = volume_group_name;
		volume_group_name = StringName();
		if (is_inside_tree()) {
			remove_from_group(old_group);
			SceneTree *tree = get_tree();
			if (tree) {
				Node *next_leader = tree->get_first_node_in_group(old_group);
				if (EnvironmentVolume3D *vol = Object::cast_to<EnvironmentVolume3D>(next_leader)) {
					vol->_update_scenario_environment();
				}
			}
		}
	}
}

void EnvironmentVolume3D::_update_scenario_environment() {
	if (!is_inside_tree() || volume_group_name == StringName()) {
		return;
	}
	SceneTree *tree = get_tree();
	if (!tree) {
		return;
	}

	// Only the first EnvironmentVolume3D in this scenario's group evaluates and submits the blended result.
	if (tree->get_first_node_in_group(volume_group_name) != this) {
		override_active = false;
		return;
	}

	Viewport *vp = get_viewport();
	if (!vp) {
		return;
	}
	Ref<World3D> world = vp->find_world_3d();
	if (world.is_null()) {
		return;
	}

	Camera3D *cam = vp->get_camera_3d();
	if (!cam) {
		for (Camera3D *c : world->get_cameras()) {
			if (c && c->is_inside_tree() && c->is_current()) {
				cam = c;
				break;
			}
		}
	}
	if (!cam) {
		_restore_base_environment();
		return;
	}

	const Vector3 cam_pos = cam->get_global_position();
	Vector<Node *> nodes = tree->get_nodes_in_group(volume_group_name);

	LocalVector<VolumeBlendEntry> entries;
	int order = 0;
	for (Node *n : nodes) {
		EnvironmentVolume3D *vol = Object::cast_to<EnvironmentVolume3D>(n);
		if (!vol || !vol->is_visible_in_tree()) {
			order++;
			continue;
		}
		float w = vol->evaluate_weight(cam_pos);
		if (w > CMP_EPSILON) {
			VolumeBlendEntry entry;
			entry.volume = vol;
			entry.priority = vol->get_priority();
			entry.order = order;
			entry.weight = w;
			entries.push_back(entry);
		}
		order++;
	}

	if (entries.is_empty()) {
		_restore_base_environment();
		return;
	}

	Ref<Environment> base_env = world->get_environment();
	if (base_env.is_null()) {
		base_env = world->get_fallback_environment();
	}

	if (_blend_volume_entries(base_env, entries, blended_environment) && blended_environment.is_valid()) {
		RS::get_singleton()->scenario_set_environment(world->get_scenario(), blended_environment->get_rid());
		override_active = true;
	}
}

void EnvironmentVolume3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_ENTER_WORLD: {
			_enter_volume_group();
		} break;

		case NOTIFICATION_EXIT_WORLD:
		case NOTIFICATION_EXIT_TREE: {
			_exit_volume_group();
		} break;

		case NOTIFICATION_INTERNAL_PROCESS: {
			_update_scenario_environment();
		} break;
	}
}

void EnvironmentVolume3D::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == "size" && (shape != SHAPE_BOX || global)) {
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	} else if (p_property.name == "radius" && (shape != SHAPE_SPHERE || global)) {
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	} else if (p_property.name == "blend_distance" && global) {
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	}
}

void EnvironmentVolume3D::set_environment(const Ref<Environment> &p_environment) {
	if (environment == p_environment) {
		return;
	}
	environment = p_environment;
	update_configuration_warnings();
}

Ref<Environment> EnvironmentVolume3D::get_environment() const {
	return environment;
}

void EnvironmentVolume3D::set_shape(Shape p_shape) {
	if (shape == p_shape) {
		return;
	}
	shape = p_shape;
	notify_property_list_changed();
	update_gizmos();
}

EnvironmentVolume3D::Shape EnvironmentVolume3D::get_shape() const {
	return shape;
}

void EnvironmentVolume3D::set_size(const Vector3 &p_size) {
	Vector3 clamped = p_size.maxf(0.001f);
	if (size == clamped) {
		return;
	}
	size = clamped;
	update_gizmos();
}

Vector3 EnvironmentVolume3D::get_size() const {
	return size;
}

void EnvironmentVolume3D::set_radius(float p_radius) {
	float clamped = MAX(p_radius, 0.001f);
	if (Math::is_equal_approx(radius, clamped)) {
		return;
	}
	radius = clamped;
	update_gizmos();
}

float EnvironmentVolume3D::get_radius() const {
	return radius;
}

void EnvironmentVolume3D::set_priority(int p_priority) {
	priority = p_priority;
}

int EnvironmentVolume3D::get_priority() const {
	return priority;
}

void EnvironmentVolume3D::set_blend_distance(float p_distance) {
	float clamped = MAX(p_distance, 0.0f);
	if (Math::is_equal_approx(blend_distance, clamped)) {
		return;
	}
	blend_distance = clamped;
	update_gizmos();
}

float EnvironmentVolume3D::get_blend_distance() const {
	return blend_distance;
}

void EnvironmentVolume3D::set_weight(float p_weight) {
	weight = CLAMP(p_weight, 0.0f, 1.0f);
}

float EnvironmentVolume3D::get_weight() const {
	return weight;
}

void EnvironmentVolume3D::set_global(bool p_global) {
	if (global == p_global) {
		return;
	}
	global = p_global;
	notify_property_list_changed();
	update_gizmos();
}

bool EnvironmentVolume3D::is_global() const {
	return global;
}

void EnvironmentVolume3D::set_enabled(bool p_enabled) {
	enabled = p_enabled;
}

bool EnvironmentVolume3D::is_enabled() const {
	return enabled;
}

float EnvironmentVolume3D::compute_signed_distance(const Vector3 &p_world_position) const {
	Transform3D xform = is_inside_tree() ? get_global_transform() : get_transform();
	if (Math::is_zero_approx(xform.basis.determinant())) {
		return FLT_MAX;
	}

	const Vector3 local = xform.affine_inverse().xform(p_world_position);
	if (shape == SHAPE_SPHERE) {
		return local.length() - radius;
	}

	// Exact 3D box signed distance (negative inside, zero on boundary, positive Euclidean distance outside).
	const Vector3 he = size * 0.5f;
	const Vector3 q(Math::abs(local.x) - he.x, Math::abs(local.y) - he.y, Math::abs(local.z) - he.z);
	const float outside_dist = Vector3(MAX(q.x, 0.0f), MAX(q.y, 0.0f), MAX(q.z, 0.0f)).length();
	const float inside_dist = MIN(MAX(q.x, MAX(q.y, q.z)), 0.0f);
	return outside_dist + inside_dist;
}

float EnvironmentVolume3D::evaluate_weight(const Vector3 &p_world_position) const {
	if (!enabled || environment.is_null() || weight <= 0.0f) {
		return 0.0f;
	}
	if (global) {
		return CLAMP(weight, 0.0f, 1.0f);
	}

	const float signed_dist = compute_signed_distance(p_world_position);
	if (signed_dist <= 0.0f) {
		return CLAMP(weight, 0.0f, 1.0f);
	}
	if (blend_distance <= CMP_EPSILON || signed_dist >= blend_distance) {
		return 0.0f;
	}

	// C1-smooth cubic Hermite falloff over [0, blend_distance].
	const float t = 1.0f - (signed_dist / blend_distance);
	const float smooth = t * t * (3.0f - 2.0f * t);
	return smooth * CLAMP(weight, 0.0f, 1.0f);
}

Ref<Environment> EnvironmentVolume3D::evaluate_blended_environment(
		const Vector3 &p_world_position,
		const Ref<Environment> &p_base_environment,
		const TypedArray<EnvironmentVolume3D> &p_volumes,
		const Ref<Environment> &p_target_environment) {
	LocalVector<VolumeBlendEntry> entries;
	for (int i = 0; i < p_volumes.size(); i++) {
		EnvironmentVolume3D *vol = Object::cast_to<EnvironmentVolume3D>(p_volumes[i]);
		if (!vol) {
			continue;
		}
		float w = vol->evaluate_weight(p_world_position);
		if (w > CMP_EPSILON) {
			VolumeBlendEntry entry;
			entry.volume = vol;
			entry.priority = vol->get_priority();
			entry.order = i;
			entry.weight = w;
			entries.push_back(entry);
		}
	}

	Ref<Environment> result = p_target_environment;
	if (entries.is_empty()) {
		if (result.is_valid() && p_base_environment.is_valid()) {
			result->copy_from(p_base_environment);
			return result;
		}
		return p_base_environment;
	}

	_blend_volume_entries(p_base_environment, entries, result);
	return result;
}

PackedStringArray EnvironmentVolume3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (environment.is_null()) {
		warnings.push_back(RTR("EnvironmentVolume3D requires an Environment resource to have any visible effect."));
	}
	return warnings;
}

void EnvironmentVolume3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_environment", "env"), &EnvironmentVolume3D::set_environment);
	ClassDB::bind_method(D_METHOD("get_environment"), &EnvironmentVolume3D::get_environment);

	ClassDB::bind_method(D_METHOD("set_shape", "shape"), &EnvironmentVolume3D::set_shape);
	ClassDB::bind_method(D_METHOD("get_shape"), &EnvironmentVolume3D::get_shape);

	ClassDB::bind_method(D_METHOD("set_size", "size"), &EnvironmentVolume3D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &EnvironmentVolume3D::get_size);

	ClassDB::bind_method(D_METHOD("set_radius", "radius"), &EnvironmentVolume3D::set_radius);
	ClassDB::bind_method(D_METHOD("get_radius"), &EnvironmentVolume3D::get_radius);

	ClassDB::bind_method(D_METHOD("set_priority", "priority"), &EnvironmentVolume3D::set_priority);
	ClassDB::bind_method(D_METHOD("get_priority"), &EnvironmentVolume3D::get_priority);

	ClassDB::bind_method(D_METHOD("set_blend_distance", "distance"), &EnvironmentVolume3D::set_blend_distance);
	ClassDB::bind_method(D_METHOD("get_blend_distance"), &EnvironmentVolume3D::get_blend_distance);

	ClassDB::bind_method(D_METHOD("set_weight", "weight"), &EnvironmentVolume3D::set_weight);
	ClassDB::bind_method(D_METHOD("get_weight"), &EnvironmentVolume3D::get_weight);

	ClassDB::bind_method(D_METHOD("set_global", "global"), &EnvironmentVolume3D::set_global);
	ClassDB::bind_method(D_METHOD("is_global"), &EnvironmentVolume3D::is_global);

	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &EnvironmentVolume3D::set_enabled);
	ClassDB::bind_method(D_METHOD("is_enabled"), &EnvironmentVolume3D::is_enabled);

	ClassDB::bind_method(D_METHOD("compute_signed_distance", "world_position"), &EnvironmentVolume3D::compute_signed_distance);
	ClassDB::bind_method(D_METHOD("evaluate_weight", "world_position"), &EnvironmentVolume3D::evaluate_weight);

	ClassDB::bind_static_method(
			"EnvironmentVolume3D",
			D_METHOD("evaluate_blended_environment", "world_position", "base_environment", "volumes", "target_environment"),
			&EnvironmentVolume3D::evaluate_blended_environment,
			DEFVAL(Ref<Environment>()));

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "environment", PROPERTY_HINT_RESOURCE_TYPE, Environment::get_class_static()), "set_environment", "get_environment");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_global"), "set_global", "is_global");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "priority", PROPERTY_HINT_RANGE, "-1000,1000,1,or_less,or_greater"), "set_priority", "get_priority");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "weight", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_weight", "get_weight");

	ADD_GROUP("Volume", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "shape", PROPERTY_HINT_ENUM, "Box,Sphere"), "set_shape", "get_shape");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "size", PROPERTY_HINT_RANGE, "0.01,1024,0.01,or_greater,suffix:m"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "radius", PROPERTY_HINT_RANGE, "0.01,1024,0.01,or_greater,suffix:m"), "set_radius", "get_radius");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "blend_distance", PROPERTY_HINT_RANGE, "0,256,0.01,or_greater,suffix:m"), "set_blend_distance", "get_blend_distance");

	BIND_ENUM_CONSTANT(SHAPE_BOX);
	BIND_ENUM_CONSTANT(SHAPE_SPHERE);
}

EnvironmentVolume3D::EnvironmentVolume3D() {
}
