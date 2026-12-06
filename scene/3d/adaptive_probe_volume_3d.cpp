/**************************************************************************/
/*  adaptive_probe_volume_3d.cpp                                          */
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

#include "adaptive_probe_volume_3d.h"

#include "core/config/project_settings.h"
#include "core/object/class_db.h"
#include "core/templates/sort_array.h"
#include "scene/3d/camera_3d.h"
#include "scene/3d/visual_instance_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/viewport.h"
#include "scene/main/window.h"
#include "servers/rendering/rendering_server.h"

/* AdaptiveProbeVolumeData */

void AdaptiveProbeVolumeData::_ensure_scenario_registered(const StringName &p_scenario) {
	if (p_scenario == StringName()) {
		return;
	}
	if (!scenario_names.has(p_scenario)) {
		scenario_names.push_back(p_scenario);
	}
}

Vector3i AdaptiveProbeVolumeData::_compute_cell_coord(const Vector3i &p_base_coord, int p_level) const {
	float brick_extent = min_brick_size * float(1 << CLAMP(p_level, 0, 6));
	Vector3 center = Vector3(p_base_coord) * min_brick_size + Vector3(brick_extent, brick_extent, brick_extent) * 0.5f;
	float cs = MAX(cell_size, min_brick_size);
	return Vector3i(
			int(Math::floor(center.x / cs)),
			int(Math::floor(center.y / cs)),
			int(Math::floor(center.z / cs)));
}

void AdaptiveProbeVolumeData::_rebuild_cell_index() {
	cell_to_bricks.clear();
	for (int i = 0; i < bricks.size(); i++) {
		Vector3i cc = _compute_cell_coord(bricks[i].base_coord, bricks[i].level);
		bricks.write[i].cell_coord = cc;
		cell_to_bricks[cc].push_back(i);
	}
}

void AdaptiveProbeVolumeData::set_bounds(const AABB &p_bounds) {
	bounds = p_bounds.abs();
	emit_changed();
}

void AdaptiveProbeVolumeData::set_min_brick_size(float p_size) {
	min_brick_size = CLAMP(p_size, 0.25f, 32.0f);
	_rebuild_cell_index();
	emit_changed();
}

void AdaptiveProbeVolumeData::set_max_subdivision_levels(int p_levels) {
	max_subdivision_levels = CLAMP(p_levels, 1, 4);
	emit_changed();
}

void AdaptiveProbeVolumeData::set_cell_size(float p_size) {
	cell_size = MAX(p_size, 0.5f);
	_rebuild_cell_index();
	emit_changed();
}

void AdaptiveProbeVolumeData::clear() {
	bricks.clear();
	cell_to_bricks.clear();
	scenario_names.clear();
	emit_changed();
}

int AdaptiveProbeVolumeData::add_brick(const Vector3i &p_base_coord, int p_level, const PackedFloat32Array &p_sh_l1_data, const PackedByteArray &p_validity, const StringName &p_scenario) {
	Brick b;
	b.base_coord = p_base_coord;
	b.level = CLAMP(p_level, 0, max_subdivision_levels - 1);
	b.cell_coord = _compute_cell_coord(b.base_coord, b.level);

	if (p_validity.size() == BRICK_PROBE_COUNT) {
		b.validity = p_validity;
	} else {
		b.validity.resize(BRICK_PROBE_COUNT);
		b.validity.fill(255);
	}

	StringName scenario = (p_scenario == StringName()) ? StringName("Default") : p_scenario;
	_ensure_scenario_registered(scenario);

	if (p_sh_l1_data.size() == SH_L1_FLOATS_PER_BRICK) {
		b.scenario_sh[scenario] = p_sh_l1_data;
	} else {
		PackedFloat32Array zero_sh;
		zero_sh.resize(SH_L1_FLOATS_PER_BRICK);
		zero_sh.fill(0.0f);
		b.scenario_sh[scenario] = zero_sh;
	}

	int idx = bricks.size();
	bricks.push_back(b);
	cell_to_bricks[b.cell_coord].push_back(idx);
	emit_changed();
	return idx;
}

void AdaptiveProbeVolumeData::set_brick_scenario_data(int p_brick_index, const StringName &p_scenario, const PackedFloat32Array &p_sh_l1_data) {
	ERR_FAIL_INDEX(p_brick_index, bricks.size());
	ERR_FAIL_COND_MSG(p_sh_l1_data.size() != SH_L1_FLOATS_PER_BRICK, "APV brick SH L1 data must contain exactly 768 floats (64 probes x 12 floats).");
	StringName scenario = (p_scenario == StringName()) ? StringName("Default") : p_scenario;
	_ensure_scenario_registered(scenario);
	bricks.write[p_brick_index].scenario_sh[scenario] = p_sh_l1_data;
	emit_changed();
}

void AdaptiveProbeVolumeData::set_brick_validity(int p_brick_index, const PackedByteArray &p_validity) {
	ERR_FAIL_INDEX(p_brick_index, bricks.size());
	ERR_FAIL_COND_MSG(p_validity.size() != BRICK_PROBE_COUNT, "APV brick validity must contain exactly 64 bytes.");
	bricks.write[p_brick_index].validity = p_validity;
	emit_changed();
}

Vector3i AdaptiveProbeVolumeData::get_brick_base_coord(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, bricks.size(), Vector3i());
	return bricks[p_index].base_coord;
}

int AdaptiveProbeVolumeData::get_brick_level(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, bricks.size(), 0);
	return bricks[p_index].level;
}

AABB AdaptiveProbeVolumeData::get_brick_world_aabb(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, bricks.size(), AABB());
	const Brick &b = bricks[p_index];
	float extent = min_brick_size * float(1 << CLAMP(b.level, 0, 6));
	Vector3 pos = bounds.position + Vector3(b.base_coord) * min_brick_size;
	return AABB(pos, Vector3(extent, extent, extent));
}

PackedFloat32Array AdaptiveProbeVolumeData::get_brick_sh_data(int p_index, const StringName &p_scenario) const {
	ERR_FAIL_INDEX_V(p_index, bricks.size(), PackedFloat32Array());
	const Brick &b = bricks[p_index];
	const PackedFloat32Array *ptr = b.scenario_sh.getptr(p_scenario);
	if (ptr != nullptr) {
		return *ptr;
	}
	if (!scenario_names.is_empty()) {
		const PackedFloat32Array *fallback = b.scenario_sh.getptr(scenario_names[0]);
		if (fallback != nullptr) {
			return *fallback;
		}
	}
	return PackedFloat32Array();
}

