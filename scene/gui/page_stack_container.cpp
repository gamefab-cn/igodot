/**************************************************************************/
/*  page_stack_container.cpp                                              */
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

#include "page_stack_container.h"

#include "core/object/class_db.h"
#include "scene/animation/ui_spring.h"

void PageStackContainer::_finish_transition() {
	if (!transitioning) {
		return;
	}
	transitioning = false;
	transition_progress = 1.0f;
	transition_velocity = 0.0f;
	set_process_internal(false);

	if (outgoing_page) {
		outgoing_page->set_modulate(Color(1, 1, 1, 1));
		outgoing_page->set_visible(false);
		if (free_outgoing_after) {
			if (outgoing_page->get_parent() == this) {
				remove_child(outgoing_page);
			}
			outgoing_page->queue_free();
		}
		outgoing_page = nullptr;
	}
	if (incoming_page) {
		incoming_page->set_modulate(Color(1, 1, 1, 1));
		incoming_page->set_visible(true);
		incoming_page = nullptr;
	}
	free_outgoing_after = false;
	_layout_steady_state();
}

void PageStackContainer::_start_transition(Control *p_outgoing, Control *p_incoming, bool p_forward, bool p_free_outgoing) {
	if (transitioning) {
		_finish_transition();
	}

	if (transition_type == TRANSITION_NONE || !is_inside_tree() || !p_outgoing || !p_incoming) {
		if (p_outgoing) {
			p_outgoing->set_modulate(Color(1, 1, 1, 1));
			p_outgoing->set_visible(false);
			if (p_free_outgoing) {
				if (p_outgoing->get_parent() == this) {
					remove_child(p_outgoing);
				}
				p_outgoing->queue_free();
			}
		}
		if (p_incoming) {
			p_incoming->set_modulate(Color(1, 1, 1, 1));
			p_incoming->set_visible(true);
		}
		_layout_steady_state();
		return;
	}

	outgoing_page = p_outgoing;
	incoming_page = p_incoming;
	transition_forward = p_forward;
	free_outgoing_after = p_free_outgoing;
	transition_progress = 0.0f;
	transition_velocity = 0.0f;
	transitioning = true;

	outgoing_page->set_visible(true);
	incoming_page->set_visible(true);
	set_process_internal(true);
	_apply_transition_layout();
}

void PageStackContainer::_apply_transition_layout() {
	const Size2 size = get_size();
	const float eased = CLAMP(transition_progress, 0.0f, 1.0f);
	const float dir = transition_forward ? 1.0f : -1.0f;

	switch (transition_type) {
		case TRANSITION_FADE: {
			if (outgoing_page) {
				fit_child_in_rect(outgoing_page, Rect2(Point2(), size));
				outgoing_page->set_modulate(Color(1, 1, 1, 1.0f - eased));
			}
			if (incoming_page) {
				fit_child_in_rect(incoming_page, Rect2(Point2(), size));
				incoming_page->set_modulate(Color(1, 1, 1, eased));
			}
		} break;

		case TRANSITION_SLIDE_HORIZONTAL: {
			const float rtl_mul = is_layout_rtl() ? -1.0f : 1.0f;
			const float shift = size.width * dir * rtl_mul;
			if (outgoing_page) {
				fit_child_in_rect(outgoing_page, Rect2(Point2(-shift * eased * 0.35f, 0.0f), size));
				outgoing_page->set_modulate(Color(1, 1, 1, 1.0f - eased * 0.4f));
			}
			if (incoming_page) {
				fit_child_in_rect(incoming_page, Rect2(Point2(shift * (1.0f - eased), 0.0f), size));
				incoming_page->set_modulate(Color(1, 1, 1, 1.0f));
			}
		} break;

		case TRANSITION_SLIDE_VERTICAL: {
			const float shift = size.height * dir;
			if (outgoing_page) {
				fit_child_in_rect(outgoing_page, Rect2(Point2(0.0f, -shift * eased * 0.25f), size));
				outgoing_page->set_modulate(Color(1, 1, 1, 1.0f - eased * 0.4f));
			}
			if (incoming_page) {
				fit_child_in_rect(incoming_page, Rect2(Point2(0.0f, shift * (1.0f - eased)), size));
				incoming_page->set_modulate(Color(1, 1, 1, 1.0f));
			}
		} break;

		case TRANSITION_NONE:
		default:
			_finish_transition();
			break;
	}
}

