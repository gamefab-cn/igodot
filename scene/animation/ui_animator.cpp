/**************************************************************************/
/*  ui_animator.cpp                                                       */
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

#include "ui_animator.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/gui/control.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"

UIAnimator *UIAnimator::singleton = nullptr;

bool UIAnimator::_variant_to_channels(const Variant &p_val, ValueKind &r_kind, int &r_channels, float r_out[4]) {
	switch (p_val.get_type()) {
		case Variant::FLOAT:
		case Variant::INT: {
			r_kind = KIND_SCALAR;
			r_channels = 1;
			r_out[0] = (float)p_val;
			r_out[1] = 0.0f;
			r_out[2] = 0.0f;
			r_out[3] = 0.0f;
			return true;
		}
		case Variant::VECTOR2: {
			const Vector2 v = p_val;
			r_kind = KIND_VECTOR2;
			r_channels = 2;
			r_out[0] = v.x;
			r_out[1] = v.y;
			r_out[2] = 0.0f;
			r_out[3] = 0.0f;
			return true;
		}
		case Variant::COLOR: {
			const Color c = p_val;
			r_kind = KIND_COLOR;
			r_channels = 4;
			r_out[0] = c.r;
			r_out[1] = c.g;
			r_out[2] = c.b;
			r_out[3] = c.a;
			return true;
		}
		case Variant::RECT2: {
			const Rect2 r = p_val;
			r_kind = KIND_RECT2;
			r_channels = 4;
			r_out[0] = r.position.x;
			r_out[1] = r.position.y;
			r_out[2] = r.size.x;
			r_out[3] = r.size.y;
			return true;
		}
		default:
			r_kind = KIND_INVALID;
			r_channels = 0;
			return false;
	}
}

Variant UIAnimator::_channels_to_variant(ValueKind p_kind, const float p_in[4]) {
	switch (p_kind) {
		case KIND_SCALAR:
			return p_in[0];
		case KIND_VECTOR2:
			return Vector2(p_in[0], p_in[1]);
		case KIND_COLOR:
			return Color(p_in[0], p_in[1], p_in[2], p_in[3]);
		case KIND_RECT2:
			return Rect2(p_in[0], p_in[1], p_in[2], p_in[3]);
		default:
			return Variant();
	}
}

Variant UIAnimator::_read_property(Object *p_target, const Vector<StringName> &p_subnames) {
	if (!p_target || p_subnames.is_empty()) {
		return Variant();
	}
	if (p_subnames.size() == 1) {
		return p_target->get(p_subnames[0]);
	}
	return p_target->get_indexed(p_subnames);
}

void UIAnimator::_write_property(Object *p_target, const Vector<StringName> &p_subnames, const Variant &p_value) {
	if (!p_target || p_subnames.is_empty()) {
		return;
	}
	if (p_subnames.size() == 1) {
		p_target->set(p_subnames[0], p_value);
	} else {
		p_target->set_indexed(p_subnames, p_value);
	}
}

int UIAnimator::_find_track(ObjectID p_id, const NodePath &p_property) const {
	for (int i = 0; i < tracks.size(); i++) {
		if (tracks[i].target_id == p_id && tracks[i].property == p_property) {
			return i;
		}
	}
	return -1;
}

void UIAnimator::_ensure_connected() {
	if (connected_to_tree || tracks.is_empty()) {
		return;
	}
	SceneTree *tree = SceneTree::get_singleton();
	if (tree) {
		tree->connect(SNAME("process_frame"), callable_mp(this, &UIAnimator::_on_process_frame));
		connected_to_tree = true;
	}
}

void UIAnimator::_disconnect_if_idle() {
	if (!connected_to_tree || !tracks.is_empty()) {
		return;
	}
	SceneTree *tree = SceneTree::get_singleton();
	if (tree && tree->is_connected(SNAME("process_frame"), callable_mp(this, &UIAnimator::_on_process_frame))) {
		tree->disconnect(SNAME("process_frame"), callable_mp(this, &UIAnimator::_on_process_frame));
	}
	connected_to_tree = false;
}

void UIAnimator::_on_process_frame() {
	SceneTree *tree = SceneTree::get_singleton();
	if (!tree) {
		return;
	}
	const float dt = CLAMP((float)tree->get_root()->get_process_delta_time(), 0.0f, 0.05f);
	step(dt);
}

