/**************************************************************************/
/*  surface_panel.cpp                                                     */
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

#include "surface_panel.h"

#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/theme/theme_db.h"

Ref<StyleBox> SurfacePanel::_get_active_stylebox() const {
	Ref<StyleBox> sb;
	switch (surface_variant) {
		case SURFACE_CANVAS:
			sb = theme_cache.surface_canvas;
			break;
		case SURFACE_BASE:
			sb = theme_cache.surface_base;
			break;
		case SURFACE_ELEVATED:
			sb = theme_cache.surface_elevated;
			break;
		case SURFACE_OUTLINED:
			sb = theme_cache.surface_outlined;
			break;
		case SURFACE_TONAL:
			sb = theme_cache.surface_tonal;
			break;
	}
	if (sb.is_valid() && sb != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return sb;
	}
	// Clean fallback when used under Classic theme without ModernTheme.
	Ref<StyleBoxFlat> fallback;
	fallback.instantiate();
	fallback->set_corner_radius_all(surface_variant == SURFACE_CANVAS ? 0 : 8);
	fallback->set_anti_aliased(true);
	switch (surface_variant) {
		case SURFACE_CANVAS:
			fallback->set_bg_color(Color(0.12f, 0.12f, 0.14f, 1.0f));
			break;
		case SURFACE_BASE:
			fallback->set_bg_color(Color(0.16f, 0.16f, 0.18f, 1.0f));
			fallback->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.08f));
			fallback->set_border_width_all(1);
			break;
		case SURFACE_ELEVATED:
			fallback->set_bg_color(Color(0.20f, 0.20f, 0.23f, 1.0f));
			fallback->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.10f));
			fallback->set_border_width_all(1);
			fallback->set_shadow_size(6);
			fallback->set_shadow_color(Color(0.0f, 0.0f, 0.0f, 0.30f));
			fallback->set_shadow_offset(Point2(0, 2));
			break;
		case SURFACE_OUTLINED:
			fallback->set_bg_color(Color(0.16f, 0.16f, 0.18f, 1.0f));
			fallback->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.18f));
			fallback->set_border_width_all(1);
			break;
		case SURFACE_TONAL:
			fallback->set_bg_color(Color(0.14f, 0.24f, 0.36f, 1.0f));
			break;
	}
	return fallback;
}

Size2 SurfacePanel::_get_padding_size() const {
	return Size2(padding_left + padding_right, padding_top + padding_bottom);
}

void SurfacePanel::set_surface_variant(SurfaceVariant p_variant) {
	if (surface_variant == p_variant) {
		return;
	}
	surface_variant = p_variant;
	update_minimum_size();
	queue_sort();
	queue_redraw();
}

SurfacePanel::SurfaceVariant SurfacePanel::get_surface_variant() const {
	return surface_variant;
}

void SurfacePanel::set_clip_rounded(bool p_clip) {
	if (clip_rounded == p_clip) {
		return;
	}
	clip_rounded = p_clip;
	set_clip_children_mode(clip_rounded ? CLIP_CHILDREN_AND_DRAW : CLIP_CHILDREN_DISABLED);
}

bool SurfacePanel::is_clip_rounded() const {
	return clip_rounded;
}

void SurfacePanel::set_padding_left(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_left == clamped) {
		return;
	}
	padding_left = clamped;
	update_minimum_size();
	queue_sort();
}

int SurfacePanel::get_padding_left() const {
	return padding_left;
}

void SurfacePanel::set_padding_top(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_top == clamped) {
		return;
	}
	padding_top = clamped;
	update_minimum_size();
	queue_sort();
}

int SurfacePanel::get_padding_top() const {
	return padding_top;
}

void SurfacePanel::set_padding_right(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_right == clamped) {
		return;
	}
	padding_right = clamped;
	update_minimum_size();
	queue_sort();
}

int SurfacePanel::get_padding_right() const {
	return padding_right;
}

void SurfacePanel::set_padding_bottom(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_bottom == clamped) {
		return;
	}
	padding_bottom = clamped;
	update_minimum_size();
	queue_sort();
}

int SurfacePanel::get_padding_bottom() const {
	return padding_bottom;
}

void SurfacePanel::set_padding_all(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_left == clamped && padding_top == clamped && padding_right == clamped && padding_bottom == clamped) {
		return;
	}
	padding_left = clamped;
	padding_top = clamped;
	padding_right = clamped;
	padding_bottom = clamped;
	update_minimum_size();
	queue_sort();
}

Size2 SurfacePanel::get_minimum_size() const {
	Size2 ms;
	for (int i = 0; i < get_child_count(); i++) {
		Control *c = as_sortable_control(get_child(i), SortableVisibilityMode::VISIBLE);
		if (!c) {
			continue;
		}
		ms = ms.max(c->get_bound_minimum_size());
	}
	ms += _get_padding_size();
	Ref<StyleBox> sb = _get_active_stylebox();
	if (sb.is_valid()) {
		ms += sb->get_minimum_size();
	}
	return ms;
}

