/**************************************************************************/
/*  segmented_control.cpp                                                 */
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

#include "segmented_control.h"

#include "core/object/class_db.h"
#include "scene/animation/ui_spring.h"
#include "scene/resources/style_box_flat.h"
#include "scene/scene_string_names.h"
#include "scene/theme/theme_db.h"

int SegmentedControl::_get_pad_h() const {
	return theme_cache.segment_padding_h > 0 ? theme_cache.segment_padding_h : 12;
}

int SegmentedControl::_get_pad_v() const {
	return theme_cache.segment_padding_v > 0 ? theme_cache.segment_padding_v : 6;
}

int SegmentedControl::_get_icon_sep() const {
	return theme_cache.icon_separation > 0 ? theme_cache.icon_separation : 6;
}

Color SegmentedControl::_color_or(const Color &p_c, const Color &p_fallback) const {
	return (p_c.a > 0.001f) ? p_c : p_fallback;
}

Ref<StyleBox> SegmentedControl::_get_panel_style() const {
	if (theme_cache.panel_style.is_valid() && theme_cache.panel_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.panel_style;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.14f, 0.14f, 0.16f, 1.0f));
	sb->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.10f));
	sb->set_border_width_all(1);
	sb->set_corner_radius_all(7);
	sb->set_content_margin_all(3);
	sb->set_anti_aliased(true);
	return sb;
}

Ref<StyleBox> SegmentedControl::_get_selected_style() const {
	if (theme_cache.segment_selected.is_valid() && theme_cache.segment_selected != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.segment_selected;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(0.24f, 0.25f, 0.29f, 1.0f));
	sb->set_border_color(Color(1.0f, 1.0f, 1.0f, 0.14f));
	sb->set_border_width_all(1);
	sb->set_corner_radius_all(5);
	sb->set_anti_aliased(true);
	return sb;
}

Ref<StyleBox> SegmentedControl::_get_hover_style() const {
	if (theme_cache.segment_hover.is_valid() && theme_cache.segment_hover != ThemeDB::get_singleton()->get_fallback_stylebox()) {
		return theme_cache.segment_hover;
	}
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(Color(1.0f, 1.0f, 1.0f, 0.06f));
	sb->set_corner_radius_all(5);
	sb->set_anti_aliased(true);
	return sb;
}

Size2 SegmentedControl::_compute_segment_min_size(int p_index) const {
	const Segment &seg = segments[p_index];
	const int pad_h = _get_pad_h();
	const int pad_v = _get_pad_v();
	const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;

	Size2 content;
	if (seg.icon.is_valid()) {
		content = seg.icon->get_size();
	}
	if (!seg.text.is_empty() && theme_cache.font.is_valid()) {
		Size2 ts = theme_cache.font->get_string_size(seg.text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs);
		if (seg.icon.is_valid()) {
			content.width += _get_icon_sep() + ts.width;
			content.height = MAX(content.height, ts.height);
		} else {
			content = ts;
		}
	}

	return Size2(content.width + pad_h * 2.0f, MAX(content.height + pad_v * 2.0f, 24.0f));
}

Vector<Rect2> SegmentedControl::_compute_segment_rects() const {
	Vector<Rect2> rects;
	const int count = segments.size();
	if (count == 0) {
		return rects;
	}
	rects.resize(count);

	Ref<StyleBox> panel = _get_panel_style();
	const Point2 ofs = panel.is_valid() ? panel->get_offset() : Point2();
	const Size2 inner = (get_size() - (panel.is_valid() ? panel->get_minimum_size() : Size2())).maxf(0.0f);
	const bool rtl = is_layout_rtl();

	if (equal_width) {
		const float seg_w = inner.width / (float)count;
		for (int i = 0; i < count; i++) {
			const int visual_i = rtl ? (count - 1 - i) : i;
			rects.write[i] = Rect2(ofs.x + visual_i * seg_w, ofs.y, seg_w, inner.height);
		}
	} else {
		Vector<float> widths;
		widths.resize(count);
		float total_min = 0.0f;
		for (int i = 0; i < count; i++) {
			widths.write[i] = _compute_segment_min_size(i).width;
			total_min += widths[i];
		}
		const float extra = MAX(0.0f, inner.width - total_min);
		const float per_extra = extra / (float)count;

		float cursor = ofs.x;
		for (int idx = 0; idx < count; idx++) {
			const int i = rtl ? (count - 1 - idx) : idx;
			const float w = widths[i] + per_extra;
			rects.write[i] = Rect2(cursor, ofs.y, w, inner.height);
			cursor += w;
		}
	}

	return rects;
}

