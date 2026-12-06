/**************************************************************************/
/*  editor_render_graph_debugger.cpp                                      */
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

#include "editor_render_graph_debugger.h"

#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/io/json.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "editor/gui/editor_file_dialog.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/panel_container.h"
#include "scene/gui/scroll_container.h"
#include "scene/main/timer.h"
#include "scene/resources/image_texture.h"
#include "servers/debugger/servers_debugger.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server.h"

void EditorRenderGraphDebugger::_bind_methods() {
	ADD_SIGNAL(MethodInfo("capture_requested"));
	ADD_SIGNAL(MethodInfo("auto_capture_toggled", PropertyInfo(Variant::BOOL, "enabled")));
	ADD_SIGNAL(MethodInfo("buffer_preview_requested", PropertyInfo(Variant::INT, "buffer_type"), PropertyInfo(Variant::INT, "max_width")));
}

void EditorRenderGraphDebugger::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_THEME_CHANGED: {
			if (filter_edit != nullptr) {
				filter_edit->set_right_icon(get_editor_theme_icon(SNAME("Search")));
			}
			if (capture_btn != nullptr) {
				capture_btn->set_button_icon(get_editor_theme_icon(SNAME("Reload")));
			}
			if (export_btn != nullptr) {
				export_btn->set_button_icon(get_editor_theme_icon(SNAME("Save")));
			}
		} break;
	}
}

void EditorRenderGraphDebugger::set_remote_connected(bool p_connected) {
	remote_connected = p_connected;
	if (capture_btn != nullptr) {
		capture_btn->set_text(remote_connected ? TTR("Capture Remote Frame") : TTR("Capture Editor Frame"));
	}
	if (!remote_connected && auto_capture && auto_capture_btn != nullptr) {
		auto_capture_btn->set_pressed(false);
	}
}

void EditorRenderGraphDebugger::clear() {
	last_frame_data.clear();
	last_passes.clear();
	last_timestamps.clear();
	cmd_index_to_pass_idx.clear();
	incoming_predecessors.clear();
	pass_idx_to_tree_item.clear();
	_rebuild_buffer_selector();
	if (pass_tree != nullptr) {
		pass_tree->clear();
	}
	if (timeline_tree != nullptr) {
		timeline_tree->clear();
	}
	if (pass_details != nullptr) {
		pass_details->clear();
	}
	if (summary_label != nullptr) {
		summary_label->set_text(TTR("Click 'Capture Frame' to inspect RenderingDeviceGraph passes, barriers, GPU timings, and buffers."));
	}
	if (pipeline_label != nullptr) {
		pipeline_label->set_text(String());
	}
	if (buffer_preview_rect != nullptr) {
		buffer_preview_rect->set_texture(Ref<Texture2D>());
	}
	if (buffer_info_label != nullptr) {
		buffer_info_label->set_text(TTR("Select a buffer and click 'Preview Buffer' to capture."));
	}
	if (timeline_canvas != nullptr) {
		timeline_canvas->queue_redraw();
	}
}

void EditorRenderGraphDebugger::_capture_pressed() {
	if (remote_connected) {
		emit_signal(SNAME("capture_requested"));
	} else {
		_capture_editor_pressed();
	}
}

void EditorRenderGraphDebugger::_capture_editor_pressed() {
	if (RS::get_singleton() != nullptr) {
		RS::get_singleton()->set_frame_profiling_enabled(true);
	}
	if (RD::get_singleton() != nullptr) {
		RD::get_singleton()->request_render_graph_snapshot();
		if (RS::get_singleton() != nullptr) {
			RS::get_singleton()->sync();
		}
	}
	Dictionary frame_data = ServersDebugger::collect_render_graph_frame_data(true);
	frame_data["source"] = "Editor Local";
	apply_frame_data(frame_data);
}

void EditorRenderGraphDebugger::_auto_capture_toggled(bool p_pressed) {
	auto_capture = p_pressed;
	if (remote_connected) {
		emit_signal(SNAME("auto_capture_toggled"), p_pressed);
	} else {
		if (RS::get_singleton() != nullptr) {
			RS::get_singleton()->set_frame_profiling_enabled(p_pressed);
		}
		if (RD::get_singleton() != nullptr) {
			RD::get_singleton()->set_render_graph_snapshot_enabled(p_pressed);
		}
	}

	if (auto_capture) {
		auto_capture_timer->start();
		_capture_pressed();
	} else {
		auto_capture_timer->stop();
	}
}

void EditorRenderGraphDebugger::_auto_capture_timeout() {
	if (!auto_capture || !is_visible_in_tree()) {
		return;
	}
	_capture_pressed();
}

void EditorRenderGraphDebugger::_capture_buffer_pressed() {
	int buf_type = buffer_select != nullptr ? buffer_select->get_selected_id() : 0;
	const int max_width = 768;
	if (remote_connected) {
		emit_signal(SNAME("buffer_preview_requested"), buf_type, max_width);
	} else {
		Dictionary preview = ServersDebugger::capture_render_graph_buffer_preview(buf_type, max_width);
		apply_buffer_preview(preview);
	}
	if (detail_tabs != nullptr) {
		detail_tabs->set_current_tab(2);
	}
}

