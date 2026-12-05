/**************************************************************************/
/*  virtual_list_container.cpp                                            */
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

#include "virtual_list_container.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/templates/local_vector.h"
#include "scene/scene_string_names.h"

int VirtualListContainer::_get_row_count() const {
	if (item_count <= 0) {
		return 0;
	}
	return (item_count + columns - 1) / columns;
}

float VirtualListContainer::_get_row_stride() const {
	return MAX(1.0f, item_height + (float)item_gap);
}

float VirtualListContainer::_get_content_height() const {
	const int rows = _get_row_count();
	if (rows == 0) {
		return (float)(padding * 2);
	}
	return (float)(padding * 2) + (float)rows * item_height + (float)(rows - 1) * (float)item_gap;
}

float VirtualListContainer::_get_viewport_height() const {
	return MAX(0.0f, get_size().height);
}

void VirtualListContainer::_update_scrollbar() {
	if (!v_scroll) {
		return;
	}
	const Size2 size = get_size();
	const float content_h = _get_content_height();
	const float sb_w = v_scroll->get_combined_minimum_size().width;
	const bool need_scroll = content_h > size.height + 0.5f;

	updating_scroll = true;
	v_scroll->set_visible(need_scroll);
	if (need_scroll) {
		const bool rtl = is_layout_rtl();
		const float sb_x = rtl ? 0.0f : MAX(0.0f, size.width - sb_w);
		v_scroll->set_position(Point2(sb_x, 0.0f));
		v_scroll->set_size(Size2(sb_w, size.height));
		v_scroll->set_min(0.0);
		v_scroll->set_max(content_h);
		v_scroll->set_page(size.height);
		const double max_scroll = MAX(0.0, (double)content_h - (double)size.height);
		if (v_scroll->get_value() > max_scroll) {
			v_scroll->set_value(max_scroll);
		}
	} else {
		v_scroll->set_min(0.0);
		v_scroll->set_max(0.0);
		v_scroll->set_page(0.0);
		v_scroll->set_value(0.0);
	}
	updating_scroll = false;
}

void VirtualListContainer::_on_scroll_changed(double p_value) {
	if (updating_scroll) {
		return;
	}
	_update_visible_items(false);
}

Control *VirtualListContainer::_acquire_item() {
	if (!item_pool.is_empty()) {
		Control *item = item_pool[item_pool.size() - 1];
		item_pool.remove_at(item_pool.size() - 1);
		item->set_visible(true);
		return item;
	}
	if (!item_factory.is_valid()) {
		return nullptr;
	}
	Variant created = item_factory.call();
	Control *ctrl = Object::cast_to<Control>(created.get_validated_object());
	ERR_FAIL_NULL_V_MSG(ctrl, nullptr, "VirtualListContainer item_factory must return a Control instance.");
	if (ctrl->get_parent() != this) {
		add_child(ctrl, false, INTERNAL_MODE_FRONT);
	}
	ctrl->set_visible(true);
	return ctrl;
}

void VirtualListContainer::_release_item(Control *p_item) {
	if (!p_item) {
		return;
	}
	p_item->set_visible(false);
	item_pool.push_back(p_item);
}

void VirtualListContainer::_bind_item(Control *p_item, int p_index) {
	if (!p_item) {
		return;
	}
	if (item_binder.is_valid()) {
		item_binder.call(p_item, p_index);
	}
	emit_signal(SNAME("item_bound"), p_item, p_index);
}

Vector2i VirtualListContainer::get_visible_range() const {
	if (item_count <= 0) {
		return Vector2i(0, -1);
	}
	const float vh = _get_viewport_height();
	if (vh <= 0.0f) {
		return Vector2i(0, -1);
	}
	const float scroll_y = get_scroll_offset();
	const float stride = _get_row_stride();
	const int total_rows = _get_row_count();

	int first_row = (int)Math::floor((scroll_y - (float)padding) / stride) - overscan;
	int last_row = (int)Math::ceil((scroll_y + vh - (float)padding) / stride) + overscan;

	first_row = CLAMP(first_row, 0, MAX(0, total_rows - 1));
	last_row = CLAMP(last_row, 0, MAX(0, total_rows - 1));

	const int start_idx = first_row * columns;
	const int end_idx = MIN(item_count - 1, (last_row + 1) * columns - 1);
	return Vector2i(start_idx, end_idx);
}