void UIAnimator::spring_to(
		Object *p_target,
		const NodePath &p_property,
		const Variant &p_target_value,
		const Ref<UISpring> &p_spring,
		const Variant &p_initial_velocity,
		const Callable &p_on_complete) {
	ERR_FAIL_NULL(p_target);
	ERR_FAIL_COND(p_property.is_empty());

	const NodePath prop_path = p_property.get_as_property_path();
	const Vector<StringName> &subnames = prop_path.get_subnames();
	ERR_FAIL_COND(subnames.is_empty());

	ValueKind target_kind = KIND_INVALID;
	int channels = 0;
	float target_vals[4] = {};
	ERR_FAIL_COND_MSG(!_variant_to_channels(p_target_value, target_kind, channels, target_vals),
			"UIAnimator supports float, int, Vector2, Color, and Rect2 properties.");

	Ref<UISpring> spring = p_spring.is_valid() ? p_spring : UISpring::create_preset(UISpring::PRESET_SNAPPY);

	const ObjectID id = p_target->get_instance_id();
	const int existing = _find_track(id, prop_path);

	if (existing >= 0 && tracks[existing].kind == target_kind) {
		// Interruptible retargeting: preserve current value and velocity!
		AnimTrack &t = tracks.write[existing];
		t.mode = MODE_SPRING;
		t.spring = spring;
		t.on_complete = p_on_complete;
		for (int c = 0; c < channels; c++) {
			t.target[c] = target_vals[c];
		}
		if (p_initial_velocity.get_type() != Variant::NIL) {
			ValueKind vel_kind = KIND_INVALID;
			int vel_ch = 0;
			float vel_vals[4] = {};
			if (_variant_to_channels(p_initial_velocity, vel_kind, vel_ch, vel_vals) && vel_ch == channels) {
				for (int c = 0; c < channels; c++) {
					t.vel[c] = vel_vals[c];
				}
			}
		}
		_ensure_connected();
		return;
	}

	if (existing >= 0) {
		tracks.remove_at(existing);
	}

	AnimTrack track;
	track.target_id = id;
	track.property = prop_path;
	track.subnames = subnames;
	track.mode = MODE_SPRING;
	track.kind = target_kind;
	track.channels = channels;
	track.spring = spring;
	track.on_complete = p_on_complete;

	const Variant cur_var = _read_property(p_target, subnames);
	ValueKind cur_kind = KIND_INVALID;
	int cur_ch = 0;
	if (!_variant_to_channels(cur_var, cur_kind, cur_ch, track.cur) || cur_ch != channels) {
		for (int c = 0; c < channels; c++) {
			track.cur[c] = target_vals[c];
		}
	}
	for (int c = 0; c < channels; c++) {
		track.start[c] = track.cur[c];
		track.target[c] = target_vals[c];
		track.vel[c] = 0.0f;
	}

	if (p_initial_velocity.get_type() != Variant::NIL) {
		ValueKind vel_kind = KIND_INVALID;
		int vel_ch = 0;
		float vel_vals[4] = {};
		if (_variant_to_channels(p_initial_velocity, vel_kind, vel_ch, vel_vals) && vel_ch == channels) {
			for (int c = 0; c < channels; c++) {
				track.vel[c] = vel_vals[c];
			}
		}
	}

	tracks.push_back(track);
	_ensure_connected();
}

void UIAnimator::spring_to_preset(
		Object *p_target,
		const NodePath &p_property,
		const Variant &p_target_value,
		UISpring::Preset p_preset,
		const Callable &p_on_complete) {
	spring_to(p_target, p_property, p_target_value, UISpring::create_preset(p_preset), Variant(), p_on_complete);
}

void UIAnimator::ease_to(
		Object *p_target,
		const NodePath &p_property,
		const Variant &p_target_value,
		float p_duration,
		const Callable &p_on_complete) {
	ERR_FAIL_NULL(p_target);
	ERR_FAIL_COND(p_property.is_empty());

	const NodePath prop_path = p_property.get_as_property_path();
	const Vector<StringName> &subnames = prop_path.get_subnames();
	ERR_FAIL_COND(subnames.is_empty());

	ValueKind target_kind = KIND_INVALID;
	int channels = 0;
	float target_vals[4] = {};
	ERR_FAIL_COND_MSG(!_variant_to_channels(p_target_value, target_kind, channels, target_vals),
			"UIAnimator supports float, int, Vector2, Color, and Rect2 properties.");

	const ObjectID id = p_target->get_instance_id();
	const int existing = _find_track(id, prop_path);
	if (existing >= 0) {
		tracks.remove_at(existing);
	}

	AnimTrack track;
	track.target_id = id;
	track.property = prop_path;
	track.subnames = subnames;
	track.mode = MODE_EASE;
	track.kind = target_kind;
	track.channels = channels;
	track.duration = MAX(0.01f, p_duration);
	track.elapsed = 0.0f;
	track.on_complete = p_on_complete;

	const Variant cur_var = _read_property(p_target, subnames);
	ValueKind cur_kind = KIND_INVALID;
	int cur_ch = 0;
	if (!_variant_to_channels(cur_var, cur_kind, cur_ch, track.cur) || cur_ch != channels) {
		for (int c = 0; c < channels; c++) {
			track.cur[c] = target_vals[c];
		}
	}
	for (int c = 0; c < channels; c++) {
		track.start[c] = track.cur[c];
		track.target[c] = target_vals[c];
		track.vel[c] = 0.0f;
	}

	tracks.push_back(track);
	_ensure_connected();
}

