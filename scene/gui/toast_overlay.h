/**************************************************************************/
/*  toast_overlay.h                                                       */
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

#include "scene/gui/control.h"

class StyleBoxFlat;

class ToastOverlay : public Control {
	GDCLASS(ToastOverlay, Control);

public:
	enum ToastLevel {
		TOAST_INFO,
		TOAST_SUCCESS,
		TOAST_WARNING,
		TOAST_DANGER,
	};

	enum ToastPosition {
		POSITION_TOP_RIGHT,
		POSITION_TOP_CENTER,
		POSITION_BOTTOM_RIGHT,
		POSITION_BOTTOM_CENTER,
	};

private:
	struct ToastItem {
		int id = 0;
		String title;
		String message;
		ToastLevel level = TOAST_INFO;
		float duration = 3.0f;
		float elapsed = 0.0f;
		float alpha = 0.0f;
		bool dismissing = false;
	};

	Vector<ToastItem> toasts;
	int next_toast_id = 1;

	ToastPosition toast_position = POSITION_TOP_RIGHT;
	int max_visible = 5;
	float toast_width = 320.0f;
	int toast_spacing = 8;
	int edge_margin = 16;

	mutable Ref<StyleBoxFlat> cached_accent_box;

	struct ThemeCache {
		Ref<StyleBox> panel_style;
		Ref<Font> font;
		int font_size = 0;

		Color title_color;
		Color message_color;
		Color info_color;
		Color success_color;
		Color warning_color;
		Color danger_color;
	} theme_cache;

	Color _color_or(const Color &p_c, const Color &p_fallback) const;
	Color _get_level_color(ToastLevel p_level) const;
	Ref<StyleBox> _get_panel_style() const;
	float _measure_toast_height(const ToastItem &p_item) const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	int show_toast(const String &p_message, ToastLevel p_level = TOAST_INFO, float p_duration = 3.0f, const String &p_title = String());
	void dismiss_toast(int p_id);
	void clear_toasts();
	int get_active_toast_count() const;

	void set_toast_position(ToastPosition p_position);
	ToastPosition get_toast_position() const;

	void set_max_visible(int p_max);
	int get_max_visible() const;

	void set_toast_width(float p_width);
	float get_toast_width() const;

	void set_toast_spacing(int p_spacing);
	int get_toast_spacing() const;

	void set_edge_margin(int p_margin);
	int get_edge_margin() const;

	ToastOverlay();
};

VARIANT_ENUM_CAST(ToastOverlay::ToastLevel);
VARIANT_ENUM_CAST(ToastOverlay::ToastPosition);