void PageStackContainer::_layout_steady_state() {
	const Size2 size = get_size();
	Control *top = get_current_page();
	for (int i = 0; i < stack.size(); i++) {
		Control *page = stack[i];
		if (!page) {
			continue;
		}
		const bool is_top = (page == top);
		page->set_visible(is_top);
		if (is_top) {
			fit_child_in_rect(page, Rect2(Point2(), size));
		}
	}
}

void PageStackContainer::push_page(Control *p_page) {
	ERR_FAIL_NULL(p_page);
	if (transitioning) {
		_finish_transition();
	}
	Control *prev = get_current_page();
	if (p_page->get_parent() != this) {
		add_child(p_page);
	}
	stack.push_back(p_page);
	update_minimum_size();
	_start_transition(prev, p_page, true, false);

	emit_signal(SNAME("page_pushed"), p_page);
	emit_signal(SNAME("current_page_changed"), p_page);
}

Control *PageStackContainer::pop_page() {
	if (stack.size() <= 1) {
		return nullptr;
	}
	if (transitioning) {
		_finish_transition();
	}
	Control *popped = stack[stack.size() - 1];
	stack.remove_at(stack.size() - 1);
	Control *next_top = get_current_page();
	update_minimum_size();

	_start_transition(popped, next_top, false, free_popped_pages);

	emit_signal(SNAME("page_popped"), popped);
	emit_signal(SNAME("current_page_changed"), next_top);
	return free_popped_pages ? nullptr : popped;
}

void PageStackContainer::replace_page(Control *p_page) {
	ERR_FAIL_NULL(p_page);
	if (transitioning) {
		_finish_transition();
	}
	Control *prev = nullptr;
	if (!stack.is_empty()) {
		prev = stack[stack.size() - 1];
		stack.remove_at(stack.size() - 1);
	}
	if (p_page->get_parent() != this) {
		add_child(p_page);
	}
	stack.push_back(p_page);
	update_minimum_size();
	_start_transition(prev, p_page, true, free_popped_pages);

	emit_signal(SNAME("page_pushed"), p_page);
	emit_signal(SNAME("current_page_changed"), p_page);
}

void PageStackContainer::pop_to_root() {
	if (stack.size() <= 1) {
		return;
	}
	if (transitioning) {
		_finish_transition();
	}
	Control *top = stack[stack.size() - 1];
	// Remove intermediate pages immediately.
	for (int i = stack.size() - 2; i >= 1; i--) {
		Control *mid = stack[i];
		stack.remove_at(i);
		if (mid) {
			mid->set_visible(false);
			if (free_popped_pages) {
				if (mid->get_parent() == this) {
					remove_child(mid);
				}
				mid->queue_free();
			}
		}
	}
	stack.remove_at(stack.size() - 1);
	Control *root_page = get_current_page();
	update_minimum_size();
	_start_transition(top, root_page, false, free_popped_pages);

	emit_signal(SNAME("page_popped"), top);
	emit_signal(SNAME("current_page_changed"), root_page);
}

void PageStackContainer::clear_stack() {
	if (transitioning) {
		_finish_transition();
	}
	for (int i = stack.size() - 1; i >= 0; i--) {
		Control *page = stack[i];
		if (page) {
			page->set_visible(false);
			if (free_popped_pages) {
				if (page->get_parent() == this) {
					remove_child(page);
				}
				page->queue_free();
			}
		}
	}
	stack.clear();
	update_minimum_size();
	emit_signal(SNAME("current_page_changed"), Variant());
}

Control *PageStackContainer::get_current_page() const {
	return stack.is_empty() ? nullptr : stack[stack.size() - 1];
}

Control *PageStackContainer::get_page_at(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, stack.size(), nullptr);
	return stack[p_index];
}

int PageStackContainer::get_stack_depth() const {
	return stack.size();
}

bool PageStackContainer::can_pop() const {
	return stack.size() > 1;
}

void PageStackContainer::set_transition_type(TransitionType p_type) {
	transition_type = p_type;
}

PageStackContainer::TransitionType PageStackContainer::get_transition_type() const {
	return transition_type;
}

void PageStackContainer::set_transition_duration(float p_duration) {
	transition_duration = CLAMP(p_duration, 0.01f, 2.0f);
}

float PageStackContainer::get_transition_duration() const {
	return transition_duration;
}

