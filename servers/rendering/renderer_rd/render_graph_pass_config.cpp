/**************************************************************************/
/*  render_graph_pass_config.cpp                                          */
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

#include "render_graph_pass_config.h"

#include "core/object/class_db.h"

void RenderGraphPassConfig::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_pass_name"), &RenderGraphPassConfig::get_pass_name);
	ClassDB::bind_method(D_METHOD("set_pass_name", "name"), &RenderGraphPassConfig::set_pass_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "pass_name"), "set_pass_name", "get_pass_name");

	ClassDB::bind_method(D_METHOD("get_cull_mask"), &RenderGraphPassConfig::get_cull_mask);
	ClassDB::bind_method(D_METHOD("set_cull_mask", "mask"), &RenderGraphPassConfig::set_cull_mask);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cull_mask", PROPERTY_HINT_LAYERS_3D_RENDER), "set_cull_mask", "get_cull_mask");

	ClassDB::bind_method(D_METHOD("get_render_queue"), &RenderGraphPassConfig::get_render_queue);
	ClassDB::bind_method(D_METHOD("set_render_queue", "queue"), &RenderGraphPassConfig::set_render_queue);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "render_queue", PROPERTY_HINT_ENUM, "Opaque,Transparent,Both"), "set_render_queue", "get_render_queue");

	ClassDB::bind_method(D_METHOD("get_pass_mode"), &RenderGraphPassConfig::get_pass_mode);
	ClassDB::bind_method(D_METHOD("set_pass_mode", "mode"), &RenderGraphPassConfig::set_pass_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "pass_mode", PROPERTY_HINT_ENUM, "Color,Depth,Depth Normal Roughness,Material"), "set_pass_mode", "get_pass_mode");

	ClassDB::bind_method(D_METHOD("get_override_material"), &RenderGraphPassConfig::get_override_material);
	ClassDB::bind_method(D_METHOD("set_override_material", "material"), &RenderGraphPassConfig::set_override_material);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "override_material"), "set_override_material", "get_override_material");

	ClassDB::bind_method(D_METHOD("get_framebuffer"), &RenderGraphPassConfig::get_framebuffer);
	ClassDB::bind_method(D_METHOD("set_framebuffer", "framebuffer"), &RenderGraphPassConfig::set_framebuffer);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "framebuffer"), "set_framebuffer", "get_framebuffer");

	ClassDB::bind_method(D_METHOD("get_transient_color_name"), &RenderGraphPassConfig::get_transient_color_name);
	ClassDB::bind_method(D_METHOD("set_transient_color_name", "name"), &RenderGraphPassConfig::set_transient_color_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "transient_color_name"), "set_transient_color_name", "get_transient_color_name");

	ClassDB::bind_method(D_METHOD("get_transient_color_format"), &RenderGraphPassConfig::get_transient_color_format);
	ClassDB::bind_method(D_METHOD("set_transient_color_format", "format"), &RenderGraphPassConfig::set_transient_color_format);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "transient_color_format"), "set_transient_color_format", "get_transient_color_format");

	ClassDB::bind_method(D_METHOD("get_resolution_scale"), &RenderGraphPassConfig::get_resolution_scale);
	ClassDB::bind_method(D_METHOD("set_resolution_scale", "scale"), &RenderGraphPassConfig::set_resolution_scale);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "resolution_scale", PROPERTY_HINT_RANGE, "0.125,2.0,0.05"), "set_resolution_scale", "get_resolution_scale");

	ClassDB::bind_method(D_METHOD("get_use_scene_depth"), &RenderGraphPassConfig::get_use_scene_depth);
	ClassDB::bind_method(D_METHOD("set_use_scene_depth", "use"), &RenderGraphPassConfig::set_use_scene_depth);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_scene_depth"), "set_use_scene_depth", "get_use_scene_depth");

	ClassDB::bind_method(D_METHOD("get_clear_color"), &RenderGraphPassConfig::get_clear_color);
	ClassDB::bind_method(D_METHOD("set_clear_color", "clear"), &RenderGraphPassConfig::set_clear_color);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clear_color"), "set_clear_color", "get_clear_color");

	ClassDB::bind_method(D_METHOD("get_clear_color_value"), &RenderGraphPassConfig::get_clear_color_value);
	ClassDB::bind_method(D_METHOD("set_clear_color_value", "color"), &RenderGraphPassConfig::set_clear_color_value);
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "clear_color_value"), "set_clear_color_value", "get_clear_color_value");

	ClassDB::bind_method(D_METHOD("get_clear_depth"), &RenderGraphPassConfig::get_clear_depth);
	ClassDB::bind_method(D_METHOD("set_clear_depth", "clear"), &RenderGraphPassConfig::set_clear_depth);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clear_depth"), "set_clear_depth", "get_clear_depth");

	ClassDB::bind_method(D_METHOD("get_clear_depth_value"), &RenderGraphPassConfig::get_clear_depth_value);
	ClassDB::bind_method(D_METHOD("set_clear_depth_value", "depth"), &RenderGraphPassConfig::set_clear_depth_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "clear_depth_value", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_clear_depth_value", "get_clear_depth_value");

	BIND_ENUM_CONSTANT(RENDER_QUEUE_OPAQUE);
	BIND_ENUM_CONSTANT(RENDER_QUEUE_TRANSPARENT);
	BIND_ENUM_CONSTANT(RENDER_QUEUE_BOTH);

	BIND_ENUM_CONSTANT(PASS_MODE_COLOR);
	BIND_ENUM_CONSTANT(PASS_MODE_DEPTH);
	BIND_ENUM_CONSTANT(PASS_MODE_DEPTH_NORMAL_ROUGHNESS);
	BIND_ENUM_CONSTANT(PASS_MODE_MATERIAL);
}