void EditorRenderGraphDebugger::_export_pressed() {
	if (last_frame_data.is_empty()) {
		return;
	}
	if (export_dialog != nullptr) {
		export_dialog->popup_file_dialog();
	}
}

void EditorRenderGraphDebugger::_export_file_selected(const String &p_path) {
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE);
	if (f.is_null()) {
		return;
	}
	f->store_string(JSON::stringify(last_frame_data, "\t"));
}

void EditorRenderGraphDebugger::_filter_changed(const String &p_text) {
	_rebuild_pass_tree();
}

void EditorRenderGraphDebugger::_type_filter_selected(int p_index) {
	_rebuild_pass_tree();
}

bool EditorRenderGraphDebugger::_matches_type_filter(const String &p_type) const {
	int sel = type_filter != nullptr ? type_filter->get_selected_id() : TYPE_FILTER_ALL;
	switch (sel) {
		case TYPE_FILTER_ALL:
			return true;
		case TYPE_FILTER_DRAW:
			return p_type == "Draw";
		case TYPE_FILTER_COMPUTE:
			return p_type == "Compute";
		case TYPE_FILTER_RAYTRACING:
			return p_type == "Raytracing";
		case TYPE_FILTER_COPY_CLEAR:
			return p_type.begins_with("Buffer") || p_type.begins_with("Texture");
		case TYPE_FILTER_AS_BUILD:
			return p_type == "BLAS" || p_type == "TLAS";
		default:
			return true;
	}
}

Color EditorRenderGraphDebugger::_color_for_pass_type(const String &p_type, const String &p_label) {
	if (p_label.contains("Custom") || p_label.contains("Compositor")) {
		return Color(0.35f, 0.90f, 0.55f);
	}
	if (p_type == "Draw") {
		return Color(0.45f, 0.75f, 1.0f);
	}
	if (p_type == "Compute") {
		return Color(0.35f, 0.90f, 0.85f);
	}
	if (p_type == "Raytracing" || p_type == "BLAS" || p_type == "TLAS") {
		return Color(0.80f, 0.55f, 1.0f);
	}
	if (p_type.begins_with("Buffer") || p_type.begins_with("Texture")) {
		return Color(0.95f, 0.78f, 0.35f);
	}
	return Color(0.75f, 0.75f, 0.78f);
}

String EditorRenderGraphDebugger::_format_stage_mask(uint32_t p_mask) {
	if (p_mask == 0) {
		return "None";
	}
	static const struct {
		uint32_t bit;
		const char *name;
	} stages[] = {
		{ 1u << 0, "TOP_OF_PIPE" },
		{ 1u << 1, "DRAW_INDIRECT" },
		{ 1u << 2, "VERTEX_INPUT" },
		{ 1u << 3, "VERTEX_SHADER" },
		{ 1u << 4, "TESS_CTRL" },
		{ 1u << 5, "TESS_EVAL" },
		{ 1u << 6, "GEOMETRY_SHADER" },
		{ 1u << 7, "FRAGMENT_SHADER" },
		{ 1u << 8, "EARLY_FRAG_TESTS" },
		{ 1u << 9, "LATE_FRAG_TESTS" },
		{ 1u << 10, "COLOR_ATTACHMENT" },
		{ 1u << 11, "COMPUTE_SHADER" },
		{ 1u << 12, "TRANSFER/COPY" },
		{ 1u << 13, "BOTTOM_OF_PIPE" },
		{ 1u << 14, "ALL_GRAPHICS" },
		{ 1u << 15, "ALL_COMMANDS" },
		{ 1u << 16, "CLEAR" },
		{ 1u << 17, "RESOLVE" },
		{ 1u << 18, "AS_BUILD" },
		{ 1u << 19, "RAY_TRACING" },
	};
	PackedStringArray names;
	for (const auto &s : stages) {
		if (p_mask & s.bit) {
			names.push_back(s.name);
		}
	}
	if (names.is_empty()) {
		return vformat("0x%x", p_mask);
	}
	return String(" | ").join(names);
}

void EditorRenderGraphDebugger::apply_frame_data(const Dictionary &p_data) {
	last_frame_data = p_data;
	last_passes = p_data.get("passes", Array());
	last_timestamps = p_data.get("timestamps", Array());
	cmd_index_to_pass_idx.clear();
	incoming_predecessors.clear();
	for (int i = 0; i < last_passes.size(); i++) {
		Dictionary pd = last_passes[i];
		uint32_t cmd_idx = uint32_t(pd.get("command_index", 0));
		cmd_index_to_pass_idx[cmd_idx] = i;
	}
	for (int i = 0; i < last_passes.size(); i++) {
		Dictionary pd = last_passes[i];
		uint32_t src_cmd = uint32_t(pd.get("command_index", 0));
		PackedInt32Array deps = pd.get("dependents", PackedInt32Array());
		for (int d = 0; d < deps.size(); d++) {
			incoming_predecessors[uint32_t(deps[d])].push_back(src_cmd);
		}
	}

	_update_summary_labels();
	_rebuild_buffer_selector();
	_rebuild_pass_tree();
	_rebuild_timeline();
}

