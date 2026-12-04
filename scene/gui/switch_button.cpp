/**************************************************************************/
/*  switch_button.cpp                                                     */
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

#include "switch_button.h"

#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/scene_string_names.h"
#include "scene/theme/theme_db.h"

int SwitchButton::_get_track_width() const {
	return theme_cache.track_width > 0 ? theme_cache.track_width : 40;
}

int SwitchButton::_get_track_height() const {
	return theme_cache.track_height > 0 ? theme_cache.track_height : 22;
}

int SwitchButton::_get_h_separation() const {
	return theme_cache.h_separation > 0 ? theme_cache.h_separation : 8;
}

Color SwitchButton::_color_or(const Color &p_c, const Color &p_fallback) const {
	return (p_c.a > 0.001f) ? p_c : p_fallback;
}

void SwitchButton::set_text(const String &p_text) {
	if (text == p_text) {
		return;
	}
	text = p_text;
	update_minimum_size();
	queue_redraw();
}

String SwitchButton::get_text() const {
	return text;
}

void SwitchButton::set_animate(bool p_animate) {
	animate = p_animate;
	if (!animate) {
		thumb_progress = is_pressed() ? 1.0f : 0.0f;
		set_process_internal(false);
		queue_redraw();
	}
}

bool SwitchButton::is_animate_enabled() const {
	return animate;
}

void SwitchButton::set_animation_duration(float p_duration) {
	animation_duration = CLAMP(p_duration, 0.01f, 2.0f);
}

float SwitchButton::get_animation_duration() const {
	return animation_duration;
}

float SwitchButton::get_thumb_progress() const {
	return thumb_progress;
}

Size2 SwitchButton::get_minimum_size() const {
	Size2 min_size(_get_track_width(), _get_track_height());

	if (!text.is_empty() && theme_cache.font.is_valid()) {
		const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
		const Size2 text_size = theme_cache.font->get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs);
		min_size.width += _get_h_separation() + text_size.width;
		min_size.height = MAX(min_size.height, text_size.height);
	}

	return min_size;
}

void SwitchButton::toggled(bool p_pressed) {
	BaseButton::toggled(p_pressed);
	const float target = p_pressed ? 1.0f : 0.0f;
	if (!animate || !is_inside_tree()) {
		thumb_progress = target;
		set_process_internal(false);
	} else if (!Math::is_equal_approx(thumb_progress, target)) {
		set_process_internal(true);
	}
	queue_redraw();
}

