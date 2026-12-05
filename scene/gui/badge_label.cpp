/**************************************************************************/
/*  badge_label.cpp                                                       */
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

#include "badge_label.h"

#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/theme/theme_db.h"

static constexpr float BADGE_PAD_H = 10.0f;
static constexpr float BADGE_PAD_V = 4.0f;
static constexpr float BADGE_CLOSE_SIZE = 14.0f;
static constexpr float BADGE_SEP = 6.0f;

Color BadgeLabel::_color_or(const Color &p_c, const Color &p_fallback) const {
	return (p_c.a > 0.001f) ? p_c : p_fallback;
}

void BadgeLabel::_resolve_colors(Color &r_bg, Color &r_fg, Color &r_border) const {
	r_border = Color(0, 0, 0, 0);
	switch (variant) {
		case BADGE_PRIMARY:
			r_bg = _color_or(theme_cache.primary_bg, Color(0.14f, 0.28f, 0.44f, 1.0f));
			r_fg = _color_or(theme_cache.primary_fg, Color(0.92f, 0.96f, 1.0f, 1.0f));
			break;
		case BADGE_SUCCESS:
			r_bg = _color_or(theme_cache.success_bg, Color(0.12f, 0.30f, 0.20f, 1.0f));
			r_fg = _color_or(theme_cache.success_fg, Color(0.76f, 0.96f, 0.82f, 1.0f));
			break;
		case BADGE_WARNING:
			r_bg = _color_or(theme_cache.warning_bg, Color(0.36f, 0.28f, 0.10f, 1.0f));
			r_fg = _color_or(theme_cache.warning_fg, Color(1.0f, 0.90f, 0.65f, 1.0f));
			break;
		case BADGE_DANGER:
			r_bg = _color_or(theme_cache.danger_bg, Color(0.38f, 0.14f, 0.14f, 1.0f));
			r_fg = _color_or(theme_cache.danger_fg, Color(1.0f, 0.80f, 0.80f, 1.0f));
			break;
		case BADGE_INFO:
			r_bg = _color_or(theme_cache.info_bg, Color(0.14f, 0.26f, 0.40f, 1.0f));
			r_fg = _color_or(theme_cache.info_fg, Color(0.78f, 0.90f, 1.0f, 1.0f));
			break;
		case BADGE_OUTLINED:
			r_bg = Color(0, 0, 0, 0);
			r_fg = _color_or(theme_cache.neutral_fg, Color(0.90f, 0.90f, 0.92f, 1.0f));
			r_border = _color_or(theme_cache.border_color, Color(1.0f, 1.0f, 1.0f, 0.20f));
			break;
		case BADGE_NEUTRAL:
		default:
			r_bg = _color_or(theme_cache.neutral_bg, Color(0.24f, 0.25f, 0.28f, 1.0f));
			r_fg = _color_or(theme_cache.neutral_fg, Color(0.92f, 0.92f, 0.94f, 1.0f));
			break;
	}
}

Rect2 BadgeLabel::_get_close_rect() const {
	if (!closable) {
		return Rect2();
	}
	const Size2 size = get_size();
	const float x = size.width - BADGE_PAD_H * 0.7f - BADGE_CLOSE_SIZE;
	const float y = Math::floor((size.height - BADGE_CLOSE_SIZE) * 0.5f);
	return Rect2(x, y, BADGE_CLOSE_SIZE, BADGE_CLOSE_SIZE);
}

void BadgeLabel::set_text(const String &p_text) {
	if (text == p_text) {
		return;
	}
	text = p_text;
	update_minimum_size();
	queue_redraw();
}

String BadgeLabel::get_text() const {
	return text;
}

void BadgeLabel::set_icon(const Ref<Texture2D> &p_icon) {
	if (icon == p_icon) {
		return;
	}
	icon = p_icon;
	update_minimum_size();
	queue_redraw();
}

Ref<Texture2D> BadgeLabel::get_icon() const {
	return icon;
}

void BadgeLabel::set_variant(BadgeVariant p_variant) {
	if (variant == p_variant) {
		return;
	}
	variant = p_variant;
	queue_redraw();
}

BadgeLabel::BadgeVariant BadgeLabel::get_variant() const {
	return variant;
}

void BadgeLabel::set_pill(bool p_pill) {
	if (pill == p_pill) {
		return;
	}
	pill = p_pill;
	queue_redraw();
}

bool BadgeLabel::is_pill() const {
	return pill;
}

void BadgeLabel::set_closable(bool p_closable) {
	if (closable == p_closable) {
		return;
	}
	closable = p_closable;
	close_hovered = false;
	update_minimum_size();
	queue_redraw();
}

bool BadgeLabel::is_closable() const {
	return closable;
}

Size2 BadgeLabel::get_minimum_size() const {
	const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 12;
	float w = BADGE_PAD_H * 2.0f;
	float h = 16.0f;
	bool has_prev = false;

	if (icon.is_valid()) {
		const Size2 isz = icon->get_size();
		w += isz.width;
		h = MAX(h, isz.height);
		has_prev = true;
	}
	if (!text.is_empty() && theme_cache.font.is_valid()) {
		const Size2 tsz = theme_cache.font->get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs);
		if (has_prev) {
			w += BADGE_SEP;
		}
		w += tsz.width;
		h = MAX(h, tsz.height);
		has_prev = true;
	}
	if (closable) {
		if (has_prev) {
			w += BADGE_SEP;
		}
		w += BADGE_CLOSE_SIZE;
		h = MAX(h, BADGE_CLOSE_SIZE);
	}

	return Size2(w, h + BADGE_PAD_V * 2.0f);
}

