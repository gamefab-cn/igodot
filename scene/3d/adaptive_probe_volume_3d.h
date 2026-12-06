/**************************************************************************/
/*  adaptive_probe_volume_3d.h                                            */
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
#include "core/variant/typed_array.h"
#include "scene/3d/node_3d.h"

// Stores hierarchical 4x4x4 L1-SH probe bricks partitioned into spatial streaming cells,
// with support for multiple named Lighting Scenarios and runtime interpolation.
class AdaptiveProbeVolumeData : public Resource {
	GDCLASS(AdaptiveProbeVolumeData, Resource);

public:
	static constexpr int BRICK_PROBES_PER_AXIS = 4;
	static constexpr int BRICK_PROBE_COUNT = 64; // 4 * 4 * 4
	static constexpr int SH_L1_FLOATS_PER_PROBE = 12; // R(L0,L1x,L1y,L1z), G(...), B(...)
	static constexpr int SH_L1_FLOATS_PER_BRICK = BRICK_PROBE_COUNT * SH_L1_FLOATS_PER_PROBE; // 768

	struct Brick {
		Vector3i base_coord; // In min_brick_size units relative to bounds.position (aligned to 1 << level).
		int32_t level = 0;
		Vector3i cell_coord; // Spatial streaming chunk coordinate.
		PackedByteArray validity; // 64 bytes (0..255).
		PackedByteArray sky_visibility; // 64 bytes (0..255): upper-hemisphere open sky ratio for indoor specular occlusion.
		HashMap<StringName, PackedFloat32Array> scenario_sh; // scenario -> 768 floats.
	};

private:
	AABB bounds = AABB(Vector3(-10.0f, -5.0f, -10.0f), Vector3(20.0f, 10.0f, 20.0f));
	float min_brick_size = 1.0f;
	int max_subdivision_levels = 3;
	float cell_size = 8.0f;

	Vector<Brick> bricks;
	HashMap<Vector3i, Vector<int32_t>> cell_to_bricks;
	Vector<StringName> scenario_names;

	void _ensure_scenario_registered(const StringName &p_scenario);
	void _rebuild_cell_index();
	Vector3i _compute_cell_coord(const Vector3i &p_base_coord, int p_level) const;

protected:
	static void _bind_methods();

public:
	void set_bounds(const AABB &p_bounds);
	AABB get_bounds() const { return bounds; }

	void set_min_brick_size(float p_size);
	float get_min_brick_size() const { return min_brick_size; }

	void set_max_subdivision_levels(int p_levels);
	int get_max_subdivision_levels() const { return max_subdivision_levels; }

	void set_cell_size(float p_size);
	float get_cell_size() const { return cell_size; }

	void clear();
	int add_brick(const Vector3i &p_base_coord, int p_level, const PackedFloat32Array &p_sh_l1_data, const PackedByteArray &p_validity, const StringName &p_scenario = StringName("Default"));
	void set_brick_scenario_data(int p_brick_index, const StringName &p_scenario, const PackedFloat32Array &p_sh_l1_data);
	void set_brick_validity(int p_brick_index, const PackedByteArray &p_validity);
	void set_brick_sky_visibility(int p_brick_index, const PackedByteArray &p_sky_visibility);

	int get_brick_count() const { return bricks.size(); }
	const Brick &get_brick_internal(int p_index) const { return bricks[p_index]; }
	Vector3i get_brick_base_coord(int p_index) const;
	int get_brick_level(int p_index) const;
	AABB get_brick_world_aabb(int p_index) const;
	PackedFloat32Array get_brick_sh_data(int p_index, const StringName &p_scenario = StringName("Default")) const;
	PackedByteArray get_brick_validity(int p_index) const;
	PackedByteArray get_brick_sky_visibility(int p_index) const;

	int get_cell_count() const { return cell_to_bricks.size(); }
	TypedArray<Vector3i> get_cell_coords() const;
	PackedInt32Array get_cell_brick_indices(const Vector3i &p_cell_coord) const;
	AABB get_cell_world_aabb(const Vector3i &p_cell_coord) const;

	PackedStringArray get_scenario_names() const;
	bool has_scenario(const StringName &p_scenario) const;
	void remove_scenario(const StringName &p_scenario);

	// Exact CPU mirrors of the Forward+ apv_resolve.glsl shader for gameplay queries & testing.
	Color sample_irradiance_cpu(const Vector3 &p_world_pos, const Vector3 &p_normal, const StringName &p_scenario_a = StringName("Default"), const StringName &p_scenario_b = StringName(), float p_blend = 0.0f, float p_normal_bias = 0.3f, float p_view_bias = 0.2f, const Vector3 &p_view_dir = Vector3(), float p_anti_leak_strength = 0.7f) const;
	float sample_sky_visibility_cpu(const Vector3 &p_world_pos, const Vector3 &p_normal = Vector3(0.0f, 1.0f, 0.0f), float p_normal_bias = 0.3f, float p_view_bias = 0.2f, const Vector3 &p_view_dir = Vector3()) const;