void EditorRenderGraphDebugger::_rebuild_buffer_selector() {
	if (buffer_select == nullptr) {
		return;
	}
	int prev_id = buffer_select->get_selected_id();
	buffer_select->clear();
	buffer_select->add_item(TTR("Color"), 0);
	buffer_select->add_item(TTR("Depth"), 1);
	buffer_select->add_item(TTR("Normal/Roughness"), 2);
	buffer_select->add_item(TTR("Velocity"), 3);
	buffer_select->add_item(TTR("Hi-Z Pyramid"), 4);
	buffer_select->add_item(TTR("Shadow Mask"), 5);
	buffer_select->add_item(TTR("RT Shadow"), 6);

	Dictionary stats = last_frame_data.get("pipeline_stats", Dictionary());
	PackedStringArray transients = stats.get("transient_textures", PackedStringArray());
	for (int i = 0; i < transients.size(); i++) {
		buffer_select->add_item(vformat("[Transient] %s", transients[i]), 7 + i);
	}

	int idx = buffer_select->get_item_index(prev_id);
	buffer_select->select(idx >= 0 ? idx : 0);
}

void EditorRenderGraphDebugger::_update_summary_labels() {
	Dictionary summary = last_frame_data.get("summary", Dictionary());
	Dictionary stats = last_frame_data.get("pipeline_stats", Dictionary());

	String gpu_name = last_frame_data.get("gpu_name", "Unknown GPU");
	String api_name = last_frame_data.get("api_name", "RD");
	String source = last_frame_data.get("source", remote_connected ? "Remote" : "Editor Local");
	uint64_t frame_num = last_frame_data.get("frame_number", 0);
	double total_gpu_ms = last_frame_data.get("total_gpu_msec", 0.0);
	double total_cpu_ms = last_frame_data.get("total_cpu_msec", 0.0);

	int total_cmds = summary.get("total_commands", 0);
	int total_levels = summary.get("total_levels", 0);
	int total_draws = summary.get("total_draw_calls", 0);
	int total_indirect = summary.get("total_indirect_draw_calls", 0);
	int total_compute = summary.get("total_compute_dispatches", 0);
	int total_rt = summary.get("total_raytracing_dispatches", 0);
	int total_barriers = int(summary.get("total_transition_barriers", 0)) +
			int(summary.get("total_buffer_barriers", 0)) +
			int(summary.get("total_memory_barriers", 0)) +
			int(summary.get("total_as_barriers", 0));

	summary_label->set_text(vformat(
			"[%s] %s (%s) | Frame #%d | Commands: %d (%d DAG Levels) | Draws: %d (Indirect: %d) | Compute: %d | RT: %d | Barriers: %d | GPU: %.2f ms (CPU: %.2f ms)",
			source, gpu_name, api_name, frame_num, total_cmds, total_levels,
			total_draws, total_indirect, total_compute, total_rt, total_barriers,
			total_gpu_ms, total_cpu_ms));

	if (!stats.is_empty()) {
		bool gpu_driven = stats.get("gpu_driven_enabled", false);
		bool hiz_cull = stats.get("gpu_occlusion_culling_enabled", false);
		int batches = stats.get("gpu_cull_batches", 0);
		int instances = stats.get("gpu_cull_instances", 0);
		int opaque_el = stats.get("opaque_elements", 0);
		int alpha_el = stats.get("alpha_elements", 0);
		int custom_passes = stats.get("custom_geometry_passes", 0);
		bool rt_shadows = stats.get("rt_shadows_active", false);
		bool rt_reflections = stats.get("rt_reflections_active", false);
		bool rtao_on = stats.get("rtao_active", false);
		int rt_local_lights = stats.get("rt_local_shadow_lights", 0);
		int rt_tlas_inst = stats.get("rt_tlas_instances", 0);
		bool dual_kawase = stats.get("dual_kawase_active", false);
		bool taa_on = stats.get("taa_active", false);
		bool apv_on = stats.get("apv_active", false);
		int apv_bricks = stats.get("apv_loaded_bricks", 0);
		String ext_up = stats.get("external_upscaler_name", "");
		Vector2i int_sz = stats.get("internal_size", Vector2i());
		Vector2i tgt_sz = stats.get("target_size", Vector2i());

		pipeline_label->set_text(vformat(
				"Forward+ %dx%d -> %dx%d | GPU-Driven: %s (Hi-Z: %s, %d batches / %d inst) | Opaque: %d, Alpha: %d | Custom Passes: %d | APV: %s | TLAS: %d | RT Shadows: %s | RTAO: %s | RT Reflections: %s | Dual-Kawase: %s | TAA: %s%s",
				int_sz.x, int_sz.y, tgt_sz.x, tgt_sz.y,
				gpu_driven ? "ON" : "OFF", hiz_cull ? "ON" : "OFF", batches, instances,
				opaque_el, alpha_el, custom_passes,
				apv_on ? vformat("ON (%d bricks)", apv_bricks) : String("OFF"),
				rt_tlas_inst,
				rt_shadows ? vformat("ON (+%d local)", rt_local_lights) : String("OFF"),
				rtao_on ? "ON" : "OFF",
				rt_reflections ? "ON" : "OFF",
				dual_kawase ? "ON" : "OFF",
				taa_on ? "ON" : "OFF",
				ext_up.is_empty() ? String() : vformat(" | Upscaler: %s", ext_up)));
	} else {
		pipeline_label->set_text(TTR("Forward+ pipeline stats unavailable (no 3D Forward+ viewport rendered yet)."));
	}
}

