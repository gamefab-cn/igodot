/**************************************************************************/
/*  page_stack_container.h                                                */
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

class PageStackContainer : public Container {
	GDCLASS(PageStackContainer, Container);

public:
	enum TransitionType {
		TRANSITION_NONE,
		TRANSITION_FADE,
		TRANSITION_SLIDE_HORIZONTAL,
		TRANSITION_SLIDE_VERTICAL,
	};

private:
	Vector<Control *> stack;

	TransitionType transition_type = TRANSITION_SLIDE_HORIZONTAL;
	float transition_duration = 0.22f;
	bool free_popped_pages = true;

	// Active transition state.
	bool transitioning = false;
	bool transition_forward = true;
	float transition_progress = 1.0f;
	float transition_velocity = 0.0f;
	Control *outgoing_page = nullptr;
	Control *incoming_page = nullptr;
	bool free_outgoing_after = false;

	void _finish_transition();
	void _start_transition(Control *p_outgoing, Control *p_incoming, bool p_forward, bool p_free_outgoing);
	void _apply_transition_layout();
	void _layout_steady_state();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void push_page(Control *p_page);
	Control *pop_page();
	void replace_page(Control *p_page);
	void pop_to_root();
	void clear_stack();

	Control *get_current_page() const;
	Control *get_page_at(int p_index) const;
	int get_stack_depth() const;
	bool can_pop() const;

	void set_transition_type(TransitionType p_type);
	TransitionType get_transition_type() const;

	void set_transition_duration(float p_duration);
	float get_transition_duration() const;

	void set_free_popped_pages(bool p_free);
	bool is_free_popped_pages() const;

	bool is_transitioning() const;

	virtual Size2 get_minimum_size() const override;

	PageStackContainer();
};

VARIANT_ENUM_CAST(PageStackContainer::TransitionType);
