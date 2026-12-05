/**************************************************************************/
/*  ui_spring.h                                                           */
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

#include "core/io/resource.h"

class UISpring : public Resource {
	GDCLASS(UISpring, Resource);

public:
	enum Preset {
		PRESET_SMOOTH,
		PRESET_SNAPPY,
		PRESET_BOUNCY,
		PRESET_GENTLE,
	};

private:
	float response = 0.35f;
	float damping_ratio = 0.86f;
	float mass = 1.0f;
	float settle_epsilon = 0.001f;

protected:
	static void _bind_methods();

public:
	void set_response(float p_response);
	float get_response() const;

	void set_damping_ratio(float p_damping_ratio);
	float get_damping_ratio() const;

	void set_mass(float p_mass);
	float get_mass() const;

	void set_settle_epsilon(float p_epsilon);
	float get_settle_epsilon() const;

	float get_stiffness() const;
	float get_damping() const;

	// Closed-form analytical spring step. Returns true if settled at target.
	bool step_scalar(float &r_value, float &r_velocity, float p_target, float p_dt) const;
	bool step_vector2(Vector2 &r_value, Vector2 &r_velocity, const Vector2 &p_target, float p_dt) const;
	bool step_color(Color &r_value, Color &r_velocity, const Color &p_target, float p_dt) const;

	// Script-friendly stateless evaluation returning Vector2(new_value, new_velocity).
	Vector2 evaluate_step(float p_value, float p_velocity, float p_target, float p_dt) const;

	// iOS Fluid Interfaces kinematics helpers.
	static float project_deceleration(float p_velocity, float p_deceleration_rate = 0.998f);
	static float rubber_band(float p_offset, float p_dimension, float p_coefficient = 0.55f);
	static float eval_cubic_bezier(float p_t, float p_x1 = 0.25f, float p_y1 = 0.1f, float p_x2 = 0.25f, float p_y2 = 1.0f);

	static Ref<UISpring> create_preset(Preset p_preset = PRESET_SNAPPY);

	UISpring(float p_response = 0.35f, float p_damping_ratio = 0.86f, float p_mass = 1.0f);
};

VARIANT_ENUM_CAST(UISpring::Preset);
