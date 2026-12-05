/**************************************************************************/
/*  command_palette.cpp                                                   */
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

#include "command_palette.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/scene_string_names.h"
#include "scene/theme/theme_db.h"

static constexpr float PALETTE_PAD = 10.0f;
static constexpr float PALETTE_SEARCH_H = 38.0f;
static constexpr float PALETTE_DIVIDER_GAP = 8.0f;

Color CommandPalette::_color_or(const Color &p_c, const Color &p_fallback) const {
	return (p_c.a > 0.001f) ? p_c : p_fallback;
}

Ref<StyleBox> CommandPalette::_get_panel_style() const {
	if (theme_cache.panel_style.is_valid() && theme_cache.panel_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.panel_style;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.18f, 0.19f, 0.22f, 0.98f));
	sb->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.14f));
	sb->set_border_width_all(1);
	sb->set_corner_radius_all(10);
	sb->set_shadow_size(18);
	sb->set_shadow_color(Color(0.0f, 0.0f, 0.0f, 0.48f));
	sb->set_shadow_offset(Point2(0, 6));
	sb->set_anti_aliased(true);
	return sb;
}

Ref<StyleBox> CommandPalette::_get_selected_style() const {
	if (theme_cache.item_selected.is_valid() && theme_cache.item_selected != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.item_selected;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.0f, 0.471f, 0.831f, 0.28f));
	sb->set_corner_radius_all(6);
	sb->set_anti_aliased(true);
	return sb;
}

Ref<StyleBox> CommandPalette::_get_hover_style() const {
	if (theme_cache.item_hover.is_valid() && theme_cache.item_hover != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.item_hover;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(1.0f, 1.0f, 1.0f, 0.06f));
	sb->set_corner_radius_all(6);
	sb->set_anti_aliased(true);
	return sb;
}

int CommandPalette::_score_match(const String &p_query, const String &p_title, const String &p_category) {
	if (p_query.is_empty()) {
		return 1;
	}
	const String q = p_query.to_lower().strip_edges();
	if (q.is_empty()) {
		return 1;
	}
	const String t = p_title.to_lower();
	const String full = p_category.is_empty() ? t : (p_category.to_lower() + " " + t);

	if (t.begins_with(q)) {
		return 1000 - (t.length() - q.length());
	}
	const int sub_pos = t.find(q);
	if (sub_pos >= 0) {
		return 600 - sub_pos * 2;
	}
	const int full_pos = full.find(q);
	if (full_pos >= 0) {
		return 400 - full_pos;
	}

	// Ordered fuzzy subsequence match.
	int qi = 0;
	int consecutive = 0;
	int bonus = 0;
	for (int i = 0; i < full.length() && qi < q.length(); i++) {
		if (full[i] == q[qi]) {
			qi++;
			consecutive++;
			bonus += consecutive * 10;
		} else {
			consecutive = 0;
		}
	}
	if (qi == q.length()) {
		return 100 + bonus - (full.length() - q.length());
	}
	return 0;
}

void CommandPalette::_rebuild_filter() {
	filtered.clear();
	const String query = search_input ? search_input->get_text() : String();
	for (int i = 0; i < commands.size(); i++) {
		const int score = _score_match(query, commands[i].title, commands[i].category);
		if (score > 0) {
			FilteredItem fi;
			fi.command_index = i;
			fi.score = score;
			filtered.push_back(fi);
		}
	}

	// Insertion sort descending by score (stable for equal scores).
	for (int i = 1; i < filtered.size(); i++) {
		FilteredItem key = filtered[i];
		int j = i - 1;
		while (j >= 0 && filtered[j].score < key.score) {
			filtered.write[j + 1] = filtered[j];
			j--;
		}
		filtered.write[j + 1] = key;
	}

	selected_filtered = filtered.is_empty() ? -1 : 0;
	hovered_filtered = -1;
	scroll_row = 0;
	_layout_search_input();
	queue_redraw();
}

Rect2 CommandPalette::_get_card_rect() const {
	const Size2 size = get_size();
	const float w = MIN(palette_width, MAX(240.0f, size.width - 32.0f));
	const int vis_rows = MIN(filtered.size(), max_visible_items);
	const float list_h = (vis_rows > 0) ? (float)(vis_rows * item_height) : (float)item_height;
	const float h = PALETTE_PAD * 2.0f + PALETTE_SEARCH_H + PALETTE_DIVIDER_GAP + list_h;
	const float x = Math::floor((size.width - w) * 0.5f);
	const float y = MIN(top_offset, MAX(12.0f, (size.height - h) * 0.25f));
	return Rect2(x, y, w, h);
}

