/**************************************************************************/
/*  drawer_container.h                                                    */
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

#include "scene/gui/container.h"

class DrawerContainer : public Container {
	GDCLASS(DrawerContainer, Container);

public:
	enum DrawerSide {
		DRAWER_LEFT,
		DRAWER_RIGHT,
		DRAWER_TOP,
		DRAWER_BOTTOM,
	};

private:
	DrawerSide side = DRAWER_LEFT;
	bool open = false;
	float drawer_size = 320.0f;
	int padding = 16;
	Color scrim_color = Color(0.0f, 0.0f, 0.0f, 0.42f);
	bool close_on_scrim_click = true;
	bool close_on_escape = true;
	bool animate = true;
	float animation_duration = 0.22f;

	float open_progress = 0.0f;
	float open_velocity = 0.0f;

	struct ThemeCache {
		Ref<StyleBox> panel_style;
	} theme_cache;

	Ref<StyleBox> _get_panel_style() const;
	float _get_eased_progress() const;
	Rect2 _compute_drawer_rect() const;
	void _update_mouse_filter();

protected:
	virtual void gui_input(const Ref<InputEvent> &p_event) override;
	virtual void unhandled_key_input(const Ref<InputEvent> &p_event) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_side(DrawerSide p_side);
	DrawerSide get_side() const;

	void set_open(bool p_open);
	bool is_open() const;

	void open_drawer();
	void close_drawer();
	void toggle_drawer();

	void set_drawer_size(float p_size);
	float get_drawer_size() const;

	void set_padding(int p_padding);
	int get_padding() const;

	void set_scrim_color(const Color &p_color);
	Color get_scrim_color() const;

	void set_close_on_scrim_click(bool p_close);
	bool is_close_on_scrim_click() const;

	void set_close_on_escape(bool p_close);
	bool is_close_on_escape() const;

	void set_animate(bool p_animate);
	bool is_animate_enabled() const;

	void set_animation_duration(float p_duration);
	float get_animation_duration() const;

	float get_open_progress() const;
	Rect2 get_drawer_rect() const;

	DrawerContainer();
};

VARIANT_ENUM_CAST(DrawerContainer::DrawerSide);
