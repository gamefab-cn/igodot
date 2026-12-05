/**************************************************************************/
/*  surface_panel.h                                                       */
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

class SurfacePanel : public Container {
	GDCLASS(SurfacePanel, Container);

public:
	enum SurfaceVariant {
		SURFACE_CANVAS,
		SURFACE_BASE,
		SURFACE_ELEVATED,
		SURFACE_OUTLINED,
		SURFACE_TONAL,
	};

private:
	SurfaceVariant surface_variant = SURFACE_BASE;
	bool clip_rounded = false;
	int padding_left = 12;
	int padding_top = 12;
	int padding_right = 12;
	int padding_bottom = 12;

	struct ThemeCache {
		Ref<StyleBox> surface_canvas;
		Ref<StyleBox> surface_base;
		Ref<StyleBox> surface_elevated;
		Ref<StyleBox> surface_outlined;
		Ref<StyleBox> surface_tonal;
	} theme_cache;

	Ref<StyleBox> _get_active_stylebox() const;
	Size2 _get_padding_size() const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_surface_variant(SurfaceVariant p_variant);
	SurfaceVariant get_surface_variant() const;

	void set_clip_rounded(bool p_clip);
	bool is_clip_rounded() const;

	void set_padding_left(int p_padding);
	int get_padding_left() const;

	void set_padding_top(int p_padding);
	int get_padding_top() const;

	void set_padding_right(int p_padding);
	int get_padding_right() const;

	void set_padding_bottom(int p_padding);
	int get_padding_bottom() const;

	void set_padding_all(int p_padding);

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;
	virtual Size2 get_inner_combined_maximum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	SurfacePanel();
};

VARIANT_ENUM_CAST(SurfacePanel::SurfaceVariant);