Rect2 CommandPalette::_get_list_item_rect(int p_visible_row) const {
	const Rect2 card = _get_card_rect();
	const float list_top = card.position.y + PALETTE_PAD + PALETTE_SEARCH_H + PALETTE_DIVIDER_GAP;
	return Rect2(
			card.position.x + PALETTE_PAD,
			list_top + (float)(p_visible_row * item_height),
			MAX(0.0f, card.size.width - PALETTE_PAD * 2.0f),
			(float)item_height);
}

int CommandPalette::_get_filtered_at_point(const Point2 &p_point) const {
	const int vis_rows = MIN(filtered.size() - scroll_row, max_visible_items);
	for (int r = 0; r < vis_rows; r++) {
		if (_get_list_item_rect(r).has_point(p_point)) {
			return scroll_row + r;
		}
	}
	return -1;
}

void CommandPalette::_layout_search_input() {
	if (!search_input) {
		return;
	}
	search_input->set_visible(palette_open);
	if (!palette_open) {
		return;
	}
	const Rect2 card = _get_card_rect();
	search_input->set_position(Point2(card.position.x + PALETTE_PAD, card.position.y + PALETTE_PAD));
	search_input->set_size(Size2(MAX(0.0f, card.size.width - PALETTE_PAD * 2.0f), PALETTE_SEARCH_H));
}

void CommandPalette::_on_search_text_changed(const String &p_text) {
	_rebuild_filter();
}

void CommandPalette::_on_search_submitted(const String &p_text) {
	execute_selected();
}

void CommandPalette::_on_search_gui_input(const Ref<InputEvent> &p_event) {
	if (!palette_open || p_event.is_null()) {
		return;
	}
	if (p_event->is_action_pressed("ui_cancel", false, true)) {
		close_palette();
		accept_event();
		return;
	}
	if (p_event->is_action_pressed("ui_down", true, true)) {
		if (!filtered.is_empty()) {
			selected_filtered = (selected_filtered + 1) % filtered.size();
			if (selected_filtered >= scroll_row + max_visible_items) {
				scroll_row = selected_filtered - max_visible_items + 1;
			} else if (selected_filtered < scroll_row) {
				scroll_row = selected_filtered;
			}
			queue_redraw();
		}
		search_input->accept_event();
		return;
	}
	if (p_event->is_action_pressed("ui_up", true, true)) {
		if (!filtered.is_empty()) {
			selected_filtered = (selected_filtered - 1 + filtered.size()) % filtered.size();
			if (selected_filtered < scroll_row) {
				scroll_row = selected_filtered;
			} else if (selected_filtered >= scroll_row + max_visible_items) {
				scroll_row = selected_filtered - max_visible_items + 1;
			}
			queue_redraw();
		}
		search_input->accept_event();
	}
}

void CommandPalette::register_command(const String &p_id, const String &p_title, const String &p_category, const String &p_shortcut, const Callable &p_action) {
	ERR_FAIL_COND(p_id.is_empty());
	for (int i = 0; i < commands.size(); i++) {
		if (commands[i].id == p_id) {
			commands.write[i].title = p_title;
			commands.write[i].category = p_category;
			commands.write[i].shortcut = p_shortcut;
			commands.write[i].action = p_action;
			_rebuild_filter();
			return;
		}
	}
	CommandEntry entry;
	entry.id = p_id;
	entry.title = p_title;
	entry.category = p_category;
	entry.shortcut = p_shortcut;
	entry.action = p_action;
	commands.push_back(entry);
	_rebuild_filter();
}

bool CommandPalette::unregister_command(const String &p_id) {
	for (int i = 0; i < commands.size(); i++) {
		if (commands[i].id == p_id) {
			commands.remove_at(i);
			_rebuild_filter();
			return true;
		}
	}
	return false;
}

void CommandPalette::clear_commands() {
	commands.clear();
	_rebuild_filter();
}

int CommandPalette::get_command_count() const {
	return commands.size();
}

int CommandPalette::get_filtered_count() const {
	return filtered.size();
}

String CommandPalette::get_filtered_command_id(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, filtered.size(), String());
	return commands[filtered[p_index].command_index].id;
}