void VirtualListContainer::_update_visible_items(bool p_force_rebind) {
	layout_dirty = false;
	_update_scrollbar();

	const Vector2i range = get_visible_range();
	const int start_idx = range.x;
	const int end_idx = range.y;

	// Recycle items outside visible range.
	LocalVector<int> to_recycle;
	for (const KeyValue<int, Control *> &E : active_items) {
		if (end_idx < start_idx || E.key < start_idx || E.key > end_idx) {
			to_recycle.push_back(E.key);
		}
	}
	for (int idx : to_recycle) {
		Control *item = active_items[idx];
		active_items.erase(idx);
		_release_item(item);
	}

	if (end_idx < start_idx) {
		return;
	}

	const Size2 size = get_size();
	const bool rtl = is_layout_rtl();
	const float sb_w = (v_scroll && v_scroll->is_visible()) ? v_scroll->get_combined_minimum_size().width : 0.0f;
	const float content_x = (rtl ? sb_w : 0.0f) + (float)padding;
	const float content_w = MAX(0.0f, size.width - sb_w - (float)(padding * 2));
	const float col_w = (columns > 1)
			? MAX(0.0f, (content_w - (float)(columns - 1) * (float)column_gap) / (float)columns)
			: content_w;
	const float stride = _get_row_stride();
	const float scroll_y = get_scroll_offset();

	for (int idx = start_idx; idx <= end_idx; idx++) {
		Control *item = nullptr;
		bool newly_bound = false;
		if (active_items.has(idx)) {
			item = active_items[idx];
		} else {
			item = _acquire_item();
			if (!item) {
				continue;
			}
			active_items[idx] = item;
			newly_bound = true;
		}

		const int row = idx / columns;
		const int col = idx % columns;
		const int visual_col = rtl ? (columns - 1 - col) : col;
		const float x = content_x + (float)visual_col * (col_w + (float)column_gap);
		const float y = (float)padding + (float)row * stride - scroll_y;

		item->set_position(Point2(x, y));
		item->set_size(Size2(col_w, item_height));

		if (newly_bound || p_force_rebind) {
			_bind_item(item, idx);
		}
	}
}

void VirtualListContainer::_queue_layout() {
	if (layout_dirty) {
		return;
	}
	layout_dirty = true;
	if (is_inside_tree()) {
		callable_mp(this, &VirtualListContainer::_update_visible_items).call_deferred(false);
	}
}

void VirtualListContainer::set_item_count(int p_count) {
	int clamped = MAX(0, p_count);
	if (item_count == clamped) {
		return;
	}
	item_count = clamped;
	_update_visible_items(false);
}

int VirtualListContainer::get_item_count() const {
	return item_count;
}

void VirtualListContainer::set_item_height(float p_height) {
	float clamped = MAX(8.0f, p_height);
	if (Math::is_equal_approx(item_height, clamped)) {
		return;
	}
	item_height = clamped;
	_queue_layout();
}

float VirtualListContainer::get_item_height() const {
	return item_height;
}

void VirtualListContainer::set_columns(int p_columns) {
	int clamped = CLAMP(p_columns, 1, 64);
	if (columns == clamped) {
		return;
	}
	columns = clamped;
	_queue_layout();
}

int VirtualListContainer::get_columns() const {
	return columns;
}

void VirtualListContainer::set_item_gap(int p_gap) {
	int clamped = MAX(0, p_gap);
	if (item_gap == clamped) {
		return;
	}
	item_gap = clamped;
	_queue_layout();
}

int VirtualListContainer::get_item_gap() const {
	return item_gap;
}

void VirtualListContainer::set_column_gap(int p_gap) {
	int clamped = MAX(0, p_gap);
	if (column_gap == clamped) {
		return;
	}
	column_gap = clamped;
	_queue_layout();
}

int VirtualListContainer::get_column_gap() const {
	return column_gap;
}

void VirtualListContainer::set_padding(int p_padding) {
	int clamped = MAX(0, p_padding);
	if (padding == clamped) {
		return;
	}
	padding = clamped;
	_queue_layout();
}

int VirtualListContainer::get_padding() const {
	return padding;
}

void VirtualListContainer::set_overscan(int p_overscan) {
	int clamped = CLAMP(p_overscan, 0, 16);
	if (overscan == clamped) {
		return;
	}
	overscan = clamped;
	_queue_layout();
}