int SegmentedControl::_get_segment_at_point(const Point2 &p_point) const {
	const Vector<Rect2> rects = _compute_segment_rects();
	for (int i = 0; i < rects.size(); i++) {
		if (rects[i].has_point(p_point)) {
			return i;
		}
	}
	return -1;
}

void SegmentedControl::_sync_indicator(bool p_immediate) {
	if (multi_select || selected_index < 0 || selected_index >= segments.size()) {
		indicator_initialized = false;
		set_process_internal(false);
		return;
	}
	const Vector<Rect2> rects = _compute_segment_rects();
	if (selected_index < rects.size()) {
		if (p_immediate || !animate || !indicator_initialized || !is_inside_tree()) {
			indicator_rect = rects[selected_index];
			indicator_initialized = true;
			set_process_internal(false);
		} else {
			set_process_internal(true);
		}
	}
}

void SegmentedControl::_activate_segment(int p_index) {
	if (p_index < 0 || p_index >= segments.size() || segments[p_index].disabled) {
		return;
	}
	if (multi_select) {
		segments.write[p_index].selected = !segments[p_index].selected;
		emit_signal(SNAME("segment_toggled"), p_index, segments[p_index].selected);
		queue_redraw();
	} else {
		if (selected_index == p_index) {
			return;
		}
		for (int i = 0; i < segments.size(); i++) {
			segments.write[i].selected = (i == p_index);
		}
		selected_index = p_index;
		_sync_indicator(false);
		emit_signal(SNAME("segment_selected"), selected_index);
		queue_redraw();
	}
}

int SegmentedControl::add_segment(const String &p_text, const Ref<Texture2D> &p_icon) {
	Segment seg;
	seg.text = p_text;
	seg.icon = p_icon;
	segments.push_back(seg);
	const int idx = segments.size() - 1;
	if (!multi_select && selected_index == -1) {
		selected_index = idx;
		segments.write[idx].selected = true;
		_sync_indicator(true);
	}
	update_minimum_size();
	queue_redraw();
	return idx;
}

void SegmentedControl::remove_segment(int p_index) {
	ERR_FAIL_INDEX(p_index, segments.size());
	segments.remove_at(p_index);
	if (hovered_index == p_index) {
		hovered_index = -1;
	} else if (hovered_index > p_index) {
		hovered_index--;
	}
	if (!multi_select) {
		if (segments.is_empty()) {
			selected_index = -1;
		} else if (selected_index == p_index) {
			selected_index = MIN(p_index, segments.size() - 1);
			segments.write[selected_index].selected = true;
		} else if (selected_index > p_index) {
			selected_index--;
		}
		_sync_indicator(true);
	}
	update_minimum_size();
	queue_redraw();
}

void SegmentedControl::clear_segments() {
	segments.clear();
	selected_index = -1;
	hovered_index = -1;
	indicator_initialized = false;
	set_process_internal(false);
	update_minimum_size();
	queue_redraw();
}

int SegmentedControl::get_segment_count() const {
	return segments.size();
}

void SegmentedControl::set_segment_text(int p_index, const String &p_text) {
	ERR_FAIL_INDEX(p_index, segments.size());
	if (segments[p_index].text == p_text) {
		return;
	}
	segments.write[p_index].text = p_text;
	update_minimum_size();
	queue_redraw();
}