PackedByteArray AdaptiveProbeVolumeData::get_brick_validity(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, bricks.size(), PackedByteArray());
	return bricks[p_index].validity;
}

TypedArray<Vector3i> AdaptiveProbeVolumeData::get_cell_coords() const {
	TypedArray<Vector3i> out;
	out.resize(cell_to_bricks.size());
	int idx = 0;
	for (const KeyValue<Vector3i, Vector<int32_t>> &E : cell_to_bricks) {
		out[idx++] = E.key;
	}
	return out;
}

PackedInt32Array AdaptiveProbeVolumeData::get_cell_brick_indices(const Vector3i &p_cell_coord) const {
	PackedInt32Array out;
	const Vector<int32_t> *list = cell_to_bricks.getptr(p_cell_coord);
	if (list == nullptr) {
		return out;
	}
	out.resize(list->size());
	for (int i = 0; i < list->size(); i++) {
		out.set(i, (*list)[i]);
	}
	return out;
}

AABB AdaptiveProbeVolumeData::get_cell_world_aabb(const Vector3i &p_cell_coord) const {
	float cs = MAX(cell_size, min_brick_size);
	return AABB(bounds.position + Vector3(p_cell_coord) * cs, Vector3(cs, cs, cs));
}

PackedStringArray AdaptiveProbeVolumeData::get_scenario_names() const {
	PackedStringArray out;
	out.resize(scenario_names.size());
	for (int i = 0; i < scenario_names.size(); i++) {
		out.set(i, String(scenario_names[i]));
	}
	return out;
}

bool AdaptiveProbeVolumeData::has_scenario(const StringName &p_scenario) const {
	return scenario_names.has(p_scenario);
}

void AdaptiveProbeVolumeData::remove_scenario(const StringName &p_scenario) {
	scenario_names.erase(p_scenario);
	for (int i = 0; i < bricks.size(); i++) {
		bricks.write[i].scenario_sh.erase(p_scenario);
	}
	emit_changed();
}

Color AdaptiveProbeVolumeData::sample_irradiance_cpu(const Vector3 &p_world_pos, const Vector3 &p_normal, const StringName &p_scenario_a, const StringName &p_scenario_b, float p_blend, float p_normal_bias, float p_view_bias, const Vector3 &p_view_dir, float p_anti_leak_strength) const {
	if (bricks.is_empty()) {
		return Color(0.0f, 0.0f, 0.0f, 0.0f);
	}

	Vector3 n = p_normal.length_squared() > 1e-8f ? p_normal.normalized() : Vector3(0.0f, 1.0f, 0.0f);
	Vector3 v = p_view_dir.length_squared() > 1e-8f ? p_view_dir.normalized() : Vector3();
	Vector3 sample_pos = p_world_pos + n * p_normal_bias + v * p_view_bias;

	// Find finest-level brick containing sample_pos.
	int best_idx = -1;
	int best_level = 999;
	for (int i = 0; i < bricks.size(); i++) {
		const Brick &b = bricks[i];
		if (b.level >= best_level) {
			continue;
		}
		AABB aabb = get_brick_world_aabb(i);
		if (aabb.has_point(sample_pos)) {
			best_idx = i;
			best_level = b.level;
			if (best_level == 0) {
				break;
			}
		}
	}

	if (best_idx < 0) {
		return Color(0.0f, 0.0f, 0.0f, 0.0f);
	}

	const Brick &b = bricks[best_idx];
	AABB aabb = get_brick_world_aabb(best_idx);
	Vector3 local_uvw = (sample_pos - aabb.position) / aabb.size;
	local_uvw = local_uvw.clamp(Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 1.0f, 1.0f));

	Vector3 probe_coord = local_uvw * 3.0f;
	Vector3i p0(
			CLAMP(int(Math::floor(probe_coord.x)), 0, 2),
			CLAMP(int(Math::floor(probe_coord.y)), 0, 2),
			CLAMP(int(Math::floor(probe_coord.z)), 0, 2));
	Vector3 f = probe_coord - Vector3(p0);

	PackedFloat32Array sh_a = get_brick_sh_data(best_idx, p_scenario_a);
	if (sh_a.size() != SH_L1_FLOATS_PER_BRICK) {
		return Color(0.0f, 0.0f, 0.0f, 0.0f);
	}
	PackedFloat32Array sh_b;
	float blend = CLAMP(p_blend, 0.0f, 1.0f);
	if (blend > 0.0f && p_scenario_b != StringName() && has_scenario(p_scenario_b)) {
		sh_b = get_brick_sh_data(best_idx, p_scenario_b);
	}
	bool use_blend = (sh_b.size() == SH_L1_FLOATS_PER_BRICK && blend > 0.0f);

	float sh_r[4] = { 0, 0, 0, 0 };
	float sh_g[4] = { 0, 0, 0, 0 };
	float sh_b_ch[4] = { 0, 0, 0, 0 };
	float val_sum = 0.0f;

	const float *pa = sh_a.ptr();
	const float *pb = use_blend ? sh_b.ptr() : nullptr;
	const uint8_t *pv = b.validity.ptr();

	for (int dz = 0; dz <= 1; dz++) {
		float wz = dz ? f.z : (1.0f - f.z);
		for (int dy = 0; dy <= 1; dy++) {
			float wy = dy ? f.y : (1.0f - f.y);
			for (int dx = 0; dx <= 1; dx++) {
				float wx = dx ? f.x : (1.0f - f.x);
				float w = wx * wy * wz;
				int px = p0.x + dx;
				int py = p0.y + dy;
				int pz = p0.z + dz;
				int pi = (pz * 4 + py) * 4 + px;
				int base = pi * SH_L1_FLOATS_PER_PROBE;
				for (int c = 0; c < 4; c++) {
					float r_c = pa[base + c];
					float g_c = pa[base + 4 + c];
					float b_c = pa[base + 8 + c];
					if (use_blend) {
						r_c = Math::lerp(r_c, pb[base + c], blend);
						g_c = Math::lerp(g_c, pb[base + 4 + c], blend);
						b_c = Math::lerp(b_c, pb[base + 8 + c], blend);
					}
					sh_r[c] += r_c * w;
					sh_g[c] += g_c * w;
					sh_b_ch[c] += b_c * w;
				}
				val_sum += (float(pv[pi]) / 255.0f) * w;
			}
		}
	}

	float r = MAX(0.0f, sh_r[0] + sh_r[1] * n.x + sh_r[2] * n.y + sh_r[3] * n.z);
	float g = MAX(0.0f, sh_g[0] + sh_g[1] * n.x + sh_g[2] * n.y + sh_g[3] * n.z);
	float bl = MAX(0.0f, sh_b_ch[0] + sh_b_ch[1] * n.x + sh_b_ch[2] * n.y + sh_b_ch[3] * n.z);
	float validity_weight = Math::lerp(1.0f, CLAMP(val_sum, 0.05f, 1.0f), CLAMP(p_anti_leak_strength, 0.0f, 1.0f));
	return Color(r, g, bl, validity_weight);
}

