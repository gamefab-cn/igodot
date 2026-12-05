/**************************************************************************/
/*  toast_overlay.cpp                                                     */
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

#include "toast_overlay.h"

#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/theme/theme_db.h"

static constexpr float TOAST_FADE_DURATION = 0.18f;

Color ToastOverlay::_color_or(const Color &p_c, const Color &p_fallback) const {
	return (p_c.a > 0.001f) ? p_c : p_fallback;
}

Color ToastOverlay::_get_level_color(ToastLevel p_level) const {
	switch (p_level) {
		case TOAST_SUCCESS:
			return _color_or(theme_cache.success_color, Color(0.24f, 0.78f, 0.45f, 1.0f));
		case TOAST_WARNING:
			return _color_or(theme_cache.warning_color, Color(0.95f, 0.72f, 0.22f, 1.0f));
		case TOAST_DANGER:
			return _color_or(theme_cache.danger_color, Color(0.90f, 0.30f, 0.30f, 1.0f));
		case TOAST_INFO:
		default:
			return _color_or(theme_cache.info_color, Color(0.18f, 0.58f, 0.94f, 1.0f));
	}
}

Ref<StyleBox> ToastOverlay::_get_panel_style() const {
	if (theme_cache.panel_style.is_valid() && theme_cache.panel_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.panel_style;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.20f, 0.21f, 0.24f, 0.98f));
	sb->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.12f));
	sb->set_border_width_all(1);
	sb->set_corner_radius_all(8);
	sb->set_shadow_size(12);
	sb->set_shadow_color(Color(0.0f, 0.0f, 0.0f, 0.35f));
	sb->set_shadow_offset(Point2(0, 4));
	sb->set_anti_aliased(true);
	return sb;
}

float ToastOverlay::_measure_toast_height(const ToastItem &p_item) const {
	const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
	const float line_h = theme_cache.font.is_valid() ? theme_cache.font->get_height(fs) : 20.0f;
	const float pad_v = 12.0f;
	if (!p_item.title.is_empty() && !p_item.message.is_empty()) {
		return pad_v * 2.0f + line_h * 2.0f + 4.0f;
	}
	return MAX(44.0f, pad_v * 2.0f + line_h);
}

int ToastOverlay::show_toast(const String &p_message, ToastLevel p_level, float p_duration, const String &p_title) {
	ToastItem item;
	item.id = next_toast_id++;
	item.title = p_title;
	item.message = p_message;
	item.level = p_level;
	item.duration = MAX(0.0f, p_duration);
	item.elapsed = 0.0f;
	item.alpha = is_inside_tree() ? 0.0f : 1.0f;
	item.dismissing = false;

	toasts.push_back(item);
	while (toasts.size() > max_visible) {
		const int removed_id = toasts[0].id;
		toasts.remove_at(0);
		emit_signal(SNAME("toast_dismissed"), removed_id);
	}

	set_process_internal(!toasts.is_empty());
	queue_redraw();
	return item.id;
}

void ToastOverlay::dismiss_toast(int p_id) {
	for (int i = 0; i < toasts.size(); i++) {
		if (toasts[i].id == p_id) {
			if (!is_inside_tree()) {
				toasts.remove_at(i);
				emit_signal(SNAME("toast_dismissed"), p_id);
				set_process_internal(!toasts.is_empty());
			} else {
				toasts.write[i].dismissing = true;
				set_process_internal(true);
			}
			queue_redraw();
			return;
		}
	}
}

void ToastOverlay::clear_toasts() {
	if (toasts.is_empty()) {
		return;
	}
	Vector<int> ids;
	for (const ToastItem &t : toasts) {
		ids.push_back(t.id);
	}
	toasts.clear();
	set_process_internal(false);
	queue_redraw();
	for (int id : ids) {
		emit_signal(SNAME("toast_dismissed"), id);
	}
}

int ToastOverlay::get_active_toast_count() const {
	return toasts.size();
}

void ToastOverlay::set_toast_position(ToastPosition p_position) {
	if (toast_position == p_position) {
		return;
	}
	toast_position = p_position;
	queue_redraw();
}

ToastOverlay::ToastPosition ToastOverlay::get_toast_position() const {
	return toast_position;
}

void ToastOverlay::set_max_visible(int p_max) {
	max_visible = CLAMP(p_max, 1, 20);
	while (toasts.size() > max_visible) {
		const int removed_id = toasts[0].id;
		toasts.remove_at(0);
		emit_signal(SNAME("toast_dismissed"), removed_id);
	}
	queue_redraw();
}