void PageStackContainer::set_free_popped_pages(bool p_free) {
	free_popped_pages = p_free;
}

bool PageStackContainer::is_free_popped_pages() const {
	return free_popped_pages;
}

bool PageStackContainer::is_transitioning() const {
	return transitioning;
}

Size2 PageStackContainer::get_minimum_size() const {
	Control *top = get_current_page();
	if (top) {
		return top->get_combined_minimum_size();
	}
	return Size2();
}

void PageStackContainer::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_INTERNAL_PROCESS: {
			if (!transitioning) {
				set_process_internal(false);
				return;
			}
			const float dt = CLAMP((float)get_process_delta_time(), 0.0f, 0.05f);
			UISpring spring(MAX(0.20f, transition_duration * 1.6f), 0.98f);
			if (spring.step_scalar(transition_progress, transition_velocity, 1.0f, dt)) {
				_finish_transition();
			} else {
				_apply_transition_layout();
			}
		} break;

		case NOTIFICATION_SORT_CHILDREN: {
			if (transitioning) {
				_apply_transition_layout();
			} else {
				_layout_steady_state();
			}
		} break;
	}
}

void PageStackContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("push_page", "page"), &PageStackContainer::push_page);
	ClassDB::bind_method(D_METHOD("pop_page"), &PageStackContainer::pop_page);
	ClassDB::bind_method(D_METHOD("replace_page", "page"), &PageStackContainer::replace_page);
	ClassDB::bind_method(D_METHOD("pop_to_root"), &PageStackContainer::pop_to_root);
	ClassDB::bind_method(D_METHOD("clear_stack"), &PageStackContainer::clear_stack);

	ClassDB::bind_method(D_METHOD("get_current_page"), &PageStackContainer::get_current_page);
	ClassDB::bind_method(D_METHOD("get_page_at", "index"), &PageStackContainer::get_page_at);
	ClassDB::bind_method(D_METHOD("get_stack_depth"), &PageStackContainer::get_stack_depth);
	ClassDB::bind_method(D_METHOD("can_pop"), &PageStackContainer::can_pop);

	ClassDB::bind_method(D_METHOD("set_transition_type", "type"), &PageStackContainer::set_transition_type);
	ClassDB::bind_method(D_METHOD("get_transition_type"), &PageStackContainer::get_transition_type);

	ClassDB::bind_method(D_METHOD("set_transition_duration", "duration"), &PageStackContainer::set_transition_duration);
	ClassDB::bind_method(D_METHOD("get_transition_duration"), &PageStackContainer::get_transition_duration);

	ClassDB::bind_method(D_METHOD("set_free_popped_pages", "free"), &PageStackContainer::set_free_popped_pages);
	ClassDB::bind_method(D_METHOD("is_free_popped_pages"), &PageStackContainer::is_free_popped_pages);

	ClassDB::bind_method(D_METHOD("is_transitioning"), &PageStackContainer::is_transitioning);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "transition_type", PROPERTY_HINT_ENUM, "None,Fade,Slide Horizontal,Slide Vertical"), "set_transition_type", "get_transition_type");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "transition_duration", PROPERTY_HINT_RANGE, "0.01,1.0,0.01,suffix:s"), "set_transition_duration", "get_transition_duration");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "free_popped_pages"), "set_free_popped_pages", "is_free_popped_pages");

	ADD_SIGNAL(MethodInfo("page_pushed", PropertyInfo(Variant::OBJECT, "page", PROPERTY_HINT_RESOURCE_TYPE, "Control")));
	ADD_SIGNAL(MethodInfo("page_popped", PropertyInfo(Variant::OBJECT, "page", PROPERTY_HINT_RESOURCE_TYPE, "Control")));
	ADD_SIGNAL(MethodInfo("current_page_changed", PropertyInfo(Variant::OBJECT, "page", PROPERTY_HINT_RESOURCE_TYPE, "Control")));

	BIND_ENUM_CONSTANT(TRANSITION_NONE);
	BIND_ENUM_CONSTANT(TRANSITION_FADE);
	BIND_ENUM_CONSTANT(TRANSITION_SLIDE_HORIZONTAL);
	BIND_ENUM_CONSTANT(TRANSITION_SLIDE_VERTICAL);
}

PageStackContainer::PageStackContainer() {
	set_clip_contents(true);
}
