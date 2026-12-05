/**************************************************************************/
/*  test_phase3_rendering.cpp                                             */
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

TEST_FORCE_LINK(test_phase3_rendering)

#include "core/config/project_settings.h"
#include "servers/rendering/renderer_rd/effects/temporal_upscaler_rd.h"
#include "servers/rendering/shader_compiler.h"

namespace TestPhase3Rendering {

class MockTemporalUpscalerRD : public TemporalUpscalerRD {
	GDCLASS(MockTemporalUpscalerRD, TemporalUpscalerRD);

public:
	bool available = true;
	int jitter_phases = 24;
	int upscale_calls = 0;
	int reset_calls = 0;
	bool last_reset_flag = false;
	Vector2i last_internal_size;
	Vector2i last_target_size;

	virtual String get_upscaler_name() const override { return "MockUpscaler"; }
	virtual bool is_available() const override { return available; }
	virtual int get_jitter_phase_count(const Vector2i &p_internal_size, const Vector2i &p_target_size) const override {
		return jitter_phases;
	}
	virtual void upscale(const Ref<TemporalUpscalerParametersRD> &p_params) override {
		upscale_calls++;
		if (p_params.is_valid()) {
			last_reset_flag = p_params->get_reset_accumulation();
			last_internal_size = p_params->get_internal_size();
			last_target_size = p_params->get_target_size();
		}
	}
	virtual void reset_history() override {
		reset_calls++;
	}
};

static void _init_spatial_compiler(ShaderCompiler &r_compiler) {
	ShaderCompiler::DefaultIdentifierActions actions;
	actions.renames["UV3"] = "uv34_interp.xy";
	actions.renames["UV4"] = "uv34_interp.zw";
	actions.renames["CUSTOM0"] = "custom0_attrib";
	actions.renames["ALBEDO"] = "albedo_highp";
	actions.renames["DIFFUSE_LIGHT"] = "diffuse_light";

	actions.usage_defines["UV3"] = "#define UV3_USED\n";
	actions.usage_defines["UV4"] = "#define UV4_USED\n";
	actions.usage_defines["CUSTOM0"] = "#define CUSTOM0_USED\n";
	r_compiler.initialize(actions);
}

TEST_CASE("[Phase3][Shader] Spatial shader UV3 and UV4 built-ins compile in vertex, fragment, and light") {
	ShaderCompiler compiler;
	_init_spatial_compiler(compiler);

	ShaderCompiler::IdentifierActions id_actions;
	id_actions.entry_point_stages["vertex"] = ShaderCompiler::STAGE_VERTEX;
	id_actions.entry_point_stages["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	id_actions.entry_point_stages["light"] = ShaderCompiler::STAGE_FRAGMENT;

	const String code = R"(
shader_type spatial;
void vertex() {
	UV3 = UV3 * 2.0 + vec2(0.25, 0.5);
	UV4 += vec2(1.0, 0.0);
}
void fragment() {
	ALBEDO = vec3(UV3.x, UV3.y, UV4.x + UV4.y);
}
void light() {
	DIFFUSE_LIGHT += vec3(UV3.x, UV4.y, 0.0);
}
)";

	ShaderCompiler::GeneratedCode gen_code;
	Error err = compiler.compile(RSE::SHADER_SPATIAL, code, &id_actions, String(), gen_code);
	CHECK(err == OK);
	CHECK(gen_code.defines.has("#define UV3_USED\n"));
	CHECK(gen_code.defines.has("#define UV4_USED\n"));
	CHECK(gen_code.code["vertex"].contains("uv34_interp.xy"));
	CHECK(gen_code.code["vertex"].contains("uv34_interp.zw"));
	CHECK(gen_code.code["fragment"].contains("uv34_interp.xy"));
	CHECK(gen_code.code["light"].contains("uv34_interp.zw"));
}

TEST_CASE("[Phase3][Shader] UV3 and UV4 are read-only in fragment stage") {
	ShaderCompiler compiler;
	_init_spatial_compiler(compiler);

	ShaderCompiler::IdentifierActions id_actions;
	id_actions.entry_point_stages["fragment"] = ShaderCompiler::STAGE_FRAGMENT;

	const String bad_code = R"(
shader_type spatial;
void fragment() {
	UV3 = vec2(0.0);
}
)";

	ShaderCompiler::GeneratedCode gen_code;
	ERR_PRINT_OFF;
	Error err = compiler.compile(RSE::SHADER_SPATIAL, bad_code, &id_actions, String(), gen_code);
	ERR_PRINT_ON;
	CHECK(err != OK);
}

TEST_CASE("[Phase3][Shader] Spatial shader using CUSTOM0 and UV3 together compiles with alias warning") {
	ShaderCompiler compiler;
	_init_spatial_compiler(compiler);

	ShaderCompiler::IdentifierActions id_actions;
	id_actions.entry_point_stages["vertex"] = ShaderCompiler::STAGE_VERTEX;
	id_actions.entry_point_stages["fragment"] = ShaderCompiler::STAGE_FRAGMENT;

	const String alias_code = R"(
shader_type spatial;
void vertex() {
	UV3 = CUSTOM0.xy * 2.0;
}
void fragment() {
	ALBEDO = vec3(UV3, 0.0);
}
)";

	ShaderCompiler::GeneratedCode gen_code;
	ERR_PRINT_OFF;
	Error err = compiler.compile(RSE::SHADER_SPATIAL, alias_code, &id_actions, String(), gen_code);
	ERR_PRINT_ON;
	CHECK(err == OK);
	CHECK(gen_code.defines.has("#define CUSTOM0_USED\n"));
	CHECK(gen_code.defines.has("#define UV3_USED\n"));
}

