/**************************************************************************/
/*  test_phase5_lighting_tonemap.cpp                                      */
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

TEST_FORCE_LINK(test_phase5_lighting_tonemap)

#include "core/config/engine.h"
#include "core/object/class_db.h"
#include "scene/3d/light_3d.h"
#include "scene/resources/environment.h"
#include "servers/rendering/rendering_server.h"

namespace TestPhase5LightingTonemap {

// Reference Khronos PBR Neutral tone mapping operator (must match tonemap.glsl / tonemap_mobile.glsl / tonemap_inc.glsl).
static Vector3 eval_pbr_neutral(Vector3 color) {
	const float start_compression = 0.8f - 0.04f;
	const float desaturation = 0.15f;

	float x = MIN(color.x, MIN(color.y, color.z));
	float offset = x < 0.08f ? x - 6.25f * x * x : 0.04f;
	color -= Vector3(offset, offset, offset);

	float peak = MAX(color.x, MAX(color.y, color.z));
	if (peak < start_compression) {
		return color;
	}

	const float d = 1.0f - start_compression;
	float new_peak = 1.0f - d * d / (peak + d - start_compression);
	color *= new_peak / peak;

	float g = 1.0f - 1.0f / (desaturation * (peak - new_peak) + 1.0f);
	return color.lerp(Vector3(new_peak, new_peak, new_peak), g);
}

TEST_CASE("[Phase5][Tonemap] Khronos PBR Neutral enum, Environment binding, and curve invariants") {
	CHECK(int(Environment::TONE_MAPPER_PBR_NEUTRAL) == int(RSE::ENV_TONE_MAPPER_PBR_NEUTRAL));
	CHECK(int(Environment::TONE_MAPPER_PBR_NEUTRAL) == 5);

	Ref<Environment> env;
	env.instantiate();
	env->set_tonemapper(Environment::TONE_MAPPER_PBR_NEUTRAL);
	CHECK(env->get_tonemapper() == Environment::TONE_MAPPER_PBR_NEUTRAL);

	// Verify tonemap_white is hidden in the editor inspector when PBR Neutral is active.
	const bool prev_editor_hint = Engine::get_singleton()->is_editor_hint();
	Engine::get_singleton()->set_editor_hint(true);
	List<PropertyInfo> props;
	env->get_property_list(&props);
	Engine::get_singleton()->set_editor_hint(prev_editor_hint);
	bool found_white = false;
	for (const PropertyInfo &pi : props) {
		if (pi.name == "tonemap_white") {
			found_white = true;
			CHECK((pi.usage & PROPERTY_USAGE_EDITOR) == 0);
		}
	}
	CHECK(found_white);

	// Curve invariants: black -> black, monotonic, bounded in [0, 1], preserves hue in mid-tones.
	Vector3 black = eval_pbr_neutral(Vector3(0.0f, 0.0f, 0.0f));
	CHECK(black.x == doctest::Approx(0.0f));
	CHECK(black.y == doctest::Approx(0.0f));
	CHECK(black.z == doctest::Approx(0.0f));

	Vector3 mid = eval_pbr_neutral(Vector3(0.5f, 0.25f, 0.1f));
	CHECK(mid.x == doctest::Approx(0.5f - 0.04f));
	CHECK(mid.y == doctest::Approx(0.25f - 0.04f));
	CHECK(mid.z == doctest::Approx(0.1f - 0.04f));

	float prev = -1.0f;
	for (float v : { 0.0f, 0.04f, 0.1f, 0.5f, 0.76f, 1.0f, 2.0f, 10.0f, 100.0f }) {
		Vector3 mapped = eval_pbr_neutral(Vector3(v, v, v));
		CHECK(mapped.x >= prev);
		CHECK(mapped.x <= 1.0f);
		prev = mapped.x;
	}
	Vector3 hdr = eval_pbr_neutral(Vector3(1000.0f, 100.0f, 10.0f));
	CHECK(hdr.x > 0.99f);
	CHECK(hdr.x <= 1.0f);
	CHECK(hdr.z > 0.9f); // High intensity desaturates smoothly toward white.
}

TEST_CASE("[Phase5][AreaLight] AreaLight3D shape enum, properties, and RenderingServer bindings") {
	CHECK(int(AreaLight3D::AREA_SHAPE_RECTANGLE) == int(RSE::LIGHT_AREA_SHAPE_RECTANGLE));
	CHECK(int(AreaLight3D::AREA_SHAPE_DISK) == int(RSE::LIGHT_AREA_SHAPE_DISK));
	CHECK(int(AreaLight3D::AREA_SHAPE_SPHERE) == int(RSE::LIGHT_AREA_SHAPE_SPHERE));
	CHECK(int(AreaLight3D::AREA_SHAPE_TUBE) == int(RSE::LIGHT_AREA_SHAPE_TUBE));

	CHECK(ClassDB::has_method("RenderingServer", "light_area_set_shape"));
	CHECK(ClassDB::has_method("AreaLight3D", "set_area_shape"));
	CHECK(ClassDB::has_method("AreaLight3D", "get_area_shape"));

	AreaLight3D *area_light = memnew(AreaLight3D);
	CHECK(area_light->get_area_shape() == AreaLight3D::AREA_SHAPE_RECTANGLE);
	CHECK(area_light->get_area_size() == Vector2(1.0f, 1.0f));
	CHECK(area_light->is_area_normalizing_energy() == true);

	area_light->set_area_shape(AreaLight3D::AREA_SHAPE_DISK);
	CHECK(area_light->get_area_shape() == AreaLight3D::AREA_SHAPE_DISK);

	area_light->set_area_shape(AreaLight3D::AREA_SHAPE_SPHERE);
	CHECK(area_light->get_area_shape() == AreaLight3D::AREA_SHAPE_SPHERE);

	area_light->set_area_shape(AreaLight3D::AREA_SHAPE_TUBE);
	CHECK(area_light->get_area_shape() == AreaLight3D::AREA_SHAPE_TUBE);

	area_light->set_area_size(Vector2(2.5f, 0.4f));
	CHECK(area_light->get_area_size().x == doctest::Approx(2.5f));
	CHECK(area_light->get_area_size().y == doctest::Approx(0.4f));

	// Negative sizes clamp to 0.
	area_light->set_area_size(Vector2(-3.0f, -1.0f));
	CHECK(area_light->get_area_size() == Vector2(0.0f, 0.0f));

	memdelete(area_light);
}

} // namespace TestPhase5LightingTonemap