int ToastOverlay::get_max_visible() const {
	return max_visible;
}

void ToastOverlay::set_toast_width(float p_width) {
	toast_width = MAX(160.0f, p_width);
	queue_redraw();
}

float ToastOverlay::get_toast_width() const {
	return toast_width;
}

void ToastOverlay::set_toast_spacing(int p_spacing) {
	toast_spacing = MAX(0, p_spacing);
	queue_redraw();
}

int ToastOverlay::get_toast_spacing() const {
	return toast_spacing;
}

void ToastOverlay::set_edge_margin(int p_margin) {
	edge_margin = MAX(0, p_margin);
	queue_redraw();
}

int ToastOverlay::get_edge_margin() const {
	return edge_margin;
}

void ToastOverlay::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_INTERNAL_PROCESS: {
			const float dt = (float)get_process_delta_time();
			bool changed = false;
			for (int i = toasts.size() - 1; i >= 0; i--) {
				ToastItem &item = toasts.write[i];
				item.elapsed += dt;
				if (!item.dismissing && item.duration > 0.0f && item.elapsed >= item.duration) {
					item.dismissing = true;
				}
				if (item.dismissing) {
					item.alpha = MAX(0.0f, item.alpha - dt / TOAST_FADE_DURATION);
					changed = true;
					if (item.alpha <= 0.001f) {
						const int removed_id = item.id;
						toasts.remove_at(i);
						emit_signal(SNAME("toast_dismissed"), removed_id);
					}
				} else if (item.alpha < 1.0f) {
					item.alpha = MIN(1.0f, item.alpha + dt / TOAST_FADE_DURATION);
					changed = true;
				}
			}
			if (toasts.is_empty()) {
				set_process_internal(false);
			}
			if (changed) {
				queue_redraw();
			}
		} break;

		case NOTIFICATION_DRAW: {
			if (toasts.is_empty()) {
				return;
			}
			const RID ci = get_canvas_item();
			const Size2 size = get_size();
			const float card_w = MIN(toast_width, MAX(120.0f, size.width - (float)(edge_margin * 2)));
			const bool is_bottom = (toast_position == POSITION_BOTTOM_RIGHT || toast_position == POSITION_BOTTOM_CENTER);
			const bool is_center = (toast_position == POSITION_TOP_CENTER || toast_position == POSITION_BOTTOM_CENTER);

			const float base_x = is_center
					? Math::floor((size.width - card_w) * 0.5f)
					: (size.width - card_w - (float)edge_margin);

			Ref<StyleBox> panel = _get_panel_style();
			const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
			const Color c_title = _color_or(theme_cache.title_color, Color(0.96f, 0.96f, 0.98f, 1.0f));
			const Color c_msg = _color_or(theme_cache.message_color, Color(0.76f, 0.78f, 0.82f, 1.0f));

			float cursor_y = is_bottom ? (size.height - (float)edge_margin) : (float)edge_margin;

			for (int i = 0; i < toasts.size(); i++) {
				const ToastItem &item = toasts[i];
				const float h = _measure_toast_height(item);
				const float slide_ofs = (1.0f - item.alpha) * (is_bottom ? 10.0f : -10.0f);
				const float y = is_bottom ? (cursor_y - h + slide_ofs) : (cursor_y + slide_ofs);
				const Rect2 card_rect(base_x, y, card_w, h);

				if (panel.is_valid()) {
					panel->draw(ci, card_rect);
				}

				// Colored leading accent bar.
				Color accent = _get_level_color(item.level);
				accent.a *= item.alpha;
				if (cached_accent_box.is_null()) {
					cached_accent_box.instantiate();
					cached_accent_box->set_corner_radius_all(3);
					cached_accent_box->set_anti_aliased(true);
				}
				cached_accent_box->set_bg_color(accent);
				cached_accent_box->draw(ci, Rect2(card_rect.position.x + 6.0f, card_rect.position.y + 8.0f, 4.0f, MAX(8.0f, h - 16.0f)));

				// Title & message text.
				if (theme_cache.font.is_valid()) {
					const float text_x = card_rect.position.x + 18.0f;
					const float avail_w = MAX(0.0f, card_w - 28.0f);
					const float asc = theme_cache.font->get_ascent(fs);
					const float line_h = theme_cache.font->get_height(fs);

					Color tc = c_title;
					tc.a *= item.alpha;
					Color mc = c_msg;
					mc.a *= item.alpha;

					if (!item.title.is_empty() && !item.message.is_empty()) {
						theme_cache.font->draw_string(ci, Point2(text_x, y + 12.0f + asc), item.title, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, tc);
						theme_cache.font->draw_string(ci, Point2(text_x, y + 16.0f + line_h + asc), item.message, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, mc);
					} else {
						const String &single = !item.title.is_empty() ? item.title : item.message;
						const float des = theme_cache.font->get_descent(fs);
						const float ty = y + Math::floor((h - (asc + des)) * 0.5f + asc);
						theme_cache.font->draw_string(ci, Point2(text_x, ty), single, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, tc);
					}
				}

				cursor_y = is_bottom ? (cursor_y - h - (float)toast_spacing) : (cursor_y + h + (float)toast_spacing);
			}
		} break;
	}
}

