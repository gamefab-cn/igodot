/**************************************************************************/
/*  editor_render_graph_debugger.h                                        */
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

#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/option_button.h"
#include "scene/gui/rich_text_label.h"
#include "scene/gui/split_container.h"
#include "scene/gui/tab_container.h"
#include "scene/gui/texture_rect.h"
#include "scene/gui/tree.h"

class EditorFileDialog;
class ImageTexture;
class Timer;

// Built-in Render Graph & Frame Debugger dock panel.
// Captures RenderingDeviceGraph passes, DAG levels, barrier counts, GPU timestamps,
// GPU-driven culling stats, and on-demand G-Buffer / Depth / Hi-Z / Shadow previews
// from either a remote running game session or the local editor viewport.
class EditorRenderGraphDebugger : public VBoxContainer {
	GDCLASS(EditorRenderGraphDebugger, VBoxContainer);

private:
	enum TypeFilter {
		TYPE_FILTER_ALL = 0,
		TYPE_FILTER_DRAW = 1,
		TYPE_FILTER_COMPUTE = 2,
		TYPE_FILTER_RAYTRACING = 3,
		TYPE_FILTER_COPY_CLEAR = 4,
		TYPE_FILTER_AS_BUILD = 5,
	};

	bool remote_connected = false;
	bool auto_capture = false;

	Button *capture_btn = nullptr;
	Button *capture_editor_btn = nullptr;
	Button *auto_capture_btn = nullptr;
	Button *export_btn = nullptr;
	LineEdit *filter_edit = nullptr;
	OptionButton *type_filter = nullptr;
	OptionButton *buffer_select = nullptr;
	Button *capture_buffer_btn = nullptr;

	Label *summary_label = nullptr;
	Label *pipeline_label = nullptr;

	HSplitContainer *main_split = nullptr;
	Tree *pass_tree = nullptr;
	TabContainer *detail_tabs = nullptr;

	enum TimelineChartMode {
		TIMELINE_CHART_BAR = 0,
		TIMELINE_CHART_STACKED = 1,
	};

	enum VramTypeFilter {
		VRAM_FILTER_ALL = 0,
		VRAM_FILTER_TEXTURES = 1,
		VRAM_FILTER_MESHES = 2,
	};

	RichTextLabel *pass_details = nullptr;
	OptionButton *timeline_chart_mode = nullptr;
	Label *timeline_budget_label = nullptr;
	Control *timeline_canvas = nullptr;
	Tree *timeline_tree = nullptr;

	Label *buffer_info_label = nullptr;
	TextureRect *buffer_preview_rect = nullptr;
	Ref<ImageTexture> buffer_preview_texture;

	Label *vram_summary_label = nullptr;
	Control *vram_bar_canvas = nullptr;
	LineEdit *vram_filter_edit = nullptr;
	OptionButton *vram_type_filter = nullptr;
	Tree *vram_tree = nullptr;

	Timer *auto_capture_timer = nullptr;
	EditorFileDialog *export_dialog = nullptr;

	Dictionary last_frame_data;
	Array last_passes;
	Array last_timestamps;
	Dictionary last_vram;
	HashMap<uint32_t, int> cmd_index_to_pass_idx;
	HashMap<uint32_t, Vector<uint32_t>> incoming_predecessors;
	HashMap<int, TreeItem *> pass_idx_to_tree_item;

	void _capture_pressed();
	void _capture_editor_pressed();
	void _auto_capture_toggled(bool p_pressed);
	void _auto_capture_timeout();
	void _capture_buffer_pressed();
	void _export_pressed();
	void _export_file_selected(const String &p_path);

	void _filter_changed(const String &p_text);
	void _type_filter_selected(int p_index);
	void _timeline_chart_mode_selected(int p_index);
	void _vram_filter_changed(const String &p_text);
	void _vram_type_filter_selected(int p_index);
	void _pass_selected();
	void _pass_meta_clicked(const Variant &p_meta);
	void _select_pass_by_cmd_index(uint32_t p_cmd_idx);

	void _rebuild_pass_tree();
	void _rebuild_timeline();
	void _rebuild_vram_panel();
	void _rebuild_buffer_selector();
	void _update_summary_labels();
	void _draw_timeline_canvas();
	void _draw_vram_bar_canvas();

	static String _format_stage_mask(uint32_t p_mask);
	static Color _color_for_pass_type(const String &p_type, const String &p_label);
	static Color _color_for_timestamp_name(const String &p_name, int p_index);
	bool _matches_type_filter(const String &p_type) const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_remote_connected(bool p_connected);
	void apply_frame_data(const Dictionary &p_data);
	void apply_buffer_preview(const Dictionary &p_preview);
	void clear();

	EditorRenderGraphDebugger();
};
