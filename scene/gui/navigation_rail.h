/**************************************************************************/
/*  navigation_rail.h                                                     */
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

class StyleBoxFlat;

class NavigationRail : public Control {
	GDCLASS(NavigationRail, Control);

	struct NavItem {
		String label;
		Ref<Texture2D> icon;
		String badge;
		bool disabled = false;
	};

	Vector<NavItem> items;
	int selected_index = -1;
	int hovered_index = -1;

	bool expanded = false;
	int collapsed_width = 64;
	int expanded_width = 220;
	int item_height = 40;
	int item_spacing = 4;
	int padding = 8;

	mutable Ref<StyleBoxFlat> cached_badge_box;
	mutable Ref<StyleBoxFlat> cached_indicator_box;

	struct ThemeCache {
		Ref<StyleBox> panel_style;
		Ref<StyleBox> item_selected;
		Ref<StyleBox> item_hover;
		Ref<StyleBox> focus_style;

		Ref<Font> font;
		int font_size = 0;

		Color font_color;
		Color font_hover_color;
		Color font_selected_color;
		Color font_disabled_color;
		Color indicator_color;
		Color badge_bg_color;
		Color badge_font_color;
	} theme_cache;

	Color _color_or(const Color &p_c, const Color &p_fallback) const;
	Ref<StyleBox> _get_panel_style() const;
	Ref<StyleBox> _get_selected_style() const;
	Ref<StyleBox> _get_hover_style() const;
	Rect2 _get_item_rect(int p_index) const;
	int _get_item_at_point(const Point2 &p_point) const;
	void _select_index(int p_index, bool p_emit);

protected:
	virtual void gui_input(const Ref<InputEvent> &p_event) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	int add_item(const String &p_label, const Ref<Texture2D> &p_icon = Ref<Texture2D>(), const String &p_badge = String());
	void remove_item(int p_index);
	void clear_items();
	int get_item_count() const;

	void set_item_label(int p_index, const String &p_label);
	String get_item_label(int p_index) const;

	void set_item_icon(int p_index, const Ref<Texture2D> &p_icon);
	Ref<Texture2D> get_item_icon(int p_index) const;

	void set_item_badge(int p_index, const String &p_badge);
	String get_item_badge(int p_index) const;

	void set_item_disabled(int p_index, bool p_disabled);
	bool is_item_disabled(int p_index) const;

	void set_selected_index(int p_index);
	int get_selected_index() const;

	void set_expanded(bool p_expanded);
	bool is_expanded() const;

	void set_collapsed_width(int p_width);
	int get_collapsed_width() const;

	void set_expanded_width(int p_width);
	int get_expanded_width() const;

	void set_item_height(int p_height);
	int get_item_height() const;

	void set_item_spacing(int p_spacing);
	int get_item_spacing() const;

	void set_padding(int p_padding);
	int get_padding() const;

	virtual Size2 get_minimum_size() const override;

	NavigationRail();
};