void AdaptiveProbeVolumeData::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_bounds", "bounds"), &AdaptiveProbeVolumeData::set_bounds);
	ClassDB::bind_method(D_METHOD("get_bounds"), &AdaptiveProbeVolumeData::get_bounds);
	ClassDB::bind_method(D_METHOD("set_min_brick_size", "size"), &AdaptiveProbeVolumeData::set_min_brick_size);
	ClassDB::bind_method(D_METHOD("get_min_brick_size"), &AdaptiveProbeVolumeData::get_min_brick_size);
	ClassDB::bind_method(D_METHOD("set_max_subdivision_levels", "levels"), &AdaptiveProbeVolumeData::set_max_subdivision_levels);
	ClassDB::bind_method(D_METHOD("get_max_subdivision_levels"), &AdaptiveProbeVolumeData::get_max_subdivision_levels);
	ClassDB::bind_method(D_METHOD("set_cell_size", "size"), &AdaptiveProbeVolumeData::set_cell_size);
	ClassDB::bind_method(D_METHOD("get_cell_size"), &AdaptiveProbeVolumeData::get_cell_size);

	ClassDB::bind_method(D_METHOD("clear"), &AdaptiveProbeVolumeData::clear);
	ClassDB::bind_method(D_METHOD("add_brick", "base_coord", "level", "sh_l1_data", "validity", "scenario"), &AdaptiveProbeVolumeData::add_brick, DEFVAL(StringName("Default")));
	ClassDB::bind_method(D_METHOD("set_brick_scenario_data", "brick_index", "scenario", "sh_l1_data"), &AdaptiveProbeVolumeData::set_brick_scenario_data);
	ClassDB::bind_method(D_METHOD("set_brick_validity", "brick_index", "validity"), &AdaptiveProbeVolumeData::set_brick_validity);

	ClassDB::bind_method(D_METHOD("get_brick_count"), &AdaptiveProbeVolumeData::get_brick_count);
	ClassDB::bind_method(D_METHOD("get_brick_base_coord", "index"), &AdaptiveProbeVolumeData::get_brick_base_coord);
	ClassDB::bind_method(D_METHOD("get_brick_level", "index"), &AdaptiveProbeVolumeData::get_brick_level);
	ClassDB::bind_method(D_METHOD("get_brick_world_aabb", "index"), &AdaptiveProbeVolumeData::get_brick_world_aabb);
	ClassDB::bind_method(D_METHOD("get_brick_sh_data", "index", "scenario"), &AdaptiveProbeVolumeData::get_brick_sh_data, DEFVAL(StringName("Default")));
	ClassDB::bind_method(D_METHOD("get_brick_validity", "index"), &AdaptiveProbeVolumeData::get_brick_validity);

	ClassDB::bind_method(D_METHOD("get_cell_count"), &AdaptiveProbeVolumeData::get_cell_count);
	ClassDB::bind_method(D_METHOD("get_cell_coords"), &AdaptiveProbeVolumeData::get_cell_coords);
	ClassDB::bind_method(D_METHOD("get_cell_brick_indices", "cell_coord"), &AdaptiveProbeVolumeData::get_cell_brick_indices);
	ClassDB::bind_method(D_METHOD("get_cell_world_aabb", "cell_coord"), &AdaptiveProbeVolumeData::get_cell_world_aabb);

	ClassDB::bind_method(D_METHOD("get_scenario_names"), &AdaptiveProbeVolumeData::get_scenario_names);
	ClassDB::bind_method(D_METHOD("has_scenario", "scenario"), &AdaptiveProbeVolumeData::has_scenario);
	ClassDB::bind_method(D_METHOD("remove_scenario", "scenario"), &AdaptiveProbeVolumeData::remove_scenario);
	ClassDB::bind_method(D_METHOD("sample_irradiance_cpu", "world_pos", "normal", "scenario_a", "scenario_b", "blend", "normal_bias", "view_bias", "view_dir", "anti_leak_strength"), &AdaptiveProbeVolumeData::sample_irradiance_cpu, DEFVAL(StringName("Default")), DEFVAL(StringName()), DEFVAL(0.0f), DEFVAL(0.3f), DEFVAL(0.2f), DEFVAL(Vector3()), DEFVAL(0.7f));

	ADD_PROPERTY(PropertyInfo(Variant::AABB, "bounds"), "set_bounds", "get_bounds");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_brick_size", PROPERTY_HINT_RANGE, "0.25,32.0,0.25,suffix:m"), "set_min_brick_size", "get_min_brick_size");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_subdivision_levels", PROPERTY_HINT_RANGE, "1,4,1"), "set_max_subdivision_levels", "get_max_subdivision_levels");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cell_size", PROPERTY_HINT_RANGE, "1.0,128.0,0.5,suffix:m"), "set_cell_size", "get_cell_size");

	BIND_CONSTANT(BRICK_PROBES_PER_AXIS);
	BIND_CONSTANT(BRICK_PROBE_COUNT);
	BIND_CONSTANT(SH_L1_FLOATS_PER_PROBE);
	BIND_CONSTANT(SH_L1_FLOATS_PER_BRICK);
}

/* AdaptiveProbeVolume3D */

void AdaptiveProbeVolume3D::_sync_gpu_params() {
	if (RS::get_singleton() != nullptr && uploaded_to_rs) {
		RS::get_singleton()->gi_apv_set_params(is_visible_in_tree() && energy > 0.0f, energy, normal_bias, view_bias, anti_leak_strength);
	}
}

