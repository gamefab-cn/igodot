/**************************************************************************/
/*  switch_button.h                                                       */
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

#include "scene/gui/base_button.h"

class StyleBoxFlat;

class SwitchButton : public BaseButton {
	GDCLASS(SwitchButton, BaseButton);

	String text;
	bool animate = true;
	float animation_duration = 0.15f;
	float thumb_progress = 0.0f;
	float thumb_velocity = 0.0f;

	mutable Ref<StyleBoxFlat> cached_track_box;
	mutable Ref<StyleBoxFlat> cached_thumb_box;
	mutable Ref<StyleBoxFlat> cached_focus_box;

	struct ThemeCache {
		Color track_off_color;
		Color track_on_color;
		Color track_hover_off_color;
		Color track_hover_on_color;
		Color track_disabled_color;
		Color track_border_color;
		Color thumb_off_color;
		Color thumb_on_color;
		Color thumb_disabled_color;
		Color focus_color;
		Color font_color;
		Color font_disabled_color;

		Ref<Font> font;
		int font_size = 0;

		int track_width = 0;
		int track_height = 0;
		int h_separation = 0;
	} theme_cache;

	int _get_track_width() const;
	int _get_track_height() const;
	int _get_h_separation() const;
	Color _color_or(const Color &p_c, const Color &p_fallback) const;

protected:
	virtual void toggled(bool p_pressed) override;
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_text(const String &p_text);
	String get_text() const;

	void set_animate(bool p_animate);
	bool is_animate_enabled() const;

	void set_animation_duration(float p_duration);
	float get_animation_duration() const;

	float get_thumb_progress() const;

	virtual Size2 get_minimum_size() const override;

	SwitchButton(const String &p_text = String());
};
