/**************************************************************************/
/*  test_geometry_instance_3d.cpp                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_geometry_instance_3d)

#ifndef _3D_DISABLED

#include "scene/3d/mesh_instance_3d.h"
#include "servers/rendering/shader_language.h"
#include "servers/rendering/shader_types.h"

namespace TestGeometryInstance3D {

TEST_CASE("[SceneTree][GeometryInstance3D] Shader User Value (RSUV)") {
	MeshInstance3D *mi = memnew(MeshInstance3D);

	SUBCASE("Default value is zero") {
		CHECK(mi->get_shader_user_value() == 0u);
	}

	SUBCASE("Set and get 32-bit unsigned value") {
		const uint32_t expected = 0xDEADBEEFu;
		mi->set_shader_user_value(expected);
		CHECK(mi->get_shader_user_value() == expected);

		mi->set_shader_user_value(0u);
		CHECK(mi->get_shader_user_value() == 0u);
	}

	memdelete(mi);
}

TEST_CASE("[Rendering][ShaderLanguage] INSTANCE_USER_DATA built-in in SHADER_SPATIAL") {
	ShaderLanguage sl;
	ShaderLanguage::ShaderCompileInfo info;
	info.functions = ShaderTypes::get_singleton()->get_functions(RSE::SHADER_SPATIAL);
	info.render_modes = ShaderTypes::get_singleton()->get_modes(RSE::SHADER_SPATIAL);
	info.shader_types = ShaderTypes::get_singleton()->get_types();

	const String shader_code = R"(
shader_type spatial;

void vertex() {
	uint tag = INSTANCE_USER_DATA;
	VERTEX.y += float(tag & 0xFFu) * 0.01;
}

void fragment() {
	uint packed = INSTANCE_USER_DATA;
	ALBEDO = vec3(float((packed >> 16u) & 0xFFu), float((packed >> 8u) & 0xFFu), float(packed & 0xFFu)) / 255.0;
}

void light() {
	uint flags = INSTANCE_USER_DATA;
	DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * ATTENUATION * ((flags & 1u) != 0u ? 1.0 : 0.5);
}
)";

	Error err = sl.compile(shader_code, info);
	CHECK_MESSAGE(err == OK, sl.get_error_text());
}

} // namespace TestGeometryInstance3D

#endif // _3D_DISABLED
