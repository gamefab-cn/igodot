/**************************************************************************/
/*  flex_container.cpp                                                    */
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

#include "flex_container.h"

#include "core/object/class_db.h"
#include "core/templates/local_vector.h"

void FlexContainer::set_direction(Direction p_direction) {
	if (direction == p_direction) {
		return;
	}
	direction = p_direction;
	cached_wrapped_cross_size = 0.0f;
	update_minimum_size();
	queue_sort();
}

FlexContainer::Direction FlexContainer::get_direction() const {
	return direction;
}

void FlexContainer::set_main_axis_alignment(MainAxisAlignment p_alignment) {
	if (main_axis_alignment == p_alignment) {
		return;
	}
	main_axis_alignment = p_alignment;
	queue_sort();
}

FlexContainer::MainAxisAlignment FlexContainer::get_main_axis_alignment() const {
	return main_axis_alignment;
}

void FlexContainer::set_cross_axis_alignment(CrossAxisAlignment p_alignment) {
	if (cross_axis_alignment == p_alignment) {
		return;
	}
	cross_axis_alignment = p_alignment;
	queue_sort();
}

FlexContainer::CrossAxisAlignment FlexContainer::get_cross_axis_alignment() const {
	return cross_axis_alignment;
}

void FlexContainer::set_main_gap(int p_gap) {
	int clamped = MAX(0, p_gap);
	if (main_gap == clamped) {
		return;
	}
	main_gap = clamped;
	update_minimum_size();
	queue_sort();
}

int FlexContainer::get_main_gap() const {
	return main_gap;
}

void FlexContainer::set_cross_gap(int p_gap) {
	int clamped = MAX(0, p_gap);
	if (cross_gap == clamped) {
		return;
	}
	cross_gap = clamped;
	update_minimum_size();
	queue_sort();
}

int FlexContainer::get_cross_gap() const {
	return cross_gap;
}

void FlexContainer::set_wrap(bool p_wrap) {
	if (wrap == p_wrap) {
		return;
	}
	wrap = p_wrap;
	cached_wrapped_cross_size = 0.0f;
	update_minimum_size();
	queue_sort();
}

bool FlexContainer::is_wrap_enabled() const {
	return wrap;
}

Size2 FlexContainer::get_minimum_size() const {
	const bool is_row = (direction == DIRECTION_ROW);
	float main_total = 0.0f;
	float max_main_item = 0.0f;
	float cross_max = 0.0f;
	int visible_count = 0;

	for (int i = 0; i < get_child_count(); i++) {
		Control *c = as_sortable_control(get_child(i), SortableVisibilityMode::VISIBLE);
		if (!c) {
			continue;
		}
		const Size2 ms = c->get_combined_minimum_size();
		const float item_main = is_row ? ms.width : ms.height;
		const float item_cross = is_row ? ms.height : ms.width;

		if (visible_count > 0) {
			main_total += main_gap;
		}
		main_total += item_main;
		max_main_item = MAX(max_main_item, item_main);
		cross_max = MAX(cross_max, item_cross);
		visible_count++;
	}

	const float final_main = wrap ? max_main_item : main_total;
	const float final_cross = wrap ? MAX(cross_max, cached_wrapped_cross_size) : cross_max;
	return is_row ? Size2(final_main, final_cross) : Size2(final_cross, final_main);
}

