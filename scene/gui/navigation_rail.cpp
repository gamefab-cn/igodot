/**************************************************************************/
/*  navigation_rail.cpp                                                   */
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

#include "navigation_rail.h"

#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/scene_string_names.h"
#include "scene/theme/theme_db.h"

Color NavigationRail::_color_or(const Color &p_c, const Color &p_fallback) const {
	return (p_c.a > 0.001f) ? p_c : p_fallback;
}

Ref<StyleBox> NavigationRail::_get_panel_style() const {
	if (theme_cache.panel_style.is_valid() && theme_cache.panel_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.panel_style;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.13f, 0.13f, 0.15f, 1.0f));
	sb->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.08f));
	sb->set_border_width(SIDE_RIGHT, 1);
	return sb;
}

Ref<StyleBox> NavigationRail::_get_selected_style() const {
	if (theme_cache.item_selected.is_valid() && theme_cache.item_selected != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.item_selected;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.22f, 0.24f, 0.29f, 1.0f));
	sb->set_corner_radius_all(6);
	sb->set_anti_aliased(true);
	return sb;
}

Ref<StyleBox> NavigationRail::_get_hover_style() const {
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

Rect2 NavigationRail::_get_item_rect(int p_index) const {
	const float w = MAX(0.0f, get_size().width - (float)(padding * 2));
	const float y = (float)padding + (float)p_index * (float)(item_height + item_spacing);
	return Rect2((float)padding, y, w, (float)item_height);
}

int NavigationRail::_get_item_at_point(const Point2 &p_point) const {
	for (int i = 0; i < items.size(); i++) {
		if (_get_item_rect(i).has_point(p_point)) {
			return i;
		}
	}
	return -1;
}

void NavigationRail::_select_index(int p_index, bool p_emit) {
	if (p_index < -1 || p_index >= items.size()) {
		return;
	}
	if (p_index >= 0 && items[p_index].disabled) {
		return;
	}
	if (selected_index == p_index) {
		return;
	}
	selected_index = p_index;
	queue_redraw();
	if (p_emit && selected_index >= 0) {
		emit_signal(SNAME("item_selected"), selected_index);
	}
}

int NavigationRail::add_item(const String &p_label, const Ref<Texture2D> &p_icon, const String &p_badge) {
	NavItem item;
	item.label = p_label;
	item.icon = p_icon;
	item.badge = p_badge;
	items.push_back(item);
	const int idx = items.size() - 1;
	if (selected_index == -1) {
		selected_index = idx;
	}
	update_minimum_size();
	queue_redraw();
	return idx;
}

void NavigationRail::remove_item(int p_index) {
	ERR_FAIL_INDEX(p_index, items.size());
	items.remove_at(p_index);
	if (hovered_index == p_index) {
		hovered_index = -1;
	} else if (hovered_index > p_index) {
		hovered_index--;
	}
	if (items.is_empty()) {
		selected_index = -1;
	} else if (selected_index == p_index) {
		selected_index = MIN(p_index, items.size() - 1);
	} else if (selected_index > p_index) {
		selected_index--;
	}
	update_minimum_size();
	queue_redraw();
}

void NavigationRail::clear_items() {
	items.clear();
	selected_index = -1;
	hovered_index = -1;
	update_minimum_size();
	queue_redraw();
}

int NavigationRail::get_item_count() const {
	return items.size();
}

void NavigationRail::set_item_label(int p_index, const String &p_label) {
	ERR_FAIL_INDEX(p_index, items.size());
	items.write[p_index].label = p_label;
	queue_redraw();
}

String NavigationRail::get_item_label(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, items.size(), String());
	return items[p_index].label;
}

void NavigationRail::set_item_icon(int p_index, const Ref<Texture2D> &p_icon) {
	ERR_FAIL_INDEX(p_index, items.size());
	items.write[p_index].icon = p_icon;
	queue_redraw();
}

Ref<Texture2D> NavigationRail::get_item_icon(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, items.size(), Ref<Texture2D>());
	return items[p_index].icon;
}

void NavigationRail::set_item_badge(int p_index, const String &p_badge) {
	ERR_FAIL_INDEX(p_index, items.size());
	items.write[p_index].badge = p_badge;
	queue_redraw();
}

String NavigationRail::get_item_badge(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, items.size(), String());
	return items[p_index].badge;
}

void NavigationRail::set_item_disabled(int p_index, bool p_disabled) {
	ERR_FAIL_INDEX(p_index, items.size());
	items.write[p_index].disabled = p_disabled;
	queue_redraw();
}

bool NavigationRail::is_item_disabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, items.size(), false);
	return items[p_index].disabled;
}

void NavigationRail::set_selected_index(int p_index) {
	_select_index(p_index, false);
}

int NavigationRail::get_selected_index() const {
	return selected_index;
}

