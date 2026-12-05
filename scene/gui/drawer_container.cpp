/**************************************************************************/
/*  drawer_container.cpp                                                  */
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

#include "drawer_container.h"

#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/theme/theme_db.h"

Ref<StyleBox> DrawerContainer::_get_panel_style() const {
	if (theme_cache.panel_style.is_valid() && theme_cache.panel_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.panel_style;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.18f, 0.19f, 0.21f, 1.0f));
	sb->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.12f));
	sb->set_border_width_all(1);
	sb->set_shadow_size(14);
	sb->set_shadow_color(Color(0.0f, 0.0f, 0.0f, 0.40f));
	sb->set_anti_aliased(true);
	return sb;
}

float DrawerContainer::_get_eased_progress() const {
	const float t = CLAMP(open_progress, 0.0f, 1.0f);
	const float inv = 1.0f - t;
	return 1.0f - inv * inv * inv; // Cubic ease-out
}

Rect2 DrawerContainer::_compute_drawer_rect() const {
	const Size2 size = get_size();
	const float p = _get_eased_progress();
	switch (side) {
		case DRAWER_LEFT: {
			const float w = MIN(drawer_size, size.width);
			return Rect2(-w * (1.0f - p), 0.0f, w, size.height);
		}
		case DRAWER_RIGHT: {
			const float w = MIN(drawer_size, size.width);
			return Rect2(size.width - w * p, 0.0f, w, size.height);
		}
		case DRAWER_TOP: {
			const float h = MIN(drawer_size, size.height);
			return Rect2(0.0f, -h * (1.0f - p), size.width, h);
		}
		case DRAWER_BOTTOM:
		default: {
			const float h = MIN(drawer_size, size.height);
			return Rect2(0.0f, size.height - h * p, size.width, h);
		}
	}
}

void DrawerContainer::_update_mouse_filter() {
	set_mouse_filter(open_progress > 0.001f ? MOUSE_FILTER_STOP : MOUSE_FILTER_IGNORE);
}

void DrawerContainer::set_side(DrawerSide p_side) {
	if (side == p_side) {
		return;
	}
	side = p_side;
	queue_sort();
	queue_redraw();
}

DrawerContainer::DrawerSide DrawerContainer::get_side() const {
	return side;
}

void DrawerContainer::set_open(bool p_open) {
	if (open == p_open) {
		return;
	}
	open = p_open;
	const float target = open ? 1.0f : 0.0f;
	if (!animate || !is_inside_tree()) {
		open_progress = target;
		set_process_internal(false);
	} else {
		set_process_internal(true);
	}
	_update_mouse_filter();
	set_process_unhandled_key_input(open && close_on_escape);
	queue_sort();
	queue_redraw();

	emit_signal(SNAME("toggled"), open);
	if (open) {
		emit_signal(SNAME("opened"));
	} else {
		emit_signal(SNAME("closed"));
	}
}

bool DrawerContainer::is_open() const {
	return open;
}

void DrawerContainer::open_drawer() {
	set_open(true);
}

void DrawerContainer::close_drawer() {
	set_open(false);
}

void DrawerContainer::toggle_drawer() {
	set_open(!open);
}

void DrawerContainer::set_drawer_size(float p_size) {
	float clamped = MAX(48.0f, p_size);
	if (Math::is_equal_approx(drawer_size, clamped)) {
		return;
	}
	drawer_size = clamped;
	queue_sort();
	queue_redraw();
}

float DrawerContainer::get_drawer_size() const {
	return drawer_size;
}

void DrawerContainer::set_padding(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding == clamped) {
		return;
	}
	padding = clamped;
	queue_sort();
}

int DrawerContainer::get_padding() const {
	return padding;
}

void DrawerContainer::set_scrim_color(const Color &p_color) {
	scrim_color = p_color;
	queue_redraw();
}

Color DrawerContainer::get_scrim_color() const {
	return scrim_color;
}

void DrawerContainer::set_close_on_scrim_click(bool p_close) {
	close_on_scrim_click = p_close;
}