void CommandPalette::open_palette() {
	if (palette_open) {
		return;
	}
	palette_open = true;
	set_mouse_filter(MOUSE_FILTER_STOP);
	if (search_input) {
		search_input->set_text(String());
	}
	_rebuild_filter();
	_layout_search_input();
	if (search_input && is_inside_tree()) {
		search_input->grab_focus();
	}
	queue_redraw();
	emit_signal(SNAME("opened"));
}

void CommandPalette::close_palette() {
	if (!palette_open) {
		return;
	}
	palette_open = false;
	hovered_filtered = -1;
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	if (search_input) {
		search_input->set_visible(false);
		search_input->release_focus();
	}
	queue_redraw();
	emit_signal(SNAME("closed"));
}

void CommandPalette::toggle_palette() {
	if (palette_open) {
		close_palette();
	} else {
		open_palette();
	}
}

bool CommandPalette::is_palette_open() const {
	return palette_open;
}

void CommandPalette::set_search_text(const String &p_text) {
	if (search_input) {
		search_input->set_text(p_text);
	}
	_rebuild_filter();
}

String CommandPalette::get_search_text() const {
	return search_input ? search_input->get_text() : String();
}

void CommandPalette::set_placeholder_text(const String &p_text) {
	placeholder_text = p_text;
	if (search_input) {
		search_input->set_placeholder(placeholder_text);
	}
}

String CommandPalette::get_placeholder_text() const {
	return placeholder_text;
}

void CommandPalette::set_palette_width(float p_width) {
	palette_width = MAX(240.0f, p_width);
	_layout_search_input();
	queue_redraw();
}

float CommandPalette::get_palette_width() const {
	return palette_width;
}

void CommandPalette::set_top_offset(float p_offset) {
	top_offset = MAX(8.0f, p_offset);
	_layout_search_input();
	queue_redraw();
}

float CommandPalette::get_top_offset() const {
	return top_offset;
}

void CommandPalette::set_max_visible_items(int p_count) {
	max_visible_items = CLAMP(p_count, 1, 32);
	_layout_search_input();
	queue_redraw();
}

int CommandPalette::get_max_visible_items() const {
	return max_visible_items;
}

void CommandPalette::set_item_height(int p_height) {
	item_height = MAX(24, p_height);
	_layout_search_input();
	queue_redraw();
}

int CommandPalette::get_item_height() const {
	return item_height;
}

bool CommandPalette::execute_selected() {
	if (selected_filtered < 0 || selected_filtered >= filtered.size()) {
		return false;
	}
	const String id = commands[filtered[selected_filtered].command_index].id;
	return execute_command(id);
}

bool CommandPalette::execute_command(const String &p_id) {
	for (int i = 0; i < commands.size(); i++) {
		if (commands[i].id == p_id) {
			Callable action = commands[i].action;
			close_palette();
			if (action.is_valid()) {
				action.call();
			}
			emit_signal(SNAME("command_executed"), p_id);
			return true;
		}
	}
	return false;
}

void CommandPalette::gui_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());
	if (!palette_open) {
		return;
	}

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		const int idx = _get_filtered_at_point(mm->get_position());
		if (idx != hovered_filtered) {
			hovered_filtered = idx;
			queue_redraw();
		}
		return;
	}

	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid() && mb->is_pressed()) {
		if (mb->get_button_index() == MouseButton::LEFT) {
			const int idx = _get_filtered_at_point(mb->get_position());
			if (idx >= 0) {
				selected_filtered = idx;
				execute_selected();
				accept_event();
				return;
			}
			if (!_get_card_rect().has_point(mb->get_position())) {
				close_palette();
				accept_event();
				return;
			}
		} else if (mb->get_button_index() == MouseButton::WHEEL_DOWN) {
			const int max_scroll = MAX(0, filtered.size() - max_visible_items);
			scroll_row = MIN(max_scroll, scroll_row + 1);
			queue_redraw();
			accept_event();
			return;
		} else if (mb->get_button_index() == MouseButton::WHEEL_UP) {
			scroll_row = MAX(0, scroll_row - 1);
			queue_redraw();
			accept_event();
			return;
		}
	}
}