void UIAnimator::press_scale(Control *p_control, bool p_pressed, float p_pressed_scale) {
	ERR_FAIL_NULL(p_control);
	p_control->set_pivot_offset(p_control->get_size() * 0.5f);
	const float s = p_pressed ? CLAMP(p_pressed_scale, 0.5f, 1.5f) : 1.0f;
	spring_to_preset(p_control, NodePath("scale"), Vector2(s, s), UISpring::PRESET_SNAPPY);
}

void UIAnimator::pop_in(Control *p_control, float p_from_scale) {
	ERR_FAIL_NULL(p_control);
	p_control->set_visible(true);
	p_control->set_pivot_offset(p_control->get_size() * 0.5f);
	p_control->set_scale(Vector2(p_from_scale, p_from_scale));
	Color mod = p_control->get_modulate();
	mod.a = 0.0f;
	p_control->set_modulate(mod);

	spring_to_preset(p_control, NodePath("scale"), Vector2(1.0f, 1.0f), UISpring::PRESET_BOUNCY);
	spring_to_preset(p_control, NodePath("modulate:a"), 1.0f, UISpring::PRESET_SMOOTH);
}

void UIAnimator::pop_out(Control *p_control, float p_to_scale, const Callable &p_on_complete) {
	ERR_FAIL_NULL(p_control);
	p_control->set_pivot_offset(p_control->get_size() * 0.5f);
	spring_to_preset(p_control, NodePath("scale"), Vector2(p_to_scale, p_to_scale), UISpring::PRESET_SNAPPY);
	spring_to_preset(p_control, NodePath("modulate:a"), 0.0f, UISpring::PRESET_SNAPPY, p_on_complete);
}

void UIAnimator::shake(Control *p_control, float p_intensity) {
	ERR_FAIL_NULL(p_control);
	Ref<UISpring> shake_spring;
	shake_spring.instantiate(0.26f, 0.32f, 1.0f);
	const float orig_x = p_control->get_position().x;
	spring_to(p_control, NodePath("position:x"), orig_x, shake_spring, p_intensity * 26.0f);
}

void UIAnimator::animate_from_rect(Control *p_control, const Rect2 &p_source_global_rect, const Ref<UISpring> &p_spring) {
	ERR_FAIL_NULL(p_control);
	const Rect2 dest_global = p_control->get_global_rect();
	if (dest_global.size.x <= 0.0f || dest_global.size.y <= 0.0f) {
		return;
	}
	const Vector2 delta = p_source_global_rect.position - dest_global.position;
	const Vector2 start_pos = p_control->get_position() + delta;
	const Vector2 dest_pos = p_control->get_position();
	const Vector2 start_scale(
			MAX(0.1f, p_source_global_rect.size.x / dest_global.size.x),
			MAX(0.1f, p_source_global_rect.size.y / dest_global.size.y));

	p_control->set_pivot_offset(Vector2());
	p_control->set_position(start_pos);
	p_control->set_scale(start_scale);

	Ref<UISpring> sp = p_spring.is_valid() ? p_spring : UISpring::create_preset(UISpring::PRESET_SMOOTH);
	spring_to(p_control, NodePath("position"), dest_pos, sp);
	spring_to(p_control, NodePath("scale"), Vector2(1.0f, 1.0f), sp);
}

void UIAnimator::stop(Object *p_target, const NodePath &p_property) {
	ERR_FAIL_NULL(p_target);
	const ObjectID id = p_target->get_instance_id();
	const NodePath prop_path = p_property.is_empty() ? NodePath() : p_property.get_as_property_path();
	for (int i = tracks.size() - 1; i >= 0; i--) {
		if (tracks[i].target_id == id && (prop_path.is_empty() || tracks[i].property == prop_path)) {
			tracks.remove_at(i);
		}
	}
	_disconnect_if_idle();
}

void UIAnimator::stop_all() {
	tracks.clear();
	_disconnect_if_idle();
}

bool UIAnimator::is_animating(Object *p_target, const NodePath &p_property) const {
	ERR_FAIL_NULL_V(p_target, false);
	const ObjectID id = p_target->get_instance_id();
	const NodePath prop_path = p_property.is_empty() ? NodePath() : p_property.get_as_property_path();
	for (int i = 0; i < tracks.size(); i++) {
		if (tracks[i].target_id == id && (prop_path.is_empty() || tracks[i].property == prop_path)) {
			return true;
		}
	}
	return false;
}