bool DrawerContainer::is_close_on_scrim_click() const {
	return close_on_scrim_click;
}

void DrawerContainer::set_close_on_escape(bool p_close) {
	close_on_escape = p_close;
	set_process_unhandled_key_input(open && close_on_escape);
}

bool DrawerContainer::is_close_on_escape() const {
	return close_on_escape;
}

void DrawerContainer::set_animate(bool p_animate) {
	animate = p_animate;
	if (!animate) {
		open_progress = open ? 1.0f : 0.0f;
		set_process_internal(false);
		_update_mouse_filter();
		queue_sort();
		queue_redraw();
	}
}

bool DrawerContainer::is_animate_enabled() const {
	return animate;
}

void DrawerContainer::set_animation_duration(float p_duration) {
	animation_duration = CLAMP(p_duration, 0.01f, 2.0f);
}

float DrawerContainer::get_animation_duration() const {
	return animation_duration;
}

float DrawerContainer::get_open_progress() const {
	return open_progress;
}

Rect2 DrawerContainer::get_drawer_rect() const {
	return _compute_drawer_rect();
}

void DrawerContainer::gui_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());
	if (!open || !close_on_scrim_click) {
		return;
	}

	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid() && mb->is_pressed() && mb->get_button_index() == MouseButton::LEFT) {
		if (!_compute_drawer_rect().has_point(mb->get_position())) {
			close_drawer();
			accept_event();
		}
	}
}

void DrawerContainer::unhandled_key_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());
	if (open && close_on_escape && p_event->is_action_pressed("ui_cancel", false, true)) {
		close_drawer();
		accept_event();
	}
}

void DrawerContainer::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			open_progress = open ? 1.0f : 0.0f;
			_update_mouse_filter();
			set_process_unhandled_key_input(open && close_on_escape);
			queue_sort();
		} break;

		case NOTIFICATION_INTERNAL_PROCESS: {
			const float target = open ? 1.0f : 0.0f;
			const float step = (float)get_process_delta_time() / MAX(0.01f, animation_duration);
			if (open_progress < target) {
				open_progress = MIN(target, open_progress + step);
			} else if (open_progress > target) {
				open_progress = MAX(target, open_progress - step);
			}
			_update_mouse_filter();
			queue_sort();
			queue_redraw();
			if (Math::is_equal_approx(open_progress, target)) {
				open_progress = target;
				set_process_internal(false);
			}
		} break;

		case NOTIFICATION_SORT_CHILDREN: {
			const Rect2 dr = _compute_drawer_rect();
			const Rect2 inner(
					dr.position.x + (float)padding,
					dr.position.y + (float)padding,
					MAX(0.0f, dr.size.width - (float)(padding * 2)),
					MAX(0.0f, dr.size.height - (float)(padding * 2)));
			const bool visible_now = open_progress > 0.001f;

			for (int i = 0; i < get_child_count(); i++) {
				Control *c = Object::cast_to<Control>(get_child(i));
				if (!c || c->is_set_as_top_level()) {
					continue;
				}
				c->set_visible(visible_now);
				if (visible_now) {
					fit_child_in_rect(c, inner);
				}
			}
		} break;

		case NOTIFICATION_DRAW: {
			if (open_progress <= 0.001f) {
				return;
			}
			const RID ci = get_canvas_item();
			const float p = _get_eased_progress();

			// Translucent scrim backdrop.
			Color scrim = scrim_color;
			scrim.a *= p;
			if (scrim.a > 0.001f) {
				draw_rect(Rect2(Point2(), get_size()), scrim, true);
			}

			// Sliding drawer surface panel.
			Ref<StyleBox> sb = _get_panel_style();
			if (sb.is_valid()) {
				sb->draw(ci, _compute_drawer_rect());
			}
		} break;
	}
}

void DrawerContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_side", "side"), &DrawerContainer::set_side);
	ClassDB::bind_method(D_METHOD("get_side"), &DrawerContainer::get_side);

	ClassDB::bind_method(D_METHOD("set_open", "open"), &DrawerContainer::set_open);
	ClassDB::bind_method(D_METHOD("is_open"), &DrawerContainer::is_open);

	ClassDB::bind_method(D_METHOD("open_drawer"), &DrawerContainer::open_drawer);
	ClassDB::bind_method(D_METHOD("close_drawer"), &DrawerContainer::close_drawer);
	ClassDB::bind_method(D_METHOD("toggle_drawer"), &DrawerContainer::toggle_drawer);

	ClassDB::bind_method(D_METHOD("set_drawer_size", "size"), &DrawerContainer::set_drawer_size);
	ClassDB::bind_method(D_METHOD("get_drawer_size"), &DrawerContainer::get_drawer_size);

	ClassDB::bind_method(D_METHOD("set_padding", "padding"), &DrawerContainer::set_padding);
	ClassDB::bind_method(D_METHOD("get_padding"), &DrawerContainer::get_padding);

	ClassDB::bind_method(D_METHOD("set_scrim_color", "color"), &DrawerContainer::set_scrim_color);
	ClassDB::bind_method(D_METHOD("get_scrim_color"), &DrawerContainer::get_scrim_color);

	ClassDB::bind_method(D_METHOD("set_close_on_scrim_click", "close"), &DrawerContainer::set_close_on_scrim_click);
	ClassDB::bind_method(D_METHOD("is_close_on_scrim_click"), &DrawerContainer::is_close_on_scrim_click);

	ClassDB::bind_method(D_METHOD("set_close_on_escape", "close"), &DrawerContainer::set_close_on_escape);
	ClassDB::bind_method(D_METHOD("is_close_on_escape"), &DrawerContainer::is_close_on_escape);

	ClassDB::bind_method(D_METHOD("set_animate", "animate"), &DrawerContainer::set_animate);
	ClassDB::bind_method(D_METHOD("is_animate_enabled"), &DrawerContainer::is_animate_enabled);

	ClassDB::bind_method(D_METHOD("set_animation_duration", "duration"), &DrawerContainer::set_animation_duration);
	ClassDB::bind_method(D_METHOD("get_animation_duration"), &DrawerContainer::get_animation_duration);

	ClassDB::bind_method(D_METHOD("get_open_progress"), &DrawerContainer::get_open_progress);
	ClassDB::bind_method(D_METHOD("get_drawer_rect"), &DrawerContainer::get_drawer_rect);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "side", PROPERTY_HINT_ENUM, "Left,Right,Top,Bottom"), "set_side", "get_side");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "open"), "set_open", "is_open");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "drawer_size", PROPERTY_HINT_RANGE, "48,1200,1,or_greater,suffix:px"), "set_drawer_size", "get_drawer_size");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding", PROPERTY_HINT_RANGE, "0,128,1,or_greater,suffix:px"), "set_padding", "get_padding");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "scrim_color"), "set_scrim_color", "get_scrim_color");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "close_on_scrim_click"), "set_close_on_scrim_click", "is_close_on_scrim_click");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "close_on_escape"), "set_close_on_escape", "is_close_on_escape");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "animate"), "set_animate", "is_animate_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "animation_duration", PROPERTY_HINT_RANGE, "0.01,1.0,0.01,suffix:s"), "set_animation_duration", "get_animation_duration");

	ADD_SIGNAL(MethodInfo("opened"));
	ADD_SIGNAL(MethodInfo("closed"));
	ADD_SIGNAL(MethodInfo("toggled", PropertyInfo(Variant::BOOL, "open")));

	BIND_ENUM_CONSTANT(DRAWER_LEFT);
	BIND_ENUM_CONSTANT(DRAWER_RIGHT);
	BIND_ENUM_CONSTANT(DRAWER_TOP);
	BIND_ENUM_CONSTANT(DRAWER_BOTTOM);

	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, DrawerContainer, panel_style, "panel");
}

DrawerContainer::DrawerContainer() {
	set_clip_contents(true);
	set_mouse_filter(MOUSE_FILTER_IGNORE);
}