void NavigationRail::set_expanded(bool p_expanded) {
	if (expanded == p_expanded) {
		return;
	}
	expanded = p_expanded;
	update_minimum_size();
	queue_redraw();
}

bool NavigationRail::is_expanded() const {
	return expanded;
}

void NavigationRail::set_collapsed_width(int p_width) {
	int clamped = MAX(36, p_width);
	if (collapsed_width == clamped) {
		return;
	}
	collapsed_width = clamped;
	update_minimum_size();
	queue_redraw();
}

int NavigationRail::get_collapsed_width() const {
	return collapsed_width;
}

void NavigationRail::set_expanded_width(int p_width) {
	int clamped = MAX(100, p_width);
	if (expanded_width == clamped) {
		return;
	}
	expanded_width = clamped;
	update_minimum_size();
	queue_redraw();
}

int NavigationRail::get_expanded_width() const {
	return expanded_width;
}

void NavigationRail::set_item_height(int p_height) {
	int clamped = MAX(24, p_height);
	if (item_height == clamped) {
		return;
	}
	item_height = clamped;
	update_minimum_size();
	queue_redraw();
}

int NavigationRail::get_item_height() const {
	return item_height;
}

void NavigationRail::set_item_spacing(int p_spacing) {
	int clamped = MAX(0, p_spacing);
	if (item_spacing == clamped) {
		return;
	}
	item_spacing = clamped;
	update_minimum_size();
	queue_redraw();
}

int NavigationRail::get_item_spacing() const {
	return item_spacing;
}

void NavigationRail::set_padding(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding == clamped) {
		return;
	}
	padding = clamped;
	update_minimum_size();
	queue_redraw();
}

int NavigationRail::get_padding() const {
	return padding;
}

Size2 NavigationRail::get_minimum_size() const {
	const float w = (float)(expanded ? expanded_width : collapsed_width);
	float h = (float)(padding * 2);
	if (!items.is_empty()) {
		h += (float)items.size() * (float)item_height + (float)(items.size() - 1) * (float)item_spacing;
	}
	return Size2(w, h);
}

void NavigationRail::gui_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		const int idx = _get_item_at_point(mm->get_position());
		if (idx != hovered_index) {
			hovered_index = idx;
			queue_redraw();
		}
		return;
	}

	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid() && mb->is_pressed() && mb->get_button_index() == MouseButton::LEFT) {
		const int idx = _get_item_at_point(mb->get_position());
		if (idx >= 0 && !items[idx].disabled) {
			grab_focus();
			_select_index(idx, true);
			accept_event();
		}
		return;
	}

	if (!items.is_empty()) {
		int dir = 0;
		if (p_event->is_action_pressed("ui_down", true, true)) {
			dir = 1;
		} else if (p_event->is_action_pressed("ui_up", true, true)) {
			dir = -1;
		}
		if (dir != 0) {
			int start = selected_index < 0 ? 0 : selected_index;
			for (int step = 1; step <= items.size(); step++) {
				int candidate = (start + dir * step + items.size()) % items.size();
				if (!items[candidate].disabled) {
					_select_index(candidate, true);
					accept_event();
					return;
				}
			}
		}
	}
}