void EditorRenderGraphDebugger::_rebuild_pass_tree() {
	if (pass_tree == nullptr) {
		return;
	}
	pass_tree->clear();
	pass_idx_to_tree_item.clear();
	TreeItem *root = pass_tree->create_item();

	String filter = filter_edit != nullptr ? filter_edit->get_text().strip_edges().to_lower() : String();

	TreeItem *current_group_item = nullptr;
	String current_group_label;
	int current_group_level = -1;

	for (int i = 0; i < last_passes.size(); i++) {
		Dictionary pd = last_passes[i];
		String label = pd.get("label", "");
		String type = pd.get("type", "Unknown");
		int level = pd.get("level", 0);

		if (!_matches_type_filter(type)) {
			continue;
		}
		if (!filter.is_empty() && !label.to_lower().contains(filter) && !type.to_lower().contains(filter)) {
			continue;
		}

		String group_key = label.is_empty() ? String("<Unlabeled>") : label;
		if (current_group_item == nullptr || current_group_label != group_key || current_group_level != level) {
			current_group_item = pass_tree->create_item(root);
			current_group_item->set_text(0, vformat("L%d", level));
			current_group_item->set_text(1, group_key);
			current_group_item->set_text(2, itos(level));
			current_group_item->set_selectable(0, false);
			current_group_item->set_custom_color(1, _color_for_pass_type(type, group_key));
			current_group_label = group_key;
			current_group_level = level;
		}

		TreeItem *item = pass_tree->create_item(current_group_item);
		int exec_order = pd.get("execution_order", i);
		int draws = pd.get("draw_calls", 0);
		int indirect = pd.get("indirect_draw_calls", 0);
		int dispatches = pd.get("compute_dispatches", 0);
		int traces = pd.get("raytracing_dispatches", 0);
		int barriers = int(pd.get("transition_barriers", 0)) +
				int(pd.get("normalization_barriers", 0)) +
				int(pd.get("buffer_barriers", 0)) +
				int(pd.get("memory_barriers", 0)) +
				int(pd.get("as_barriers", 0));

		String ops_str;
		if (draws > 0) {
			ops_str = indirect > 0 ? vformat("%d draw (%d ind)", draws, indirect) : vformat("%d draw", draws);
		} else if (dispatches > 0) {
			ops_str = vformat("%d dispatch", dispatches);
		} else if (traces > 0) {
			ops_str = vformat("%d trace", traces);
		} else {
			ops_str = "-";
		}

		item->set_text(0, itos(exec_order));
		item->set_text(1, group_key);
		item->set_text(2, itos(level));
		item->set_text(3, type);
		item->set_text(4, ops_str);
		item->set_text(5, barriers > 0 ? itos(barriers) : "-");
		item->set_metadata(0, i);

		Color col = _color_for_pass_type(type, group_key);
		item->set_custom_color(3, col);
		pass_idx_to_tree_item[i] = item;
	}
}

void EditorRenderGraphDebugger::_pass_meta_clicked(const Variant &p_meta) {
	String url = String(p_meta);
	if (url.begins_with("cmd:")) {
		uint32_t target_cmd = uint32_t(url.substr(4).to_int());
		_select_pass_by_cmd_index(target_cmd);
	}
}

void EditorRenderGraphDebugger::_select_pass_by_cmd_index(uint32_t p_cmd_idx) {
	if (!cmd_index_to_pass_idx.has(p_cmd_idx) || pass_tree == nullptr) {
		return;
	}
	int pass_idx = cmd_index_to_pass_idx[p_cmd_idx];
	if (!pass_idx_to_tree_item.has(pass_idx)) {
		// Clear active search/type filter so the linked pass becomes visible.
		if (filter_edit != nullptr && !filter_edit->get_text().is_empty()) {
			filter_edit->set_text("");
		}
		if (type_filter != nullptr && type_filter->get_selected_id() != TYPE_FILTER_ALL) {
			type_filter->select(0);
		}
		_rebuild_pass_tree();
	}
	if (pass_idx_to_tree_item.has(pass_idx)) {
		TreeItem *item = pass_idx_to_tree_item[pass_idx];
		if (item != nullptr) {
			if (item->get_parent() != nullptr) {
				item->get_parent()->set_collapsed(false);
			}
			item->select(0);
			pass_tree->scroll_to_item(item, true);
			_pass_selected();
		}
	}
}

