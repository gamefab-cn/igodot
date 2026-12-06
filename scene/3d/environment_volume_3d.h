/**************************************************************************/
/*  environment_volume_3d.h                                               */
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

#include "core/variant/typed_array.h"
#include "scene/3d/node_3d.h"
#include "scene/resources/environment.h"

class EnvironmentVolume3D : public Node3D {
	GDCLASS(EnvironmentVolume3D, Node3D);

public:
	enum Shape {
		SHAPE_BOX,
		SHAPE_SPHERE,
	};

private:
	Ref<Environment> environment;
	Shape shape = SHAPE_BOX;
	Vector3 size = Vector3(4.0f, 4.0f, 4.0f);
	float radius = 2.0f;
	int priority = 0;
	float blend_distance = 1.0f;
	float weight = 1.0f;
	bool global = false;
	bool enabled = true;

	StringName volume_group_name;
	Ref<Environment> blended_environment;
	bool override_active = false;

	void _enter_volume_group();
	void _exit_volume_group();
	void _restore_base_environment();
	void _update_scenario_environment();

protected:
	void _notification(int p_what);
	void _validate_property(PropertyInfo &p_property) const;
	static void _bind_methods();

public:
	void set_environment(const Ref<Environment> &p_environment);
	Ref<Environment> get_environment() const;

	void set_shape(Shape p_shape);
	Shape get_shape() const;

	void set_size(const Vector3 &p_size);
	Vector3 get_size() const;

	void set_radius(float p_radius);
	float get_radius() const;

	void set_priority(int p_priority);
	int get_priority() const;

	void set_blend_distance(float p_distance);
	float get_blend_distance() const;

	void set_weight(float p_weight);
	float get_weight() const;

	void set_global(bool p_global);
	bool is_global() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	float compute_signed_distance(const Vector3 &p_world_position) const;
	float evaluate_weight(const Vector3 &p_world_position) const;

	static Ref<Environment> evaluate_blended_environment(
			const Vector3 &p_world_position,
			const Ref<Environment> &p_base_environment,
			const TypedArray<EnvironmentVolume3D> &p_volumes,
			const Ref<Environment> &p_target_environment = Ref<Environment>());

	PackedStringArray get_configuration_warnings() const override;

	EnvironmentVolume3D();
};

VARIANT_ENUM_CAST(EnvironmentVolume3D::Shape);
