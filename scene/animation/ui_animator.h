/**************************************************************************/
/*  ui_animator.h                                                         */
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

#include "core/object/object.h"
#include "scene/animation/ui_spring.h"

class Control;

class UIAnimator : public Object {
	GDCLASS(UIAnimator, Object);

	static UIAnimator *singleton;

	enum TrackMode {
		MODE_SPRING,
		MODE_EASE,
	};

	enum ValueKind {
		KIND_INVALID,
		KIND_SCALAR,
		KIND_VECTOR2,
		KIND_COLOR,
		KIND_RECT2,
	};

	struct AnimTrack {
		ObjectID target_id;
		NodePath property;
		Vector<StringName> subnames;

		TrackMode mode = MODE_SPRING;
		ValueKind kind = KIND_INVALID;
		int channels = 1;

		float cur[4] = {};
		float vel[4] = {};
		float start[4] = {};
		float target[4] = {};

		Ref<UISpring> spring;
		float duration = 0.28f;
		float elapsed = 0.0f;
		float bezier_x1 = 0.25f;
		float bezier_y1 = 0.1f;
		float bezier_x2 = 0.25f;
		float bezier_y2 = 1.0f;

		Callable on_complete;
	};

	Vector<AnimTrack> tracks;
	bool connected_to_tree = false;

	static bool _variant_to_channels(const Variant &p_val, ValueKind &r_kind, int &r_channels, float r_out[4]);
	static Variant _channels_to_variant(ValueKind p_kind, const float p_in[4]);
	static Variant _read_property(Object *p_target, const Vector<StringName> &p_subnames);
	static void _write_property(Object *p_target, const Vector<StringName> &p_subnames, const Variant &p_value);

	int _find_track(ObjectID p_id, const NodePath &p_property) const;
	void _ensure_connected();
	void _disconnect_if_idle();
	void _on_process_frame();

protected:
	static void _bind_methods();

public:
	static UIAnimator *get_singleton() { return singleton; }

	void spring_to(
			Object *p_target,
			const NodePath &p_property,
			const Variant &p_target_value,
			const Ref<UISpring> &p_spring = Ref<UISpring>(),
			const Variant &p_initial_velocity = Variant(),
			const Callable &p_on_complete = Callable());

	void spring_to_preset(
			Object *p_target,
			const NodePath &p_property,
			const Variant &p_target_value,
			UISpring::Preset p_preset = UISpring::PRESET_SNAPPY,
			const Callable &p_on_complete = Callable());

	void ease_to(
			Object *p_target,
			const NodePath &p_property,
			const Variant &p_target_value,
			float p_duration = 0.28f,
			const Callable &p_on_complete = Callable());

	// High-level iOS Fluid Interfaces micro-interactions.
	void press_scale(Control *p_control, bool p_pressed, float p_pressed_scale = 0.95f);
	void pop_in(Control *p_control, float p_from_scale = 0.92f);
	void pop_out(Control *p_control, float p_to_scale = 0.92f, const Callable &p_on_complete = Callable());
	void shake(Control *p_control, float p_intensity = 14.0f);
	void animate_from_rect(Control *p_control, const Rect2 &p_source_global_rect, const Ref<UISpring> &p_spring = Ref<UISpring>());

	void stop(Object *p_target, const NodePath &p_property = NodePath());
	void stop_all();
	bool is_animating(Object *p_target, const NodePath &p_property = NodePath()) const;
	int get_active_track_count() const;

	// Deterministic step (automatically driven by SceneTree process_frame, also callable directly in tests).
	void step(float p_delta);

	UIAnimator();
	~UIAnimator();
};
