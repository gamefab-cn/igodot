/**************************************************************************/
/*  test_phase5_apv.cpp                                                   */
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

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_phase5_apv)

#include "core/config/project_settings.h"
#include "core/object/class_db.h"
#include "scene/3d/adaptive_probe_volume_3d.h"

namespace TestPhase5APV {

TEST_CASE("[Phase5][APV] ProjectSettings registration and ClassDB bindings") {
	CHECK(ClassDB::class_exists("AdaptiveProbeVolumeData"));
	CHECK(ClassDB::class_exists("AdaptiveProbeVolume3D"));
	CHECK(ClassDB::has_method("RenderingServer", "gi_apv_upload_bricks"));
	CHECK(ClassDB::has_method("RenderingServer", "gi_apv_set_params"));
	CHECK(ClassDB::has_method("RenderingServer", "gi_apv_clear"));

	ProjectSettings *ps = ProjectSettings::get_singleton();
	REQUIRE(ps != nullptr);
	CHECK(ps->has_setting("rendering/global_illumination/apv/enabled"));
	CHECK(bool(ps->get_setting("rendering/global_illumination/apv/enabled")) == true);
	CHECK(ps->has_setting("rendering/global_illumination/apv/max_loaded_bricks"));
	CHECK(int(ps->get_setting("rendering/global_illumination/apv/max_loaded_bricks")) == 4096);
	CHECK(ps->has_setting("rendering/global_illumination/apv/streaming_budget_per_frame"));
	CHECK(int(ps->get_setting("rendering/global_illumination/apv/streaming_budget_per_frame")) == 64);
}

TEST_CASE("[Phase5][APV] Adaptive octree subdivision refines near geometry while keeping open space coarse") {
	AdaptiveProbeVolume3D *apv = memnew(AdaptiveProbeVolume3D);
	apv->set_size(Vector3(16.0f, 8.0f, 16.0f));
	apv->set_min_brick_size(1.0f);
	apv->set_max_subdivision_levels(3); // Level 2 = 4m, Level 1 = 2m, Level 0 = 1m.

	// Empty volume: only coarse level-2 bricks (4x2x4 = 32 bricks).
	int coarse_count = apv->build_adaptive_bricks();
	CHECK(coarse_count == 32);
	Ref<AdaptiveProbeVolumeData> data = apv->get_probe_data();
	REQUIRE(data.is_valid());
	for (int i = 0; i < data->get_brick_count(); i++) {
		CHECK(data->get_brick_level(i) == 2);
	}

	// Add a small geometry AABB near origin -> should subdivide down to level 0 locally,
	// while remaining dramatically sparser than a uniform 16*8*16 = 2048-brick grid.
	TypedArray<AABB> details;
	details.push_back(AABB(Vector3(-0.5f, -0.5f, -0.5f), Vector3(1.0f, 1.0f, 1.0f)));
	int adaptive_count = apv->build_adaptive_bricks(details);
	CHECK(adaptive_count > coarse_count);
	CHECK(adaptive_count < 2048);

	bool has_level_0 = false;
	bool has_level_2 = false;
	for (int i = 0; i < data->get_brick_count(); i++) {
		int lvl = data->get_brick_level(i);
		if (lvl == 0) {
			has_level_0 = true;
		} else if (lvl == 2) {
			has_level_2 = true;
		}
	}
	CHECK(has_level_0);
	CHECK(has_level_2);

	memdelete(apv);
}

TEST_CASE("[Phase5][APV] Multi-scenario L1 SH baking, scenario blending, and anti-leak validity") {
	AdaptiveProbeVolume3D *apv = memnew(AdaptiveProbeVolume3D);
	apv->set_size(Vector3(8.0f, 8.0f, 8.0f));
	apv->set_min_brick_size(1.0f);
	apv->set_max_subdivision_levels(2);
	TypedArray<AABB> details;
	details.push_back(AABB(Vector3(-1.0f, -1.0f, -1.0f), Vector3(2.0f, 2.0f, 2.0f)));
	apv->build_adaptive_bricks(details);

	TypedArray<AABB> occluders;
	occluders.push_back(AABB(Vector3(1.0f, -1.0f, -1.0f), Vector3(2.0f, 2.0f, 2.0f)));

	// Bake "Day" (bright warm sky/sun) and "Night" (dim cool blue).
	int baked_day = apv->bake_analytic_scenario(StringName("Day"), Color(0.8f, 0.9f, 1.0f), Color(0.2f, 0.15f, 0.1f), Vector3(0.0f, -1.0f, 0.0f), Color(1.0f, 0.95f, 0.8f), 2.0f, occluders);
	int baked_night = apv->bake_analytic_scenario(StringName("Night"), Color(0.05f, 0.08f, 0.2f), Color(0.02f, 0.02f, 0.04f), Vector3(0.0f, -1.0f, 0.0f), Color(0.2f, 0.3f, 0.6f), 0.2f, occluders);
	CHECK(baked_day > 0);
	CHECK(baked_night == baked_day);

	Ref<AdaptiveProbeVolumeData> data = apv->get_probe_data();
	CHECK(data->has_scenario(StringName("Day")));
	CHECK(data->has_scenario(StringName("Night")));

	// Sample open-air probe facing up vs down in Day scenario: upward normal must be significantly brighter.
	Color day_up = data->sample_irradiance_cpu(Vector3(-2.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), StringName("Day"), StringName(), 0.0f, 0.0f, 0.0f);
	Color day_down = data->sample_irradiance_cpu(Vector3(-2.0f, 0.0f, 0.0f), Vector3(0.0f, -1.0f, 0.0f), StringName("Day"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(day_up.r > day_down.r * 2.0f);
	CHECK(day_up.a == doctest::Approx(1.0f));

	// Scenario blending (0.5 between Day and Night) must match midpoint linearly.
	Color night_up = data->sample_irradiance_cpu(Vector3(-2.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), StringName("Night"), StringName(), 0.0f, 0.0f, 0.0f);
	Color mid_up = data->sample_irradiance_cpu(Vector3(-2.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), StringName("Day"), StringName("Night"), 0.5f, 0.0f, 0.0f);
	CHECK(mid_up.r == doctest::Approx(0.5f * (day_up.r + night_up.r)).epsilon(1e-3));
	CHECK(mid_up.g == doctest::Approx(0.5f * (day_up.g + night_up.g)).epsilon(1e-3));
	CHECK(mid_up.b == doctest::Approx(0.5f * (day_up.b + night_up.b)).epsilon(1e-3));

	// Sample inside occluder -> anti-leak validity weight must drop sharply below 1.0.
	Color occ_sample = data->sample_irradiance_cpu(Vector3(2.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), StringName("Day"), StringName(), 0.0f, 0.0f, 0.0f, Vector3(), 1.0f);
	CHECK(occ_sample.a < 0.5f);

	memdelete(apv);
}

TEST_CASE("[Phase5][APV] Camera-centered chunk streaming respects budget and hysteresis eviction") {
	AdaptiveProbeVolume3D *apv = memnew(AdaptiveProbeVolume3D);
	apv->set_size(Vector3(64.0f, 8.0f, 64.0f));
	apv->set_min_brick_size(1.0f);
	apv->set_max_subdivision_levels(3); // Coarse brick = 4m, cell_size = 8m -> 8x1x8 = 64 cells.
	apv->set_streaming_radius(10.0f);
	int total_bricks = apv->build_adaptive_bricks();
	CHECK(total_bricks > 0);
	apv->bake_analytic_scenario(StringName("Default"), Color(0.5f, 0.6f, 0.8f), Color(0.1f, 0.1f, 0.1f), Vector3(0.0f, -1.0f, 0.0f), Color(1.0f, 1.0f, 1.0f), 1.0f);

	// Stream around (-24, 0, -24) with tight per-frame budget of 8 bricks.
	Dictionary st1 = apv->update_streaming(Vector3(-24.0f, 0.0f, -24.0f), 8);
	CHECK(int(st1["loaded_cells"]) > 0);
	CHECK(int(st1["loaded_bricks"]) > 0);
	CHECK(int(st1["loaded_bricks"]) < total_bricks);
	CHECK(int(st1["bricks_streamed_this_frame"]) > 0);

	// Step again at same focus -> loads more nearby cells within radius until satisfied.
	Dictionary st2 = apv->update_streaming(Vector3(-24.0f, 0.0f, -24.0f), 32);
	CHECK(int(st2["loaded_bricks"]) >= int(st1["loaded_bricks"]));
	CHECK(int(st2["cells_evicted_this_frame"]) == 0);

	// Move camera far away to (+28, 0, +28) -> old cells beyond hysteresis radius (11.5m) must be evicted.
	Dictionary st3 = apv->update_streaming(Vector3(28.0f, 0.0f, 28.0f), 32);
	CHECK(int(st3["cells_evicted_this_frame"]) > 0);
	CHECK(int(st3["loaded_cells"]) > 0);

	apv->clear_streaming();
	CHECK(apv->get_loaded_brick_count() == 0);
	CHECK(apv->get_loaded_cell_count() == 0);

	memdelete(apv);
}

} // namespace TestPhase5APV