void ToastOverlay::_bind_methods() {
	ClassDB::bind_method(D_METHOD("show_toast", "message", "level", "duration", "title"), &ToastOverlay::show_toast, DEFVAL(TOAST_INFO), DEFVAL(3.0f), DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("dismiss_toast", "id"), &ToastOverlay::dismiss_toast);
	ClassDB::bind_method(D_METHOD("clear_toasts"), &ToastOverlay::clear_toasts);
	ClassDB::bind_method(D_METHOD("get_active_toast_count"), &ToastOverlay::get_active_toast_count);

	ClassDB::bind_method(D_METHOD("set_toast_position", "position"), &ToastOverlay::set_toast_position);
	ClassDB::bind_method(D_METHOD("get_toast_position"), &ToastOverlay::get_toast_position);

	ClassDB::bind_method(D_METHOD("set_max_visible", "max"), &ToastOverlay::set_max_visible);
	ClassDB::bind_method(D_METHOD("get_max_visible"), &ToastOverlay::get_max_visible);

	ClassDB::bind_method(D_METHOD("set_toast_width", "width"), &ToastOverlay::set_toast_width);
	ClassDB::bind_method(D_METHOD("get_toast_width"), &ToastOverlay::get_toast_width);

	ClassDB::bind_method(D_METHOD("set_toast_spacing", "spacing"), &ToastOverlay::set_toast_spacing);
	ClassDB::bind_method(D_METHOD("get_toast_spacing"), &ToastOverlay::get_toast_spacing);

	ClassDB::bind_method(D_METHOD("set_edge_margin", "margin"), &ToastOverlay::set_edge_margin);
	ClassDB::bind_method(D_METHOD("get_edge_margin"), &ToastOverlay::get_edge_margin);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "toast_position", PROPERTY_HINT_ENUM, "Top Right,Top Center,Bottom Right,Bottom Center"), "set_toast_position", "get_toast_position");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_visible", PROPERTY_HINT_RANGE, "1,20,1"), "set_max_visible", "get_max_visible");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "toast_width", PROPERTY_HINT_RANGE, "160,800,1,or_greater,suffix:px"), "set_toast_width", "get_toast_width");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "toast_spacing", PROPERTY_HINT_RANGE, "0,64,1,or_greater,suffix:px"), "set_toast_spacing", "get_toast_spacing");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "edge_margin", PROPERTY_HINT_RANGE, "0,128,1,or_greater,suffix:px"), "set_edge_margin", "get_edge_margin");

	ADD_SIGNAL(MethodInfo("toast_dismissed", PropertyInfo(Variant::INT, "id")));

	BIND_ENUM_CONSTANT(TOAST_INFO);
	BIND_ENUM_CONSTANT(TOAST_SUCCESS);
	BIND_ENUM_CONSTANT(TOAST_WARNING);
	BIND_ENUM_CONSTANT(TOAST_DANGER);

	BIND_ENUM_CONSTANT(POSITION_TOP_RIGHT);
	BIND_ENUM_CONSTANT(POSITION_TOP_CENTER);
	BIND_ENUM_CONSTANT(POSITION_BOTTOM_RIGHT);
	BIND_ENUM_CONSTANT(POSITION_BOTTOM_CENTER);

	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, ToastOverlay, panel_style, "panel");
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT, ToastOverlay, font);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT_SIZE, ToastOverlay, font_size);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, ToastOverlay, title_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, ToastOverlay, message_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, ToastOverlay, info_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, ToastOverlay, success_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, ToastOverlay, warning_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, ToastOverlay, danger_color);
}

ToastOverlay::ToastOverlay() {
	set_mouse_filter(MOUSE_FILTER_IGNORE);
}
