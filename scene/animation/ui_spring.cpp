/**************************************************************************/
/*  ui_spring.cpp                                                         */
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

#include "ui_spring.h"

#include "core/object/class_db.h"

void UISpring::set_response(float p_response) {
	const float clamped = MAX(0.02f, p_response);
	if (Math::is_equal_approx(response, clamped)) {
		return;
	}
	response = clamped;
	emit_changed();
}

float UISpring::get_response() const {
	return response;
}

void UISpring::set_damping_ratio(float p_damping_ratio) {
	const float clamped = CLAMP(p_damping_ratio, 0.05f, 4.0f);
	if (Math::is_equal_approx(damping_ratio, clamped)) {
		return;
	}
	damping_ratio = clamped;
	emit_changed();
}

float UISpring::get_damping_ratio() const {
	return damping_ratio;
}

void UISpring::set_mass(float p_mass) {
	const float clamped = MAX(0.05f, p_mass);
	if (Math::is_equal_approx(mass, clamped)) {
		return;
	}
	mass = clamped;
	emit_changed();
}

float UISpring::get_mass() const {
	return mass;
}

void UISpring::set_settle_epsilon(float p_epsilon) {
	settle_epsilon = MAX(0.00001f, p_epsilon);
}

float UISpring::get_settle_epsilon() const {
	return settle_epsilon;
}

float UISpring::get_stiffness() const {
	const float omega = (float)Math::TAU / MAX(0.02f, response);
	return omega * omega * mass;
}

float UISpring::get_damping() const {
	const float omega = (float)Math::TAU / MAX(0.02f, response);
	return 2.0f * damping_ratio * omega * mass;
}

bool UISpring::step_scalar(float &r_value, float &r_velocity, float p_target, float p_dt) const {
	if (p_dt <= 0.0f) {
		return Math::abs(r_value - p_target) <= settle_epsilon && Math::abs(r_velocity) <= settle_epsilon;
	}

	const float x0 = r_value - p_target;
	const float v0 = r_velocity;
	const float omega = (float)Math::TAU / MAX(0.02f, response);
	const float zeta = damping_ratio;

	float x = 0.0f;
	float v = 0.0f;

	if (Math::abs(zeta - 1.0f) < 0.0001f) {
		// Critically damped: x(t) = (x0 + (v0 + w*x0)*t) * exp(-w*t)
		const float e = Math::exp(-omega * p_dt);
		const float c2 = v0 + omega * x0;
		x = (x0 + c2 * p_dt) * e;
		v = (c2 - omega * (x0 + c2 * p_dt)) * e;
	} else if (zeta < 1.0f) {
		// Underdamped: damped sinusoid
		const float wd = omega * Math::sqrt(1.0f - zeta * zeta);
		const float e = Math::exp(-zeta * omega * p_dt);
		const float c = Math::cos(wd * p_dt);
		const float s = Math::sin(wd * p_dt);
		const float b = (v0 + zeta * omega * x0) / wd;
		x = e * (x0 * c + b * s);
		v = e * ((-zeta * omega * x0 + wd * b) * c + (-zeta * omega * b - wd * x0) * s);
	} else {
		// Overdamped: two real decaying exponentials
		const float root = omega * Math::sqrt(zeta * zeta - 1.0f);
		const float r1 = -zeta * omega + root;
		const float r2 = -zeta * omega - root;
		const float c1 = (v0 - r2 * x0) / (r1 - r2);
		const float c2 = x0 - c1;
		const float e1 = Math::exp(r1 * p_dt);
		const float e2 = Math::exp(r2 * p_dt);
		x = c1 * e1 + c2 * e2;
		v = c1 * r1 * e1 + c2 * r2 * e2;
	}

	r_value = p_target + x;
	r_velocity = v;

	const float vel_eps = MAX(settle_epsilon * 10.0f, 0.01f);
	if (Math::abs(x) <= settle_epsilon && Math::abs(v) <= vel_eps) {
		r_value = p_target;
		r_velocity = 0.0f;
		return true;
	}
	return false;
}

bool UISpring::step_vector2(Vector2 &r_value, Vector2 &r_velocity, const Vector2 &p_target, float p_dt) const {
	const bool sx = step_scalar(r_value.x, r_velocity.x, p_target.x, p_dt);
	const bool sy = step_scalar(r_value.y, r_velocity.y, p_target.y, p_dt);
	return sx && sy;
}

bool UISpring::step_color(Color &r_value, Color &r_velocity, const Color &p_target, float p_dt) const {
	const bool sr = step_scalar(r_value.r, r_velocity.r, p_target.r, p_dt);
	const bool sg = step_scalar(r_value.g, r_velocity.g, p_target.g, p_dt);
	const bool sb = step_scalar(r_value.b, r_velocity.b, p_target.b, p_dt);
	const bool sa = step_scalar(r_value.a, r_velocity.a, p_target.a, p_dt);
	return sr && sg && sb && sa;
}

Vector2 UISpring::evaluate_step(float p_value, float p_velocity, float p_target, float p_dt) const {
	float v = p_value;
	float vel = p_velocity;
	step_scalar(v, vel, p_target, p_dt);
	return Vector2(v, vel);
}

float UISpring::project_deceleration(float p_velocity, float p_deceleration_rate) {
	const float d = CLAMP(p_deceleration_rate, 0.001f, 0.9999f);
	return (p_velocity / 1000.0f) * d / (1.0f - d);
}

