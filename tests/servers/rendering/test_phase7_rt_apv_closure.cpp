/**************************************************************************/
/*  test_phase7_rt_apv_closure.cpp                                        */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "tests/test_macros.h"

#include "core/config/project_settings.h"
#include "scene/3d/adaptive_probe_volume_3d.h"
#include "scene/3d/light_3d.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/node_3d.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "scene/resources/material.h"

namespace TestPhase7RTAPVClosure {

TEST_CASE("[Phase7] Ray-Tracing AO, Local Light Shadows, and MultiMesh TLAS ProjectSettings registration") {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	REQUIRE(ps != nullptr);

	CHECK(ps->has_setting("rendering/raytracing/max_multimesh_instances"));
	CHECK(ps->has_setting("rendering/raytracing/shadows/local_lights_enabled"));
	CHECK(ps->has_setting("rendering/raytracing/ao/enabled"));
	CHECK(ps->has_setting("rendering/raytracing/ao/radius"));
	CHECK(ps->has_setting("rendering/raytracing/ao/samples"));
	CHECK(ps->has_setting("rendering/raytracing/ao/intensity"));
	CHECK(ps->has_setting("rendering/raytracing/ao/denoise"));

	CHECK(int(ps->get_setting("rendering/raytracing/max_multimesh_instances")) == 256);
	CHECK(bool(ps->get_setting("rendering/raytracing/shadows/local_lights_enabled")) == true);
	CHECK(bool(ps->get_setting("rendering/raytracing/ao/enabled")) == true);
	CHECK(float(ps->get_setting("rendering/raytracing/ao/radius")) == doctest::Approx(1.5f));
	CHECK(int(ps->get_setting("rendering/raytracing/ao/samples")) == 2);
	CHECK(float(ps->get_setting("rendering/raytracing/ao/intensity")) == doctest::Approx(1.0f));
	CHECK(bool(ps->get_setting("rendering/raytracing/ao/denoise")) == true);
}

TEST_CASE("[Phase7] APV Ray-Traced Baker: OmniLight3D, SpotLight3D, and AreaLight3D colored bounce & wall occlusion") {
	Node3D *root = memnew(Node3D);

	Ref<BoxMesh> wall_mesh;
	wall_mesh.instantiate();
	wall_mesh->set_size(Vector3(0.5f, 8.0f, 8.0f));

	Ref<BoxMesh> z_wall_mesh;
	z_wall_mesh.instantiate();
	z_wall_mesh->set_size(Vector3(8.0f, 8.0f, 0.5f));

	Ref<StandardMaterial3D> white_mat;
	white_mat.instantiate();
	white_mat->set_albedo(Color(0.9f, 0.9f, 0.9f));
	white_mat->set_roughness(0.9f);

	// White diffuse walls at X = -2.25 (facing +X), X = +2.25 (facing -X), and Z = -2.25 (facing +Z).
	MeshInstance3D *west_wall = memnew(MeshInstance3D);
	west_wall->set_mesh(wall_mesh);
	west_wall->set_surface_override_material(0, white_mat);
	west_wall->set_position(Vector3(-2.25f, 0.0f, 0.0f));
	root->add_child(west_wall);

	MeshInstance3D *east_wall = memnew(MeshInstance3D);
	east_wall->set_mesh(wall_mesh);
	east_wall->set_surface_override_material(0, white_mat);
	east_wall->set_position(Vector3(2.25f, 0.0f, 0.0f));
	root->add_child(east_wall);

	MeshInstance3D *north_wall = memnew(MeshInstance3D);
	north_wall->set_mesh(z_wall_mesh);
	north_wall->set_surface_override_material(0, white_mat);
	north_wall->set_position(Vector3(0.0f, 0.0f, -2.25f));
	root->add_child(north_wall);

	// 1. Red OmniLight3D illuminating west wall (-X) without reaching east/north walls.
	OmniLight3D *omni = memnew(OmniLight3D);
	omni->set_position(Vector3(-0.8f, 0.0f, 0.0f));
	omni->set_color(Color(1.0f, 0.05f, 0.05f));
	omni->set_param(Light3D::PARAM_ENERGY, 10.0f);
	omni->set_param(Light3D::PARAM_RANGE, 2.2f);
	root->add_child(omni);

	// 2. Green SpotLight3D aimed at east wall (+X).
	SpotLight3D *spot = memnew(SpotLight3D);
	spot->set_position(Vector3(0.8f, 0.0f, 0.0f));
	spot->set_rotation(Vector3(0.0f, -float(Math::PI) * 0.5f, 0.0f)); // -Z local points toward +X world.
	spot->set_color(Color(0.05f, 1.0f, 0.05f));
	spot->set_param(Light3D::PARAM_ENERGY, 8.0f);
	spot->set_param(Light3D::PARAM_RANGE, 4.0f);
	spot->set_param(Light3D::PARAM_SPOT_ANGLE, 50.0f);
	root->add_child(spot);

	// 3. Blue AreaLight3D facing north wall (-Z).
	AreaLight3D *area = memnew(AreaLight3D);
	area->set_position(Vector3(0.0f, 0.0f, -0.8f));
	area->set_color(Color(0.05f, 0.1f, 1.0f));
	area->set_param(Light3D::PARAM_ENERGY, 8.0f);
	area->set_param(Light3D::PARAM_RANGE, 4.0f);
	area->set_area_size(Vector2(1.5f, 1.5f));
	area->set_area_shape(AreaLight3D::AREA_SHAPE_DISK);
	root->add_child(area);

	// Disabled bake light must NOT be counted.
	OmniLight3D *disabled_light = memnew(OmniLight3D);
	disabled_light->set_bake_mode(Light3D::BAKE_DISABLED);
	disabled_light->set_param(Light3D::PARAM_ENERGY, 50.0f);
	root->add_child(disabled_light);

	AdaptiveProbeVolume3D *apv = memnew(AdaptiveProbeVolume3D);
	apv->set_size(Vector3(4.0f, 4.0f, 4.0f));
	apv->set_min_brick_size(2.0f);
	apv->set_max_subdivision_levels(1);
	root->add_child(apv);

	apv->build_from_scene_tree();

	// Zero sky, ground, and sun: ALL probe lighting must come strictly from the 3 local lights bouncing off the white walls.
	apv->bake_raytraced_scenario(
			StringName("LocalLights"),
			Color(0.0f, 0.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			Vector3(0.0f, -1.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			0.0f,
			64,
			1.0f,
			1,
			false);

	Dictionary stats = apv->get_last_bake_stats();
	CHECK(int(stats.get("local_light_count", 0)) == 3);

	Ref<AdaptiveProbeVolumeData> data = apv->get_probe_data();
	REQUIRE(data.is_valid());

	// Looking toward west wall (-X) must pick up strong RED Omni bounce.
	Color west_irr = data->sample_irradiance_cpu(Vector3(-1.5f, 0.0f, 0.0f), Vector3(-1.0f, 0.0f, 0.0f), StringName("LocalLights"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(west_irr.r > 0.2f);
	CHECK(west_irr.r > west_irr.g * 2.0f);

	// Looking toward east wall (+X) must pick up strong GREEN Spot bounce.
	Color east_irr = data->sample_irradiance_cpu(Vector3(1.0f, 0.0f, 0.0f), Vector3(1.0f, 0.0f, 0.0f), StringName("LocalLights"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(east_irr.g > 0.2f);
	CHECK(east_irr.g > east_irr.r * 2.0f);

	// Looking toward north wall (-Z) must pick up strong BLUE Area bounce.
	Color north_irr = data->sample_irradiance_cpu(Vector3(0.0f, 0.0f, -1.0f), Vector3(0.0f, 0.0f, -1.0f), StringName("LocalLights"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(north_irr.b > 0.2f);
	CHECK(north_irr.b > north_irr.r * 2.0f);

	// Insert an opaque divider wall at X = -1.1 between omni (-0.8) and west wall (-2.25):
	// both probes at X=-2.0 and X=-1.333 lie strictly inside the shadowed chamber [-2.0, -1.175].
	MeshInstance3D *blocker = memnew(MeshInstance3D);
	Ref<BoxMesh> blocker_mesh;
	blocker_mesh.instantiate();
	blocker_mesh->set_size(Vector3(0.15f, 8.0f, 8.0f));
	blocker->set_mesh(blocker_mesh);
	blocker->set_position(Vector3(-1.1f, 0.0f, 0.0f));
	root->add_child(blocker);

	apv->bake_raytraced_scenario(
			StringName("LocalLightsBlocked"),
			Color(0.0f, 0.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			Vector3(0.0f, -1.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			0.0f,
			64,
			1.0f,
			1,
			false);

	// Sample inside the shadowed chamber (-1.5) facing west wall: secondary shadow rays must eliminate red bounce from the blocked Omni!
	Color blocked_west_irr = data->sample_irradiance_cpu(Vector3(-1.5f, 0.0f, 0.0f), Vector3(-1.0f, 0.0f, 0.0f), StringName("LocalLightsBlocked"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(blocked_west_irr.r < west_irr.r * 0.05f);

	memdelete(root);
}

TEST_CASE("[Phase7] APV Sky Visibility: open outdoor sky vs enclosed interior specular occlusion") {
	// Case 1: Open outdoor floor only -> upper hemisphere sees 100% open sky (sky_visibility ~ 1.0).
	Node3D *outdoor_root = memnew(Node3D);
	MeshInstance3D *floor_mi = memnew(MeshInstance3D);
	Ref<BoxMesh> slab_mesh;
	slab_mesh.instantiate();
	slab_mesh->set_size(Vector3(12.0f, 0.4f, 12.0f));
	floor_mi->set_mesh(slab_mesh);
	floor_mi->set_position(Vector3(0.0f, -2.2f, 0.0f));
	outdoor_root->add_child(floor_mi);

	AdaptiveProbeVolume3D *apv_out = memnew(AdaptiveProbeVolume3D);
	apv_out->set_size(Vector3(4.0f, 4.0f, 4.0f));
	apv_out->set_min_brick_size(2.0f);
	apv_out->set_max_subdivision_levels(1);
	outdoor_root->add_child(apv_out);

	apv_out->build_from_scene_tree();
	apv_out->bake_raytraced_scenario(StringName("Default"), Color(0.5f, 0.7f, 1.0f), Color(0.1f, 0.1f, 0.1f), Vector3(0.0f, -1.0f, 0.0f), Color(1, 1, 1), 1.0f, 64, 0.5f, 1, false);

	Ref<AdaptiveProbeVolumeData> out_data = apv_out->get_probe_data();
	REQUIRE(out_data.is_valid());
	float outdoor_sky_vis = out_data->sample_sky_visibility_cpu(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 0.0f, 0.0f);
	CHECK(outdoor_sky_vis > 0.9f);

	// Case 2: Enclosed room (floor + ceiling + 4 walls around origin) -> upper hemisphere completely blocked (sky_visibility ~ 0.0).
	Node3D *indoor_root = memnew(Node3D);
	auto add_slab = [&](const Vector3 &p_pos, const Vector3 &p_sz) {
		MeshInstance3D *m = memnew(MeshInstance3D);
		Ref<BoxMesh> bm;
		bm.instantiate();
		bm->set_size(p_sz);
		m->set_mesh(bm);
		m->set_position(p_pos);
		indoor_root->add_child(m);
	};
	add_slab(Vector3(0.0f, -2.2f, 0.0f), Vector3(6.0f, 0.4f, 6.0f)); // floor
	add_slab(Vector3(0.0f, 2.2f, 0.0f), Vector3(6.0f, 0.4f, 6.0f)); // ceiling
	add_slab(Vector3(-2.6f, 0.0f, 0.0f), Vector3(0.4f, 5.0f, 6.0f)); // -X wall
	add_slab(Vector3(2.6f, 0.0f, 0.0f), Vector3(0.4f, 5.0f, 6.0f)); // +X wall
	add_slab(Vector3(0.0f, 0.0f, -2.6f), Vector3(6.0f, 5.0f, 0.4f)); // -Z wall
	add_slab(Vector3(0.0f, 0.0f, 2.6f), Vector3(6.0f, 5.0f, 0.4f)); // +Z wall

	AdaptiveProbeVolume3D *apv_in = memnew(AdaptiveProbeVolume3D);
	apv_in->set_size(Vector3(3.0f, 3.0f, 3.0f));
	apv_in->set_min_brick_size(1.5f);
	apv_in->set_max_subdivision_levels(1);
	indoor_root->add_child(apv_in);

	apv_in->build_from_scene_tree();
	apv_in->bake_raytraced_scenario(StringName("Default"), Color(0.5f, 0.7f, 1.0f), Color(0.1f, 0.1f, 0.1f), Vector3(0.0f, -1.0f, 0.0f), Color(1, 1, 1), 1.0f, 64, 0.5f, 1, false);

	Ref<AdaptiveProbeVolumeData> in_data = apv_in->get_probe_data();
	REQUIRE(in_data.is_valid());
	float indoor_sky_vis = in_data->sample_sky_visibility_cpu(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), 0.0f, 0.0f);
	CHECK(indoor_sky_vis < 0.05f);

	// Verify brick-level sky visibility API roundtrip.
	PackedByteArray brick_sv = in_data->get_brick_sky_visibility(0);
	CHECK(brick_sv.size() == AdaptiveProbeVolumeData::BRICK_PROBE_COUNT);

	memdelete(outdoor_root);
	memdelete(indoor_root);
}

} // namespace TestPhase7RTAPVClosure

TEST_FORCE_LINK(test_phase7_rt_apv_closure)
