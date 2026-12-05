/**************************************************************************/
/*  segmented_control.h                                                   */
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

#include "scene/gui/control.h"

class SegmentedControl : public Control {
	GDCLASS(SegmentedControl, Control);

	struct Segment {
		String text;
		Ref<Texture2D> icon;
		bool disabled = false;
		bool selected = false;
	};

	Vector<Segment> segments;
	int selected_index = -1;
	int hovered_index = -1;
	bool multi_select = false;
	bool equal_width = true;
	bool animate = true;
	float animation_speed = 14.0f;

	Rect2 indicator_rect;
	Vector2 indicator_pos_vel;
	Vector2 indicator_size_vel;
	bool indicator_initialized = false;

	struct ThemeCache {
		Ref<StyleBox> panel_style;
		Ref<StyleBox> segment_selected;
		Ref<StyleBox> segment_hover;
		Ref<StyleBox> focus_style;

		Ref<Font> font;
		int font_size = 0;

		Color font_color;
		Color font_hover_color;
		Color font_selected_color;
		Color font_disabled_color;
		Color separator_color;

		int segment_padding_h = 0;
		int segment_padding_v = 0;
		int icon_separation = 0;
	} theme_cache;

	int _get_pad_h() const;
	int _get_pad_v() const;
	int _get_icon_sep() const;
	Color _color_or(const Color &p_c, const Color &p_fallback) const;
	Ref<StyleBox> _get_panel_style() const;
	Ref<StyleBox> _get_selected_style() const;
	Ref<StyleBox> _get_hover_style() const;

	Size2 _compute_segment_min_size(int p_index) const;
	Vector<Rect2> _compute_segment_rects() const;
	int _get_segment_at_point(const Point2 &p_point) const;
	void _activate_segment(int p_index);
	void _sync_indicator(bool p_immediate);

protected:
	virtual void gui_input(const Ref<InputEvent> &p_event) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	int add_segment(const String &p_text, const Ref<Texture2D> &p_icon = Ref<Texture2D>());
	void remove_segment(int p_index);
	void clear_segments();
	int get_segment_count() const;

	void set_segment_text(int p_index, const String &p_text);
	String get_segment_text(int p_index) const;

	void set_segment_icon(int p_index, const Ref<Texture2D> &p_icon);
	Ref<Texture2D> get_segment_icon(int p_index) const;

	void set_segment_disabled(int p_index, bool p_disabled);
	bool is_segment_disabled(int p_index) const;

	void set_selected_index(int p_index);
	int get_selected_index() const;

	void set_multi_select(bool p_multi_select);
	bool is_multi_select() const;

	void set_segment_selected(int p_index, bool p_selected);
	bool is_segment_selected(int p_index) const;
	PackedInt32Array get_selected_indices() const;

	void set_equal_width(bool p_equal_width);
	bool is_equal_width() const;

	void set_animate(bool p_animate);
	bool is_animate_enabled() const;

	virtual Size2 get_minimum_size() const override;

	SegmentedControl();
};
