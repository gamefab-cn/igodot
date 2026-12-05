/**************************************************************************/
/*  temporal_upscaler_rd.h                                                */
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

#include "core/math/projection.h"
#include "core/math/vector2.h"
#include "core/math/vector2i.h"
#include "core/object/gdvirtual.gen.h"
#include "core/object/ref_counted.h"
#include "core/os/mutex.h"
#include "core/string/ustring.h"
#include "core/templates/rid.h"

#include <atomic>

class TemporalUpscalerParametersRD : public RefCounted {
	GDCLASS(TemporalUpscalerParametersRD, RefCounted);

private:
	Vector2i internal_size;
	Vector2i target_size;
	float sharpness = 0.0f;
	RID color;
	RID depth;
	RID velocity;
	RID reactive;
	RID exposure;
	RID output;
	float z_near = 0.05f;
	float z_far = 4000.0f;
	float fovy = 0.0f;
	Vector2 jitter;
	float delta_time = 0.0f;
	uint32_t view_index = 0;
	bool reset_accumulation = false;
	Projection reprojection;

protected:
	static void _bind_methods();

public:
	Vector2i get_internal_size() const { return internal_size; }
	void set_internal_size(const Vector2i &p_size) { internal_size = p_size; }

	Vector2i get_target_size() const { return target_size; }
	void set_target_size(const Vector2i &p_size) { target_size = p_size; }

	float get_sharpness() const { return sharpness; }
	void set_sharpness(float p_sharpness) { sharpness = p_sharpness; }

	RID get_color() const { return color; }
	void set_color(const RID &p_color) { color = p_color; }

	RID get_depth() const { return depth; }
	void set_depth(const RID &p_depth) { depth = p_depth; }

	RID get_velocity() const { return velocity; }
	void set_velocity(const RID &p_velocity) { velocity = p_velocity; }

	RID get_reactive() const { return reactive; }
	void set_reactive(const RID &p_reactive) { reactive = p_reactive; }

	RID get_exposure() const { return exposure; }
	void set_exposure(const RID &p_exposure) { exposure = p_exposure; }

	RID get_output() const { return output; }
	void set_output(const RID &p_output) { output = p_output; }

	float get_z_near() const { return z_near; }
	void set_z_near(float p_z_near) { z_near = p_z_near; }

	float get_z_far() const { return z_far; }
	void set_z_far(float p_z_far) { z_far = p_z_far; }

	float get_fovy() const { return fovy; }
	void set_fovy(float p_fovy) { fovy = p_fovy; }

	Vector2 get_jitter() const { return jitter; }
	void set_jitter(const Vector2 &p_jitter) { jitter = p_jitter; }

	float get_delta_time() const { return delta_time; }
	void set_delta_time(float p_delta_time) { delta_time = p_delta_time; }

	uint32_t get_view_index() const { return view_index; }
	void set_view_index(uint32_t p_view_index) { view_index = p_view_index; }

	bool get_reset_accumulation() const { return reset_accumulation; }
	void set_reset_accumulation(bool p_reset) { reset_accumulation = p_reset; }

	Projection get_reprojection() const { return reprojection; }
	void set_reprojection(const Projection &p_reprojection) { reprojection = p_reprojection; }
};

// Pluggable temporal upscaler interface allowing external C++ / GDExtension backends
// (NVIDIA DLSS, Intel XeSS, AMD FSR 3) to replace the built-in FSR2 pass in Forward+.
class TemporalUpscalerRD : public RefCounted {
	GDCLASS(TemporalUpscalerRD, RefCounted);

private:
	static Mutex registry_mutex;
	static Ref<TemporalUpscalerRD> external_upscaler;
	static std::atomic<uint64_t> reset_generation;

protected:
	static void _bind_methods();

	GDVIRTUAL0RC(String, _get_upscaler_name)
	GDVIRTUAL0RC(bool, _is_available)
	GDVIRTUAL2RC(int, _get_jitter_phase_count, Vector2i, Vector2i)
	GDVIRTUAL1(_upscale, Ref<TemporalUpscalerParametersRD>)
	GDVIRTUAL0(_reset_history)

public:
	virtual ~TemporalUpscalerRD() = default;

	virtual String get_upscaler_name() const;
	virtual bool is_available() const;
	virtual int get_jitter_phase_count(const Vector2i &p_internal_size, const Vector2i &p_target_size) const;
	virtual void upscale(const Ref<TemporalUpscalerParametersRD> &p_params);
	virtual void reset_history();

	static void register_external_upscaler(const Ref<TemporalUpscalerRD> &p_upscaler);
	static void unregister_external_upscaler(const Ref<TemporalUpscalerRD> &p_upscaler);
	static Ref<TemporalUpscalerRD> get_external_upscaler();
	static void clear_external_upscaler();

	static void request_reset_accumulation();
	static uint64_t get_reset_accumulation_generation();
};