String SegmentedControl::get_segment_text(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, segments.size(), String());
	return segments[p_index].text;
}

void SegmentedControl::set_segment_icon(int p_index, const Ref<Texture2D> &p_icon) {
	ERR_FAIL_INDEX(p_index, segments.size());
	segments.write[p_index].icon = p_icon;
	update_minimum_size();
	queue_redraw();
}

Ref<Texture2D> SegmentedControl::get_segment_icon(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, segments.size(), Ref<Texture2D>());
	return segments[p_index].icon;
}

void SegmentedControl::set_segment_disabled(int p_index, bool p_disabled) {
	ERR_FAIL_INDEX(p_index, segments.size());
	if (segments[p_index].disabled == p_disabled) {
		return;
	}
	segments.write[p_index].disabled = p_disabled;
	queue_redraw();
}

bool SegmentedControl::is_segment_disabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, segments.size(), false);
	return segments[p_index].disabled;
}

void SegmentedControl::set_selected_index(int p_index) {
	if (p_index < -1 || p_index >= segments.size()) {
		return;
	}
	selected_index = p_index;
	for (int i = 0; i < segments.size(); i++) {
		segments.write[i].selected = (i == selected_index);
	}
	_sync_indicator(false);
	queue_redraw();
}

int SegmentedControl::get_selected_index() const {
	return selected_index;
}

void SegmentedControl::set_multi_select(bool p_multi_select) {
	if (multi_select == p_multi_select) {
		return;
	}
	multi_select = p_multi_select;
	if (!multi_select && segments.size() > 0) {
		int first_selected = -1;
		for (int i = 0; i < segments.size(); i++) {
			if (segments[i].selected && first_selected == -1) {
				first_selected = i;
			} else {
				segments.write[i].selected = false;
			}
		}
		selected_index = first_selected;
		_sync_indicator(true);
	} else {
		set_process_internal(false);
	}
	queue_redraw();
}

bool SegmentedControl::is_multi_select() const {
	return multi_select;
}

void SegmentedControl::set_segment_selected(int p_index, bool p_selected) {
	ERR_FAIL_INDEX(p_index, segments.size());
	if (!multi_select) {
		if (p_selected) {
			set_selected_index(p_index);
		} else if (selected_index == p_index) {
			set_selected_index(-1);
		}
		return;
	}
	segments.write[p_index].selected = p_selected;
	queue_redraw();
}

bool SegmentedControl::is_segment_selected(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, segments.size(), false);
	return segments[p_index].selected;
}

PackedInt32Array SegmentedControl::get_selected_indices() const {
	PackedInt32Array result;
	for (int i = 0; i < segments.size(); i++) {
		if (segments[i].selected) {
			result.push_back(i);
		}
	}
	return result;
}

void SegmentedControl::set_equal_width(bool p_equal_width) {
	if (equal_width == p_equal_width) {
		return;
	}
	equal_width = p_equal_width;
	update_minimum_size();
	_sync_indicator(true);
	queue_redraw();
}

bool SegmentedControl::is_equal_width() const {
	return equal_width;
}

void SegmentedControl::set_animate(bool p_animate) {
	animate = p_animate;
	if (!animate) {
		_sync_indicator(true);
		queue_redraw();
	}
}

bool SegmentedControl::is_animate_enabled() const {
	return animate;
}

Size2 SegmentedControl::get_minimum_size() const {
	Ref<StyleBox> panel = _get_panel_style();
	const Size2 panel_ms = panel.is_valid() ? panel->get_minimum_size() : Size2();
	if (segments.is_empty()) {
		return panel_ms + Size2(48, 28);
	}

	float max_w = 0.0f;
	float total_w = 0.0f;
	float max_h = 0.0f;
	for (int i = 0; i < segments.size(); i++) {
		const Size2 s = _compute_segment_min_size(i);
		max_w = MAX(max_w, s.width);
		total_w += s.width;
		max_h = MAX(max_h, s.height);
	}

	const float content_w = equal_width ? (max_w * (float)segments.size()) : total_w;
	return panel_ms + Size2(content_w, max_h);
}

