/**************************************************************************/
/*  constrained_container.cpp                                             */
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

#include "constrained_container.h"

#include "core/object/class_db.h"

Size2 ConstrainedContainer::_get_padding_size() const {
	return Size2(padding_left + padding_right, padding_top + padding_bottom);
}

void ConstrainedContainer::set_min_content_size(const Size2 &p_size) {
	Size2 clamped = p_size.maxf(0.0f);
	if (min_content_size == clamped) {
		return;
	}
	min_content_size = clamped;
	update_minimum_size();
	queue_sort();
}

Size2 ConstrainedContainer::get_min_content_size() const {
	return min_content_size;
}

void ConstrainedContainer::set_max_content_size(const Size2 &p_size) {
	if (max_content_size == p_size) {
		return;
	}
	max_content_size = p_size;
	update_minimum_size();
	queue_sort();
}

Size2 ConstrainedContainer::get_max_content_size() const {
	return max_content_size;
}

void ConstrainedContainer::set_padding_left(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_left == clamped) {
		return;
	}
	padding_left = clamped;
	update_minimum_size();
	queue_sort();
}

int ConstrainedContainer::get_padding_left() const {
	return padding_left;
}

void ConstrainedContainer::set_padding_top(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_top == clamped) {
		return;
	}
	padding_top = clamped;
	update_minimum_size();
	queue_sort();
}

int ConstrainedContainer::get_padding_top() const {
	return padding_top;
}

void ConstrainedContainer::set_padding_right(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_right == clamped) {
		return;
	}
	padding_right = clamped;
	update_minimum_size();
	queue_sort();
}

int ConstrainedContainer::get_padding_right() const {
	return padding_right;
}

void ConstrainedContainer::set_padding_bottom(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding_bottom == clamped) {
		return;
	}
	padding_bottom = clamped;
	update_minimum_size();
	queue_sort();
}

int ConstrainedContainer::get_padding_bottom() const {
	return padding_bottom;
}

