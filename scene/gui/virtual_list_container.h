/**************************************************************************/
/*  virtual_list_container.h                                              */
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

#pragma once

#include "core/templates/hash_map.h"
#include "scene/gui/control.h"
#include "scene/gui/scroll_bar.h"

class VirtualListContainer : public Control {
	GDCLASS(VirtualListContainer, Control);

	VScrollBar *v_scroll = nullptr;

	int item_count = 0;
	float item_height = 44.0f;
	int columns = 1;
	int item_gap = 4;
	int column_gap = 4;
	int padding = 0;
	int overscan = 2;
	float wheel_scroll_step = 48.0f;

	Callable item_factory;
	Callable item_binder;

	HashMap<int, Control *> active_items;
	Vector<Control *> item_pool;
	bool updating_scroll = false;
	bool layout_dirty = false;

	int _get_row_count() const;
	float _get_row_stride() const;
	float _get_content_height() const;
	float _get_viewport_height() const;
	void _update_scrollbar();
	void _on_scroll_changed(double p_value);
	Control *_acquire_item();
	void _release_item(Control *p_item);
	void _bind_item(Control *p_item, int p_index);
	void _update_visible_items(bool p_force_rebind = false);
	void _queue_layout();

protected:
	virtual void gui_input(const Ref<InputEvent> &p_event) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_item_count(int p_count);
	int get_item_count() const;

	void set_item_height(float p_height);
	float get_item_height() const;

	void set_columns(int p_columns);
	int get_columns() const;

	void set_item_gap(int p_gap);
	int get_item_gap() const;

	void set_column_gap(int p_gap);
	int get_column_gap() const;

	void set_padding(int p_padding);
	int get_padding() const;

	void set_overscan(int p_overscan);
	int get_overscan() const;

	void set_wheel_scroll_step(float p_step);
	float get_wheel_scroll_step() const;

	void set_item_factory(const Callable &p_factory);
	Callable get_item_factory() const;

	void set_item_binder(const Callable &p_binder);
	Callable get_item_binder() const;

	void set_scroll_offset(float p_offset);
	float get_scroll_offset() const;
	void scroll_to_index(int p_index);

	void refresh();
	void refresh_item(int p_index);
	void clear_pool();

	int get_active_item_count() const;
	int get_pooled_item_count() const;
	Vector2i get_visible_range() const;
	Control *get_active_item(int p_index) const;

	virtual Size2 get_minimum_size() const override;

	VirtualListContainer();
};