void SegmentedControl::gui_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		const int idx = _get_segment_at_point(mm->get_position());
		if (idx != hovered_index) {
			hovered_index = idx;
			queue_redraw();
		}
		return;
	}

	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid() && mb->is_pressed() && mb->get_button_index() == MouseButton::LEFT) {
		const int idx = _get_segment_at_point(mb->get_position());
		if (idx >= 0) {
			grab_focus();
			_activate_segment(idx);
			accept_event();
		}
		return;
	}

	if (!multi_select && segments.size() > 0) {
		const bool rtl = is_layout_rtl();
		int dir = 0;
		if (p_event->is_action_pressed("ui_right", true, true)) {
			dir = rtl ? -1 : 1;
		} else if (p_event->is_action_pressed("ui_left", true, true)) {
			dir = rtl ? 1 : -1;
		}
		if (dir != 0) {
			int start = selected_index < 0 ? 0 : selected_index;
			for (int step = 1; step <= segments.size(); step++) {
				int candidate = (start + dir * step + segments.size()) % segments.size();
				if (!segments[candidate].disabled) {
					_activate_segment(candidate);
					accept_event();
					return;
				}
			}
		}
	}
}

void SegmentedControl::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_RESIZED: {
			_sync_indicator(true);
		} break;

		case NOTIFICATION_MOUSE_EXIT: {
			if (hovered_index != -1) {
				hovered_index = -1;
				queue_redraw();
			}
		} break;

		case NOTIFICATION_INTERNAL_PROCESS: {
			if (multi_select || selected_index < 0 || selected_index >= segments.size()) {
				set_process_internal(false);
				return;
			}
			const Vector<Rect2> rects = _compute_segment_rects();
			if (selected_index >= rects.size()) {
				set_process_internal(false);
				return;
			}
			const Rect2 target = rects[selected_index];
			const float dt = CLAMP((float)get_process_delta_time(), 0.0f, 0.05f);
			UISpring spring(0.26f, 0.86f);
			spring.set_settle_epsilon(0.25f);
			const bool pos_done = spring.step_vector2(indicator_rect.position, indicator_pos_vel, target.position, dt);
			const bool size_done = spring.step_vector2(indicator_rect.size, indicator_size_vel, target.size, dt);
			queue_redraw();

			if (pos_done && size_done) {
				indicator_rect = target;
				indicator_pos_vel = Vector2();
				indicator_size_vel = Vector2();
				set_process_internal(false);
			}
		} break;

		case NOTIFICATION_DRAW: {
			const RID ci = get_canvas_item();
			const Size2 size = get_size();

			Ref<StyleBox> panel = _get_panel_style();
			if (panel.is_valid()) {
				panel->draw(ci, Rect2(Point2(), size));
			}

			const Vector<Rect2> rects = _compute_segment_rects();
			Ref<StyleBox> selected_sb = _get_selected_style();
			Ref<StyleBox> hover_sb = _get_hover_style();

			const Color sep_col = _color_or(theme_cache.separator_color, Color(1.0f, 1.0f, 1.0f, 0.08f));

			// Subtle separators between unselected segments.
			for (int i = 0; i + 1 < rects.size(); i++) {
				if (!segments[i].selected && !segments[i + 1].selected && hovered_index != i && hovered_index != i + 1) {
					const float x = Math::round(rects[i].position.x + rects[i].size.width);
					const float y1 = rects[i].position.y + 5.0f;
					const float y2 = rects[i].position.y + rects[i].size.height - 5.0f;
					if (y2 > y1) {
						draw_line(Point2(x, y1), Point2(x, y2), sep_col, 1.0f);
					}
				}
			}

			// Hover highlight.
			if (hovered_index >= 0 && hovered_index < rects.size() && !segments[hovered_index].disabled && !segments[hovered_index].selected && hover_sb.is_valid()) {
				hover_sb->draw(ci, rects[hovered_index]);
			}

			// Selected indicator(s).
			if (selected_sb.is_valid()) {
				if (multi_select) {
					for (int i = 0; i < rects.size(); i++) {
						if (segments[i].selected) {
							selected_sb->draw(ci, rects[i]);
						}
					}
				} else if (selected_index >= 0 && selected_index < rects.size()) {
					if (!indicator_initialized) {
						indicator_rect = rects[selected_index];
						indicator_initialized = true;
					}
					selected_sb->draw(ci, indicator_rect);
				}
			}

			// Segment content (icon + text).
			const int fs = theme_cache.font_size > 0 ? theme_cache.font_size : 14;
			const int icon_sep = _get_icon_sep();
			const Color c_normal = _color_or(theme_cache.font_color, Color(0.75f, 0.76f, 0.80f, 1.0f));
			const Color c_hover = _color_or(theme_cache.font_hover_color, Color(0.95f, 0.95f, 0.97f, 1.0f));
			const Color c_selected = _color_or(theme_cache.font_selected_color, Color(1.0f, 1.0f, 1.0f, 1.0f));
			const Color c_disabled = _color_or(theme_cache.font_disabled_color, Color(0.5f, 0.5f, 0.52f, 0.7f));

			for (int i = 0; i < rects.size(); i++) {
				const Segment &seg = segments[i];
				const Rect2 &r = rects[i];
				Color col = c_normal;
				if (seg.disabled) {
					col = c_disabled;
				} else if (seg.selected) {
					col = c_selected;
				} else if (hovered_index == i) {
					col = c_hover;
				}

				Size2 icon_sz = seg.icon.is_valid() ? seg.icon->get_size() : Size2();
				Size2 text_sz = (!seg.text.is_empty() && theme_cache.font.is_valid())
						? theme_cache.font->get_string_size(seg.text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs)
						: Size2();

				float content_w = icon_sz.width + text_sz.width + (seg.icon.is_valid() && !seg.text.is_empty() ? icon_sep : 0.0f);
				float x = r.position.x + Math::floor((r.size.width - content_w) * 0.5f);

				if (seg.icon.is_valid()) {
					float iy = r.position.y + Math::floor((r.size.height - icon_sz.height) * 0.5f);
					seg.icon->draw(ci, Point2(x, iy), col);
					x += icon_sz.width + icon_sep;
				}
				if (!seg.text.is_empty() && theme_cache.font.is_valid()) {
					const float ascent = theme_cache.font->get_ascent(fs);
					const float descent = theme_cache.font->get_descent(fs);
					const float ty = r.position.y + Math::floor((r.size.height - (ascent + descent)) * 0.5f + ascent);
					theme_cache.font->draw_string(ci, Point2(x, ty), seg.text, HORIZONTAL_ALIGNMENT_LEFT, MAX(0.0f, r.size.width - (x - r.position.x)), fs, col);
				}
			}

			if (has_focus(true) && theme_cache.focus_style.is_valid() && theme_cache.focus_style != ThemeDB::get_singleton()->get_fallback_stylebox()) {
				theme_cache.focus_style->draw(ci, Rect2(Point2(), size));
			}
		} break;
	}
}