void CommandPalette::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_RESIZED: {
			_layout_search_input();
		} break;

		case NOTIFICATION_DRAW: {
			if (!palette_open) {
				return;
			}
			const RID ci = get_canvas_item();
			const Size2 size = get_size();

			// Translucent scrim.
			if (scrim_color.a > 0.001f) {
				draw_rect(Rect2(Point2(), size), scrim_color, true);
			}

			const Rect2 card = _get_card_rect();
			Ref<StyleBox> panel = _get_panel_style();
			if (panel.is_valid()) {
				panel->draw(ci, card);
			}

			// Divider below search bar.
			const Color sep_col = _color_or(theme_cache.separator_color, Color(1.0f, 1.0f, 1.0f, 0.08f));
			const float div_y = card.position.y + PALETTE_PAD + PALETTE_SEARCH_H + PALETTE_DIVIDER_GAP * 0.5f;
			draw_line(Point2(card.position.x + PALETTE_PAD, div_y), Point2(card.position.x + card.size.width - PALETTE_PAD, div_y), sep_col, 1.0f);

			const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
			const int small_fs = MAX(11, fs - 2);
			const Color c_normal = _color_or(theme_cache.font_color, Color(0.92f, 0.92f, 0.94f, 1.0f));
			const Color c_sel = _color_or(theme_cache.font_selected_color, Color(1.0f, 1.0f, 1.0f, 1.0f));
			const Color c_cat = _color_or(theme_cache.category_color, Color(0.65f, 0.67f, 0.72f, 1.0f));
			const Color c_short = _color_or(theme_cache.shortcut_color, Color(0.60f, 0.62f, 0.68f, 1.0f));

			if (filtered.is_empty()) {
				if (theme_cache.font.is_valid()) {
					const Rect2 r = _get_list_item_rect(0);
					const float asc = theme_cache.font->get_ascent(fs);
					const float des = theme_cache.font->get_descent(fs);
					const float ty = r.position.y + Math::floor((r.size.height - (asc + des)) * 0.5f + asc);
					theme_cache.font->draw_string(ci, Point2(r.position.x + 10.0f, ty), "No matching commands", HORIZONTAL_ALIGNMENT_LEFT, r.size.width - 20.0f, fs, c_cat);
				}
				return;
			}

			Ref<StyleBox> sel_sb = _get_selected_style();
			Ref<StyleBox> hov_sb = _get_hover_style();
			const int vis_rows = MIN(filtered.size() - scroll_row, max_visible_items);

			for (int r = 0; r < vis_rows; r++) {
				const int f_idx = scroll_row + r;
				const CommandEntry &cmd = commands[filtered[f_idx].command_index];
				const Rect2 ir = _get_list_item_rect(r);
				const bool is_sel = (f_idx == selected_filtered);
				const bool is_hov = (f_idx == hovered_filtered);

				if (is_sel && sel_sb.is_valid()) {
					sel_sb->draw(ci, ir);
				} else if (is_hov && hov_sb.is_valid()) {
					hov_sb->draw(ci, ir);
				}

				if (theme_cache.font.is_valid()) {
					const float asc = theme_cache.font->get_ascent(fs);
					const float des = theme_cache.font->get_descent(fs);
					const float ty = ir.position.y + Math::floor((ir.size.height - (asc + des)) * 0.5f + asc);

					float x = ir.position.x + 12.0f;
					float right_reserve = 12.0f;

					if (!cmd.shortcut.is_empty()) {
						const Size2 ssz = theme_cache.font->get_string_size(cmd.shortcut, HORIZONTAL_ALIGNMENT_LEFT, -1, small_fs);
						const float sx = ir.position.x + ir.size.width - ssz.width - 12.0f;
						theme_cache.font->draw_string(ci, Point2(sx, ty), cmd.shortcut, HORIZONTAL_ALIGNMENT_LEFT, ssz.width + 2.0f, small_fs, c_short);
						right_reserve += ssz.width + 12.0f;
					}

					if (!cmd.category.is_empty()) {
						const String cat_prefix = cmd.category + ": ";
						const Size2 csz = theme_cache.font->get_string_size(cat_prefix, HORIZONTAL_ALIGNMENT_LEFT, -1, fs);
						theme_cache.font->draw_string(ci, Point2(x, ty), cat_prefix, HORIZONTAL_ALIGNMENT_LEFT, csz.width + 2.0f, fs, c_cat);
						x += csz.width;
					}

					const float avail_w = MAX(0.0f, ir.position.x + ir.size.width - x - right_reserve);
					theme_cache.font->draw_string(ci, Point2(x, ty), cmd.title, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, is_sel ? c_sel : c_normal);
				}
			}
		} break;
	}
}