int UIAnimator::get_active_track_count() const {
	return tracks.size();
}

void UIAnimator::step(float p_delta) {
	if (tracks.is_empty() || p_delta <= 0.0f) {
		return;
	}

	Vector<Callable> completed_callbacks;

	for (int i = tracks.size() - 1; i >= 0; i--) {
		AnimTrack &t = tracks.write[i];
		Object *target = ObjectDB::get_instance(t.target_id);
		if (!target) {
			tracks.remove_at(i);
			continue;
		}

		bool finished = false;
		if (t.mode == MODE_SPRING && t.spring.is_valid()) {
			finished = true;
			for (int c = 0; c < t.channels; c++) {
				if (!t.spring->step_scalar(t.cur[c], t.vel[c], t.target[c], p_delta)) {
					finished = false;
				}
			}
		} else {
			t.elapsed += p_delta;
			const float progress = CLAMP(t.elapsed / MAX(0.01f, t.duration), 0.0f, 1.0f);
			const float eased = UISpring::eval_cubic_bezier(progress, t.bezier_x1, t.bezier_y1, t.bezier_x2, t.bezier_y2);
			for (int c = 0; c < t.channels; c++) {
				const float prev = t.cur[c];
				t.cur[c] = Math::lerp(t.start[c], t.target[c], eased);
				t.vel[c] = (t.cur[c] - prev) / MAX(0.0001f, p_delta);
			}
			if (progress >= 1.0f) {
				for (int c = 0; c < t.channels; c++) {
					t.cur[c] = t.target[c];
					t.vel[c] = 0.0f;
				}
				finished = true;
			}
		}

		_write_property(target, t.subnames, _channels_to_variant(t.kind, t.cur));

		if (finished) {
			Callable cb = t.on_complete;
			tracks.remove_at(i);
			if (cb.is_valid()) {
				completed_callbacks.push_back(cb);
			}
		}
	}

	_disconnect_if_idle();

	for (int i = 0; i < completed_callbacks.size(); i++) {
		completed_callbacks[i].call();
	}
}

void UIAnimator::_bind_methods() {
	ClassDB::bind_method(D_METHOD("spring_to", "target", "property", "target_value", "spring", "initial_velocity", "on_complete"), &UIAnimator::spring_to, DEFVAL(Ref<UISpring>()), DEFVAL(Variant()), DEFVAL(Callable()));
	ClassDB::bind_method(D_METHOD("spring_to_preset", "target", "property", "target_value", "preset", "on_complete"), &UIAnimator::spring_to_preset, DEFVAL(UISpring::PRESET_SNAPPY), DEFVAL(Callable()));
	ClassDB::bind_method(D_METHOD("ease_to", "target", "property", "target_value", "duration", "on_complete"), &UIAnimator::ease_to, DEFVAL(0.28f), DEFVAL(Callable()));

	ClassDB::bind_method(D_METHOD("press_scale", "control", "pressed", "pressed_scale"), &UIAnimator::press_scale, DEFVAL(0.95f));
	ClassDB::bind_method(D_METHOD("pop_in", "control", "from_scale"), &UIAnimator::pop_in, DEFVAL(0.92f));
	ClassDB::bind_method(D_METHOD("pop_out", "control", "to_scale", "on_complete"), &UIAnimator::pop_out, DEFVAL(0.92f), DEFVAL(Callable()));
	ClassDB::bind_method(D_METHOD("shake", "control", "intensity"), &UIAnimator::shake, DEFVAL(14.0f));
	ClassDB::bind_method(D_METHOD("animate_from_rect", "control", "source_global_rect", "spring"), &UIAnimator::animate_from_rect, DEFVAL(Ref<UISpring>()));

	ClassDB::bind_method(D_METHOD("stop", "target", "property"), &UIAnimator::stop, DEFVAL(NodePath()));
	ClassDB::bind_method(D_METHOD("stop_all"), &UIAnimator::stop_all);
	ClassDB::bind_method(D_METHOD("is_animating", "target", "property"), &UIAnimator::is_animating, DEFVAL(NodePath()));
	ClassDB::bind_method(D_METHOD("get_active_track_count"), &UIAnimator::get_active_track_count);
	ClassDB::bind_method(D_METHOD("step", "delta"), &UIAnimator::step);
}

UIAnimator::UIAnimator() {
	singleton = this;
}

UIAnimator::~UIAnimator() {
	stop_all();
	if (singleton == this) {
		singleton = nullptr;
	}
}
