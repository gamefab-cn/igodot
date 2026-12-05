/**************************************************************************/
/*  temporal_upscaler_rd.cpp                                              */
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

#include "temporal_upscaler_rd.h"

#include "core/object/class_db.h"

// TemporalUpscalerParametersRD

void TemporalUpscalerParametersRD::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_internal_size"), &TemporalUpscalerParametersRD::get_internal_size);
	ClassDB::bind_method(D_METHOD("set_internal_size", "size"), &TemporalUpscalerParametersRD::set_internal_size);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2I, "internal_size"), "set_internal_size", "get_internal_size");

	ClassDB::bind_method(D_METHOD("get_target_size"), &TemporalUpscalerParametersRD::get_target_size);
	ClassDB::bind_method(D_METHOD("set_target_size", "size"), &TemporalUpscalerParametersRD::set_target_size);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2I, "target_size"), "set_target_size", "get_target_size");

	ClassDB::bind_method(D_METHOD("get_sharpness"), &TemporalUpscalerParametersRD::get_sharpness);
	ClassDB::bind_method(D_METHOD("set_sharpness", "sharpness"), &TemporalUpscalerParametersRD::set_sharpness);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "sharpness"), "set_sharpness", "get_sharpness");

	ClassDB::bind_method(D_METHOD("get_color"), &TemporalUpscalerParametersRD::get_color);
	ClassDB::bind_method(D_METHOD("set_color", "color"), &TemporalUpscalerParametersRD::set_color);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "color"), "set_color", "get_color");

	ClassDB::bind_method(D_METHOD("get_depth"), &TemporalUpscalerParametersRD::get_depth);
	ClassDB::bind_method(D_METHOD("set_depth", "depth"), &TemporalUpscalerParametersRD::set_depth);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "depth"), "set_depth", "get_depth");

	ClassDB::bind_method(D_METHOD("get_velocity"), &TemporalUpscalerParametersRD::get_velocity);
	ClassDB::bind_method(D_METHOD("set_velocity", "velocity"), &TemporalUpscalerParametersRD::set_velocity);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "velocity"), "set_velocity", "get_velocity");

	ClassDB::bind_method(D_METHOD("get_reactive"), &TemporalUpscalerParametersRD::get_reactive);
	ClassDB::bind_method(D_METHOD("set_reactive", "reactive"), &TemporalUpscalerParametersRD::set_reactive);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "reactive"), "set_reactive", "get_reactive");

	ClassDB::bind_method(D_METHOD("get_exposure"), &TemporalUpscalerParametersRD::get_exposure);
	ClassDB::bind_method(D_METHOD("set_exposure", "exposure"), &TemporalUpscalerParametersRD::set_exposure);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "exposure"), "set_exposure", "get_exposure");

	ClassDB::bind_method(D_METHOD("get_output"), &TemporalUpscalerParametersRD::get_output);
	ClassDB::bind_method(D_METHOD("set_output", "output"), &TemporalUpscalerParametersRD::set_output);
	ADD_PROPERTY(PropertyInfo(Variant::RID, "output"), "set_output", "get_output");

	ClassDB::bind_method(D_METHOD("get_z_near"), &TemporalUpscalerParametersRD::get_z_near);
	ClassDB::bind_method(D_METHOD("set_z_near", "z_near"), &TemporalUpscalerParametersRD::set_z_near);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "z_near"), "set_z_near", "get_z_near");

	ClassDB::bind_method(D_METHOD("get_z_far"), &TemporalUpscalerParametersRD::get_z_far);
	ClassDB::bind_method(D_METHOD("set_z_far", "z_far"), &TemporalUpscalerParametersRD::set_z_far);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "z_far"), "set_z_far", "get_z_far");

	ClassDB::bind_method(D_METHOD("get_fovy"), &TemporalUpscalerParametersRD::get_fovy);
	ClassDB::bind_method(D_METHOD("set_fovy", "fovy"), &TemporalUpscalerParametersRD::set_fovy);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fovy"), "set_fovy", "get_fovy");

	ClassDB::bind_method(D_METHOD("get_jitter"), &TemporalUpscalerParametersRD::get_jitter);
	ClassDB::bind_method(D_METHOD("set_jitter", "jitter"), &TemporalUpscalerParametersRD::set_jitter);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "jitter"), "set_jitter", "get_jitter");

	ClassDB::bind_method(D_METHOD("get_delta_time"), &TemporalUpscalerParametersRD::get_delta_time);
	ClassDB::bind_method(D_METHOD("set_delta_time", "delta_time"), &TemporalUpscalerParametersRD::set_delta_time);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "delta_time"), "set_delta_time", "get_delta_time");

	ClassDB::bind_method(D_METHOD("get_view_index"), &TemporalUpscalerParametersRD::get_view_index);
	ClassDB::bind_method(D_METHOD("set_view_index", "view_index"), &TemporalUpscalerParametersRD::set_view_index);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "view_index"), "set_view_index", "get_view_index");

	ClassDB::bind_method(D_METHOD("get_reset_accumulation"), &TemporalUpscalerParametersRD::get_reset_accumulation);
	ClassDB::bind_method(D_METHOD("set_reset_accumulation", "reset"), &TemporalUpscalerParametersRD::set_reset_accumulation);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "reset_accumulation"), "set_reset_accumulation", "get_reset_accumulation");

	ClassDB::bind_method(D_METHOD("get_reprojection"), &TemporalUpscalerParametersRD::get_reprojection);
	ClassDB::bind_method(D_METHOD("set_reprojection", "reprojection"), &TemporalUpscalerParametersRD::set_reprojection);
	ADD_PROPERTY(PropertyInfo(Variant::PROJECTION, "reprojection"), "set_reprojection", "get_reprojection");
}