void AdaptiveProbeVolume3D::_subdivide_recursive(const Vector3 &p_vol_min, const Vector3i &p_coord, int p_level, const Vector<AABB> &p_detail_bounds, const Vector3i &p_grid_max, Vector<Pair<Vector3i, int>> &r_out_bricks) const {
	int step = 1 << p_level;
	if (p_coord.x >= p_grid_max.x || p_coord.y >= p_grid_max.y || p_coord.z >= p_grid_max.z) {
		return;
	}

	float extent = min_brick_size * float(step);
	AABB brick_aabb(p_vol_min + Vector3(p_coord) * min_brick_size, Vector3(extent, extent, extent));

	bool needs_subdivision = false;
	if (p_level > 0 && !p_detail_bounds.is_empty()) {
		AABB expanded = brick_aabb.grow(min_brick_size * 0.5f);
		for (int i = 0; i < p_detail_bounds.size(); i++) {
			if (expanded.intersects(p_detail_bounds[i])) {
				needs_subdivision = true;
				break;
			}
		}
	}

	if (needs_subdivision) {
		int half_step = 1 << (p_level - 1);
		for (int dz = 0; dz < 2; dz++) {
			for (int dy = 0; dy < 2; dy++) {
				for (int dx = 0; dx < 2; dx++) {
					Vector3i child(p_coord.x + dx * half_step, p_coord.y + dy * half_step, p_coord.z + dz * half_step);
					_subdivide_recursive(p_vol_min, child, p_level - 1, p_detail_bounds, p_grid_max, r_out_bricks);
				}
			}
		}
	} else {
		r_out_bricks.push_back(Pair<Vector3i, int>(p_coord, p_level));
	}
}

void AdaptiveProbeVolume3D::_collect_scene_geometry_aabbs(Node *p_node, const AABB &p_vol_aabb, Vector<AABB> &r_aabbs) const {
	if (p_node == nullptr) {
		return;
	}
	GeometryInstance3D *gi = Object::cast_to<GeometryInstance3D>(p_node);
	if (gi != nullptr && gi->is_visible_in_tree()) {
		AABB world_aabb = gi->get_global_transform().xform(gi->get_aabb());
		if (world_aabb.has_volume() && p_vol_aabb.intersects(world_aabb)) {
			r_aabbs.push_back(world_aabb);
		}
	}
	int count = p_node->get_child_count();
	for (int i = 0; i < count; i++) {
		_collect_scene_geometry_aabbs(p_node->get_child(i), p_vol_aabb, r_aabbs);
	}
}

int AdaptiveProbeVolume3D::build_adaptive_bricks(const TypedArray<AABB> &p_detail_bounds) {
	if (probe_data.is_null()) {
		probe_data.instantiate();
	}
	probe_data->clear();

	Vector3 origin = is_inside_tree() ? get_global_position() : get_position();
	Vector3 vol_min = origin - size * 0.5f;
	int coarse_step = 1 << (max_subdivision_levels - 1);
	Vector3i grid_cells(
			MAX(1, int(Math::ceil(size.x / min_brick_size))),
			MAX(1, int(Math::ceil(size.y / min_brick_size))),
			MAX(1, int(Math::ceil(size.z / min_brick_size))));
	// Clamp grid cells to keep indirection textures compact.
	grid_cells.x = MIN(grid_cells.x, 128);
	grid_cells.y = MIN(grid_cells.y, 128);
	grid_cells.z = MIN(grid_cells.z, 128);

	AABB vol_bounds(vol_min, Vector3(grid_cells) * min_brick_size);
	probe_data->set_bounds(vol_bounds);
	probe_data->set_min_brick_size(min_brick_size);
	probe_data->set_max_subdivision_levels(max_subdivision_levels);
	probe_data->set_cell_size(min_brick_size * float(coarse_step) * 2.0f);

	Vector<AABB> details;
	details.resize(p_detail_bounds.size());
	for (int i = 0; i < p_detail_bounds.size(); i++) {
		details.write[i] = p_detail_bounds[i];
	}

	Vector<Pair<Vector3i, int>> brick_specs;
	for (int z = 0; z < grid_cells.z; z += coarse_step) {
		for (int y = 0; y < grid_cells.y; y += coarse_step) {
			for (int x = 0; x < grid_cells.x; x += coarse_step) {
				_subdivide_recursive(vol_min, Vector3i(x, y, z), max_subdivision_levels - 1, details, grid_cells, brick_specs);
			}
		}
	}

	PackedFloat32Array empty_sh;
	empty_sh.resize(AdaptiveProbeVolumeData::SH_L1_FLOATS_PER_BRICK);
	empty_sh.fill(0.0f);
	PackedByteArray full_valid;
	full_valid.resize(AdaptiveProbeVolumeData::BRICK_PROBE_COUNT);
	full_valid.fill(255);

	StringName scenario = (active_scenario == StringName()) ? StringName("Default") : active_scenario;
	for (int i = 0; i < brick_specs.size(); i++) {
		probe_data->add_brick(brick_specs[i].first, brick_specs[i].second, empty_sh, full_valid, scenario);
	}

	clear_streaming();
	return probe_data->get_brick_count();
}

int AdaptiveProbeVolume3D::build_from_scene_tree() {
	Vector3 origin = is_inside_tree() ? get_global_position() : get_position();
	AABB vol_aabb(origin - size * 0.5f, size);
	Vector<AABB> aabbs;
	if (is_inside_tree() && get_tree() != nullptr && get_tree()->get_root() != nullptr) {
		_collect_scene_geometry_aabbs(get_tree()->get_root(), vol_aabb, aabbs);
	}
	TypedArray<AABB> detail_bounds;
	detail_bounds.resize(aabbs.size());
	for (int i = 0; i < aabbs.size(); i++) {
		detail_bounds[i] = aabbs[i];
	}
	return build_adaptive_bricks(detail_bounds);
}