void EditorRenderGraphDebugger::_pass_selected() {
	if (pass_tree == nullptr || pass_details == nullptr) {
		return;
	}
	TreeItem *sel = pass_tree->get_selected();
	if (sel == nullptr) {
		return;
	}
	Variant meta = sel->get_metadata(0);
	if (meta.get_type() != Variant::INT) {
		return;
	}
	int idx = int(meta);
	if (idx < 0 || idx >= last_passes.size()) {
		return;
	}

	Dictionary pd = last_passes[idx];
	String label = pd.get("label", "<Unlabeled>");
	if (label.is_empty()) {
		label = "<Unlabeled>";
	}
	String type = pd.get("type", "Unknown");
	int cmd_idx = pd.get("command_index", 0);
	int exec_order = pd.get("execution_order", 0);
	int level = pd.get("level", 0);
	int priority = pd.get("priority", 0);

	int draws = pd.get("draw_calls", 0);
	int indirect = pd.get("indirect_draw_calls", 0);
	int dispatches = pd.get("compute_dispatches", 0);
	int traces = pd.get("raytracing_dispatches", 0);

	int trans_b = pd.get("transition_barriers", 0);
	int norm_b = pd.get("normalization_barriers", 0);
	int buf_b = pd.get("buffer_barriers", 0);
	int mem_b = pd.get("memory_barriers", 0);
	int as_b = pd.get("as_barriers", 0);

	uint32_t self_st = uint32_t(pd.get("self_stages", 0));
	uint32_t prev_st = uint32_t(pd.get("prev_stages", 0));
	uint32_t next_st = uint32_t(pd.get("next_stages", 0));
	PackedInt32Array deps = pd.get("dependents", PackedInt32Array());

	auto format_cmd_link = [&](uint32_t p_target_cmd) -> String {
		String desc = vformat("cmd #%d", p_target_cmd);
		if (cmd_index_to_pass_idx.has(p_target_cmd)) {
			Dictionary dp = last_passes[cmd_index_to_pass_idx[p_target_cmd]];
			String dlabel = dp.get("label", "");
			String dtype = dp.get("type", "");
			int dlevel = dp.get("level", 0);
			desc = vformat("cmd #%d [L%d %s] %s", p_target_cmd, dlevel, dtype, dlabel.is_empty() ? "<Unlabeled>" : dlabel);
		}
		return vformat("[url=cmd:%d]%s[/url]", p_target_cmd, desc);
	};

	String text;
	text += vformat("[b]Pass:[/b] %s\n", label);
	text += vformat("[b]Command Type:[/b] %s\n", type);
	text += vformat("[b]Execution Order:[/b] #%d   [b]Command Index:[/b] %d\n", exec_order, cmd_idx);
	text += vformat("[b]DAG Level:[/b] %d   [b]Priority:[/b] %d\n\n", level, priority);

	text += "[b]GPU Workloads[/b]\n";
	text += vformat("  Draw Calls: %d (Indirect: %d)\n", draws, indirect);
	text += vformat("  Compute Dispatches: %d\n", dispatches);
	text += vformat("  Raytracing Traces: %d\n\n", traces);

	text += "[b]Synchronization & Barriers[/b]\n";
	text += vformat("  Image Transition Barriers: %d (Normalization: %d)\n", trans_b, norm_b);
	text += vformat("  Buffer Barriers: %d   Memory Barriers: %d   AS Barriers: %d\n", buf_b, mem_b, as_b);
	text += vformat("  Prev Stages: %s\n", _format_stage_mask(prev_st));
	text += vformat("  Self Stages: %s\n", _format_stage_mask(self_st));
	text += vformat("  Next Stages: %s\n\n", _format_stage_mask(next_st));

	const Vector<uint32_t> *preds = incoming_predecessors.getptr(uint32_t(cmd_idx));
	int pred_count = preds != nullptr ? preds->size() : 0;
	text += vformat("[b]Incoming DAG Predecessors (%d)[/b] (click to jump)\n", pred_count);
	int shown_preds = MIN(pred_count, 32);
	for (int p = 0; p < shown_preds; p++) {
		text += "  <- " + format_cmd_link((*preds)[p]) + "\n";
	}
	if (pred_count > shown_preds) {
		text += vformat("  ... (%d more)\n", pred_count - shown_preds);
	}
	text += "\n";

	text += vformat("[b]Outgoing DAG Dependents (%d)[/b] (click to jump)\n", deps.size());
	int shown = MIN(deps.size(), 32);
	for (int d = 0; d < shown; d++) {
		text += "  -> " + format_cmd_link(uint32_t(deps[d])) + "\n";
	}
	if (deps.size() > shown) {
		text += vformat("  ... (%d more)\n", deps.size() - shown);
	}

	pass_details->clear();
	pass_details->parse_bbcode(text);
}

