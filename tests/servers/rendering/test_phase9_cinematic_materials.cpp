/**************************************************************************/
/*  test_phase9_cinematic_materials.cpp                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "tests/test_macros.h"

#include "core/variant/typed_array.h"
#include "scene/3d/environment_volume_3d.h"
#include "scene/resources/environment.h"
#include "scene/resources/material.h"
#include "servers/rendering/rendering_server.h"

namespace TestPhase9CinematicMaterials {

TEST_CASE("[SceneTree][Phase9] Environment Motion Blur, Lens Effects and Lens Flare defaults and clamping") {
	Ref<Environment> env;
	env.instantiate();

	// Defaults.
	CHECK_FALSE(env->is_motion_blur_enabled());
	CHECK(env->get_motion_blur_intensity() == doctest::Approx(0.5f));
	CHECK(env->get_motion_blur_samples() == 8);
	CHECK(env->get_motion_blur_max_velocity() == doctest::Approx(0.05f));
	CHECK(env->get_vignette_intensity() == doctest::Approx(0.0f));
	CHECK(env->get_vignette_smoothness() == doctest::Approx(0.5f));
	CHECK(env->get_chromatic_aberration() == doctest::Approx(0.0f));
	CHECK(env->get_film_grain_intensity() == doctest::Approx(0.0f));
	CHECK(env->get_film_grain_size() == doctest::Approx(1.0f));
	CHECK_FALSE(env->is_lens_flare_enabled());
	CHECK(env->get_lens_flare_ghosts() == 4);

	// Clamping.
	env->set_motion_blur_samples(100);
	CHECK(env->get_motion_blur_samples() == 32);
	env->set_motion_blur_samples(0);
	CHECK(env->get_motion_blur_samples() == 2);
	env->set_motion_blur_max_velocity(2.0f);
	CHECK(env->get_motion_blur_max_velocity() == doctest::Approx(0.5f));
	env->set_motion_blur_intensity(-1.0f);
	CHECK(env->get_motion_blur_intensity() == doctest::Approx(0.0f));
	env->set_vignette_intensity(10.0f);
	CHECK(env->get_vignette_intensity() == doctest::Approx(4.0f));
	env->set_vignette_smoothness(0.0f);
	CHECK(env->get_vignette_smoothness() == doctest::Approx(0.01f));
	env->set_chromatic_aberration(1.0f);
	CHECK(env->get_chromatic_aberration() == doctest::Approx(0.1f));
	env->set_film_grain_intensity(2.0f);
	CHECK(env->get_film_grain_intensity() == doctest::Approx(1.0f));
	env->set_film_grain_size(10.0f);
	CHECK(env->get_film_grain_size() == doctest::Approx(4.0f));
	env->set_lens_flare_ghosts(20);
	CHECK(env->get_lens_flare_ghosts() == 8);
	env->set_lens_flare_dispersal(0.0f);
	CHECK(env->get_lens_flare_dispersal() == doctest::Approx(0.05f));
	env->set_lens_flare_halo_radius(5.0f);
	CHECK(env->get_lens_flare_halo_radius() == doctest::Approx(1.0f));

	env->set_vignette_color(Color(0.2f, 0.1f, 0.05f));
	CHECK(env->get_vignette_color().is_equal_approx(Color(0.2f, 0.1f, 0.05f)));
}

TEST_CASE("[SceneTree][Phase9] Environment copy_from and blend_from interpolation") {
	Ref<Environment> a;
	a.instantiate();
	Ref<Environment> b;
	b.instantiate();

	a->set_tonemap_exposure(1.0f);
	a->set_vignette_intensity(0.0f);
	a->set_chromatic_aberration(0.0f);
	a->set_film_grain_intensity(0.0f);

	b->set_tonemap_exposure(3.0f);
	b->set_vignette_intensity(2.0f);
	b->set_vignette_color(Color(1.0f, 0.0f, 0.0f));
	b->set_chromatic_aberration(0.08f);
	b->set_film_grain_intensity(0.6f);
	b->set_motion_blur_enabled(true);
	b->set_motion_blur_intensity(1.0f);
	b->set_motion_blur_samples(16);
	b->set_lens_flare_enabled(true);
	b->set_lens_flare_intensity(0.8f);
	b->set_lens_flare_ghosts(8);

	SUBCASE("copy_from duplicates all cinematic parameters") {
		Ref<Environment> c;
		c.instantiate();
		c->copy_from(b);
		CHECK(c->get_tonemap_exposure() == doctest::Approx(3.0f));
		CHECK(c->get_vignette_intensity() == doctest::Approx(2.0f));
		CHECK(c->get_vignette_color().is_equal_approx(Color(1.0f, 0.0f, 0.0f)));
		CHECK(c->get_chromatic_aberration() == doctest::Approx(0.08f));
		CHECK(c->get_film_grain_intensity() == doctest::Approx(0.6f));
		CHECK(c->is_motion_blur_enabled());
		CHECK(c->get_motion_blur_samples() == 16);
		CHECK(c->is_lens_flare_enabled());
		CHECK(c->get_lens_flare_ghosts() == 8);
	}

	SUBCASE("blend_from weight 0 is a no-op") {
		a->blend_from(b, 0.0f);
		CHECK(a->get_tonemap_exposure() == doctest::Approx(1.0f));
		CHECK(a->get_vignette_intensity() == doctest::Approx(0.0f));
		CHECK_FALSE(a->is_motion_blur_enabled());
	}

	SUBCASE("blend_from weight 0.5 interpolates") {
		a->blend_from(b, 0.5f);
		CHECK(a->get_tonemap_exposure() == doctest::Approx(2.0f));
		CHECK(a->get_vignette_intensity() == doctest::Approx(1.0f));
		CHECK(a->get_chromatic_aberration() == doctest::Approx(0.04f));
		CHECK(a->get_film_grain_intensity() == doctest::Approx(0.3f));
		CHECK(a->is_motion_blur_enabled());
		CHECK(a->get_motion_blur_intensity() == doctest::Approx(0.5f));
		CHECK(a->get_motion_blur_samples() == 12);
		CHECK(a->is_lens_flare_enabled());
		CHECK(a->get_lens_flare_intensity() == doctest::Approx(0.4f));
		CHECK(a->get_lens_flare_ghosts() == 6);
		CHECK(a->get_vignette_color().is_equal_approx(Color(0.5f, 0.0f, 0.0f)));
	}

	SUBCASE("blend_from weight 1 equals copy") {
		a->blend_from(b, 1.0f);
		CHECK(a->get_tonemap_exposure() == doctest::Approx(3.0f));
		CHECK(a->get_vignette_intensity() == doctest::Approx(2.0f));
		CHECK(a->get_motion_blur_samples() == 16);
	}
}

TEST_CASE("[SceneTree][Phase9] EnvironmentVolume3D signed distance and weight falloff") {
	EnvironmentVolume3D *box = memnew(EnvironmentVolume3D);
	Ref<Environment> env;
	env.instantiate();
	box->set_environment(env);
	box->set_shape(EnvironmentVolume3D::SHAPE_BOX);
	box->set_size(Vector3(4, 4, 4));
	box->set_blend_distance(2.0f);

	CHECK(box->compute_signed_distance(Vector3(0, 0, 0)) == doctest::Approx(-2.0f));
	CHECK(box->compute_signed_distance(Vector3(2, 0, 0)) == doctest::Approx(0.0f));
	CHECK(box->compute_signed_distance(Vector3(5, 0, 0)) == doctest::Approx(3.0f));
	CHECK(box->compute_signed_distance(Vector3(3, 3, 0)) == doctest::Approx(Math::sqrt(2.0f)));

	CHECK(box->evaluate_weight(Vector3(0, 0, 0)) == doctest::Approx(1.0f));
	CHECK(box->evaluate_weight(Vector3(2, 0, 0)) == doctest::Approx(1.0f));
	CHECK(box->evaluate_weight(Vector3(3, 0, 0)) == doctest::Approx(0.5f)); // Hermite midpoint.
	CHECK(box->evaluate_weight(Vector3(4, 0, 0)) == doctest::Approx(0.0f));
	CHECK(box->evaluate_weight(Vector3(10, 0, 0)) == doctest::Approx(0.0f));

	box->set_weight(0.5f);
	CHECK(box->evaluate_weight(Vector3(0, 0, 0)) == doctest::Approx(0.5f));
	box->set_weight(1.0f);

	// Translated + rotated transform.
	Transform3D xf;
	xf.basis = Basis(Vector3(0, 1, 0), Math::PI * 0.5f);
	xf.origin = Vector3(10, 0, 0);
	box->set_size(Vector3(8, 2, 2));
	box->set_transform(xf);
	// Rotated 90 deg about Y: local X axis (half 4) maps to world Z.
	CHECK(box->compute_signed_distance(Vector3(10, 0, 3)) < 0.0f);
	CHECK(box->compute_signed_distance(Vector3(13, 0, 0)) == doctest::Approx(2.0f));

	// Global & disabled.
	box->set_global(true);
	CHECK(box->evaluate_weight(Vector3(1000, 0, 0)) == doctest::Approx(1.0f));
	box->set_enabled(false);
	CHECK(box->evaluate_weight(Vector3(10, 0, 0)) == doctest::Approx(0.0f));

	EnvironmentVolume3D *sphere = memnew(EnvironmentVolume3D);
	sphere->set_environment(env);
	sphere->set_shape(EnvironmentVolume3D::SHAPE_SPHERE);
	sphere->set_radius(2.0f);
	sphere->set_blend_distance(1.0f);
	CHECK(sphere->compute_signed_distance(Vector3(0, 0, 0)) == doctest::Approx(-2.0f));
	CHECK(sphere->compute_signed_distance(Vector3(0, 2, 0)) == doctest::Approx(0.0f));
	CHECK(sphere->compute_signed_distance(Vector3(0, 0, 5)) == doctest::Approx(3.0f));
	CHECK(sphere->evaluate_weight(Vector3(2.5f, 0, 0)) == doctest::Approx(0.5f));

	// No environment => zero weight.
	sphere->set_environment(Ref<Environment>());
	CHECK(sphere->evaluate_weight(Vector3(0, 0, 0)) == doctest::Approx(0.0f));

	memdelete(box);
	memdelete(sphere);
}

TEST_CASE("[SceneTree][Phase9] EnvironmentVolume3D priority stacking via evaluate_blended_environment") {
	Ref<Environment> base;
	base.instantiate();
	base->set_tonemap_exposure(1.0f);

	Ref<Environment> env_a;
	env_a.instantiate();
	env_a->set_tonemap_exposure(3.0f);
	Ref<Environment> env_b;
	env_b.instantiate();
	env_b->set_tonemap_exposure(5.0f);

	EnvironmentVolume3D *vol_a = memnew(EnvironmentVolume3D);
	vol_a->set_environment(env_a);
	vol_a->set_shape(EnvironmentVolume3D::SHAPE_BOX);
	vol_a->set_size(Vector3(4, 4, 4));
	vol_a->set_blend_distance(1.0f);
	vol_a->set_priority(0);

	EnvironmentVolume3D *vol_b = memnew(EnvironmentVolume3D);
	vol_b->set_environment(env_b);
	vol_b->set_shape(EnvironmentVolume3D::SHAPE_SPHERE);
	vol_b->set_radius(1.0f);
	vol_b->set_blend_distance(1.0f);
	vol_b->set_priority(1);

	// High priority volume listed first: sorting must still apply it last.
	TypedArray<EnvironmentVolume3D> volumes;
	volumes.push_back(vol_b);
	volumes.push_back(vol_a);

	Ref<Environment> target;
	target.instantiate();

	Ref<Environment> r = EnvironmentVolume3D::evaluate_blended_environment(Vector3(0, 0, 0), base, volumes, target);
	REQUIRE(r.is_valid());
	CHECK(r == target);
	CHECK(r->get_tonemap_exposure() == doctest::Approx(5.0f));

	r = EnvironmentVolume3D::evaluate_blended_environment(Vector3(1.5f, 0, 0), base, volumes, target);
	CHECK(r->get_tonemap_exposure() == doctest::Approx(4.0f));

	r = EnvironmentVolume3D::evaluate_blended_environment(Vector3(2.5f, 0, 0), base, volumes, target);
	CHECK(r->get_tonemap_exposure() == doctest::Approx(2.0f));

	r = EnvironmentVolume3D::evaluate_blended_environment(Vector3(50, 0, 0), base, volumes, target);
	CHECK(r->get_tonemap_exposure() == doctest::Approx(1.0f));

	// Base environment must remain untouched.
	CHECK(base->get_tonemap_exposure() == doctest::Approx(1.0f));

	memdelete(vol_a);
	memdelete(vol_b);
}

TEST_CASE("[SceneTree][Phase9] BaseMaterial3D Sheen and Iridescence properties and shader generation") {
	CHECK(int(BaseMaterial3D::TEXTURE_SHEEN_COLOR) == 19);
	CHECK(int(BaseMaterial3D::TEXTURE_IRIDESCENCE_THICKNESS) == 22);
	CHECK(int(BaseMaterial3D::TEXTURE_MAX) == 23);
	CHECK(int(BaseMaterial3D::FEATURE_SHEEN) == 13);
	CHECK(int(BaseMaterial3D::FEATURE_IRIDESCENCE) == 14);
	CHECK(int(BaseMaterial3D::FEATURE_MAX) == 15);

	Ref<StandardMaterial3D> mat;
	mat.instantiate();

	CHECK_FALSE(mat->get_feature(BaseMaterial3D::FEATURE_SHEEN));
	CHECK_FALSE(mat->get_feature(BaseMaterial3D::FEATURE_IRIDESCENCE));
	CHECK(mat->get_sheen_roughness() == doctest::Approx(0.5f));
	CHECK(mat->get_iridescence_ior() == doctest::Approx(1.3f));
	CHECK(mat->get_iridescence_thickness_min() == doctest::Approx(100.0f));
	CHECK(mat->get_iridescence_thickness_max() == doctest::Approx(400.0f));

	mat->set_sheen_roughness(3.0f);
	CHECK(mat->get_sheen_roughness() == doctest::Approx(1.0f));
	mat->set_iridescence_ior(0.5f);
	CHECK(mat->get_iridescence_ior() == doctest::Approx(1.0f));
	mat->set_iridescence_ior(9.0f);
	CHECK(mat->get_iridescence_ior() == doctest::Approx(2.5f));
	mat->set_iridescence_thickness_max(5000.0f);
	CHECK(mat->get_iridescence_thickness_max() == doctest::Approx(1200.0f));
	mat->set_iridescence_factor(-1.0f);
	CHECK(mat->get_iridescence_factor() == doctest::Approx(0.0f));
	mat->set_iridescence_factor(0.75f);
	mat->set_sheen_color(Color(0.9f, 0.2f, 0.4f));
	CHECK(mat->get_sheen_color().is_equal_approx(Color(0.9f, 0.2f, 0.4f)));

	mat->set_feature(BaseMaterial3D::FEATURE_SHEEN, true);
	mat->set_feature(BaseMaterial3D::FEATURE_IRIDESCENCE, true);
	CHECK(mat->get_feature(BaseMaterial3D::FEATURE_SHEEN));
	CHECK(mat->get_feature(BaseMaterial3D::FEATURE_IRIDESCENCE));

	// Generated shader must compile through the ShaderCompiler (dummy renderer) and expose new uniforms.
	BaseMaterial3D::flush_changes();
	RID shader = mat->get_shader_rid();
	REQUIRE(shader.is_valid());

	List<PropertyInfo> params;
	RS::get_singleton()->get_shader_parameter_list(shader, &params);
	HashSet<String> names;
	for (const PropertyInfo &pi : params) {
		names.insert(pi.name);
	}
	CHECK(names.has("sheen_color"));
	CHECK(names.has("sheen_roughness"));
	CHECK(names.has("texture_sheen_color"));
	CHECK(names.has("texture_sheen_roughness"));
	CHECK(names.has("iridescence_factor"));
	CHECK(names.has("iridescence_ior"));
	CHECK(names.has("iridescence_thickness_min"));
	CHECK(names.has("iridescence_thickness_max"));
	CHECK(names.has("texture_iridescence"));
	CHECK(names.has("texture_iridescence_thickness"));

	// Triplanar UV path must also compile.
	Ref<StandardMaterial3D> tri;
	tri.instantiate();
	tri->set_flag(BaseMaterial3D::FLAG_UV1_USE_TRIPLANAR, true);
	tri->set_feature(BaseMaterial3D::FEATURE_SHEEN, true);
	tri->set_feature(BaseMaterial3D::FEATURE_IRIDESCENCE, true);
	BaseMaterial3D::flush_changes();
	List<PropertyInfo> tri_params;
	RS::get_singleton()->get_shader_parameter_list(tri->get_shader_rid(), &tri_params);
	bool tri_has_sheen = false;
	for (const PropertyInfo &pi : tri_params) {
		if (pi.name == "texture_iridescence_thickness") {
			tri_has_sheen = true;
		}
	}
	CHECK(tri_has_sheen);
}

TEST_CASE("[SceneTree][Phase9] Spatial shader built-ins SHEEN / IRIDESCENCE compile in user shaders") {
	Ref<Shader> sh;
	sh.instantiate();
	sh->set_code(R"(shader_type spatial;
uniform float user_param = 1.0;
void fragment() {
	ALBEDO = vec3(0.5);
	SHEEN = vec3(1.0, 0.5, 0.25);
	SHEEN_ROUGHNESS = 0.3;
	IRIDESCENCE = 1.0;
	IRIDESCENCE_IOR = 1.3;
	IRIDESCENCE_THICKNESS = 400.0;
}
)");
	List<PropertyInfo> params;
	RS::get_singleton()->get_shader_parameter_list(sh->get_rid(), &params);
	bool found = false;
	for (const PropertyInfo &pi : params) {
		if (pi.name == "user_param") {
			found = true;
		}
	}
	CHECK(found);
}

} // namespace TestPhase9CinematicMaterials

TEST_FORCE_LINK(test_phase9_cinematic_materials)