void ConstrainedContainer::set_padding_all(int p_padding) {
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

void ConstrainedContainer::set_horizontal_alignment(AlignmentMode p_alignment) {
	if (horizontal_alignment == p_alignment) {
		return;
	}
	horizontal_alignment = p_alignment;
	queue_sort();
}

ConstrainedContainer::AlignmentMode ConstrainedContainer::get_horizontal_alignment() const {
	return horizontal_alignment;
}

void ConstrainedContainer::set_vertical_alignment(AlignmentMode p_alignment) {
	if (vertical_alignment == p_alignment) {
		return;
	}
	vertical_alignment = p_alignment;
	queue_sort();
}

ConstrainedContainer::AlignmentMode ConstrainedContainer::get_vertical_alignment() const {
	return vertical_alignment;
}

Size2 ConstrainedContainer::get_minimum_size() const {
	Size2 ms;
	for (int i = 0; i < get_child_count(); i++) {
		Control *c = as_sortable_control(get_child(i), SortableVisibilityMode::VISIBLE);
		if (!c) {
			continue;
		}
		ms = ms.max(c->get_bound_minimum_size());
	}
	ms = ms.max(min_content_size);
	return ms + _get_padding_size();
}

Size2 ConstrainedContainer::get_desired_size() const {
	Size2 ds;
	for (int i = 0; i < get_child_count(); i++) {
		Control *c = as_sortable_control(get_child(i), SortableVisibilityMode::VISIBLE);
		if (!c) {
			continue;
		}
		ds = ds.max(c->get_bound_desired_size());
	}
	ds = ds.max(min_content_size);
	if (max_content_size.width >= 0.0f) {
		ds.width = MIN(ds.width, MAX(max_content_size.width, min_content_size.width));
	}
	if (max_content_size.height >= 0.0f) {
		ds.height = MIN(ds.height, MAX(max_content_size.height, min_content_size.height));
	}
	return ds + _get_padding_size();
}

Size2 ConstrainedContainer::get_inner_combined_maximum_size() const {
	Size2 ms = Container::get_inner_combined_maximum_size() - _get_padding_size();
	if (max_content_size.width >= 0.0f) {
		ms.width = (ms.width >= 0.0f) ? MIN(ms.width, max_content_size.width) : max_content_size.width;
	}
	if (max_content_size.height >= 0.0f) {
		ms.height = (ms.height >= 0.0f) ? MIN(ms.height, max_content_size.height) : max_content_size.height;
	}
	return ms;
}

Vector<int> ConstrainedContainer::get_allowed_size_flags_horizontal() const {
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

Vector<int> ConstrainedContainer::get_allowed_size_flags_vertical() const {
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

void ConstrainedContainer::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_SORT_CHILDREN: {
			const Size2 total = get_size();
			const Size2 avail = (total - _get_padding_size()).maxf(0.0f);
			const bool rtl = is_layout_rtl();

			for (int i = 0; i < get_child_count(); i++) {
				Control *c = as_sortable_control(get_child(i));
				if (!c) {
					continue;
				}

				const Size2 child_min = c->get_combined_minimum_size();
				Size2 target = avail;

				if (horizontal_alignment != ALIGNMENT_FILL) {
					float w = avail.width;
					if (max_content_size.width >= 0.0f) {
						w = MIN(w, MAX(max_content_size.width, min_content_size.width));
					}
					target.width = MAX(w, child_min.width);
					if (avail.width > 0.0f) {
						target.width = MIN(target.width, MAX(avail.width, child_min.width));
					}
				} else if (max_content_size.width >= 0.0f) {
					target.width = MIN(avail.width, MAX(max_content_size.width, MAX(min_content_size.width, child_min.width)));
				}

				if (vertical_alignment != ALIGNMENT_FILL) {
					float h = avail.height;
					if (max_content_size.height >= 0.0f) {
						h = MIN(h, MAX(max_content_size.height, min_content_size.height));
					}
					target.height = MAX(h, child_min.height);
					if (avail.height > 0.0f) {
						target.height = MIN(target.height, MAX(avail.height, child_min.height));
					}
				} else if (max_content_size.height >= 0.0f) {
					target.height = MIN(avail.height, MAX(max_content_size.height, MAX(min_content_size.height, child_min.height)));
				}

				Point2 pos(padding_left, padding_top);
				const float extra_w = MAX(0.0f, avail.width - target.width);
				const float extra_h = MAX(0.0f, avail.height - target.height);

				AlignmentMode h_align = horizontal_alignment;
				if (rtl) {
					if (h_align == ALIGNMENT_BEGIN) {
						h_align = ALIGNMENT_END;
					} else if (h_align == ALIGNMENT_END) {
						h_align = ALIGNMENT_BEGIN;
					}
				}

				switch (h_align) {
					case ALIGNMENT_CENTER:
						pos.x += Math::floor(extra_w * 0.5f);
						break;
					case ALIGNMENT_END:
						pos.x += extra_w;
						break;
					case ALIGNMENT_BEGIN:
					case ALIGNMENT_FILL:
					default:
						break;
				}

				switch (vertical_alignment) {
					case ALIGNMENT_CENTER:
						pos.y += Math::floor(extra_h * 0.5f);
						break;
					case ALIGNMENT_END:
						pos.y += extra_h;
						break;
					case ALIGNMENT_BEGIN:
					case ALIGNMENT_FILL:
					default:
						break;
				}

				fit_child_in_rect(c, Rect2(pos, target));
			}
		} break;
	}
}

void ConstrainedContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_min_content_size", "size"), &ConstrainedContainer::set_min_content_size);
	ClassDB::bind_method(D_METHOD("get_min_content_size"), &ConstrainedContainer::get_min_content_size);

	ClassDB::bind_method(D_METHOD("set_max_content_size", "size"), &ConstrainedContainer::set_max_content_size);
	ClassDB::bind_method(D_METHOD("get_max_content_size"), &ConstrainedContainer::get_max_content_size);

	ClassDB::bind_method(D_METHOD("set_padding_left", "padding"), &ConstrainedContainer::set_padding_left);
	ClassDB::bind_method(D_METHOD("get_padding_left"), &ConstrainedContainer::get_padding_left);
	ClassDB::bind_method(D_METHOD("set_padding_top", "padding"), &ConstrainedContainer::set_padding_top);
	ClassDB::bind_method(D_METHOD("get_padding_top"), &ConstrainedContainer::get_padding_top);
	ClassDB::bind_method(D_METHOD("set_padding_right", "padding"), &ConstrainedContainer::set_padding_right);
	ClassDB::bind_method(D_METHOD("get_padding_right"), &ConstrainedContainer::get_padding_right);
	ClassDB::bind_method(D_METHOD("set_padding_bottom", "padding"), &ConstrainedContainer::set_padding_bottom);
	ClassDB::bind_method(D_METHOD("get_padding_bottom"), &ConstrainedContainer::get_padding_bottom);
	ClassDB::bind_method(D_METHOD("set_padding_all", "padding"), &ConstrainedContainer::set_padding_all);

	ClassDB::bind_method(D_METHOD("set_horizontal_alignment", "alignment"), &ConstrainedContainer::set_horizontal_alignment);
	ClassDB::bind_method(D_METHOD("get_horizontal_alignment"), &ConstrainedContainer::get_horizontal_alignment);
	ClassDB::bind_method(D_METHOD("set_vertical_alignment", "alignment"), &ConstrainedContainer::set_vertical_alignment);
	ClassDB::bind_method(D_METHOD("get_vertical_alignment"), &ConstrainedContainer::get_vertical_alignment);

	ADD_GROUP("Constraints", "");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "min_content_size", PROPERTY_HINT_NONE, "suffix:px"), "set_min_content_size", "get_min_content_size");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "max_content_size", PROPERTY_HINT_NONE, "suffix:px"), "set_max_content_size", "get_max_content_size");

	ADD_GROUP("Alignment", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "horizontal_alignment", PROPERTY_HINT_ENUM, "Begin,Center,End,Fill"), "set_horizontal_alignment", "get_horizontal_alignment");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "vertical_alignment", PROPERTY_HINT_ENUM, "Begin,Center,End,Fill"), "set_vertical_alignment", "get_vertical_alignment");

	ADD_GROUP("Padding", "padding_");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_left", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_left", "get_padding_left");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_top", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_top", "get_padding_top");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_right", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_right", "get_padding_right");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding_bottom", PROPERTY_HINT_RANGE, "0,512,1,or_greater,suffix:px"), "set_padding_bottom", "get_padding_bottom");

	BIND_ENUM_CONSTANT(ALIGNMENT_BEGIN);
	BIND_ENUM_CONSTANT(ALIGNMENT_CENTER);
	BIND_ENUM_CONSTANT(ALIGNMENT_END);
	BIND_ENUM_CONSTANT(ALIGNMENT_FILL);
}

ConstrainedContainer::ConstrainedContainer() {
}