Vector<int> FlexContainer::get_allowed_size_flags_horizontal() const {
	Vector<int> flags;
	flags.append(SIZE_FILL);
	if (direction == DIRECTION_ROW) {
		flags.append(SIZE_EXPAND);
	}
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

Vector<int> FlexContainer::get_allowed_size_flags_vertical() const {
	Vector<int> flags;
	flags.append(SIZE_FILL);
	if (direction == DIRECTION_COLUMN) {
		flags.append(SIZE_EXPAND);
	}
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

void FlexContainer::_resort() {
	const bool is_row = (direction == DIRECTION_ROW);
	const bool rtl = is_row && is_layout_rtl();
	const Size2 size = get_size();
	const float avail_main = is_row ? size.width : size.height;
	const float avail_cross = is_row ? size.height : size.width;

	struct FlexItem {
		Control *control = nullptr;
		float min_main = 0.0f;
		float min_cross = 0.0f;
		bool expand = false;
		float ratio = 0.0f;
	};

	LocalVector<FlexItem> items;
	for (int i = 0; i < get_child_count(); i++) {
		Control *c = as_sortable_control(get_child(i));
		if (!c) {
			continue;
		}
		const Size2 ms = c->get_combined_minimum_size();
		FlexItem item;
		item.control = c;
		item.min_main = is_row ? ms.width : ms.height;
		item.min_cross = is_row ? ms.height : ms.width;
		const BitField<SizeFlags> main_flags = is_row ? c->get_h_size_flags() : c->get_v_size_flags();
		item.expand = main_flags.has_flag(SIZE_EXPAND);
		item.ratio = item.expand ? MAX(0.0001f, c->get_stretch_ratio()) : 0.0f;
		items.push_back(item);
	}

	if (items.is_empty()) {
		if (wrap && !Math::is_zero_approx(cached_wrapped_cross_size)) {
			cached_wrapped_cross_size = 0.0f;
			update_minimum_size();
		}
		return;
	}

	struct FlexLine {
		uint32_t start = 0;
		uint32_t count = 0;
		float base_main = 0.0f;
		float max_cross = 0.0f;
		float total_ratio = 0.0f;
	};

	LocalVector<FlexLine> lines;
	FlexLine current;
	current.start = 0;

	for (uint32_t i = 0; i < items.size(); i++) {
		const FlexItem &it = items[i];
		const float added = (current.count > 0 ? main_gap : 0.0f) + it.min_main;

		if (wrap && current.count > 0 && (current.base_main + added > avail_main + 0.001f)) {
			lines.push_back(current);
			current = FlexLine();
			current.start = i;
		}

		if (current.count > 0) {
			current.base_main += main_gap;
		}
		current.base_main += it.min_main;
		current.max_cross = MAX(current.max_cross, it.min_cross);
		current.total_ratio += it.ratio;
		current.count++;
	}
	if (current.count > 0) {
		lines.push_back(current);
	}

	float cross_cursor = 0.0f;
	for (uint32_t l = 0; l < lines.size(); l++) {
		const FlexLine &line = lines[l];
		const float line_cross = (!wrap && lines.size() == 1) ? MAX(avail_cross, line.max_cross) : line.max_cross;
		const float remaining = MAX(0.0f, avail_main - line.base_main);

		float start_offset = 0.0f;
		float extra_gap = 0.0f;

		if (line.total_ratio <= 0.0f && remaining > 0.0f) {
			switch (main_axis_alignment) {
				case MAIN_AXIS_START:
					break;
				case MAIN_AXIS_CENTER:
					start_offset = remaining * 0.5f;
					break;
				case MAIN_AXIS_END:
					start_offset = remaining;
					break;
				case MAIN_AXIS_SPACE_BETWEEN:
					if (line.count > 1) {
						extra_gap = remaining / (float)(line.count - 1);
					}
					break;
				case MAIN_AXIS_SPACE_AROUND:
					if (line.count > 0) {
						extra_gap = remaining / (float)line.count;
						start_offset = extra_gap * 0.5f;
					}
					break;
				case MAIN_AXIS_SPACE_EVENLY:
					if (line.count > 0) {
						extra_gap = remaining / (float)(line.count + 1);
						start_offset = extra_gap;
					}
					break;
			}
		}

		float main_cursor = start_offset;
		for (uint32_t j = 0; j < line.count; j++) {
			const FlexItem &it = items[line.start + j];
			float item_main = it.min_main;
			if (line.total_ratio > 0.0f && it.expand && remaining > 0.0f) {
				item_main += remaining * (it.ratio / line.total_ratio);
			}

			float item_cross = (cross_axis_alignment == CROSS_AXIS_STRETCH) ? line_cross : it.min_cross;
			float cross_ofs = 0.0f;
			switch (cross_axis_alignment) {
				case CROSS_AXIS_START:
				case CROSS_AXIS_STRETCH:
					cross_ofs = 0.0f;
					break;
				case CROSS_AXIS_CENTER:
					cross_ofs = MAX(0.0f, (line_cross - item_cross) * 0.5f);
					break;
				case CROSS_AXIS_END:
					cross_ofs = MAX(0.0f, line_cross - item_cross);
					break;
			}

			Rect2 rect;
			if (is_row) {
				float x = rtl ? (avail_main - (main_cursor + item_main)) : main_cursor;
				rect = Rect2(x, cross_cursor + cross_ofs, item_main, item_cross);
			} else {
				rect = Rect2(cross_cursor + cross_ofs, main_cursor, item_cross, item_main);
			}

			fit_child_in_rect(it.control, rect);
			main_cursor += item_main + main_gap + extra_gap;
		}

		cross_cursor += line_cross;
		if (l + 1 < lines.size()) {
			cross_cursor += cross_gap;
		}
	}

	if (wrap && !Math::is_equal_approx(cached_wrapped_cross_size, cross_cursor)) {
		cached_wrapped_cross_size = cross_cursor;
		update_minimum_size();
	}
}

void FlexContainer::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_SORT_CHILDREN: {
			_resort();
		} break;
		case NOTIFICATION_TRANSLATION_CHANGED:
		case NOTIFICATION_LAYOUT_DIRECTION_CHANGED: {
			queue_sort();
		} break;
	}
}

void FlexContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_direction", "direction"), &FlexContainer::set_direction);
	ClassDB::bind_method(D_METHOD("get_direction"), &FlexContainer::get_direction);

	ClassDB::bind_method(D_METHOD("set_main_axis_alignment", "alignment"), &FlexContainer::set_main_axis_alignment);
	ClassDB::bind_method(D_METHOD("get_main_axis_alignment"), &FlexContainer::get_main_axis_alignment);

	ClassDB::bind_method(D_METHOD("set_cross_axis_alignment", "alignment"), &FlexContainer::set_cross_axis_alignment);
	ClassDB::bind_method(D_METHOD("get_cross_axis_alignment"), &FlexContainer::get_cross_axis_alignment);

	ClassDB::bind_method(D_METHOD("set_main_gap", "gap"), &FlexContainer::set_main_gap);
	ClassDB::bind_method(D_METHOD("get_main_gap"), &FlexContainer::get_main_gap);

	ClassDB::bind_method(D_METHOD("set_cross_gap", "gap"), &FlexContainer::set_cross_gap);
	ClassDB::bind_method(D_METHOD("get_cross_gap"), &FlexContainer::get_cross_gap);

	ClassDB::bind_method(D_METHOD("set_wrap", "wrap"), &FlexContainer::set_wrap);
	ClassDB::bind_method(D_METHOD("is_wrap_enabled"), &FlexContainer::is_wrap_enabled);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "direction", PROPERTY_HINT_ENUM, "Row,Column"), "set_direction", "get_direction");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "main_axis_alignment", PROPERTY_HINT_ENUM, "Start,Center,End,Space Between,Space Around,Space Evenly"), "set_main_axis_alignment", "get_main_axis_alignment");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cross_axis_alignment", PROPERTY_HINT_ENUM, "Start,Center,End,Stretch"), "set_cross_axis_alignment", "get_cross_axis_alignment");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "main_gap", PROPERTY_HINT_RANGE, "0,256,1,or_greater,suffix:px"), "set_main_gap", "get_main_gap");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cross_gap", PROPERTY_HINT_RANGE, "0,256,1,or_greater,suffix:px"), "set_cross_gap", "get_cross_gap");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "wrap"), "set_wrap", "is_wrap_enabled");

	BIND_ENUM_CONSTANT(DIRECTION_ROW);
	BIND_ENUM_CONSTANT(DIRECTION_COLUMN);

	BIND_ENUM_CONSTANT(MAIN_AXIS_START);
	BIND_ENUM_CONSTANT(MAIN_AXIS_CENTER);
	BIND_ENUM_CONSTANT(MAIN_AXIS_END);
	BIND_ENUM_CONSTANT(MAIN_AXIS_SPACE_BETWEEN);
	BIND_ENUM_CONSTANT(MAIN_AXIS_SPACE_AROUND);
	BIND_ENUM_CONSTANT(MAIN_AXIS_SPACE_EVENLY);

	BIND_ENUM_CONSTANT(CROSS_AXIS_START);
	BIND_ENUM_CONSTANT(CROSS_AXIS_CENTER);
	BIND_ENUM_CONSTANT(CROSS_AXIS_END);
	BIND_ENUM_CONSTANT(CROSS_AXIS_STRETCH);
}

FlexContainer::FlexContainer() {
}