void NavigationRail::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_MOUSE_EXIT: {
			if (hovered_index != -1) {
				hovered_index = -1;
				queue_redraw();
			}
		} break;

		case NOTIFICATION_DRAW: {
			const RID ci = get_canvas_item();
			const Size2 size = get_size();
			const bool rtl = is_layout_rtl();

			Ref<StyleBox> panel = _get_panel_style();
			if (panel.is_valid()) {
				panel->draw(ci, Rect2(Point2(), size));
			}

			Ref<StyleBox> sel_sb = _get_selected_style();
			Ref<StyleBox> hov_sb = _get_hover_style();

			const Color c_normal = _color_or(theme_cache.font_color, Color(0.75f, 0.76f, 0.80f, 1.0f));
			const Color c_hover = _color_or(theme_cache.font_hover_color, Color(0.95f, 0.95f, 0.97f, 1.0f));
			const Color c_selected = _color_or(theme_cache.font_selected_color, Color(1.0f, 1.0f, 1.0f, 1.0f));
			const Color c_disabled = _color_or(theme_cache.font_disabled_color, Color(0.50f, 0.51f, 0.54f, 0.70f));
			const Color c_indicator = _color_or(theme_cache.indicator_color, Color(0.0f, 0.471f, 0.831f, 1.0f));
			const Color c_badge_bg = _color_or(theme_cache.badge_bg_color, c_indicator);
			const Color c_badge_fg = _color_or(theme_cache.badge_font_color, Color(1.0f, 1.0f, 1.0f, 1.0f));

			const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
			const int badge_fs = MAX(10, fs - 3);

			for (int i = 0; i < items.size(); i++) {
				const NavItem &item = items[i];
				const Rect2 r = _get_item_rect(i);
				const bool is_sel = (i == selected_index);
				const bool is_hov = (i == hovered_index && !item.disabled);

				if (is_sel && sel_sb.is_valid()) {
					sel_sb->draw(ci, r);
					// Fluent-style vertical accent pill on the leading edge.
					if (cached_indicator_box.is_null()) {
						cached_indicator_box.instantiate();
						cached_indicator_box->set_corner_radius_all(3);
						cached_indicator_box->set_anti_aliased(true);
					}
					cached_indicator_box->set_bg_color(c_indicator);
					const float ind_h = Math::round(r.size.height * 0.46f);
					const float ind_y = r.position.y + Math::floor((r.size.height - ind_h) * 0.5f);
					const float ind_x = rtl ? (r.position.x + r.size.width - 3.0f) : r.position.x;
					cached_indicator_box->draw(ci, Rect2(ind_x, ind_y, 3.0f, ind_h));
				} else if (is_hov && hov_sb.is_valid()) {
					hov_sb->draw(ci, r);
				}

				Color col = c_normal;
				if (item.disabled) {
					col = c_disabled;
				} else if (is_sel) {
					col = c_selected;
				} else if (is_hov) {
					col = c_hover;
				}

				if (expanded) {
					float cursor_x = r.position.x + 12.0f;
					if (item.icon.is_valid()) {
						const Size2 isz = item.icon->get_size();
						const float iy = r.position.y + Math::floor((r.size.height - isz.height) * 0.5f);
						item.icon->draw(ci, Point2(cursor_x, iy), col);
						cursor_x += isz.width + 10.0f;
					}

					float badge_reserved = 0.0f;
					if (!item.badge.is_empty() && theme_cache.font.is_valid()) {
						const Size2 bsz = theme_cache.font->get_string_size(item.badge, HORIZONTAL_ALIGNMENT_LEFT, -1, badge_fs);
						const float bw = MAX(18.0f, bsz.width + 12.0f);
						const float bh = 18.0f;
						const float bx = r.position.x + r.size.width - bw - 8.0f;
						const float by = r.position.y + Math::floor((r.size.height - bh) * 0.5f);
						if (cached_badge_box.is_null()) {
							cached_badge_box.instantiate();
							cached_badge_box->set_corner_radius_all(999);
							cached_badge_box->set_anti_aliased(true);
						}
						cached_badge_box->set_bg_color(c_badge_bg);
						cached_badge_box->draw(ci, Rect2(bx, by, bw, bh));
						const float basc = theme_cache.font->get_ascent(badge_fs);
						const float bdes = theme_cache.font->get_descent(badge_fs);
						const float bty = by + Math::floor((bh - (basc + bdes)) * 0.5f + basc);
						theme_cache.font->draw_string(ci, Point2(bx, bty), item.badge, HORIZONTAL_ALIGNMENT_CENTER, bw, badge_fs, c_badge_fg);
						badge_reserved = bw + 14.0f;
					}

					if (!item.label.is_empty() && theme_cache.font.is_valid()) {
						const float asc = theme_cache.font->get_ascent(fs);
						const float des = theme_cache.font->get_descent(fs);
						const float ty = r.position.y + Math::floor((r.size.height - (asc + des)) * 0.5f + asc);
						const float avail_w = MAX(0.0f, r.position.x + r.size.width - cursor_x - 8.0f - badge_reserved);
						theme_cache.font->draw_string(ci, Point2(cursor_x, ty), item.label, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, col);
					}
				} else {
					// Compact icon-centered mode (falls back to first letter if no icon).
					if (item.icon.is_valid()) {
						const Size2 isz = item.icon->get_size();
						const float ix = r.position.x + Math::floor((r.size.width - isz.width) * 0.5f);
						const float iy = r.position.y + Math::floor((r.size.height - isz.height) * 0.5f);
						item.icon->draw(ci, Point2(ix, iy), col);
					} else if (!item.label.is_empty() && theme_cache.font.is_valid()) {
						const String initial = item.label.substr(0, 1).to_upper();
						const float asc = theme_cache.font->get_ascent(fs);
						const float des = theme_cache.font->get_descent(fs);
						const float ty = r.position.y + Math::floor((r.size.height - (asc + des)) * 0.5f + asc);
						theme_cache.font->draw_string(ci, Point2(r.position.x, ty), initial, HORIZONTAL_ALIGNMENT_CENTER, r.size.width, fs, col);
					}

					if (!item.badge.is_empty()) {
						if (cached_badge_box.is_null()) {
							cached_badge_box.instantiate();
							cached_badge_box->set_corner_radius_all(999);
							cached_badge_box->set_anti_aliased(true);
						}
						cached_badge_box->set_bg_color(c_badge_bg);
						cached_badge_box->draw(ci, Rect2(r.position.x + r.size.width - 12.0f, r.position.y + 5.0f, 8.0f, 8.0f));
					}
				}
			}

			if (has_focus(true) && theme_cache.focus_style.is_valid() && theme_cache.focus_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
				theme_cache.focus_style->draw(ci, Rect2(Point2(), size));
			}
		} break;
	}
}