void EditorRenderGraphDebugger::_rebuild_timeline() {
	if (timeline_tree == nullptr) {
		return;
	}
	timeline_tree->clear();
	TreeItem *root = timeline_tree->create_item();

	double total_gpu = MAX(0.0001, double(last_frame_data.get("total_gpu_msec", 0.0)));
	for (int i = 0; i < last_timestamps.size(); i++) {
		Dictionary td = last_timestamps[i];
		String name = td.get("name", "");
		double cpu_ms = td.get("cpu_msec", 0.0);
		double gpu_ms = td.get("gpu_msec", 0.0);
		double pct = (gpu_ms / total_gpu) * 100.0;

		TreeItem *item = timeline_tree->create_item(root);
		item->set_text(0, name);
		item->set_text(1, vformat("%.3f ms", gpu_ms));
		item->set_text(2, vformat("%.1f%%", pct));
		item->set_text(3, vformat("%.3f ms", cpu_ms));
	}

	if (timeline_canvas != nullptr) {
		timeline_canvas->queue_redraw();
	}
}

void EditorRenderGraphDebugger::_draw_timeline_canvas() {
	if (timeline_canvas == nullptr) {
		return;
	}
	Size2 size = timeline_canvas->get_size();
	timeline_canvas->draw_rect(Rect2(Point2(), size), Color(0.11f, 0.12f, 0.14f, 1.0f));

	if (last_timestamps.is_empty() || size.x <= 4.0f) {
		return;
	}

	double total_gpu = 0.0;
	for (int i = 0; i < last_timestamps.size(); i++) {
		Dictionary td = last_timestamps[i];
		total_gpu += MAX(0.0, double(td.get("gpu_msec", 0.0)));
	}
	if (total_gpu <= 0.00001) {
		return;
	}

	float x = 2.0f;
	float usable_w = size.x - 4.0f;
	float bar_h = MAX(8.0f, size.y - 8.0f);
	for (int i = 0; i < last_timestamps.size(); i++) {
		Dictionary td = last_timestamps[i];
		double gpu_ms = MAX(0.0, double(td.get("gpu_msec", 0.0)));
		float w = float((gpu_ms / total_gpu) * usable_w);
		if (w < 1.0f) {
			continue;
		}
		float hue = Math::fmod(float(i) * 0.16180339f, 1.0f);
		Color c = Color::from_hsv(hue, 0.65f, 0.85f);
		timeline_canvas->draw_rect(Rect2(x, 4.0f, MAX(1.0f, w - 1.0f), bar_h), c);
		x += w;
	}
}

void EditorRenderGraphDebugger::apply_buffer_preview(const Dictionary &p_preview) {
	bool valid = p_preview.get("valid", false);
	if (!valid) {
		buffer_preview_rect->set_texture(Ref<Texture2D>());
		buffer_info_label->set_text(TTR("Buffer not active or unavailable on the current frame (e.g., Hi-Z / RT Shadow / NormalRoughness may be disabled)."));
		return;
	}

	PackedByteArray png = p_preview.get("png", PackedByteArray());
	Ref<Image> img;
	img.instantiate();
	if (png.is_empty() || img->load_png_from_buffer(png) != OK) {
		buffer_info_label->set_text(TTR("Failed to decode captured buffer preview."));
		return;
	}

	if (buffer_preview_texture.is_null()) {
		buffer_preview_texture = ImageTexture::create_from_image(img);
	} else {
		buffer_preview_texture->set_image(img);
	}
	buffer_preview_rect->set_texture(buffer_preview_texture);

	int sw = p_preview.get("source_width", img->get_width());
	int sh = p_preview.get("source_height", img->get_height());
	int fmt_id = p_preview.get("format", 0);
	buffer_info_label->set_text(vformat("Captured %dx%d (preview %dx%d) | RD Format #%d", sw, sh, img->get_width(), img->get_height(), fmt_id));
}

