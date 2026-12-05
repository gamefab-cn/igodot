/**************************************************************************/
/*  render_data_rd.cpp                                                    */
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

#include "render_data_rd.h"

#include "core/object/class_db.h"
#include "servers/rendering/renderer_rd/renderer_scene_render_rd.h"

void RenderDataRD::_bind_methods() {
	ClassDB::bind_method(D_METHOD("execute_geometry_pass", "config"), &RenderDataRD::execute_geometry_pass);
	ClassDB::bind_method(D_METHOD("get_transient_texture", "name", "view"), &RenderDataRD::get_transient_texture, DEFVAL(0));
	ClassDB::bind_method(D_METHOD("get_debug_buffer_texture", "buffer_type", "view"), &RenderDataRD::get_debug_buffer_texture, DEFVAL(0));

	BIND_ENUM_CONSTANT(DEBUG_BUFFER_COLOR);
	BIND_ENUM_CONSTANT(DEBUG_BUFFER_DEPTH);
	BIND_ENUM_CONSTANT(DEBUG_BUFFER_NORMAL_ROUGHNESS);
	BIND_ENUM_CONSTANT(DEBUG_BUFFER_VELOCITY);
	BIND_ENUM_CONSTANT(DEBUG_BUFFER_HIZ);
	BIND_ENUM_CONSTANT(DEBUG_BUFFER_SHADOW_MASK);
	BIND_ENUM_CONSTANT(DEBUG_BUFFER_RT_SHADOW);
}

bool RenderDataRD::execute_geometry_pass(const Ref<RenderGraphPassConfig> &p_config) const {
	RendererSceneRenderRD *scene_render = RendererSceneRenderRD::get_singleton();
	ERR_FAIL_NULL_V(scene_render, false);
	return scene_render->execute_geometry_pass(this, p_config);
}

RID RenderDataRD::get_transient_texture(const StringName &p_name, uint32_t p_view) const {
	if (render_buffers.is_null() || p_name == StringName()) {
		return RID();
	}
	static const StringName rg_scope("render_graph");
	if (!render_buffers->has_texture(rg_scope, p_name)) {
		return RID();
	}
	return render_buffers->get_texture_slice(rg_scope, p_name, p_view, 0);
}

RID RenderDataRD::get_debug_buffer_texture(DebugBufferType p_buffer_type, uint32_t p_view) const {
	RendererSceneRenderRD *scene_render = RendererSceneRenderRD::get_singleton();
	if (scene_render == nullptr) {
		return RID();
	}
	return scene_render->get_debug_buffer_texture(this, int(p_buffer_type), p_view);
}