int AdaptiveProbeVolume3D::bake_analytic_scenario(const StringName &p_scenario_name, const Color &p_sky_color, const Color &p_ground_color, const Vector3 &p_sun_dir, const Color &p_sun_color, float p_sun_energy, const TypedArray<AABB> &p_occluders) {
	if (probe_data.is_null() || probe_data->get_brick_count() == 0) {
		build_adaptive_bricks();
	}
	ERR_FAIL_COND_V(probe_data.is_null(), 0);

	StringName scenario = (p_scenario_name == StringName()) ? StringName("Default") : p_scenario_name;
	Vector3 sun_to_light = p_sun_dir.length_squared() > 1e-8f ? -p_sun_dir.normalized() : Vector3(0.0f, 1.0f, 0.0f);
	Color sky_lin = p_sky_color.srgb_to_linear();
	Color ground_lin = p_ground_color.srgb_to_linear();
	Color sun_lin = p_sun_color.srgb_to_linear() * MAX(0.0f, p_sun_energy);

	Vector<AABB> occluders;
	occluders.resize(p_occluders.size());
	for (int i = 0; i < p_occluders.size(); i++) {
		occluders.write[i] = p_occluders[i];
	}

	const int brick_count = probe_data->get_brick_count();
	for (int b_idx = 0; b_idx < brick_count; b_idx++) {
		AABB b_aabb = probe_data->get_brick_world_aabb(b_idx);
		PackedFloat32Array sh;
		sh.resize(AdaptiveProbeVolumeData::SH_L1_FLOATS_PER_BRICK);
		float *sh_w = sh.ptrw();

		PackedByteArray validity;
		validity.resize(AdaptiveProbeVolumeData::BRICK_PROBE_COUNT);
		uint8_t *val_w = validity.ptrw();

		for (int pz = 0; pz < 4; pz++) {
			for (int py = 0; py < 4; py++) {
				for (int px = 0; px < 4; px++) {
					Vector3 probe_pos = b_aabb.position + Vector3(float(px) / 3.0f, float(py) / 3.0f, float(pz) / 3.0f) * b_aabb.size;
					bool occluded = false;
					for (int o = 0; o < occluders.size(); o++) {
						if (occluders[o].has_point(probe_pos)) {
							occluded = true;
							break;
						}
					}

					float sun_vis = occluded ? 0.1f : 1.0f;
					float amb_vis = occluded ? 0.35f : 1.0f;

					// Hemisphere sky/ground + clamped cosine directional sun projected to L1 SH.
					float l0_r = 0.5f * (sky_lin.r + ground_lin.r) * amb_vis + 0.25f * sun_lin.r * sun_vis;
					float l0_g = 0.5f * (sky_lin.g + ground_lin.g) * amb_vis + 0.25f * sun_lin.g * sun_vis;
					float l0_b = 0.5f * (sky_lin.b + ground_lin.b) * amb_vis + 0.25f * sun_lin.b * sun_vis;

					float l1x_r = 0.5f * sun_lin.r * sun_vis * sun_to_light.x;
					float l1y_r = 0.5f * (sky_lin.r - ground_lin.r) * amb_vis + 0.5f * sun_lin.r * sun_vis * sun_to_light.y;
					float l1z_r = 0.5f * sun_lin.r * sun_vis * sun_to_light.z;

					float l1x_g = 0.5f * sun_lin.g * sun_vis * sun_to_light.x;
					float l1y_g = 0.5f * (sky_lin.g - ground_lin.g) * amb_vis + 0.5f * sun_lin.g * sun_vis * sun_to_light.y;
					float l1z_g = 0.5f * sun_lin.g * sun_vis * sun_to_light.z;

					float l1x_b = 0.5f * sun_lin.b * sun_vis * sun_to_light.x;
					float l1y_b = 0.5f * (sky_lin.b - ground_lin.b) * amb_vis + 0.5f * sun_lin.b * sun_vis * sun_to_light.y;
					float l1z_b = 0.5f * sun_lin.b * sun_vis * sun_to_light.z;

					int pi = (pz * 4 + py) * 4 + px;
					int base = pi * AdaptiveProbeVolumeData::SH_L1_FLOATS_PER_PROBE;
					sh_w[base + 0] = l0_r;
					sh_w[base + 1] = l1x_r;
					sh_w[base + 2] = l1y_r;
					sh_w[base + 3] = l1z_r;
					sh_w[base + 4] = l0_g;
					sh_w[base + 5] = l1x_g;
					sh_w[base + 6] = l1y_g;
					sh_w[base + 7] = l1z_g;
					sh_w[base + 8] = l0_b;
					sh_w[base + 9] = l1x_b;
					sh_w[base + 10] = l1y_b;
					sh_w[base + 11] = l1z_b;

					val_w[pi] = occluded ? 0 : 255;
				}
			}
		}

		probe_data->set_brick_scenario_data(b_idx, scenario, sh);
		probe_data->set_brick_validity(b_idx, validity);
	}

	gpu_dirty = true;
	return brick_count;
}