EditorRenderGraphDebugger::EditorRenderGraphDebugger() {
	set_v_size_flags(SIZE_EXPAND_FILL);
	set_h_size_flags(SIZE_EXPAND_FILL);

	// Toolbar
	HBoxContainer *toolbar = memnew(HBoxContainer);
	add_child(toolbar);

	capture_btn = memnew(Button);
	capture_btn->set_text(TTR("Capture Editor Frame"));
	capture_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorRenderGraphDebugger::_capture_pressed));
	toolbar->add_child(capture_btn);

	capture_editor_btn = memnew(Button);
	capture_editor_btn->set_text(TTR("Capture Editor"));
	capture_editor_btn->set_tooltip_text(TTR("Capture the Editor's own 3D viewport Render Graph locally."));
	capture_editor_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorRenderGraphDebugger::_capture_editor_pressed));
	toolbar->add_child(capture_editor_btn);

	auto_capture_btn = memnew(Button);
	auto_capture_btn->set_toggle_mode(true);
	auto_capture_btn->set_text(TTR("Auto-Capture"));
	auto_capture_btn->connect(SceneStringName(toggled), callable_mp(this, &EditorRenderGraphDebugger::_auto_capture_toggled));
	toolbar->add_child(auto_capture_btn);

	filter_edit = memnew(LineEdit);
	filter_edit->set_placeholder(TTR("Filter passes..."));
	filter_edit->set_h_size_flags(SIZE_EXPAND_FILL);
	filter_edit->set_clear_button_enabled(true);
	filter_edit->connect(SceneStringName(text_changed), callable_mp(this, &EditorRenderGraphDebugger::_filter_changed));
	toolbar->add_child(filter_edit);

	type_filter = memnew(OptionButton);
	type_filter->add_item(TTR("All Types"), TYPE_FILTER_ALL);
	type_filter->add_item(TTR("Draw"), TYPE_FILTER_DRAW);
	type_filter->add_item(TTR("Compute"), TYPE_FILTER_COMPUTE);
	type_filter->add_item(TTR("Raytracing"), TYPE_FILTER_RAYTRACING);
	type_filter->add_item(TTR("Copy / Clear"), TYPE_FILTER_COPY_CLEAR);
	type_filter->add_item(TTR("BLAS / TLAS"), TYPE_FILTER_AS_BUILD);
	type_filter->connect(SceneStringName(item_selected), callable_mp(this, &EditorRenderGraphDebugger::_type_filter_selected));
	toolbar->add_child(type_filter);

	buffer_select = memnew(OptionButton);
	buffer_select->add_item(TTR("Color"), 0);
	buffer_select->add_item(TTR("Depth"), 1);
	buffer_select->add_item(TTR("Normal/Roughness"), 2);
	buffer_select->add_item(TTR("Velocity"), 3);
	buffer_select->add_item(TTR("Hi-Z Pyramid"), 4);
	buffer_select->add_item(TTR("Shadow Mask"), 5);
	buffer_select->add_item(TTR("RT Shadow"), 6);
	toolbar->add_child(buffer_select);

	capture_buffer_btn = memnew(Button);
	capture_buffer_btn->set_text(TTR("Preview Buffer"));
	capture_buffer_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorRenderGraphDebugger::_capture_buffer_pressed));
	toolbar->add_child(capture_buffer_btn);

	export_btn = memnew(Button);
	export_btn->set_text(TTR("Export JSON"));
	export_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorRenderGraphDebugger::_export_pressed));
	toolbar->add_child(export_btn);

	// Summary bar
	summary_label = memnew(Label);
	summary_label->set_clip_text(true);
	summary_label->set_text(TTR("Click 'Capture Frame' to inspect RenderingDeviceGraph passes, barriers, GPU timings, and buffers."));
	add_child(summary_label);

	pipeline_label = memnew(Label);
	pipeline_label->set_clip_text(true);
	pipeline_label->add_theme_color_override(SceneStringName(font_color), Color(0.75f, 0.85f, 0.95f));
	add_child(pipeline_label);

	// Main split view
	main_split = memnew(HSplitContainer);
	main_split->set_v_size_flags(SIZE_EXPAND_FILL);
	main_split->set_h_size_flags(SIZE_EXPAND_FILL);
	add_child(main_split);

	pass_tree = memnew(Tree);
	pass_tree->set_h_size_flags(SIZE_EXPAND_FILL);
	pass_tree->set_v_size_flags(SIZE_EXPAND_FILL);
	pass_tree->set_custom_minimum_size(Size2(420, 0) * EDSCALE);
	pass_tree->set_hide_root(true);
	pass_tree->set_columns(6);
	pass_tree->set_column_titles_visible(true);
	pass_tree->set_column_title(0, "#");
	pass_tree->set_column_title(1, TTR("Pass / Label"));
	pass_tree->set_column_title(2, TTR("Lvl"));
	pass_tree->set_column_title(3, TTR("Type"));
	pass_tree->set_column_title(4, TTR("Ops"));
	pass_tree->set_column_title(5, TTR("Barriers"));
	pass_tree->set_column_expand(0, false);
	pass_tree->set_column_custom_minimum_width(0, 48 * EDSCALE);
	pass_tree->set_column_expand(1, true);
	pass_tree->set_column_expand(2, false);
	pass_tree->set_column_custom_minimum_width(2, 40 * EDSCALE);
	pass_tree->set_column_expand(3, false);
	pass_tree->set_column_custom_minimum_width(3, 100 * EDSCALE);
	pass_tree->set_column_expand(4, false);
	pass_tree->set_column_custom_minimum_width(4, 110 * EDSCALE);
	pass_tree->set_column_expand(5, false);
	pass_tree->set_column_custom_minimum_width(5, 64 * EDSCALE);
	pass_tree->connect(SceneStringName(item_selected), callable_mp(this, &EditorRenderGraphDebugger::_pass_selected));
	main_split->add_child(pass_tree);

	detail_tabs = memnew(TabContainer);
	detail_tabs->set_h_size_flags(SIZE_EXPAND_FILL);
	detail_tabs->set_v_size_flags(SIZE_EXPAND_FILL);
	main_split->add_child(detail_tabs);

	// Tab 0: Pass Details
	pass_details = memnew(RichTextLabel);
	pass_details->set_name(TTR("Pass Details"));
	pass_details->set_use_bbcode(true);
	pass_details->set_selection_enabled(true);
	pass_details->set_h_size_flags(SIZE_EXPAND_FILL);
	pass_details->set_v_size_flags(SIZE_EXPAND_FILL);
	pass_details->connect("meta_clicked", callable_mp(this, &EditorRenderGraphDebugger::_pass_meta_clicked));
	detail_tabs->add_child(pass_details);

	// Tab 1: GPU Timeline
	VBoxContainer *timeline_vb = memnew(VBoxContainer);
	timeline_vb->set_name(TTR("GPU Timeline"));
	timeline_vb->set_h_size_flags(SIZE_EXPAND_FILL);
	timeline_vb->set_v_size_flags(SIZE_EXPAND_FILL);
	detail_tabs->add_child(timeline_vb);

	timeline_canvas = memnew(Control);
	timeline_canvas->set_custom_minimum_size(Size2(0, 32) * EDSCALE);
	timeline_canvas->set_h_size_flags(SIZE_EXPAND_FILL);
	timeline_canvas->connect(SceneStringName(draw), callable_mp(this, &EditorRenderGraphDebugger::_draw_timeline_canvas));
	timeline_vb->add_child(timeline_canvas);

	timeline_tree = memnew(Tree);
	timeline_tree->set_h_size_flags(SIZE_EXPAND_FILL);
	timeline_tree->set_v_size_flags(SIZE_EXPAND_FILL);
	timeline_tree->set_hide_root(true);
	timeline_tree->set_columns(4);
	timeline_tree->set_column_titles_visible(true);
	timeline_tree->set_column_title(0, TTR("Pass / Timestamp"));
	timeline_tree->set_column_title(1, TTR("GPU Time"));
	timeline_tree->set_column_title(2, TTR("Share"));
	timeline_tree->set_column_title(3, TTR("CPU Time"));
	timeline_tree->set_column_expand(0, true);
	timeline_tree->set_column_expand(1, false);
	timeline_tree->set_column_custom_minimum_width(1, 90 * EDSCALE);
	timeline_tree->set_column_expand(2, false);
	timeline_tree->set_column_custom_minimum_width(2, 65 * EDSCALE);
	timeline_tree->set_column_expand(3, false);
	timeline_tree->set_column_custom_minimum_width(3, 90 * EDSCALE);
	timeline_vb->add_child(timeline_tree);

	// Tab 2: Buffer Preview
	VBoxContainer *buf_vb = memnew(VBoxContainer);
	buf_vb->set_name(TTR("Buffer Preview"));
	buf_vb->set_h_size_flags(SIZE_EXPAND_FILL);
	buf_vb->set_v_size_flags(SIZE_EXPAND_FILL);
	detail_tabs->add_child(buf_vb);

	buffer_info_label = memnew(Label);
	buffer_info_label->set_text(TTR("Select a buffer and click 'Preview Buffer' to capture."));
	buf_vb->add_child(buffer_info_label);

	buffer_preview_rect = memnew(TextureRect);
	buffer_preview_rect->set_h_size_flags(SIZE_EXPAND_FILL);
	buffer_preview_rect->set_v_size_flags(SIZE_EXPAND_FILL);
	buffer_preview_rect->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
	buffer_preview_rect->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
	buf_vb->add_child(buffer_preview_rect);

	// Auto-capture timer
	auto_capture_timer = memnew(Timer);
	auto_capture_timer->set_wait_time(0.5);
	auto_capture_timer->set_one_shot(false);
	auto_capture_timer->connect("timeout", callable_mp(this, &EditorRenderGraphDebugger::_auto_capture_timeout));
	add_child(auto_capture_timer);

	// JSON Export dialog
	export_dialog = memnew(EditorFileDialog);
	export_dialog->set_file_mode(EditorFileDialog::FILE_MODE_SAVE_FILE);
	export_dialog->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
	export_dialog->add_filter("*.json", TTR("JSON File"));
	export_dialog->set_current_file("render_graph_capture.json");
	export_dialog->connect("file_selected", callable_mp(this, &EditorRenderGraphDebugger::_export_file_selected));
	add_child(export_dialog);
}
