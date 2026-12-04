/**************************************************************************/
/*  constrained_container.h                                               */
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

class ConstrainedContainer : public Container {
	GDCLASS(ConstrainedContainer, Container);

public:
	enum AlignmentMode {
		ALIGNMENT_BEGIN,
		ALIGNMENT_CENTER,
		ALIGNMENT_END,
		ALIGNMENT_FILL,
	};

private:
	Size2 min_content_size;
	Size2 max_content_size = Size2(-1, -1);

	int padding_left = 0;
	int padding_top = 0;
	int padding_right = 0;
	int padding_bottom = 0;

	AlignmentMode horizontal_alignment = ALIGNMENT_CENTER;
	AlignmentMode vertical_alignment = ALIGNMENT_FILL;

	Size2 _get_padding_size() const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_min_content_size(const Size2 &p_size);
	Size2 get_min_content_size() const;

	void set_max_content_size(const Size2 &p_size);
	Size2 get_max_content_size() const;

	void set_padding_left(int p_padding);
	int get_padding_left() const;

	void set_padding_top(int p_padding);
	int get_padding_top() const;

	void set_padding_right(int p_padding);
	int get_padding_right() const;

	void set_padding_bottom(int p_padding);
	int get_padding_bottom() const;

	void set_padding_all(int p_padding);

	void set_horizontal_alignment(AlignmentMode p_alignment);
	AlignmentMode get_horizontal_alignment() const;

	void set_vertical_alignment(AlignmentMode p_alignment);
	AlignmentMode get_vertical_alignment() const;

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;
	virtual Size2 get_inner_combined_maximum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	ConstrainedContainer();
};

VARIANT_ENUM_CAST(ConstrainedContainer::AlignmentMode);
