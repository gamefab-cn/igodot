/**************************************************************************/
/*  badge_label.h                                                         */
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

class BadgeLabel : public Control {
	GDCLASS(BadgeLabel, Control);

public:
	enum BadgeVariant {
		BADGE_NEUTRAL,
		BADGE_PRIMARY,
		BADGE_SUCCESS,
		BADGE_WARNING,
		BADGE_DANGER,
		BADGE_INFO,
		BADGE_OUTLINED,
	};

private:
	String text;
	Ref<Texture2D> icon;
	BadgeVariant variant = BADGE_NEUTRAL;
	bool pill = true;
	bool closable = false;
	bool close_hovered = false;

	mutable Ref<StyleBoxFlat> cached_box;

	struct ThemeCache {
		Ref<Font> font;
		int font_size = 0;

		Color neutral_bg;
		Color neutral_fg;
		Color primary_bg;
		Color primary_fg;
		Color success_bg;
		Color success_fg;
		Color warning_bg;
		Color warning_fg;
		Color danger_bg;
		Color danger_fg;
		Color info_bg;
		Color info_fg;
		Color border_color;
	} theme_cache;

	Color _color_or(const Color &p_c, const Color &p_fallback) const;
	void _resolve_colors(Color &r_bg, Color &r_fg, Color &r_border) const;
	Rect2 _get_close_rect() const;

protected:
	virtual void gui_input(const Ref<InputEvent> &p_event) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_text(const String &p_text);
	String get_text() const;

	void set_icon(const Ref<Texture2D> &p_icon);
	Ref<Texture2D> get_icon() const;

	void set_variant(BadgeVariant p_variant);
	BadgeVariant get_variant() const;

	void set_pill(bool p_pill);
	bool is_pill() const;

	void set_closable(bool p_closable);
	bool is_closable() const;

	virtual Size2 get_minimum_size() const override;

	BadgeLabel(const String &p_text = String());
};

VARIANT_ENUM_CAST(BadgeLabel::BadgeVariant);