bool AdaptiveProbeVolume3D::_upload_loaded_bricks_to_gpu() {
	if (RS::get_singleton() == nullptr || probe_data.is_null()) {
		return false;
	}
	if (loaded_brick_indices.is_empty()) {
		if (uploaded_to_rs) {
			RS::get_singleton()->gi_apv_clear();
			uploaded_to_rs = false;
		}
		gpu_dirty = false;
		return false;
	}

	const AABB bounds = probe_data->get_bounds();
	const float mb = MAX(0.25f, probe_data->get_min_brick_size());
	const Vector3i indir_size(
			CLAMP(int(Math::ceil(bounds.size.x / mb)), 1, 128),
			CLAMP(int(Math::ceil(bounds.size.y / mb)), 1, 128),
			CLAMP(int(Math::ceil(bounds.size.z / mb)), 1, 128));

	const int brick_count = loaded_brick_indices.size();
	int bpa = 1;
	while (bpa * bpa * bpa < brick_count && bpa < 32) {
		bpa++;
	}
	const int pool_axis = bpa * 4;
	const int64_t pool_texels = int64_t(pool_axis) * pool_axis * pool_axis;

	PackedInt32Array indir_table;
	indir_table.resize(int64_t(indir_size.x) * indir_size.y * indir_size.z);
	indir_table.fill(0);
	int32_t *indir_w = indir_table.ptrw();

	PackedFloat32Array pool_sh_r;
	PackedFloat32Array pool_sh_g;
	PackedFloat32Array pool_sh_b;
	PackedByteArray pool_validity;
	pool_sh_r.resize(pool_texels * 4);
	pool_sh_g.resize(pool_texels * 4);
	pool_sh_b.resize(pool_texels * 4);
	pool_validity.resize(pool_texels);
	pool_sh_r.fill(0.0f);
	pool_sh_g.fill(0.0f);
	pool_sh_b.fill(0.0f);
	pool_validity.fill(255);

	float *sh_r_w = pool_sh_r.ptrw();
	float *sh_g_w = pool_sh_g.ptrw();
	float *sh_b_w = pool_sh_b.ptrw();
	uint8_t *val_w = pool_validity.ptrw();

	// Sort loaded bricks coarse-to-fine so finer bricks overwrite coarser ones in the indirection 3D texture.
	Vector<Pair<int, int>> sorted_bricks; // (level_desc, pool_slot)
	sorted_bricks.resize(brick_count);
	for (int i = 0; i < brick_count; i++) {
		sorted_bricks.write[i] = Pair<int, int>(probe_data->get_brick_level(loaded_brick_indices[i]), i);
	}
	struct CoarseFirstComp {
		bool operator()(const Pair<int, int> &p_a, const Pair<int, int> &p_b) const {
			return p_a.first > p_b.first;
		}
	};
	SortArray<Pair<int, int>, CoarseFirstComp> sorter;
	sorter.sort(sorted_bricks.ptrw(), sorted_bricks.size());

	const bool do_blend = (scenario_blend_weight > 0.0f && blend_scenario != StringName() && probe_data->has_scenario(blend_scenario));
	const float blend_w = CLAMP(scenario_blend_weight, 0.0f, 1.0f);

	for (int s = 0; s < brick_count; s++) {
		int pool_slot = sorted_bricks[s].second;
		int brick_idx = loaded_brick_indices[pool_slot];
		const AdaptiveProbeVolumeData::Brick &brick = probe_data->get_brick_internal(brick_idx);

		// Paint indirection grid cells covered by this brick.
		uint32_t entry = (uint32_t(pool_slot) & 0xFFFFu) | ((uint32_t(brick.level) & 0xFFu) << 16) | 0x01000000u;
		int span = 1 << CLAMP(brick.level, 0, 6);
		int z_end = MIN(brick.base_coord.z + span, indir_size.z);
		int y_end = MIN(brick.base_coord.y + span, indir_size.y);
		int x_end = MIN(brick.base_coord.x + span, indir_size.x);
		for (int gz = MAX(0, brick.base_coord.z); gz < z_end; gz++) {
			for (int gy = MAX(0, brick.base_coord.y); gy < y_end; gy++) {
				int64_t row = (int64_t(gz) * indir_size.y + gy) * indir_size.x;
				for (int gx = MAX(0, brick.base_coord.x); gx < x_end; gx++) {
					indir_w[row + gx] = int32_t(entry);
				}
			}
		}

		// Copy 4x4x4 probes into brick pool slot with optional scenario interpolation.
		int sx = (pool_slot % bpa) * 4;
		int sy = ((pool_slot / bpa) % bpa) * 4;
		int sz = (pool_slot / (bpa * bpa)) * 4;

		PackedFloat32Array sh_a = probe_data->get_brick_sh_data(brick_idx, active_scenario);
		PackedFloat32Array sh_b = do_blend ? probe_data->get_brick_sh_data(brick_idx, blend_scenario) : PackedFloat32Array();
		const float *pa = (sh_a.size() == AdaptiveProbeVolumeData::SH_L1_FLOATS_PER_BRICK) ? sh_a.ptr() : nullptr;
		const float *pb = (do_blend && sh_b.size() == AdaptiveProbeVolumeData::SH_L1_FLOATS_PER_BRICK) ? sh_b.ptr() : nullptr;
		const uint8_t *pv = (brick.validity.size() == AdaptiveProbeVolumeData::BRICK_PROBE_COUNT) ? brick.validity.ptr() : nullptr;

		for (int pz = 0; pz < 4; pz++) {
			for (int py = 0; py < 4; py++) {
				for (int px = 0; px < 4; px++) {
					int pi = (pz * 4 + py) * 4 + px;
					int64_t tex_idx = (int64_t(sz + pz) * pool_axis + (sy + py)) * pool_axis + (sx + px);
					val_w[tex_idx] = pv != nullptr ? pv[pi] : 255;

					if (pa != nullptr) {
						int base = pi * AdaptiveProbeVolumeData::SH_L1_FLOATS_PER_PROBE;
						for (int c = 0; c < 4; c++) {
							float rc = pa[base + c];
							float gc = pa[base + 4 + c];
							float bc = pa[base + 8 + c];
							if (pb != nullptr) {
								rc = Math::lerp(rc, pb[base + c], blend_w);
								gc = Math::lerp(gc, pb[base + 4 + c], blend_w);
								bc = Math::lerp(bc, pb[base + 8 + c], blend_w);
							}
							sh_r_w[tex_idx * 4 + c] = rc;
							sh_g_w[tex_idx * 4 + c] = gc;
							sh_b_w[tex_idx * 4 + c] = bc;
						}
					}
				}
			}
		}
	}

	Dictionary payload;
	payload["volume_min"] = bounds.position;
	payload["min_brick_size"] = mb;
	payload["indirection_size"] = indir_size;
	payload["indirection_table"] = indir_table;
	payload["brick_count"] = brick_count;
	payload["pool_bricks_per_axis"] = bpa;
	payload["pool_sh_r"] = pool_sh_r;
	payload["pool_sh_g"] = pool_sh_g;
	payload["pool_sh_b"] = pool_sh_b;
	payload["pool_validity"] = pool_validity;

	RS::get_singleton()->gi_apv_upload_bricks(payload);
	uploaded_to_rs = true;
	_sync_gpu_params();
	gpu_dirty = false;
	return true;
}