// TemporalUpscalerRD

Mutex TemporalUpscalerRD::registry_mutex;
Ref<TemporalUpscalerRD> TemporalUpscalerRD::external_upscaler;
std::atomic<uint64_t> TemporalUpscalerRD::reset_generation{ 0 };

void TemporalUpscalerRD::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_upscaler_name"), &TemporalUpscalerRD::get_upscaler_name);
	ClassDB::bind_method(D_METHOD("is_available"), &TemporalUpscalerRD::is_available);
	ClassDB::bind_method(D_METHOD("get_jitter_phase_count", "internal_size", "target_size"), &TemporalUpscalerRD::get_jitter_phase_count);
	ClassDB::bind_method(D_METHOD("upscale", "params"), &TemporalUpscalerRD::upscale);
	ClassDB::bind_method(D_METHOD("reset_history"), &TemporalUpscalerRD::reset_history);

	ClassDB::bind_static_method("TemporalUpscalerRD", D_METHOD("register_external_upscaler", "upscaler"), &TemporalUpscalerRD::register_external_upscaler);
	ClassDB::bind_static_method("TemporalUpscalerRD", D_METHOD("unregister_external_upscaler", "upscaler"), &TemporalUpscalerRD::unregister_external_upscaler);
	ClassDB::bind_static_method("TemporalUpscalerRD", D_METHOD("get_external_upscaler"), &TemporalUpscalerRD::get_external_upscaler);
	ClassDB::bind_static_method("TemporalUpscalerRD", D_METHOD("request_reset_accumulation"), &TemporalUpscalerRD::request_reset_accumulation);

	GDVIRTUAL_BIND(_get_upscaler_name);
	GDVIRTUAL_BIND(_is_available);
	GDVIRTUAL_BIND(_get_jitter_phase_count, "internal_size", "target_size");
	GDVIRTUAL_BIND(_upscale, "params");
	GDVIRTUAL_BIND(_reset_history);
}

String TemporalUpscalerRD::get_upscaler_name() const {
	String ret;
	if (GDVIRTUAL_CALL(_get_upscaler_name, ret)) {
		return ret;
	}
	return String();
}

bool TemporalUpscalerRD::is_available() const {
	bool ret = false;
	if (GDVIRTUAL_CALL(_is_available, ret)) {
		return ret;
	}
	return false;
}

int TemporalUpscalerRD::get_jitter_phase_count(const Vector2i &p_internal_size, const Vector2i &p_target_size) const {
	int ret = 0;
	if (GDVIRTUAL_CALL(_get_jitter_phase_count, p_internal_size, p_target_size, ret)) {
		return ret;
	}
	return 0;
}

void TemporalUpscalerRD::upscale(const Ref<TemporalUpscalerParametersRD> &p_params) {
	GDVIRTUAL_CALL(_upscale, p_params);
}

void TemporalUpscalerRD::reset_history() {
	GDVIRTUAL_CALL(_reset_history);
}

void TemporalUpscalerRD::register_external_upscaler(const Ref<TemporalUpscalerRD> &p_upscaler) {
	MutexLock lock(registry_mutex);
	external_upscaler = p_upscaler;
	reset_generation.fetch_add(1, std::memory_order_release);
}

void TemporalUpscalerRD::unregister_external_upscaler(const Ref<TemporalUpscalerRD> &p_upscaler) {
	MutexLock lock(registry_mutex);
	if (external_upscaler == p_upscaler) {
		external_upscaler.unref();
		reset_generation.fetch_add(1, std::memory_order_release);
	}
}

Ref<TemporalUpscalerRD> TemporalUpscalerRD::get_external_upscaler() {
	MutexLock lock(registry_mutex);
	return external_upscaler;
}

void TemporalUpscalerRD::clear_external_upscaler() {
	MutexLock lock(registry_mutex);
	external_upscaler.unref();
}

void TemporalUpscalerRD::request_reset_accumulation() {
	reset_generation.fetch_add(1, std::memory_order_release);
}

uint64_t TemporalUpscalerRD::get_reset_accumulation_generation() {
	return reset_generation.load(std::memory_order_acquire);
}
