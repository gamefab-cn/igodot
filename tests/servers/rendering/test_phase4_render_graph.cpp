/**************************************************************************/
/*  test_phase4_render_graph.cpp                                          */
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

TEST_FORCE_LINK(test_phase4_render_graph)

#include "scene/resources/compositor.h"
#include "scene/resources/material.h"
#include "servers/debugger/servers_debugger.h"
#include "servers/rendering/renderer_rd/render_graph_pass_config.h"
#include "servers/rendering/rendering_device_graph.h"

namespace TestPhase4RenderGraph {

TEST_CASE("[Phase4][RenderGraph] RenderGraphPassConfig properties and resolution scale clamping") {
	Ref<RenderGraphPassConfig> cfg;
	cfg.instantiate();

	CHECK(cfg->get_pass_name() == "Custom Geometry Pass");
	CHECK(cfg->get_cull_mask() == 0xFFFFFFFFu);
	CHECK(cfg->get_render_queue() == RenderGraphPassConfig::RENDER_QUEUE_OPAQUE);
	CHECK(cfg->get_pass_mode() == RenderGraphPassConfig::PASS_MODE_COLOR);
	CHECK(cfg->get_resolution_scale() == doctest::Approx(1.0f));
	CHECK(cfg->get_use_scene_depth() == true);
	CHECK(cfg->get_clear_color() == false);
	CHECK(cfg->get_clear_depth() == false);

	cfg->set_pass_name("Outline Silhouette Pass");
	cfg->set_cull_mask(1u << 3);
	cfg->set_render_queue(RenderGraphPassConfig::RENDER_QUEUE_BOTH);
	cfg->set_pass_mode(RenderGraphPassConfig::PASS_MODE_DEPTH_NORMAL_ROUGHNESS);
	cfg->set_transient_color_name(StringName("outline_mask"));
	cfg->set_transient_color_format(RenderingDevice::DATA_FORMAT_R8G8B8A8_UNORM);
	cfg->set_resolution_scale(0.5f);
	cfg->set_use_scene_depth(false);
	cfg->set_clear_color(true);
	cfg->set_clear_color_value(Color(0.2f, 0.4f, 0.6f, 1.0f));
	cfg->set_clear_depth(true);
	cfg->set_clear_depth_value(0.25f);

	CHECK(cfg->get_pass_name() == "Outline Silhouette Pass");
	CHECK(cfg->get_cull_mask() == (1u << 3));
	CHECK(cfg->get_render_queue() == RenderGraphPassConfig::RENDER_QUEUE_BOTH);
	CHECK(cfg->get_pass_mode() == RenderGraphPassConfig::PASS_MODE_DEPTH_NORMAL_ROUGHNESS);
	CHECK(cfg->get_transient_color_name() == StringName("outline_mask"));
	CHECK(cfg->get_transient_color_format() == RenderingDevice::DATA_FORMAT_R8G8B8A8_UNORM);
	CHECK(cfg->get_resolution_scale() == doctest::Approx(0.5f));
	CHECK(cfg->get_use_scene_depth() == false);
	CHECK(cfg->get_clear_color() == true);
	CHECK(cfg->get_clear_color_value().is_equal_approx(Color(0.2f, 0.4f, 0.6f, 1.0f)));
	CHECK(cfg->get_clear_depth() == true);
	CHECK(cfg->get_clear_depth_value() == doctest::Approx(0.25f));

	// Clamping checks.
	cfg->set_resolution_scale(0.01f);
	CHECK(cfg->get_resolution_scale() == doctest::Approx(0.125f));
	cfg->set_resolution_scale(8.0f);
	CHECK(cfg->get_resolution_scale() == doctest::Approx(2.0f));
}

TEST_CASE("[Phase4][RenderGraph] CompositorGeometryPass builds declarative RenderGraphPassConfig") {
	Ref<CompositorGeometryPass> pass;
	pass.instantiate();

	CHECK(pass->get_effect_callback_type() == CompositorEffect::EFFECT_CALLBACK_TYPE_POST_OPAQUE);
	pass->set_pass_name("Custom GBuffer Pass");
	pass->set_cull_mask(0b1010);
	pass->set_render_queue(RenderGraphPassConfig::RENDER_QUEUE_TRANSPARENT);
	pass->set_pass_mode(RenderGraphPassConfig::PASS_MODE_MATERIAL);
	pass->set_transient_color_name(StringName("custom_gbuf"));
	pass->set_resolution_scale(0.75f);
	pass->set_clear_color(true);
	pass->set_clear_color_value(Color(1, 0, 0, 1));

	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	pass->set_override_material(mat);

	Ref<RenderGraphPassConfig> cfg = pass->build_pass_config();
	REQUIRE(cfg.is_valid());
	CHECK(cfg->get_pass_name() == "Custom GBuffer Pass");
	CHECK(cfg->get_cull_mask() == 0b1010u);
	CHECK(cfg->get_render_queue() == RenderGraphPassConfig::RENDER_QUEUE_TRANSPARENT);
	CHECK(cfg->get_pass_mode() == RenderGraphPassConfig::PASS_MODE_MATERIAL);
	CHECK(cfg->get_override_material() == mat->get_rid());
	CHECK(cfg->get_transient_color_name() == StringName("custom_gbuf"));
	CHECK(cfg->get_resolution_scale() == doctest::Approx(0.75f));
	CHECK(cfg->get_clear_color() == true);
	CHECK(cfg->get_clear_color_value().is_equal_approx(Color(1, 0, 0, 1)));
}

TEST_CASE("[Phase4][RenderGraph] RenderingDeviceGraph::GraphSnapshot serialization") {
	RenderingDeviceGraph::GraphSnapshot snap;
	snap.capture_id = 42;
	snap.total_commands = 2;
	snap.total_levels = 2;
	snap.total_draw_calls = 5;
	snap.total_indirect_draw_calls = 3;
	snap.total_compute_dispatches = 2;
	snap.total_transition_barriers = 4;
	snap.total_buffer_barriers = 1;

	RenderingDeviceGraph::PassSnapshot p0;
	p0.command_index = 0;
	p0.execution_order = 0;
	p0.level = 0;
	p0.command_type = RenderingDeviceGraph::RecordedCommand::TYPE_COMPUTE_LIST;
	p0.label = "GPU Cull Phase 1";
	p0.compute_dispatches = 2;
	p0.buffer_barriers = 1;
	p0.dependents.push_back(1);

	RenderingDeviceGraph::PassSnapshot p1;
	p1.command_index = 1;
	p1.execution_order = 1;
	p1.level = 1;
	p1.command_type = RenderingDeviceGraph::RecordedCommand::TYPE_DRAW_LIST;
	p1.label = "Render Opaque Pass";
	p1.draw_calls = 5;
	p1.indirect_draw_calls = 3;
	p1.transition_barriers = 4;

	snap.passes.push_back(p0);
	snap.passes.push_back(p1);

	Dictionary dict = snap.to_dictionary();
	REQUIRE(dict.has("summary"));
	REQUIRE(dict.has("passes"));

	Dictionary summary = dict["summary"];
	CHECK(uint64_t(summary["capture_id"]) == 42u);
	CHECK(int(summary["total_commands"]) == 2);
	CHECK(int(summary["total_levels"]) == 2);
	CHECK(int(summary["total_draw_calls"]) == 5);
	CHECK(int(summary["total_indirect_draw_calls"]) == 3);
	CHECK(int(summary["total_compute_dispatches"]) == 2);
	CHECK(int(summary["total_transition_barriers"]) == 4);
	CHECK(int(summary["total_buffer_barriers"]) == 1);

	Array passes = dict["passes"];
	REQUIRE(passes.size() == 2);
	Dictionary d0 = passes[0];
	Dictionary d1 = passes[1];
	CHECK(String(d0["type"]) == "Compute");
	CHECK(String(d0["label"]) == "GPU Cull Phase 1");
	CHECK(int(d0["compute_dispatches"]) == 2);
	PackedInt32Array deps0 = d0["dependents"];
	REQUIRE(deps0.size() == 1);
	CHECK(deps0[0] == 1);

	CHECK(String(d1["type"]) == "Draw");
	CHECK(String(d1["label"]) == "Render Opaque Pass");
	CHECK(int(d1["draw_calls"]) == 5);
	CHECK(int(d1["indirect_draw_calls"]) == 3);
	CHECK(int(d1["level"]) == 1);

	CHECK(RenderingDeviceGraph::GraphSnapshot::command_type_to_string(RenderingDeviceGraph::RecordedCommand::TYPE_RAYTRACING_LIST) == "Raytracing");
	CHECK(RenderingDeviceGraph::GraphSnapshot::command_type_to_string(RenderingDeviceGraph::RecordedCommand::TYPE_TOP_LEVEL_ACCELERATION_STRUCTURE_BUILD) == "TLAS");
}

TEST_CASE("[Phase4][RenderGraph] ServersDebugger frame data collection works safely in headless mode") {
	Dictionary frame_data = ServersDebugger::collect_render_graph_frame_data(false);
	CHECK(frame_data.has("summary"));
	CHECK(frame_data.has("passes"));
	CHECK(frame_data.has("pipeline_stats"));
	CHECK(frame_data.has("api_name"));

	Dictionary preview = ServersDebugger::capture_render_graph_buffer_preview(0, 256);
	CHECK(preview.has("valid"));
	CHECK(bool(preview["valid"]) == false);
}

} // namespace TestPhase4RenderGraph