TEST_CASE("[Phase3][TemporalUpscalerRD] Parameters, registry, and reset accumulation") {
	TemporalUpscalerRD::clear_external_upscaler();
	CHECK(TemporalUpscalerRD::get_external_upscaler().is_null());

	Ref<TemporalUpscalerParametersRD> params;
	params.instantiate();
	params->set_internal_size(Vector2i(1280, 720));
	params->set_target_size(Vector2i(1920, 1080));
	params->set_sharpness(0.5f);
	params->set_z_near(0.1f);
	params->set_z_far(1000.0f);
	params->set_fovy(75.0f);
	params->set_jitter(Vector2(0.25f, -0.25f));
	params->set_delta_time(0.016f);
	params->set_view_index(1);
	params->set_reset_accumulation(true);

	CHECK(params->get_internal_size() == Vector2i(1280, 720));
	CHECK(params->get_target_size() == Vector2i(1920, 1080));
	CHECK(params->get_sharpness() == doctest::Approx(0.5f));
	CHECK(params->get_z_near() == doctest::Approx(0.1f));
	CHECK(params->get_z_far() == doctest::Approx(1000.0f));
	CHECK(params->get_fovy() == doctest::Approx(75.0f));
	CHECK(params->get_jitter() == Vector2(0.25f, -0.25f));
	CHECK(params->get_delta_time() == doctest::Approx(0.016f));
	CHECK(params->get_view_index() == 1);
	CHECK(params->get_reset_accumulation() == true);

	Ref<MockTemporalUpscalerRD> upscaler;
	upscaler.instantiate();
	Ref<MockTemporalUpscalerRD> other;
	other.instantiate();

	const uint64_t gen_before_reg = TemporalUpscalerRD::get_reset_accumulation_generation();
	TemporalUpscalerRD::register_external_upscaler(upscaler);
	CHECK(TemporalUpscalerRD::get_external_upscaler() == upscaler);
	CHECK(TemporalUpscalerRD::get_reset_accumulation_generation() == gen_before_reg + 1);

	CHECK(upscaler->get_upscaler_name() == "MockUpscaler");
	CHECK(upscaler->is_available() == true);
	CHECK(upscaler->get_jitter_phase_count(Vector2i(1280, 720), Vector2i(1920, 1080)) == 24);

	upscaler->reset_history();
	upscaler->upscale(params);
	CHECK(upscaler->reset_calls == 1);
	CHECK(upscaler->upscale_calls == 1);
	CHECK(upscaler->last_reset_flag == true);
	CHECK(upscaler->last_internal_size == Vector2i(1280, 720));
	CHECK(upscaler->last_target_size == Vector2i(1920, 1080));

	const uint64_t gen_before_reset = TemporalUpscalerRD::get_reset_accumulation_generation();
	TemporalUpscalerRD::request_reset_accumulation();
	CHECK(TemporalUpscalerRD::get_reset_accumulation_generation() == gen_before_reset + 1);

	// Unregistering a different instance must leave the active upscaler intact.
	TemporalUpscalerRD::unregister_external_upscaler(other);
	CHECK(TemporalUpscalerRD::get_external_upscaler() == upscaler);

	// Unregistering the active instance clears it and bumps reset generation.
	const uint64_t gen_before_unreg = TemporalUpscalerRD::get_reset_accumulation_generation();
	TemporalUpscalerRD::unregister_external_upscaler(upscaler);
	CHECK(TemporalUpscalerRD::get_external_upscaler().is_null());
	CHECK(TemporalUpscalerRD::get_reset_accumulation_generation() == gen_before_unreg + 1);
}

TEST_CASE("[Phase3][ProjectSettings] igodot Phase 1-3 rendering settings are registered") {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	REQUIRE(ps != nullptr);

	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/enabled"));
	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/gpu_occlusion_culling"));
	CHECK(ps->has_setting("rendering/raytracing/enabled"));
	CHECK(ps->has_setting("rendering/raytracing/shadows/enabled"));
	CHECK(ps->has_setting("rendering/reflections/ssr/temporal_denoise"));
	CHECK(ps->has_setting("rendering/lights_and_shadows/contact_shadows/enabled"));
	CHECK(ps->has_setting("rendering/environment/glow/use_dual_kawase"));
	CHECK(ps->has_setting("rendering/environment/glow/dual_kawase_scatter"));
	CHECK(ps->has_setting("rendering/anti_aliasing/quality/taa_sharpness"));
	CHECK(ps->has_setting("rendering/anti_aliasing/quality/taa_use_ycocg_clipping"));
	CHECK(ps->has_setting("rendering/scaling_3d/use_external_temporal_upscaler"));
	CHECK(ps->has_setting("rendering/global_illumination/sdfgi/apv_view_bias"));
	CHECK(ps->has_setting("rendering/global_illumination/sdfgi/apv_anti_leak"));
	CHECK(ps->has_setting("rendering/global_illumination/voxel_gi/apv_view_bias"));
	CHECK(ps->has_setting("rendering/global_illumination/voxel_gi/blend_falloff"));
	CHECK(ps->has_setting("rendering/global_illumination/voxel_gi/scenario_blend_weight"));

	CHECK(bool(ps->get_setting("rendering/environment/glow/use_dual_kawase")) == true);
	CHECK(double(ps->get_setting("rendering/environment/glow/dual_kawase_scatter")) == doctest::Approx(1.0));
	CHECK(double(ps->get_setting("rendering/anti_aliasing/quality/taa_sharpness")) == doctest::Approx(0.35));
	CHECK(bool(ps->get_setting("rendering/anti_aliasing/quality/taa_use_ycocg_clipping")) == true);
	CHECK(bool(ps->get_setting("rendering/scaling_3d/use_external_temporal_upscaler")) == true);
}

} // namespace TestPhase3Rendering