Dictionary AdaptiveProbeVolume3D::update_streaming(const Vector3 &p_focus_position, int p_max_bricks_per_frame) {
	Dictionary stats;
	if (probe_data.is_null() || probe_data->get_brick_count() == 0) {
		clear_streaming();
		stats["loaded_cells"] = 0;
		stats["loaded_bricks"] = 0;
		stats["total_cells"] = 0;
		stats["total_bricks"] = 0;
		stats["bricks_streamed_this_frame"] = 0;
		stats["cells_evicted_this_frame"] = 0;
		stats["uploaded_to_gpu"] = false;
		last_streaming_stats = stats;
		return stats;
	}

	int max_loaded = 4096;
	int budget = 64;
	if (ProjectSettings::get_singleton() != nullptr) {
		if (ProjectSettings::get_singleton()->has_setting("rendering/global_illumination/apv/max_loaded_bricks")) {
			max_loaded = MAX(64, int(GLOBAL_GET("rendering/global_illumination/apv/max_loaded_bricks")));
		}
		if (ProjectSettings::get_singleton()->has_setting("rendering/global_illumination/apv/streaming_budget_per_frame")) {
			budget = MAX(1, int(GLOBAL_GET("rendering/global_illumination/apv/streaming_budget_per_frame")));
		}
	}
	if (p_max_bricks_per_frame > 0) {
		budget = p_max_bricks_per_frame;
	}

	const float load_r = MAX(1.0f, streaming_radius);
	const float evict_r = load_r * 1.15f; // Hysteresis prevents boundary thrashing.

	// 1. Evict out-of-range cells.
	Vector<Vector3i> to_evict;
	for (const Vector3i &cc : loaded_cells) {
		AABB caabb = probe_data->get_cell_world_aabb(cc);
		Vector3 closest = p_focus_position.clamp(caabb.position, caabb.position + caabb.size);
		if (closest.distance_to(p_focus_position) > evict_r) {
			to_evict.push_back(cc);
		}
	}
	int evicted_cells = to_evict.size();
	if (evicted_cells > 0) {
		for (int i = 0; i < evicted_cells; i++) {
			loaded_cells.erase(to_evict[i]);
		}
		gpu_dirty = true;
	}

	// 2. Gather candidate unloaded cells within load_r, sorted nearest-first.
	struct CellCandidate {
		Vector3i coord;
		float dist_sq = 0.0f;
		bool operator<(const CellCandidate &p_other) const {
			return dist_sq < p_other.dist_sq;
		}
	};
	Vector<CellCandidate> candidates;
	TypedArray<Vector3i> all_cells = probe_data->get_cell_coords();
	for (int i = 0; i < all_cells.size(); i++) {
		Vector3i cc = all_cells[i];
		if (loaded_cells.has(cc)) {
			continue;
		}
		AABB caabb = probe_data->get_cell_world_aabb(cc);
		Vector3 closest = p_focus_position.clamp(caabb.position, caabb.position + caabb.size);
		float d2 = closest.distance_squared_to(p_focus_position);
		if (d2 <= load_r * load_r) {
			candidates.push_back({ cc, d2 });
		}
	}
	if (!candidates.is_empty()) {
		SortArray<CellCandidate> sorter;
		sorter.sort(candidates.ptrw(), candidates.size());
	}

	// Count currently loaded bricks after eviction.
	int current_brick_count = 0;
	for (const Vector3i &cc : loaded_cells) {
		current_brick_count += probe_data->get_cell_brick_indices(cc).size();
	}

	int streamed_bricks = 0;
	for (int i = 0; i < candidates.size(); i++) {
		int cell_bricks = probe_data->get_cell_brick_indices(candidates[i].coord).size();
		if (cell_bricks == 0) {
			continue;
		}
		if (current_brick_count + cell_bricks > max_loaded) {
			break;
		}
		if (streamed_bricks > 0 && streamed_bricks + cell_bricks > budget) {
			break;
		}
		loaded_cells.insert(candidates[i].coord);
		current_brick_count += cell_bricks;
		streamed_bricks += cell_bricks;
		gpu_dirty = true;
		if (streamed_bricks >= budget) {
			break;
		}
	}

	// Rebuild flat loaded brick list if dirty.
	bool did_upload = false;
	if (gpu_dirty) {
		loaded_brick_indices.clear();
		for (const Vector3i &cc : loaded_cells) {
			PackedInt32Array idxs = probe_data->get_cell_brick_indices(cc);
			for (int j = 0; j < idxs.size(); j++) {
				if (loaded_brick_indices.size() >= max_loaded) {
					break;
				}
				loaded_brick_indices.push_back(idxs[j]);
			}
		}
		did_upload = _upload_loaded_bricks_to_gpu();
	}

	stats["loaded_cells"] = loaded_cells.size();
	stats["loaded_bricks"] = loaded_brick_indices.size();
	stats["total_cells"] = probe_data->get_cell_count();
	stats["total_bricks"] = probe_data->get_brick_count();
	stats["bricks_streamed_this_frame"] = streamed_bricks;
	stats["cells_evicted_this_frame"] = evicted_cells;
	stats["uploaded_to_gpu"] = did_upload;
	last_streaming_stats = stats;
	return stats;
}

void AdaptiveProbeVolume3D::clear_streaming() {
	loaded_cells.clear();
	loaded_brick_indices.clear();
	gpu_dirty = true;
	if (uploaded_to_rs && RS::get_singleton() != nullptr) {
		RS::get_singleton()->gi_apv_clear();
		uploaded_to_rs = false;
	}
}

void AdaptiveProbeVolume3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			set_process(streaming_enabled);
			gpu_dirty = true;
		} break;
		case NOTIFICATION_EXIT_TREE: {
			clear_streaming();
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			_sync_gpu_params();
		} break;
		case NOTIFICATION_PROCESS: {
			if (streaming_enabled && probe_data.is_valid() && probe_data->get_brick_count() > 0) {
				Vector3 focus = get_global_position();
				Viewport *vp = get_viewport();
				if (vp != nullptr) {
					Camera3D *cam = vp->get_camera_3d();
					if (cam != nullptr) {
						focus = cam->get_global_position();
					}
				}
				update_streaming(focus);
			}
		} break;
	}
}

void AdaptiveProbeVolume3D::set_probe_data(const Ref<AdaptiveProbeVolumeData> &p_data) {
	probe_data = p_data;
	clear_streaming();
}

void AdaptiveProbeVolume3D::set_size(const Vector3 &p_size) {
	size = p_size.maxf(0.5f);
}

void AdaptiveProbeVolume3D::set_min_brick_size(float p_size) {
	min_brick_size = CLAMP(p_size, 0.25f, 32.0f);
}

void AdaptiveProbeVolume3D::set_max_subdivision_levels(int p_levels) {
	max_subdivision_levels = CLAMP(p_levels, 1, 4);
}

void AdaptiveProbeVolume3D::set_streaming_enabled(bool p_enabled) {
	streaming_enabled = p_enabled;
	if (is_inside_tree()) {
		set_process(streaming_enabled);
	}
}

void AdaptiveProbeVolume3D::set_streaming_radius(float p_radius) {
	streaming_radius = MAX(1.0f, p_radius);
}

void AdaptiveProbeVolume3D::set_normal_bias(float p_bias) {
	normal_bias = CLAMP(p_bias, 0.0f, 4.0f);
	_sync_gpu_params();
}

void AdaptiveProbeVolume3D::set_view_bias(float p_bias) {
	view_bias = CLAMP(p_bias, 0.0f, 4.0f);
	_sync_gpu_params();
}

void AdaptiveProbeVolume3D::set_anti_leak_strength(float p_strength) {
	anti_leak_strength = CLAMP(p_strength, 0.0f, 1.0f);
	_sync_gpu_params();
}

void AdaptiveProbeVolume3D::set_energy(float p_energy) {
	energy = MAX(0.0f, p_energy);
	_sync_gpu_params();
}

void AdaptiveProbeVolume3D::set_active_scenario(const StringName &p_scenario) {
	if (active_scenario == p_scenario) {
		return;
	}
	active_scenario = p_scenario;
	gpu_dirty = true;
}

void AdaptiveProbeVolume3D::set_blend_scenario(const StringName &p_scenario) {
	if (blend_scenario == p_scenario) {
		return;
	}
	blend_scenario = p_scenario;
	gpu_dirty = true;
}

void AdaptiveProbeVolume3D::set_scenario_blend_weight(float p_weight) {
	float clamped = CLAMP(p_weight, 0.0f, 1.0f);
	if (Math::is_equal_approx(scenario_blend_weight, clamped)) {
		return;
	}
	scenario_blend_weight = clamped;
	gpu_dirty = true;
}