void SegmentedControl::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_segment", "text", "icon"), &SegmentedControl::add_segment, DEFVAL(Ref<Texture2D>()));
	ClassDB::bind_method(D_METHOD("remove_segment", "index"), &SegmentedControl::remove_segment);
	ClassDB::bind_method(D_METHOD("clear_segments"), &SegmentedControl::clear_segments);
	ClassDB::bind_method(D_METHOD("get_segment_count"), &SegmentedControl::get_segment_count);

	ClassDB::bind_method(D_METHOD("set_segment_text", "index", "text"), &SegmentedControl::set_segment_text);
	ClassDB::bind_method(D_METHOD("get_segment_text", "index"), &SegmentedControl::get_segment_text);

	ClassDB::bind_method(D_METHOD("set_segment_icon", "index", "icon"), &SegmentedControl::set_segment_icon);
	ClassDB::bind_method(D_METHOD("get_segment_icon", "index"), &SegmentedControl::get_segment_icon);

	ClassDB::bind_method(D_METHOD("set_segment_disabled", "index", "disabled"), &SegmentedControl::set_segment_disabled);
	ClassDB::bind_method(D_METHOD("is_segment_disabled", "index"), &SegmentedControl::is_segment_disabled);

	ClassDB::bind_method(D_METHOD("set_selected_index", "index"), &SegmentedControl::set_selected_index);
	ClassDB::bind_method(D_METHOD("get_selected_index"), &SegmentedControl::get_selected_index);

	ClassDB::bind_method(D_METHOD("set_multi_select", "multi_select"), &SegmentedControl::set_multi_select);
	ClassDB::bind_method(D_METHOD("is_multi_select"), &SegmentedControl::is_multi_select);

	ClassDB::bind_method(D_METHOD("set_segment_selected", "index", "selected"), &SegmentedControl::set_segment_selected);
	ClassDB::bind_method(D_METHOD("is_segment_selected", "index"), &SegmentedControl::is_segment_selected);
	ClassDB::bind_method(D_METHOD("get_selected_indices"), &SegmentedControl::get_selected_indices);

	ClassDB::bind_method(D_METHOD("set_equal_width", "equal_width"), &SegmentedControl::set_equal_width);
	ClassDB::bind_method(D_METHOD("is_equal_width"), &SegmentedControl::is_equal_width);

	ClassDB::bind_method(D_METHOD("set_animate", "animate"), &SegmentedControl::set_animate);
	ClassDB::bind_method(D_METHOD("is_animate_enabled"), &SegmentedControl::is_animate_enabled);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "selected_index", PROPERTY_HINT_RANGE, "-1,256,1,or_greater"), "set_selected_index", "get_selected_index");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "multi_select"), "set_multi_select", "is_multi_select");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "equal_width"), "set_equal_width", "is_equal_width");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "animate"), "set_animate", "is_animate_enabled");

	ADD_SIGNAL(MethodInfo("segment_selected", PropertyInfo(Variant::INT, "index")));
	ADD_SIGNAL(MethodInfo("segment_toggled", PropertyInfo(Variant::INT, "index"), PropertyInfo(Variant::BOOL, "selected")));

	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, SegmentedControl, panel_style, "panel");
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SegmentedControl, segment_selected);
	BIND_THEME_ITEM(Theme::DATA_TYPE_STYLEBOX, SegmentedControl, segment_hover);
	BIND_THEME_ITEM_CUSTOM(Theme::DATA_TYPE_STYLEBOX, SegmentedControl, focus_style, "focus");
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT, SegmentedControl, font);
	BIND_THEME_ITEM(Theme::DATA_TYPE_FONT_SIZE, SegmentedControl, font_size);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SegmentedControl, font_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SegmentedControl, font_hover_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SegmentedControl, font_selected_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SegmentedControl, font_disabled_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_COLOR, SegmentedControl, separator_color);
	BIND_THEME_ITEM(Theme::DATA_TYPE_CONSTANT, SegmentedControl, segment_padding_h);
	BIND_THEME_ITEM(Theme::DATA_TYPE_CONSTANT, SegmentedControl, segment_padding_v);
	BIND_THEME_ITEM(Theme::DATA_TYPE_CONSTANT, SegmentedControl, icon_separation);
}

SegmentedControl::SegmentedControl() {
	set_focus_mode(FOCUS_ALL);
}
