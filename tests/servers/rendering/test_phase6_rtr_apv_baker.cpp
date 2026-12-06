/**************************************************************************/
/*  test_phase6_rtr_apv_baker.cpp                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "tests/test_macros.h"

#include "core/config/project_settings.h"
#include "scene/3d/adaptive_probe_volume_3d.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/node_3d.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "scene/resources/material.h"
#include "servers/rendering/rendering_server.h"

namespace TestPhase6RTRAPVBaker {

TEST_CASE("[Phase6] Ray-Traced Reflections ProjectSettings registration and defaults") {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	REQUIRE(ps != nullptr);

	CHECK(ps->has_setting("rendering/raytracing/reflections/enabled"));
	CHECK(ps->has_setting("rendering/raytracing/reflections/hybrid_with_ssr"));
	CHECK(ps->has_setting("rendering/raytracing/reflections/max_roughness"));
	CHECK(ps->has_setting("rendering/raytracing/reflections/max_distance"));
	CHECK(ps->has_setting("rendering/raytracing/reflections/normal_bias"));

	CHECK(bool(ps->get_setting("rendering/raytracing/reflections/enabled")) == true);
	CHECK(bool(ps->get_setting("rendering/raytracing/reflections/hybrid_with_ssr")) == true);
	CHECK(float(ps->get_setting("rendering/raytracing/reflections/max_roughness")) == doctest::Approx(0.65f));
	CHECK(float(ps->get_setting("rendering/raytracing/reflections/max_distance")) == doctest::Approx(100.0f));
	CHECK(float(ps->get_setting("rendering/raytracing/reflections/normal_bias")) == doctest::Approx(0.02f));
}

TEST_CASE("[Phase6] RenderingServer gi_apv_bake_probes_rt graceful handling on empty/headless request") {
	RenderingServer *rs = RenderingServer::get_singleton();
	REQUIRE(rs != nullptr);

	Dictionary empty_req;
	Dictionary res = rs->gi_apv_bake_probes_rt(empty_req);
	// On dummy/headless or with empty request, must return safely without crashing and never claim ok=true.
	CHECK(bool(res.get("ok", false)) == false);
}

TEST_CASE("[Phase6] APV Ray-Traced Baker: solid box interior validity and sky occlusion") {
	Node3D *root = memnew(Node3D);

	// Solid 4x4x4 box centered at origin enclosing interior probes.
	MeshInstance3D *solid_box = memnew(MeshInstance3D);
	Ref<BoxMesh> box_mesh;
	box_mesh.instantiate();
	box_mesh->set_size(Vector3(4.0f, 4.0f, 4.0f));
	solid_box->set_mesh(box_mesh);
	root->add_child(solid_box);

	AdaptiveProbeVolume3D *apv = memnew(AdaptiveProbeVolume3D);
	apv->set_size(Vector3(8.0f, 8.0f, 8.0f));
	apv->set_min_brick_size(2.0f);
	apv->set_max_subdivision_levels(2);
	root->add_child(apv);

	int brick_count = apv->build_from_scene_tree();
	CHECK(brick_count > 0);

	// Force deterministic CPU BVH path for headless unit test verification.
	int baked = apv->bake_raytraced_scenario(
			StringName("Default"),
			Color(0.6f, 0.75f, 1.0f),
			Color(0.1f, 0.1f, 0.1f),
			Vector3(0.0f, -1.0f, 0.0f),
			Color(1.0f, 0.98f, 0.9f),
			1.5f,
			32,
			0.5f,
			1,
			false);
	CHECK(baked == brick_count);

	Dictionary stats = apv->get_last_bake_stats();
	CHECK(String(stats.get("backend", "")) == "cpu_bvh");
	CHECK(int(stats.get("triangle_count", 0)) >= 12);
	CHECK(int(stats.get("probe_count", 0)) == brick_count * 64);

	Ref<AdaptiveProbeVolumeData> data = apv->get_probe_data();
	REQUIRE(data.is_valid());

	// Verify probes strictly inside the closed box receive backface hits -> low validity (~0),
	// while probes strictly outside the box receive high validity (~255).
	int interior_probes = 0;
	int interior_invalid = 0;
	int exterior_probes = 0;
	int exterior_valid = 0;

	const AABB inner_safe(Vector3(-1.5f, -1.5f, -1.5f), Vector3(3.0f, 3.0f, 3.0f));
	const AABB outer_box(Vector3(-2.3f, -2.3f, -2.3f), Vector3(4.6f, 4.6f, 4.6f));

	for (int b = 0; b < data->get_brick_count(); b++) {
		AABB wb = data->get_brick_world_aabb(b);
		PackedByteArray val = data->get_brick_validity(b);
		for (int pz = 0; pz < 4; pz++) {
			for (int py = 0; py < 4; py++) {
				for (int px = 0; px < 4; px++) {
					Vector3 wp = wb.position + Vector3(float(px) / 3.0f, float(py) / 3.0f, float(pz) / 3.0f) * wb.size;
					int pi = (pz * 4 + py) * 4 + px;
					if (inner_safe.has_point(wp)) {
						interior_probes++;
						if (val[pi] < 32) {
							interior_invalid++;
						}
					} else if (!outer_box.has_point(wp)) {
						exterior_probes++;
						if (val[pi] > 200) {
							exterior_valid++;
						}
					}
				}
			}
		}
	}

	CHECK(interior_probes > 0);
	CHECK(interior_invalid == interior_probes);
	CHECK(exterior_probes > 0);
	CHECK(exterior_valid == exterior_probes);

	memdelete(root);
}

TEST_CASE("[Phase6] APV Ray-Traced Baker: red sunlit wall color bleed, emissive bounce, and multi-bounce energy") {
	Node3D *root = memnew(Node3D);

	// Bright red diffuse wall at X = -2 facing +X (illuminated by sunlight traveling along -X -> sun_to_light = +X).
	MeshInstance3D *red_wall = memnew(MeshInstance3D);
	Ref<BoxMesh> wall_mesh;
	wall_mesh.instantiate();
	wall_mesh->set_size(Vector3(0.5f, 8.0f, 8.0f));
	Ref<StandardMaterial3D> red_mat;
	red_mat.instantiate();
	red_mat->set_albedo(Color(0.95f, 0.05f, 0.05f));
	red_mat->set_roughness(0.9f);
	red_wall->set_mesh(wall_mesh);
	red_wall->set_surface_override_material(0, red_mat);
	red_wall->set_position(Vector3(-2.25f, 0.0f, 0.0f));
	root->add_child(red_wall);

	// Bright green emissive panel at Z = +2.25 facing -Z (orthogonal to red_wall so it does not shadow +X sunlight).
	MeshInstance3D *green_emitter = memnew(MeshInstance3D);
	Ref<BoxMesh> em_mesh;
	em_mesh.instantiate();
	em_mesh->set_size(Vector3(8.0f, 8.0f, 0.5f));
	Ref<StandardMaterial3D> em_mat;
	em_mat.instantiate();
	em_mat->set_albedo(Color(0.05f, 0.05f, 0.05f));
	em_mat->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
	em_mat->set_emission(Color(0.0f, 1.0f, 0.0f));
	em_mat->set_emission_energy_multiplier(3.0f);
	green_emitter->set_mesh(em_mesh);
	green_emitter->set_surface_override_material(0, em_mat);
	green_emitter->set_position(Vector3(0.0f, 0.0f, 2.25f));
	root->add_child(green_emitter);

	AdaptiveProbeVolume3D *apv = memnew(AdaptiveProbeVolume3D);
	apv->set_size(Vector3(4.0f, 4.0f, 4.0f));
	apv->set_min_brick_size(2.0f);
	apv->set_max_subdivision_levels(1);
	root->add_child(apv);

	apv->build_from_scene_tree();

	// Zero sky/ground so ALL illumination comes strictly from sunlit red wall bounce + green emissive panel.
	// sun_dir = (-1, 0, 0) means light travels toward -X, hitting the +X face of red_wall directly.
	apv->bake_raytraced_scenario(
			StringName("Bounce1"),
			Color(0.0f, 0.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			Vector3(-1.0f, 0.0f, 0.0f),
			Color(1.0f, 1.0f, 1.0f),
			2.5f,
			64,
			0.8f,
			1,
			false);

	apv->bake_raytraced_scenario(
			StringName("Bounce2"),
			Color(0.0f, 0.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			Vector3(-1.0f, 0.0f, 0.0f),
			Color(1.0f, 1.0f, 1.0f),
			2.5f,
			64,
			0.8f,
			2,
			false);

	Ref<AdaptiveProbeVolumeData> data = apv->get_probe_data();
	REQUIRE(data.is_valid());

	// Surface facing -X (toward the sunlit red wall) must receive strong red indirect bleed (R >> B).
	Color facing_red = data->sample_irradiance_cpu(Vector3(-0.5f, 0.0f, 0.0f), Vector3(-1.0f, 0.0f, 0.0f), StringName("Bounce1"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(facing_red.r > 0.15f);
	CHECK(facing_red.r > facing_red.b * 3.0f);

	// Surface facing +Z (toward the green emissive panel) must receive strong green emissive irradiance (G >> B).
	Color facing_green = data->sample_irradiance_cpu(Vector3(0.0f, 0.0f, 0.5f), Vector3(0.0f, 0.0f, 1.0f), StringName("Bounce1"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(facing_green.g > 0.3f);
	CHECK(facing_green.g > facing_green.b * 3.0f);

	// Bounce 2 must accumulate additional indirect energy over Bounce 1.
	Color b2_red = data->sample_irradiance_cpu(Vector3(-0.5f, 0.0f, 0.0f), Vector3(-1.0f, 0.0f, 0.0f), StringName("Bounce2"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(b2_red.r >= facing_red.r);

	// Now place an opaque blocker at X = +2.25 casting a shadow onto red_wall and verify secondary shadow rays eliminate red bounce!
	MeshInstance3D *sun_blocker = memnew(MeshInstance3D);
	sun_blocker->set_mesh(wall_mesh);
	sun_blocker->set_position(Vector3(2.25f, 0.0f, 0.0f));
	root->add_child(sun_blocker);

	apv->bake_raytraced_scenario(
			StringName("Shadowed"),
			Color(0.0f, 0.0f, 0.0f),
			Color(0.0f, 0.0f, 0.0f),
			Vector3(-1.0f, 0.0f, 0.0f),
			Color(1.0f, 1.0f, 1.0f),
			2.5f,
			64,
			0.8f,
			1,
			false);

	Color shadowed_red = data->sample_irradiance_cpu(Vector3(-0.5f, 0.0f, 0.0f), Vector3(-1.0f, 0.0f, 0.0f), StringName("Shadowed"), StringName(), 0.0f, 0.0f, 0.0f);
	CHECK(shadowed_red.r < facing_red.r * 0.05f);

	memdelete(root);
}

} // namespace TestPhase6RTRAPVBaker

TEST_FORCE_LINK(test_phase6_rtr_apv_baker)