float UISpring::rubber_band(float p_offset, float p_dimension, float p_coefficient) {
	if (p_dimension <= 0.0f || Math::is_zero_approx(p_offset)) {
		return 0.0f;
	}
	const float c = MAX(0.0f, p_coefficient);
	const float abs_x = Math::abs(p_offset);
	const float result = (c * abs_x * p_dimension) / (p_dimension + c * abs_x);
	return (p_offset < 0.0f) ? -result : result;
}

static float _cubic_bezier_sample(float p_t, float p_a, float p_b) {
	const float inv = 1.0f - p_t;
	return 3.0f * inv * inv * p_t * p_a + 3.0f * inv * p_t * p_t * p_b + p_t * p_t * p_t;
}

static float _cubic_bezier_deriv(float p_t, float p_a, float p_b) {
	const float inv = 1.0f - p_t;
	return 3.0f * inv * inv * p_a + 6.0f * inv * p_t * (p_b - p_a) + 3.0f * p_t * p_t * (1.0f - p_b);
}

float UISpring::eval_cubic_bezier(float p_t, float p_x1, float p_y1, float p_x2, float p_y2) {
	const float target_x = CLAMP(p_t, 0.0f, 1.0f);
	if (target_x <= 0.0f) {
		return 0.0f;
	}
	if (target_x >= 1.0f) {
		return 1.0f;
	}

	// Newton-Raphson solve for parameter u where BezierX(u) == target_x.
	float u = target_x;
	for (int i = 0; i < 6; i++) {
		const float err = _cubic_bezier_sample(u, p_x1, p_x2) - target_x;
		if (Math::abs(err) < 1e-5f) {
			break;
		}
		const float d = _cubic_bezier_deriv(u, p_x1, p_x2);
		if (Math::abs(d) < 1e-6f) {
			break;
		}
		u = CLAMP(u - err / d, 0.0f, 1.0f);
	}
	return _cubic_bezier_sample(u, p_y1, p_y2);
}

Ref<UISpring> UISpring::create_preset(Preset p_preset) {
	Ref<UISpring> spring;
	switch (p_preset) {
		case PRESET_SMOOTH:
			spring.instantiate(0.38f, 1.0f, 1.0f);
			break;
		case PRESET_BOUNCY:
			spring.instantiate(0.42f, 0.68f, 1.0f);
			break;
		case PRESET_GENTLE:
			spring.instantiate(0.55f, 0.95f, 1.0f);
			break;
		case PRESET_SNAPPY:
		default:
			spring.instantiate(0.28f, 0.85f, 1.0f);
			break;
	}
	return spring;
}

void UISpring::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_response", "response"), &UISpring::set_response);
	ClassDB::bind_method(D_METHOD("get_response"), &UISpring::get_response);

	ClassDB::bind_method(D_METHOD("set_damping_ratio", "damping_ratio"), &UISpring::set_damping_ratio);
	ClassDB::bind_method(D_METHOD("get_damping_ratio"), &UISpring::get_damping_ratio);

	ClassDB::bind_method(D_METHOD("set_mass", "mass"), &UISpring::set_mass);
	ClassDB::bind_method(D_METHOD("get_mass"), &UISpring::get_mass);

	ClassDB::bind_method(D_METHOD("set_settle_epsilon", "epsilon"), &UISpring::set_settle_epsilon);
	ClassDB::bind_method(D_METHOD("get_settle_epsilon"), &UISpring::get_settle_epsilon);

	ClassDB::bind_method(D_METHOD("get_stiffness"), &UISpring::get_stiffness);
	ClassDB::bind_method(D_METHOD("get_damping"), &UISpring::get_damping);
	ClassDB::bind_method(D_METHOD("evaluate_step", "value", "velocity", "target", "dt"), &UISpring::evaluate_step);

	ClassDB::bind_static_method("UISpring", D_METHOD("project_deceleration", "velocity", "deceleration_rate"), &UISpring::project_deceleration, DEFVAL(0.998f));
	ClassDB::bind_static_method("UISpring", D_METHOD("rubber_band", "offset", "dimension", "coefficient"), &UISpring::rubber_band, DEFVAL(0.55f));
	ClassDB::bind_static_method("UISpring", D_METHOD("eval_cubic_bezier", "t", "x1", "y1", "x2", "y2"), &UISpring::eval_cubic_bezier, DEFVAL(0.25f), DEFVAL(0.1f), DEFVAL(0.25f), DEFVAL(1.0f));
	ClassDB::bind_static_method("UISpring", D_METHOD("create_preset", "preset"), &UISpring::create_preset, DEFVAL(PRESET_SNAPPY));

	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "response", PROPERTY_HINT_RANGE, "0.05,2.0,0.01,suffix:s"), "set_response", "get_response");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "damping_ratio", PROPERTY_HINT_RANGE, "0.1,2.0,0.01"), "set_damping_ratio", "get_damping_ratio");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "mass", PROPERTY_HINT_RANGE, "0.1,10.0,0.05"), "set_mass", "get_mass");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "settle_epsilon", PROPERTY_HINT_RANGE, "0.0001,0.1,0.0001"), "set_settle_epsilon", "get_settle_epsilon");

	BIND_ENUM_CONSTANT(PRESET_SMOOTH);
	BIND_ENUM_CONSTANT(PRESET_SNAPPY);
	BIND_ENUM_CONSTANT(PRESET_BOUNCY);
	BIND_ENUM_CONSTANT(PRESET_GENTLE);
}

UISpring::UISpring(float p_response, float p_damping_ratio, float p_mass) {
	response = MAX(0.02f, p_response);
	damping_ratio = CLAMP(p_damping_ratio, 0.05f, 4.0f);
	mass = MAX(0.05f, p_mass);
}
