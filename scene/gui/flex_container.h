/**************************************************************************/
/*  flex_container.h                                                      */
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

class FlexContainer : public Container {
	GDCLASS(FlexContainer, Container);

public:
	enum Direction {
		DIRECTION_ROW,
		DIRECTION_COLUMN,
	};

	enum MainAxisAlignment {
		MAIN_AXIS_START,
		MAIN_AXIS_CENTER,
		MAIN_AXIS_END,
		MAIN_AXIS_SPACE_BETWEEN,
		MAIN_AXIS_SPACE_AROUND,
		MAIN_AXIS_SPACE_EVENLY,
	};

	enum CrossAxisAlignment {
		CROSS_AXIS_START,
		CROSS_AXIS_CENTER,
		CROSS_AXIS_END,
		CROSS_AXIS_STRETCH,
	};

private:
	Direction direction = DIRECTION_ROW;
	MainAxisAlignment main_axis_alignment = MAIN_AXIS_START;
	CrossAxisAlignment cross_axis_alignment = CROSS_AXIS_STRETCH;
	int main_gap = 8;
	int cross_gap = 8;
	bool wrap = false;

	float cached_wrapped_cross_size = 0.0f;

	void _resort();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_direction(Direction p_direction);
	Direction get_direction() const;

	void set_main_axis_alignment(MainAxisAlignment p_alignment);
	MainAxisAlignment get_main_axis_alignment() const;

	void set_cross_axis_alignment(CrossAxisAlignment p_alignment);
	CrossAxisAlignment get_cross_axis_alignment() const;

	void set_main_gap(int p_gap);
	int get_main_gap() const;

	void set_cross_gap(int p_gap);
	int get_cross_gap() const;

	void set_wrap(bool p_wrap);
	bool is_wrap_enabled() const;

	virtual Size2 get_minimum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	FlexContainer();
};

VARIANT_ENUM_CAST(FlexContainer::Direction);
VARIANT_ENUM_CAST(FlexContainer::MainAxisAlignment);
VARIANT_ENUM_CAST(FlexContainer::CrossAxisAlignment);