Size2 SurfacePanel::get_desired_size() const {
	Size2 ds;
	for (int i = 0; i < get_child_count(); i++) {
		Control *c = as_sortable_control(get_child(i), SortableVisibilityMode::VISIBLE);
		if (!c) {
			continue;
		}
		ds = ds.max(c->get_bound_desired_size());
	}
	ds += _get_padding_size();
	Ref<StyleBox> sb = _get_active_stylebox();
	if (sb.is_valid()) {
		ds += sb->get_minimum_size();
	}
	return ds;
}

Size2 SurfacePanel::get_inner_combined_maximum_size() const {
	Size2 ms = Container::get_inner_combined_maximum_size() - _get_padding_size();
	Ref<StyleBox> sb = _get_active_stylebox();
	if (sb.is_valid()) {
		ms -= sb->get_minimum_size();
	}
	return ms;
}

Vector<int> SurfacePanel::get_allowed_size_flags_horizontal() const {
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

Vector<int> SurfacePanel::get_allowed_size_flags_vertical() const {
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

void SurfacePanel::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_DRAW: {
			Ref<StyleBox> sb = _get_active_stylebox();
			if (sb.is_valid()) {
				sb->draw(get_canvas_item(), Rect2(Point2(), get_size()));
			}
		} break;

		case NOTIFICATION_SORT_CHILDREN: {
			Size2 size = get_size() - _get_padding_size();
			Point2 ofs(padding_left, padding_top);
			Ref<StyleBox> sb = _get_active_stylebox();
			if (sb.is_valid()) {
				size -= sb->get_minimum_size();
				ofs += sb->get_offset();
			}
			size = size.maxf(0.0f);

			for (int i = 0; i < get_child_count(); i++) {
				Control *c = as_sortable_control(get_child(i));
				if (!c) {
					continue;
				}
				fit_child_in_rect(c, Rect2(ofs, size));
			}
		} break;
	}
}

void SurfacePanel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_surface_variant", "variant"), &SurfacePanel::set_surface_variant);
	ClassDB::bind_method(D_METHOD("get_surface_variant"), &SurfacePanel::get_surface_variant);

	ClassDB::bind_method(D_METHOD("set_clip_rounded", "clip"), &SurfacePanel::set_clip_rounded);
	ClassDB::bind_method(D_METHOD("is_clip_rounded"), &SurfacePanel::is_clip_rounded);

	ClassDB::bind_method(D_METHOD("set_padding_left", "padding"), &SurfacePanel::set_padding_left);
	ClassDB::bind_method(D_METHOD("get_padding_left"), &SurfacePanel::get_padding_left);
	ClassDB::bind_method(D_METHOD("set_padding_top", "padding"), &SurfacePanel::set_padding_top);
	ClassDB::bind_method(D_METHOD("get_padding_top"), &SurfacePanel::get_padding_top);
	ClassDB::bind_method(D_METHOD("set_padding_right", "padding"), &SurfacePanel::set_padding_right);
	ClassDB::bind_method(D_METHOD("get_padding_right"), &SurfacePanel::get_padding_right);
	ClassDB::bind_method(D_METHOD("set_padding_bottom", "padding"), &SurfacePanel::set_padding_bottom);
	ClassDB::bind_method(D_METHOD("get_padding_bottom"), &SurfacePanel::get_padding_bottom);
	ClassDB::bind_method(D_METHOD("set_padding_all", "padding"), &SurfacePanel::set_padding_all);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "surface_variant", PROPERTY_HINT_ENUM, "Canvas,Base,Elevated,Outlined,Tonal"), "set_surface_variant", "get_surface_variant");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clip_rounded"), "set_clip_rounded", "is_clip_rounded");

	ADD_GROUP("Padding", "padding_");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_left", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_left", "get_padding_left");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_top", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_top", "get_padding_top");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_right", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_right", "get_padding_right");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_bottom", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_bottom", "get_padding_bottom");

	BIND_ENUM_CONSTANT(SURFACE_CANVAS);
	BIND_ENUM_CONSTANT(SURFACE_BASE);
	BIND_ENUM_CONSTANT(SURFACE_ELEVATED);
	BIND_ENUM_CONSTANT(SURFACE_OUTLINED);
	BIND_ENUM_CONSTANT(SURFACE_TONAL);

	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SurfacePanel, surface_canvas);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SurfacePanel, surface_base);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SurfacePanel, surface_elevated);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SurfacePanel, surface_outlined);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SurfacePanel, surface_tonal);
}

SurfacePanel::SurfacePanel() {
}