void BadgeLabel::gui_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());
	if (!closable) {
		return;
	}

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		const bool hov = _get_close_rect().has_point(mm->get_position());
		if (hov != close_hovered) {
			close_hovered = hov;
			queue_redraw();
		}
		return;
	}

	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid() && mb->is_pressed() && mb->get_button_index() == MouseButton::LEFT) {
		if (_get_close_rect().has_point(mb->get_position())) {
			emit_signal(SNAME("closed"));
			accept_event();
		}
	}
}

void BadgeLabel::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_MOUSE_EXIT: {
			if (close_hovered) {
				close_hovered = false;
				queue_redraw();
			}
		} break;

		case NOTIFICATION_DRAW: {
			const RID ci = get_canvas_item();
			const Size2 size = get_size();

			Color bg, fg, border;
			_resolve_colors(bg, fg, border);

			if (cached_box.is_null()) {
				cached_box.instantiate();
				cached_box->set_corner_detail(8);
				cached_box->set_anti_aliased(true);
			}
			cached_box->set_bg_color(bg);
			cached_box->set_draw_center(bg.a > 0.001f);
			cached_box->set_border_color(border);
			cached_box->set_border_width_all(border.a > 0.001f ? 1 : 0);
			cached_box->set_corner_radius_all(pill ? (int)Math::ceil(size.height * 0.5f) : 6);
			cached_box->draw(ci, Rect2(Point2(), size));

			const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 12;
			float x = BADGE_PAD_H;

			if (icon.is_valid()) {
				const Size2 isz = icon->get_size();
				const float iy = Math::floor((size.height - isz.height) * 0.5f);
				icon->draw(ci, Point2(x, iy), fg);
				x += isz.width + BADGE_SEP;
			}

			if (!text.is_empty() && theme_cache.font.is_valid()) {
				const float asc = theme_cache.font->get_ascent(fs);
				const float des = theme_cache.font->get_descent(fs);
				const float ty = Math::floor((size.height - (asc + des)) * 0.5f + asc);
				const float right_reserve = closable ? (BADGE_CLOSE_SIZE + BADGE_SEP + BADGE_PAD_H * 0.7f) : BADGE_PAD_H;
				const float avail_w = MAX(0.0f, size.width - x - right_reserve);
				theme_cache.font->draw_string(ci, Point2(x, ty), text, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, fg);
			}

			if (closable) {
				const Rect2 cr = _get_close_rect();
				const Color xcol = close_hovered ? fg : Color(fg.r, fg.g, fg.b, fg.a * 0.72f);
				const float pad = 3.5f;
				draw_line(Point2(cr.position.x + pad, cr.position.y + pad), Point2(cr.position.x + cr.size.width - pad, cr.position.y + cr.size.height - pad), xcol, 1.5f, true);
				draw_line(Point2(cr.position.x + cr.size.width - pad, cr.position.y + pad), Point2(cr.position.x + pad, cr.position.y + cr.size.height - pad), xcol, 1.5f, true);
			}
		} break;
	}
}

void BadgeLabel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_text", "text"), &BadgeLabel::set_text);
	ClassDB::bind_method(D_METHOD("get_text"), &BadgeLabel::get_text);

	ClassDB::bind_method(D_METHOD("set_icon", "icon"), &BadgeLabel::set_icon);
	ClassDB::bind_method(D_METHOD("get_icon"), &BadgeLabel::get_icon);

	ClassDB::bind_method(D_METHOD("set_variant", "variant"), &BadgeLabel::set_variant);
	ClassDB::bind_method(D_METHOD("get_variant"), &BadgeLabel::get_variant);

	ClassDB::bind_method(D_METHOD("set_pill", "pill"), &BadgeLabel::set_pill);
	ClassDB::bind_method(D_METHOD("is_pill"), &BadgeLabel::is_pill);

	ClassDB::bind_method(D_METHOD("set_closable", "closable"), &BadgeLabel::set_closable);
	ClassDB::bind_method(D_METHOD("is_closable"), &BadgeLabel::is_closable);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "text"), "set_text", "get_text");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "icon", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_icon", "get_icon");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "variant", PROPERTY_HINT_ENUM, "Neutral,Primary,Success,Warning,Danger,Info,Outlined"), "set_variant", "get_variant");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "pill"), "set_pill", "is_pill");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "closable"), "set_closable", "is_closable");

	ADD_SIGNAL(MethodInfo("closed"));

	BIND_ENUM_CONSTANT(BADGE_NEUTRAL);
	BIND_ENUM_CONSTANT(BADGE_PRIMARY);
	BIND_ENUM_CONSTANT(BADGE_SUCCESS);
	BIND_ENUM_CONSTANT(BADGE_WARNING);
	BIND_ENUM_CONSTANT(BADGE_DANGER);
	BIND_ENUM_CONSTANT(BADGE_INFO);
	BIND_ENUM_CONSTANT(BADGE_OUTLINED);

	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT, BadgeLabel, font);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT_SIZE, BadgeLabel, font_size);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, neutral_bg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, neutral_fg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, primary_bg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, primary_fg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, success_bg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, success_fg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, warning_bg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, warning_fg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, danger_bg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, danger_fg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, info_bg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, info_fg);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, BadgeLabel, border_color);
}

BadgeLabel::BadgeLabel(const String &p_text) {
	set_text(p_text);
}