void CommandPalette::_bind_methods() {
	ClassDB::bind_method(D_METHOD("register_command", "id", "title", "category", "shortcut", "action"), &CommandPalette::register_command, DEFVAL(String()), DEFVAL(String()), DEFVAL(Callable()));
	ClassDB::bind_method(D_METHOD("unregister_command", "id"), &CommandPalette::unregister_command);
	ClassDB::bind_method(D_METHOD("clear_commands"), &CommandPalette::clear_commands);
	ClassDB::bind_method(D_METHOD("get_command_count"), &CommandPalette::get_command_count);
	ClassDB::bind_method(D_METHOD("get_filtered_count"), &CommandPalette::get_filtered_count);
	ClassDB::bind_method(D_METHOD("get_filtered_command_id", "index"), &CommandPalette::get_filtered_command_id);

	ClassDB::bind_method(D_METHOD("open_palette"), &CommandPalette::open_palette);
	ClassDB::bind_method(D_METHOD("close_palette"), &CommandPalette::close_palette);
	ClassDB::bind_method(D_METHOD("toggle_palette"), &CommandPalette::toggle_palette);
	ClassDB::bind_method(D_METHOD("is_palette_open"), &CommandPalette::is_palette_open);

	ClassDB::bind_method(D_METHOD("set_search_text", "text"), &CommandPalette::set_search_text);
	ClassDB::bind_method(D_METHOD("get_search_text"), &CommandPalette::get_search_text);

	ClassDB::bind_method(D_METHOD("set_placeholder_text", "text"), &CommandPalette::set_placeholder_text);
	ClassDB::bind_method(D_METHOD("get_placeholder_text"), &CommandPalette::get_placeholder_text);

	ClassDB::bind_method(D_METHOD("set_palette_width", "width"), &CommandPalette::set_palette_width);
	ClassDB::bind_method(D_METHOD("get_palette_width"), &CommandPalette::get_palette_width);

	ClassDB::bind_method(D_METHOD("set_top_offset", "offset"), &CommandPalette::set_top_offset);
	ClassDB::bind_method(D_METHOD("get_top_offset"), &CommandPalette::get_top_offset);

	ClassDB::bind_method(D_METHOD("set_max_visible_items", "count"), &CommandPalette::set_max_visible_items);
	ClassDB::bind_method(D_METHOD("get_max_visible_items"), &CommandPalette::get_max_visible_items);

	ClassDB::bind_method(D_METHOD("set_item_height", "height"), &CommandPalette::set_item_height);
	ClassDB::bind_method(D_METHOD("get_item_height"), &CommandPalette::get_item_height);

	ClassDB::bind_method(D_METHOD("execute_selected"), &CommandPalette::execute_selected);
	ClassDB::bind_method(D_METHOD("execute_command", "id"), &CommandPalette::execute_command);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "placeholder_text"), "set_placeholder_text", "get_placeholder_text");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "palette_width", PROPERTY_HINT_RANGE, "240,1000,1,or_greater,suffix:px"), "set_palette_width", "get_palette_width");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "top_offset", PROPERTY_HINT_RANGE, "8,400,1,or_greater,suffix:px"), "set_top_offset", "get_top_offset");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_visible_items", PROPERTY_HINT_RANGE, "1,32,1"), "set_max_visible_items", "get_max_visible_items");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "item_height", PROPERTY_HINT_RANGE, "24,72,1,or_greater,suffix:px"), "set_item_height", "get_item_height");

	ADD_SIGNAL(MethodInfo("command_executed", PropertyInfo(Variant::STRING, "id")));
	ADD_SIGNAL(MethodInfo("opened"));
	ADD_SIGNAL(MethodInfo("closed"));

	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, CommandPalette, panel_style, "panel");
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, CommandPalette, item_selected);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, CommandPalette, item_hover);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT, CommandPalette, font);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT_SIZE, CommandPalette, font_size);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, CommandPalette, font_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, CommandPalette, font_selected_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, CommandPalette, category_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, CommandPalette, shortcut_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, CommandPalette, separator_color);
}

CommandPalette::CommandPalette() {
	set_clip_contents(true);
	set_mouse_filter(MOUSE_FILTER_IGNORE);

	search_input = memnew(LineEdit);
	search_input->set_placeholder(placeholder_text);
	search_input->set_visible(false);
	search_input->set_theme_type_variation("SearchEdit");
	search_input->connect(SceneStringName(text_changed), callable_mp(this, &CommandPalette::_on_search_text_changed));
	search_input->connect(SceneStringName(text_submitted), callable_mp(this, &CommandPalette::_on_search_submitted));
	search_input->connect(SceneStringName(gui_input), callable_mp(this, &CommandPalette::_on_search_gui_input));
	add_child(search_input, false, INTERNAL_MODE_FRONT);
}