int VirtualListContainer::get_overscan() const {
	return overscan;
}

void VirtualListContainer::set_wheel_scroll_step(float p_step) {
	wheel_scroll_step = MAX(4.0f, p_step);
}

float VirtualListContainer::get_wheel_scroll_step() const {
	return wheel_scroll_step;
}

void VirtualListContainer::set_item_factory(const Callable &p_factory) {
	item_factory = p_factory;
	_update_visible_items(true);
}

Callable VirtualListContainer::get_item_factory() const {
	return item_factory;
}

void VirtualListContainer::set_item_binder(const Callable &p_binder) {
	item_binder = p_binder;
	_update_visible_items(true);
}

Callable VirtualListContainer::get_item_binder() const {
	return item_binder;
}

void VirtualListContainer::set_scroll_offset(float p_offset) {
	if (!v_scroll) {
		return;
	}
	const float max_scroll = MAX(0.0f, _get_content_height() - _get_viewport_height());
	const float clamped = CLAMP(p_offset, 0.0f, max_scroll);
	updating_scroll = true;
	v_scroll->set_value(clamped);
	updating_scroll = false;
	_update_visible_items(false);
}

float VirtualListContainer::get_scroll_offset() const {
	return v_scroll ? (float)v_scroll->get_value() : 0.0f;
}

void VirtualListContainer::scroll_to_index(int p_index) {
	if (item_count <= 0) {
		return;
	}
	const int clamped = CLAMP(p_index, 0, item_count - 1);
	const int row = clamped / columns;
	const float target_y = (float)padding + (float)row * _get_row_stride();
	set_scroll_offset(target_y);
}

void VirtualListContainer::refresh() {
	_update_visible_items(true);
}

void VirtualListContainer::refresh_item(int p_index) {
	if (active_items.has(p_index)) {
		_bind_item(active_items[p_index], p_index);
	}
}

void VirtualListContainer::clear_pool() {
	for (const KeyValue<int, Control *> &E : active_items) {
		if (E.value) {
			E.value->queue_free();
		}
	}
	active_items.clear();
	for (Control *item : item_pool) {
		if (item) {
			item->queue_free();
		}
	}
	item_pool.clear();
}

int VirtualListContainer::get_active_item_count() const {
	return active_items.size();
}

int VirtualListContainer::get_pooled_item_count() const {
	return item_pool.size();
}

Control *VirtualListContainer::get_active_item(int p_index) const {
	return active_items.has(p_index) ? active_items[p_index] : nullptr;
}

Size2 VirtualListContainer::get_minimum_size() const {
	return Size2(64, item_height + (float)(padding * 2));
}

void VirtualListContainer::gui_input(const Ref<InputEvent> &p_event) {
	ERR_FAIL_COND(p_event.is_null());

	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid() && mb->is_pressed()) {
		const float factor = mb->get_factor() > 0.0f ? mb->get_factor() : 1.0f;
		if (mb->get_button_index() == MouseButton::WHEEL_DOWN) {
			set_scroll_offset(get_scroll_offset() + wheel_scroll_step * factor);
			accept_event();
			return;
		}
		if (mb->get_button_index() == MouseButton::WHEEL_UP) {
			set_scroll_offset(get_scroll_offset() - wheel_scroll_step * factor);
			accept_event();
			return;
		}
	}
}

void VirtualListContainer::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_RESIZED:
		case NOTIFICATION_LAYOUT_DIRECTION_CHANGED: {
			_update_visible_items(false);
		} break;
	}
}

void VirtualListContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_item_count", "count"), &VirtualListContainer::set_item_count);
	ClassDB::bind_method(D_METHOD("get_item_count"), &VirtualListContainer::get_item_count);

	ClassDB::bind_method(D_METHOD("set_item_height", "height"), &VirtualListContainer::set_item_height);
	ClassDB::bind_method(D_METHOD("get_item_height"), &VirtualListContainer::get_item_height);

	ClassDB::bind_method(D_METHOD("set_columns", "columns"), &VirtualListContainer::set_columns);
	ClassDB::bind_method(D_METHOD("get_columns"), &VirtualListContainer::get_columns);

	ClassDB::bind_method(D_METHOD("set_item_gap", "gap"), &VirtualListContainer::set_item_gap);
	ClassDB::bind_method(D_METHOD("get_item_gap"), &VirtualListContainer::get_item_gap);

	ClassDB::bind_method(D_METHOD("set_column_gap", "gap"), &VirtualListContainer::set_column_gap);
	ClassDB::bind_method(D_METHOD("get_column_gap"), &VirtualListContainer::get_column_gap);

	ClassDB::bind_method(D_METHOD("set_padding", "padding"), &VirtualListContainer::set_padding);
	ClassDB::bind_method(D_METHOD("get_padding"), &VirtualListContainer::get_padding);

	ClassDB::bind_method(D_METHOD("set_overscan", "overscan"), &VirtualListContainer::set_overscan);
	ClassDB::bind_method(D_METHOD("get_overscan"), &VirtualListContainer::get_overscan);

	ClassDB::bind_method(D_METHOD("set_wheel_scroll_step", "step"), &VirtualListContainer::set_wheel_scroll_step);
	ClassDB::bind_method(D_METHOD("get_wheel_scroll_step"), &VirtualListContainer::get_wheel_scroll_step);

	ClassDB::bind_method(D_METHOD("set_item_factory", "factory"), &VirtualListContainer::set_item_factory);
	ClassDB::bind_method(D_METHOD("get_item_factory"), &VirtualListContainer::get_item_factory);

	ClassDB::bind_method(D_METHOD("set_item_binder", "binder"), &VirtualListContainer::set_item_binder);
	ClassDB::bind_method(D_METHOD("get_item_binder"), &VirtualListContainer::get_item_binder);

	ClassDB::bind_method(D_METHOD("set_scroll_offset", "offset"), &VirtualListContainer::set_scroll_offset);
	ClassDB::bind_method(D_METHOD("get_scroll_offset"), &VirtualListContainer::get_scroll_offset);
	ClassDB::bind_method(D_METHOD("scroll_to_index", "index"), &VirtualListContainer::scroll_to_index);

	ClassDB::bind_method(D_METHOD("refresh"), &VirtualListContainer::refresh);
	ClassDB::bind_method(D_METHOD("refresh_item", "index"), &VirtualListContainer::refresh_item);
	ClassDB::bind_method(D_METHOD("clear_pool"), &VirtualListContainer::clear_pool);

	ClassDB::bind_method(D_METHOD("get_active_item_count"), &VirtualListContainer::get_active_item_count);
	ClassDB::bind_method(D_METHOD("get_pooled_item_count"), &VirtualListContainer::get_pooled_item_count);
	ClassDB::bind_method(D_METHOD("get_visible_range"), &VirtualListContainer::get_visible_range);
	ClassDB::bind_method(D_METHOD("get_active_item", "index"), &VirtualListContainer::get_active_item);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "item_count", PROPERTY_HINT_RANGE, "0,1000000,1,or_greater"), "set_item_count", "get_item_count");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "item_height", PROPERTY_HINT_RANGE, "8,512,1,or_greater,suffix:px"), "set_item_height", "get_item_height");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "columns", PROPERTY_HINT_RANGE, "1,64,1"), "set_columns", "get_columns");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "item_gap", PROPERTY_HINT_RANGE, "0,128,1,or_greater,suffix:px"), "set_item_gap", "get_item_gap");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "column_gap", PROPERTY_HINT_RANGE, "0,128,1,or_greater,suffix:px"), "set_column_gap", "get_column_gap");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "padding", PROPERTY_HINT_RANGE, "0,128,1,or_greater,suffix:px"), "set_padding", "get_padding");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "overscan", PROPERTY_HINT_RANGE, "0,16,1"), "set_overscan", "get_overscan");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "wheel_scroll_step", PROPERTY_HINT_RANGE, "4,256,1,or_greater,suffix:px"), "set_wheel_scroll_step", "get_wheel_scroll_step");

	ADD_SIGNAL(MethodInfo("item_bound", PropertyInfo(Variant::OBJECT, "item", PROPERTY_HINT_RESOURCE_TYPE, "Control"), PropertyInfo(Variant::INT, "index")));
}

VirtualListContainer::VirtualListContainer() {
	set_clip_contents(true);
	v_scroll = memnew(VScrollBar);
	v_scroll->set_visible(false);
	v_scroll->connect(SceneStringName(value_changed), callable_mp(this, &VirtualListContainer::_on_scroll_changed));
	add_child(v_scroll, false, INTERNAL_MODE_BACK);
}