void AdaptiveProbeVolume3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_probe_data", "data"), &AdaptiveProbeVolume3D::set_probe_data);
	ClassDB::bind_method(D_METHOD("get_probe_data"), &AdaptiveProbeVolume3D::get_probe_data);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &AdaptiveProbeVolume3D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &AdaptiveProbeVolume3D::get_size);
	ClassDB::bind_method(D_METHOD("set_min_brick_size", "size"), &AdaptiveProbeVolume3D::set_min_brick_size);
	ClassDB::bind_method(D_METHOD("get_min_brick_size"), &AdaptiveProbeVolume3D::get_min_brick_size);
	ClassDB::bind_method(D_METHOD("set_max_subdivision_levels", "levels"), &AdaptiveProbeVolume3D::set_max_subdivision_levels);
	ClassDB::bind_method(D_METHOD("get_max_subdivision_levels"), &AdaptiveProbeVolume3D::get_max_subdivision_levels);

	ClassDB::bind_method(D_METHOD("set_streaming_enabled", "enabled"), &AdaptiveProbeVolume3D::set_streaming_enabled);
	ClassDB::bind_method(D_METHOD("is_streaming_enabled"), &AdaptiveProbeVolume3D::is_streaming_enabled);
	ClassDB::bind_method(D_METHOD("set_streaming_radius", "radius"), &AdaptiveProbeVolume3D::set_streaming_radius);
	ClassDB::bind_method(D_METHOD("get_streaming_radius"), &AdaptiveProbeVolume3D::get_streaming_radius);

	ClassDB::bind_method(D_METHOD("set_normal_bias", "bias"), &AdaptiveProbeVolume3D::set_normal_bias);
	ClassDB::bind_method(D_METHOD("get_normal_bias"), &AdaptiveProbeVolume3D::get_normal_bias);
	ClassDB::bind_method(D_METHOD("set_view_bias", "bias"), &AdaptiveProbeVolume3D::set_view_bias);
	ClassDB::bind_method(D_METHOD("get_view_bias"), &AdaptiveProbeVolume3D::get_view_bias);
	ClassDB::bind_method(D_METHOD("set_anti_leak_strength", "strength"), &AdaptiveProbeVolume3D::set_anti_leak_strength);
	ClassDB::bind_method(D_METHOD("get_anti_leak_strength"), &AdaptiveProbeVolume3D::get_anti_leak_strength);
	ClassDB::bind_method(D_METHOD("set_energy", "energy"), &AdaptiveProbeVolume3D::set_energy);
	ClassDB::bind_method(D_METHOD("get_energy"), &AdaptiveProbeVolume3D::get_energy);

	ClassDB::bind_method(D_METHOD("set_active_scenario", "scenario"), &AdaptiveProbeVolume3D::set_active_scenario);
	ClassDB::bind_method(D_METHOD("get_active_scenario"), &AdaptiveProbeVolume3D::get_active_scenario);
	ClassDB::bind_method(D_METHOD("set_blend_scenario", "scenario"), &AdaptiveProbeVolume3D::set_blend_scenario);
	ClassDB::bind_method(D_METHOD("get_blend_scenario"), &AdaptiveProbeVolume3D::get_blend_scenario);
	ClassDB::bind_method(D_METHOD("set_scenario_blend_weight", "weight"), &AdaptiveProbeVolume3D::set_scenario_blend_weight);
	ClassDB::bind_method(D_METHOD("get_scenario_blend_weight"), &AdaptiveProbeVolume3D::get_scenario_blend_weight);

	ClassDB::bind_method(D_METHOD("build_adaptive_bricks", "detail_bounds"), &AdaptiveProbeVolume3D::build_adaptive_bricks, DEFVAL(TypedArray<AABB>()));
	ClassDB::bind_method(D_METHOD("build_from_scene_tree"), &AdaptiveProbeVolume3D::build_from_scene_tree);
	ClassDB::bind_method(D_METHOD("bake_analytic_scenario", "scenario_name", "sky_color", "ground_color", "sun_dir", "sun_color", "sun_energy", "occluders"), &AdaptiveProbeVolume3D::bake_analytic_scenario, DEFVAL(1.0f), DEFVAL(TypedArray<AABB>()));
	ClassDB::bind_method(D_METHOD("update_streaming", "focus_position", "max_bricks_per_frame"), &AdaptiveProbeVolume3D::update_streaming, DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("clear_streaming"), &AdaptiveProbeVolume3D::clear_streaming);
	ClassDB::bind_method(D_METHOD("get_loaded_brick_count"), &AdaptiveProbeVolume3D::get_loaded_brick_count);
	ClassDB::bind_method(D_METHOD("get_loaded_cell_count"), &AdaptiveProbeVolume3D::get_loaded_cell_count);
	ClassDB::bind_method(D_METHOD("get_streaming_stats"), &AdaptiveProbeVolume3D::get_streaming_stats);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "probe_data", PROPERTY_HINT_RESOURCE_TYPE, "AdaptiveProbeVolumeData"), "set_probe_data", "get_probe_data");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "size", PROPERTY_HINT_NONE, "suffix:m"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_brick_size", PROPERTY_HINT_RANGE, "0.25,32.0,0.25,suffix:m"), "set_min_brick_size", "get_min_brick_size");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_subdivision_levels", PROPERTY_HINT_RANGE, "1,4,1"), "set_max_subdivision_levels", "get_max_subdivision_levels");

	ADD_GROUP("Streaming", "streaming_");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "streaming_enabled"), "set_streaming_enabled", "is_streaming_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "streaming_radius", PROPERTY_HINT_RANGE, "1.0,512.0,1.0,or_greater,suffix:m"), "set_streaming_radius", "get_streaming_radius");

	ADD_GROUP("Shading", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "energy", PROPERTY_HINT_RANGE, "0.0,16.0,0.01,or_greater"), "set_energy", "get_energy");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "normal_bias", PROPERTY_HINT_RANGE, "0.0,4.0,0.01,suffix:m"), "set_normal_bias", "get_normal_bias");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "view_bias", PROPERTY_HINT_RANGE, "0.0,4.0,0.01,suffix:m"), "set_view_bias", "get_view_bias");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "anti_leak_strength", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_anti_leak_strength", "get_anti_leak_strength");

	ADD_GROUP("Scenarios", "");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "active_scenario"), "set_active_scenario", "get_active_scenario");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "blend_scenario"), "set_blend_scenario", "get_blend_scenario");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scenario_blend_weight", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_scenario_blend_weight", "get_scenario_blend_weight");
}

AdaptiveProbeVolume3D::AdaptiveProbeVolume3D() = default;

AdaptiveProbeVolume3D::~AdaptiveProbeVolume3D() {
	clear_streaming();
}
