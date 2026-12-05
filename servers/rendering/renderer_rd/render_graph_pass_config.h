/**************************************************************************/
/*  render_graph_pass_config.h                                            */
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

#include "core/math/color.h"
#include "core/object/ref_counted.h"
#include "core/string/string_name.h"
#include "core/string/ustring.h"
#include "core/templates/rid.h"
#include "servers/rendering/rendering_device.h"

// Declarative configuration for executing a custom scene geometry pass within
// the Render Graph (Forward+ CompositorEffect / CompositorGeometryPass).
class RenderGraphPassConfig : public RefCounted {
	GDCLASS(RenderGraphPassConfig, RefCounted);

public:
	enum RenderQueue {
		RENDER_QUEUE_OPAQUE = 0,
		RENDER_QUEUE_TRANSPARENT = 1,
		RENDER_QUEUE_BOTH = 2,
	};

	enum PassMode {
		PASS_MODE_COLOR = 0,
		PASS_MODE_DEPTH = 1,
		PASS_MODE_DEPTH_NORMAL_ROUGHNESS = 2,
		PASS_MODE_MATERIAL = 3,
	};

private:
	String pass_name = "Custom Geometry Pass";
	uint32_t cull_mask = 0xFFFFFFFF;
	RenderQueue render_queue = RENDER_QUEUE_OPAQUE;
	PassMode pass_mode = PASS_MODE_COLOR;
	RID override_material;
	RID framebuffer;
	StringName transient_color_name;
	RenderingDevice::DataFormat transient_color_format = RenderingDevice::DATA_FORMAT_R16G16B16A16_SFLOAT;
	float resolution_scale = 1.0f;
	bool use_scene_depth = true;
	bool clear_color = false;
	Color clear_color_value = Color(0.0f, 0.0f, 0.0f, 0.0f);
	bool clear_depth = false;
	float clear_depth_value = 0.0f;

protected:
	static void _bind_methods();

public:
	String get_pass_name() const { return pass_name; }
	void set_pass_name(const String &p_name) { pass_name = p_name; }

	uint32_t get_cull_mask() const { return cull_mask; }
	void set_cull_mask(uint32_t p_mask) { cull_mask = p_mask; }

	RenderQueue get_render_queue() const { return render_queue; }
	void set_render_queue(RenderQueue p_queue) { render_queue = p_queue; }

	PassMode get_pass_mode() const { return pass_mode; }
	void set_pass_mode(PassMode p_mode) { pass_mode = p_mode; }

	RID get_override_material() const { return override_material; }
	void set_override_material(const RID &p_material) { override_material = p_material; }

	RID get_framebuffer() const { return framebuffer; }
	void set_framebuffer(const RID &p_framebuffer) { framebuffer = p_framebuffer; }

	StringName get_transient_color_name() const { return transient_color_name; }
	void set_transient_color_name(const StringName &p_name) { transient_color_name = p_name; }

	RenderingDevice::DataFormat get_transient_color_format() const { return transient_color_format; }
	void set_transient_color_format(RenderingDevice::DataFormat p_format) { transient_color_format = p_format; }

	float get_resolution_scale() const { return resolution_scale; }
	void set_resolution_scale(float p_scale) { resolution_scale = CLAMP(p_scale, 0.125f, 2.0f); }

	bool get_use_scene_depth() const { return use_scene_depth; }
	void set_use_scene_depth(bool p_use) { use_scene_depth = p_use; }

	bool get_clear_color() const { return clear_color; }
	void set_clear_color(bool p_clear) { clear_color = p_clear; }

	Color get_clear_color_value() const { return clear_color_value; }
	void set_clear_color_value(const Color &p_color) { clear_color_value = p_color; }

	bool get_clear_depth() const { return clear_depth; }
	void set_clear_depth(bool p_clear) { clear_depth = p_clear; }

	float get_clear_depth_value() const { return clear_depth_value; }
	void set_clear_depth_value(float p_depth) { clear_depth_value = p_depth; }
};

VARIANT_ENUM_CAST(RenderGraphPassConfig::RenderQueue);
VARIANT_ENUM_CAST(RenderGraphPassConfig::PassMode);