	AdaptiveProbeVolumeData() = default;
};

// Scene node controlling adaptive brick subdivision, analytic/baked lighting scenarios,
// and camera-centered chunk streaming into the Forward+ GPU APV brick pool.
class AdaptiveProbeVolume3D : public Node3D {
	GDCLASS(AdaptiveProbeVolume3D, Node3D);

private:
	Ref<AdaptiveProbeVolumeData> probe_data;
	Vector3 size = Vector3(20.0f, 10.0f, 20.0f);
	float min_brick_size = 1.0f;
	int max_subdivision_levels = 3;

	bool streaming_enabled = true;
	float streaming_radius = 64.0f;

	float normal_bias = 0.3f;
	float view_bias = 0.2f;
	float anti_leak_strength = 0.7f;
	float energy = 1.0f;

	StringName active_scenario = StringName("Default");
	StringName blend_scenario;
	float scenario_blend_weight = 0.0f;

	// Runtime streaming state.
	HashSet<Vector3i> loaded_cells;
	Vector<int32_t> loaded_brick_indices;
	bool gpu_dirty = true;
	bool uploaded_to_rs = false;
	Dictionary last_streaming_stats;
	Dictionary last_bake_stats;

	void _sync_gpu_params();
	bool _upload_loaded_bricks_to_gpu();
	Node *_get_scene_search_root() const;
	void _subdivide_recursive(const Vector3 &p_vol_min, const Vector3i &p_coord, int p_level, const Vector<AABB> &p_detail_bounds, const Vector3i &p_grid_max, Vector<Pair<Vector3i, int>> &r_out_bricks) const;
	void _collect_scene_geometry_aabbs(Node *p_node, const AABB &p_vol_aabb, Vector<AABB> &r_aabbs) const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_probe_data(const Ref<AdaptiveProbeVolumeData> &p_data);
	Ref<AdaptiveProbeVolumeData> get_probe_data() const { return probe_data; }

	void set_size(const Vector3 &p_size);
	Vector3 get_size() const { return size; }

	void set_min_brick_size(float p_size);
	float get_min_brick_size() const { return min_brick_size; }

	void set_max_subdivision_levels(int p_levels);
	int get_max_subdivision_levels() const { return max_subdivision_levels; }

	void set_streaming_enabled(bool p_enabled);
	bool is_streaming_enabled() const { return streaming_enabled; }

	void set_streaming_radius(float p_radius);
	float get_streaming_radius() const { return streaming_radius; }

	void set_normal_bias(float p_bias);
	float get_normal_bias() const { return normal_bias; }

	void set_view_bias(float p_bias);
	float get_view_bias() const { return view_bias; }

	void set_anti_leak_strength(float p_strength);
	float get_anti_leak_strength() const { return anti_leak_strength; }

	void set_energy(float p_energy);
	float get_energy() const { return energy; }

	void set_active_scenario(const StringName &p_scenario);
	StringName get_active_scenario() const { return active_scenario; }

	void set_blend_scenario(const StringName &p_scenario);
	StringName get_blend_scenario() const { return blend_scenario; }

	void set_scenario_blend_weight(float p_weight);
	float get_scenario_blend_weight() const { return scenario_blend_weight; }

	int build_adaptive_bricks(const TypedArray<AABB> &p_detail_bounds = TypedArray<AABB>());
	int build_from_scene_tree();
	int bake_analytic_scenario(const StringName &p_scenario_name, const Color &p_sky_color, const Color &p_ground_color, const Vector3 &p_sun_dir, const Color &p_sun_color, float p_sun_energy = 1.0f, const TypedArray<AABB> &p_occluders = TypedArray<AABB>());
	int bake_raytraced_scenario(const StringName &p_scenario_name, const Color &p_sky_color, const Color &p_ground_color, const Vector3 &p_sun_dir, const Color &p_sun_color, float p_sun_energy = 1.0f, int p_samples_per_probe = 64, float p_bounce_intensity = 0.5f, int p_bounces = 1, bool p_use_gpu = true);
	Dictionary get_last_bake_stats() const { return last_bake_stats; }

	Dictionary update_streaming(const Vector3 &p_focus_position, int p_max_bricks_per_frame = -1);
	void clear_streaming();
	int get_loaded_brick_count() const { return loaded_brick_indices.size(); }
	int get_loaded_cell_count() const { return loaded_cells.size(); }
	Dictionary get_streaming_stats() const { return last_streaming_stats; }

	AdaptiveProbeVolume3D();
	~AdaptiveProbeVolume3D();
};