void SwitchButton::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			thumb_progress = is_pressed() ? 1.0f : 0.0f;
		} break;

		case NOTIFICATION_INTERNAL_PROCESS: {
			const float target = is_pressed() ? 1.0f : 0.0f;
			const float step = (float)get_process_delta_time() / MAX(0.01f, animation_duration);
			if (thumb_progress < target) {
				thumb_progress = MIN(target, thumb_progress + step);
			} else if (thumb_progress > target) {
				thumb_progress = MAX(target, thumb_progress - step);
			}
			queue_redraw();
			if (Math::is_equal_approx(thumb_progress, target)) {
				thumb_progress = target;
				set_process_internal(false);
			}
		} break;

		case NOTIFICATION_DRAW: {
			const RID ci = get_canvas_item();
			const Size2 size = get_size();
			const float tw = (float)_get_track_width();
			const float th = (float)_get_track_height();
			const bool rtl = is_layout_rtl();
			const bool disabled = is_disabled();
			const bool hovered = is_hovered();

			const Color track_off = _color_or(theme_cache.track_off_color, Color(0.32f, 0.33f, 0.36f, 1.0f));
			const Color track_on = _color_or(theme_cache.track_on_color, Color(0.0f, 0.471f, 0.831f, 1.0f));
			const Color track_hover_off = _color_or(theme_cache.track_hover_off_color, Color(0.40f, 0.41f, 0.45f, 1.0f));
			const Color track_hover_on = _color_or(theme_cache.track_hover_on_color, track_on.lightened(0.08f));
			const Color track_disabled = _color_or(theme_cache.track_disabled_color, Color(0.24f, 0.24f, 0.26f, 0.6f));
			const Color border_col = _color_or(theme_cache.track_border_color, Color(1.0f, 1.0f, 1.0f, 0.16f));
			const Color thumb_off = _color_or(theme_cache.thumb_off_color, Color(0.95f, 0.95f, 0.97f, 1.0f));
			const Color thumb_on = _color_or(theme_cache.thumb_on_color, Color(1.0f, 1.0f, 1.0f, 1.0f));
			const Color thumb_disabled = _color_or(theme_cache.thumb_disabled_color, Color(0.6f, 0.6f, 0.62f, 0.8f));
			const Color focus_col = _color_or(theme_cache.focus_color, Color(track_on.r, track_on.g, track_on.b, 0.8f));

			// Smooth cubic ease-out curve for thumb travel.
			const float t = thumb_progress;
			const float eased = t * t * (3.0f - 2.0f * t);

			Color track_color;
			if (disabled) {
				track_color = track_disabled;
			} else {
				const Color c_off = hovered ? track_hover_off : track_off;
				const Color c_on = hovered ? track_hover_on : track_on;
				track_color = c_off.lerp(c_on, eased);
			}

			const float track_x = rtl ? (size.width - tw) : 0.0f;
			const float track_y = Math::floor((size.height - th) * 0.5f);
			const Rect2 track_rect(track_x, track_y, tw, th);
			const int radius = (int)Math::ceil(th * 0.5f);

			if (cached_track_box.is_null()) {
				cached_track_box.instantiate();
				cached_track_box->set_corner_detail(8);
				cached_track_box->set_anti_aliased(true);
			}
			cached_track_box->set_bg_color(track_color);
			cached_track_box->set_corner_radius_all(radius);
			cached_track_box->set_border_width_all(eased < 0.5f ? 1 : 0);
			cached_track_box->set_border_color(border_col);
			cached_track_box->draw(ci, track_rect);

			// Focus ring around track.
			if (has_focus(true)) {
				if (cached_focus_box.is_null()) {
					cached_focus_box.instantiate();
					cached_focus_box->set_draw_center(false);
					cached_focus_box->set_corner_detail(8);
					cached_focus_box->set_anti_aliased(true);
				}
				cached_focus_box->set_border_color(focus_col);
				cached_focus_box->set_border_width_all(2);
				cached_focus_box->set_corner_radius_all(radius + 2);
				cached_focus_box->set_expand_margin_all(2);
				cached_focus_box->draw(ci, track_rect);
			}

			// Thumb circle.
			const float pad = MAX(2.0f, Math::round(th * 0.14f));
			const float thumb_d = MAX(6.0f, th - pad * 2.0f);
			const float travel = MAX(0.0f, tw - pad * 2.0f - thumb_d);
			const float thumb_pos_t = rtl ? (1.0f - eased) : eased;
			const Rect2 thumb_rect(track_x + pad + travel * thumb_pos_t, track_y + pad, thumb_d, thumb_d);

			if (cached_thumb_box.is_null()) {
				cached_thumb_box.instantiate();
				cached_thumb_box->set_corner_detail(8);
				cached_thumb_box->set_anti_aliased(true);
			}
			cached_thumb_box->set_bg_color(disabled ? thumb_disabled : thumb_off.lerp(thumb_on, eased));
			cached_thumb_box->set_corner_radius_all((int)Math::ceil(thumb_d * 0.5f));
			cached_thumb_box->draw(ci, thumb_rect);

			// Optional label text.
			if (!text.is_empty() && theme_cache.font.is_valid()) {
				const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
				const Color fcol = disabled
						? _color_or(theme_cache.font_disabled_color, Color(0.55f, 0.55f, 0.58f, 0.7f))
						: _color_or(theme_cache.font_color, Color(0.92f, 0.92f, 0.94f, 1.0f));
				const float ascent = theme_cache.font->get_ascent(fs);
				const float descent = theme_cache.font->get_descent(fs);
				const float text_y = Math::floor((size.height - (ascent + descent)) * 0.5f + ascent);
				const float sep = (float)_get_h_separation();
				if (rtl) {
					const float avail_w = MAX(0.0f, size.width - tw - sep);
					theme_cache.font->draw_string(ci, Point2(0.0f, text_y), text, HORIZONTAL_ALIGNMENT_RIGHT, avail_w, fs, fcol);
				} else {
					const float text_x = tw + sep;
					const float avail_w = MAX(0.0f, size.width - text_x);
					theme_cache.font->draw_string(ci, Point2(text_x, text_y), text, HORIZONTAL_ALIGNMENT_LEFT, avail_w, fs, fcol);
				}
			}
		} break;
	}
}

void SwitchButton::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_text", "text"), &SwitchButton::set_text);
	ClassDB::bind_method(D_METHOD("get_text"), &SwitchButton::get_text);

	ClassDB::bind_method(D_METHOD("set_animate", "animate"), &SwitchButton::set_animate);
	ClassDB::bind_method(D_METHOD("is_animate_enabled"), &SwitchButton::is_animate_enabled);

	ClassDB::bind_method(D_METHOD("set_animation_duration", "duration"), &SwitchButton::set_animation_duration);
	ClassDB::bind_method(D_METHOD("get_animation_duration"), &SwitchButton::get_animation_duration);

	ClassDB::bind_method(D_METHOD("get_thumb_progress"), &SwitchButton::get_thumb_progress);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "text"), "set_text", "get_text");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "animate"), "set_animate", "is_animate_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "animation_duration", PROPERTY_HINT_RANGE, "0.01,1.0,0.01,suffix:s"), "set_animation_duration", "get_animation_duration");

	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, track_off_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, track_on_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, track_hover_off_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, track_hover_on_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, track_disabled_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, track_border_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, thumb_off_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, thumb_on_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, thumb_disabled_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, focus_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, font_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SwitchButton, font_disabled_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT, SwitchButton, font);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT_SIZE, SwitchButton, font_size);
	BIND_THEME_ITEM(Theme::DATA_TYPE_CONSTANT, SwitchButton, track_width);
	BIND_THEME_ITEM(Theme::DATA_TYPE_CONSTANT, SwitchButton, track_height);
	BIND_THEME_ITEM(Theme::DATA_TYPE_CONSTANT, SwitchButton, h_separation);
}

SwitchButton::SwitchButton(const String &p_text) {
	set_toggle_mode(true);
	set_text(p_text);
}