void NavigationRail::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_item", "label", "icon", "badge"), &NavigationRail::add_item, DEFVAL(Ref<Texture2D>()), DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("remove_item", "index"), &NavigationRail::remove_item);
	ClassDB::bind_method(D_METHOD("clear_items"), &NavigationRail::clear_items);
	ClassDB::bind_method(D_METHOD("get_item_count"), &NavigationRail::get_item_count);

	ClassDB::bind_method(D_METHOD("set_item_label", "index", "label"), &NavigationRail::set_item_label);
	ClassDB::bind_method(D_METHOD("get_item_label", "index"), &NavigationRail::get_item_label);

	ClassDB::bind_method(D_METHOD("set_item_icon", "index", "icon"), &NavigationRail::set_item_icon);
	ClassDB::bind_method(D_METHOD("get_item_icon", "index"), &NavigationRail::get_item_icon);

	ClassDB::bind_method(D_METHOD("set_item_badge", "index", "badge"), &NavigationRail::set_item_badge);
	ClassDB::bind_method(D_METHOD("get_item_badge", "index"), &NavigationRail::get_item_badge);

	ClassDB::bind_method(D_METHOD("set_item_disabled", "index", "disabled"), &NavigationRail::set_item_disabled);
	ClassDB::bind_method(D_METHOD("is_item_disabled", "index"), &NavigationRail::is_item_disabled);

	ClassDB::bind_method(D_METHOD("set_selected_index", "index"), &NavigationRail::set_selected_index);
	ClassDB::bind_method(D_METHOD("get_selected_index"), &NavigationRail::get_selected_index);

	ClassDB::bind_method(D_METHOD("set_expanded", "expanded"), &NavigationRail::set_expanded);
	ClassDB::bind_method(D_METHOD("is_expanded"), &NavigationRail::is_expanded);

	ClassDB::bind_method(D_METHOD("set_collapsed_width", "width"), &NavigationRail::set_collapsed_width);
	ClassDB::bind_method(D_METHOD("get_collapsed_width"), &NavigationRail::get_collapsed_width);

	ClassDB::bind_method(D_METHOD("set_expanded_width", "width"), &NavigationRail::set_expanded_width);
	ClassDB::bind_method(D_METHOD("get_expanded_width"), &NavigationRail::get_expanded_width);

	ClassDB::bind_method(D_METHOD("set_item_height", "height"), &NavigationRail::set_item_height);
	ClassDB::bind_method(D_METHOD("get_item_height"), &NavigationRail::get_item_height);

	ClassDB::bind_method(D_METHOD("set_item_spacing", "spacing"), &NavigationRail::set_item_spacing);
	ClassDB::bind_method(D_METHOD("get_item_spacing"), &NavigationRail::get_item_spacing);

	ClassDB::bind_method(D_METHOD("set_padding", "padding"), &NavigationRail::set_padding);
	ClassDB::bind_method(D_METHOD("get_padding"), &NavigationRail::get_padding);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "expanded"), "set_expanded", "is_expanded");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "selected_index", PROPERTY_HINT_RANGE, "-1,256,1,or_greater"), "set_selected_index", "get_selected_index");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collapsed_width", PROPERTY_HINT_RANGE, "36,200,1,or_greater,suffix:px"), "set_collapsed_width", "get_collapsed_width");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "expanded_width", PROPERTY_HINT_RANGE, "100,480,1,or_greater,suffix:px"), "set_expanded_width", "get_expanded_width");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "item_height", PROPERTY_HINT_RANGE, "24,96,1,or_greater,suffix:px"), "set_item_height", "get_item_height");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "item_spacing", PROPERTY_HINT_RANGE, "0,32,1,or_greater,suffix:px"), "set_item_spacing", "get_item_spacing");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding", PROPERTY_HINT_RANGE, "0,64,1,or_greater,suffix:px"), "set_padding", "get_padding");

	ADD_SIGNAL(MethodInfo("item_selected", PropertyInfo(Variant::INT, "index")));

	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, NavigationRail, panel_style, "panel");
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, NavigationRail, item_selected);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, NavigationRail, item_hover);
	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, NavigationRail, focus_style, "focus");
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT, NavigationRail, font);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT_SIZE, NavigationRail, font_size);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, font_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, font_hover_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, font_selected_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, font_disabled_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, indicator_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, badge_bg_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, NavigationRail, badge_font_color);
}

NavigationRail::NavigationRail() {
	set_focus_mode(FOCUS_ALL);
}
