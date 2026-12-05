/**************************************************************************/
/*  command_palette.h                                                     */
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
#include "scene/gui/line_edit.h"

class CommandPalette : public Control {
	GDCLASS(CommandPalette, Control);

	struct CommandEntry {
		String id;
		String title;
		String category;
		String shortcut;
		Callable action;
	};

	struct FilteredItem {
		int command_index = -1;
		int score = 0;
	};

	LineEdit *search_input = nullptr;
	Vector<CommandEntry> commands;
	Vector<FilteredItem> filtered;

	bool palette_open = false;
	int selected_filtered = 0;
	int hovered_filtered = -1;
	int scroll_row = 0;

	float palette_width = 560.0f;
	float top_offset = 72.0f;
	int max_visible_items = 8;
	int item_height = 38;
	String placeholder_text = "Type a command...";
	Color scrim_color = Color(0.0f, 0.0f, 0.0f, 0.42f);

	struct ThemeCache {
		Ref<StyleBox> panel_style;
		Ref<StyleBox> item_selected;
		Ref<StyleBox> item_hover;

		Ref<Font> font;
		int font_size = 0;

		Color font_color;
		Color font_selected_color;
		Color category_color;
		Color shortcut_color;
		Color separator_color;
	} theme_cache;

	Color _color_or(const Color &p_c, const Color &p_fallback) const;
	Ref<StyleBox> _get_panel_style() const;
	Ref<StyleBox> _get_selected_style() const;
	Ref<StyleBox> _get_hover_style() const;

	static int _score_match(const String &p_query, const String &p_title, const String &p_category);
	void _rebuild_filter();
	void _layout_search_input();
	Rect2 _get_card_rect() const;
	Rect2 _get_list_item_rect(int p_visible_row) const;
	int _get_filtered_at_point(const Point2 &p_point) const;
	void _on_search_text_changed(const String &p_text);
	void _on_search_submitted(const String &p_text);
	void _on_search_gui_input(const Ref<InputEvent> &p_event);

protected:
	virtual void gui_input(const Ref<InputEvent> &p_event) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	void register_command(const String &p_id, const String &p_title, const String &p_category = String(), const String &p_shortcut = String(), const Callable &p_action = Callable());
	bool unregister_command(const String &p_id);
	void clear_commands();
	int get_command_count() const;
	int get_filtered_count() const;
	String get_filtered_command_id(int p_index) const;

	void open_palette();
	void close_palette();
	void toggle_palette();
	bool is_palette_open() const;

	void set_search_text(const String &p_text);
	String get_search_text() const;

	void set_placeholder_text(const String &p_text);
	String get_placeholder_text() const;

	void set_palette_width(float p_width);
	float get_palette_width() const;

	void set_top_offset(float p_offset);
	float get_top_offset() const;

	void set_max_visible_items(int p_count);
	int get_max_visible_items() const;

	void set_item_height(int p_height);
	int get_item_height() const;

	bool execute_selected();
	bool execute_command(const String &p_id);

	CommandPalette();
};
