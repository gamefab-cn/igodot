/**************************************************************************/
/*  compositor.cpp                                                        */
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

#include "compositor.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "servers/rendering/renderer_rd/storage_rd/render_data_rd.h"
#include "servers/rendering/rendering_server.h"

/* Compositor Effect */

void CompositorEffect::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &CompositorEffect::set_enabled);
	ClassDB::bind_method(D_METHOD("get_enabled"), &CompositorEffect::get_enabled);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "get_enabled");

	ClassDB::bind_method(D_METHOD("set_effect_callback_type", "effect_callback_type"), &CompositorEffect::set_effect_callback_type);
	ClassDB::bind_method(D_METHOD("get_effect_callback_type"), &CompositorEffect::get_effect_callback_type);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "effect_callback_type", PROPERTY_HINT_ENUM, "Pre Opaque,Post Opaque,Post Sky,Pre Transparent,Post Transparent"), "set_effect_callback_type", "get_effect_callback_type");

	ClassDB::bind_method(D_METHOD("set_access_resolved_color", "enable"), &CompositorEffect::set_access_resolved_color);
	ClassDB::bind_method(D_METHOD("get_access_resolved_color"), &CompositorEffect::get_access_resolved_color);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "access_resolved_color"), "set_access_resolved_color", "get_access_resolved_color");

	ClassDB::bind_method(D_METHOD("set_access_resolved_depth", "enable"), &CompositorEffect::set_access_resolved_depth);
	ClassDB::bind_method(D_METHOD("get_access_resolved_depth"), &CompositorEffect::get_access_resolved_depth);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "access_resolved_depth"), "set_access_resolved_depth", "get_access_resolved_depth");

	ClassDB::bind_method(D_METHOD("set_needs_motion_vectors", "enable"), &CompositorEffect::set_needs_motion_vectors);
	ClassDB::bind_method(D_METHOD("get_needs_motion_vectors"), &CompositorEffect::get_needs_motion_vectors);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "needs_motion_vectors"), "set_needs_motion_vectors", "get_needs_motion_vectors");

	ClassDB::bind_method(D_METHOD("set_needs_normal_roughness", "enable"), &CompositorEffect::set_needs_normal_roughness);
	ClassDB::bind_method(D_METHOD("get_needs_normal_roughness"), &CompositorEffect::get_needs_normal_roughness);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "needs_normal_roughness"), "set_needs_normal_roughness", "get_needs_normal_roughness");

	ClassDB::bind_method(D_METHOD("set_needs_separate_specular", "enable"), &CompositorEffect::set_needs_separate_specular);
	ClassDB::bind_method(D_METHOD("get_needs_separate_specular"), &CompositorEffect::get_needs_separate_specular);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "needs_separate_specular"), "set_needs_separate_specular", "get_needs_separate_specular");

	BIND_ENUM_CONSTANT(EFFECT_CALLBACK_TYPE_PRE_OPAQUE)
	BIND_ENUM_CONSTANT(EFFECT_CALLBACK_TYPE_POST_OPAQUE)
	BIND_ENUM_CONSTANT(EFFECT_CALLBACK_TYPE_POST_SKY)
	BIND_ENUM_CONSTANT(EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT)
	BIND_ENUM_CONSTANT(EFFECT_CALLBACK_TYPE_POST_TRANSPARENT)
	BIND_ENUM_CONSTANT(EFFECT_CALLBACK_TYPE_MAX)

	GDVIRTUAL_BIND(_render_callback, "effect_callback_type", "render_data");
}

void CompositorEffect::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == "access_resolved_color") {
		if (effect_callback_type == EFFECT_CALLBACK_TYPE_POST_TRANSPARENT) {
			p_property.usage = PROPERTY_USAGE_NONE;
		}
	} else if (p_property.name == "access_resolved_depth") {
		if (effect_callback_type == EFFECT_CALLBACK_TYPE_POST_TRANSPARENT) {
			p_property.usage = PROPERTY_USAGE_NONE;
		}
	} else if (p_property.name == "needs_separate_specular") {
		if (effect_callback_type != EFFECT_CALLBACK_TYPE_POST_SKY) {
			p_property.usage = PROPERTY_USAGE_NONE;
		}
	}
}

void CompositorEffect::_call_render_callback(int p_effect_callback_type, const RenderData *p_render_data) {
	GDVIRTUAL_CALL(_render_callback, p_effect_callback_type, p_render_data);
}

void CompositorEffect::set_enabled(bool p_enabled) {
	enabled = p_enabled;
	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_enabled(rid, enabled);
	}
}

bool CompositorEffect::get_enabled() const {
	return enabled;
}

void CompositorEffect::set_effect_callback_type(EffectCallbackType p_callback_type) {
	effect_callback_type = p_callback_type;
	notify_property_list_changed();

	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_callback(rid, RSE::CompositorEffectCallbackType(effect_callback_type), callable_mp(this, &CompositorEffect::_call_render_callback));
	}
}

CompositorEffect::EffectCallbackType CompositorEffect::get_effect_callback_type() const {
	return effect_callback_type;
}

void CompositorEffect::set_access_resolved_color(bool p_enabled) {
	access_resolved_color = p_enabled;
	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_flag(rid, RSE::CompositorEffectFlags::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_COLOR, access_resolved_color);
	}
}

bool CompositorEffect::get_access_resolved_color() const {
	return access_resolved_color;
}

void CompositorEffect::set_access_resolved_depth(bool p_enabled) {
	access_resolved_depth = p_enabled;
	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_flag(rid, RSE::CompositorEffectFlags::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_DEPTH, access_resolved_depth);
	}
}

bool CompositorEffect::get_access_resolved_depth() const {
	return access_resolved_depth;
}

void CompositorEffect::set_needs_motion_vectors(bool p_enabled) {
	needs_motion_vectors = p_enabled;
	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_flag(rid, RSE::CompositorEffectFlags::COMPOSITOR_EFFECT_FLAG_NEEDS_MOTION_VECTORS, needs_motion_vectors);
	}
}

bool CompositorEffect::get_needs_motion_vectors() const {
	return needs_motion_vectors;
}

void CompositorEffect::set_needs_normal_roughness(bool p_enabled) {
	needs_normal_roughness = p_enabled;
	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_flag(rid, RSE::CompositorEffectFlags::COMPOSITOR_EFFECT_FLAG_NEEDS_ROUGHNESS, needs_normal_roughness);
	}
}

bool CompositorEffect::get_needs_normal_roughness() const {
	return needs_normal_roughness;
}

void CompositorEffect::set_needs_separate_specular(bool p_enabled) {
	needs_separate_specular = p_enabled;
	if (rid.is_valid()) {
		RenderingServer *rs = RenderingServer::get_singleton();
		ERR_FAIL_NULL(rs);
		rs->compositor_effect_set_flag(rid, RSE::CompositorEffectFlags::COMPOSITOR_EFFECT_FLAG_NEEDS_SEPARATE_SPECULAR, needs_separate_specular);
	}
}

bool CompositorEffect::get_needs_separate_specular() const {
	return needs_separate_specular;
}

CompositorEffect::CompositorEffect() {
	RenderingServer *rs = RenderingServer::get_singleton();
	if (rs != nullptr) {
		rid = rs->compositor_effect_create();
		rs->compositor_effect_set_callback(rid, RSE::CompositorEffectCallbackType(effect_callback_type), callable_mp(this, &CompositorEffect::_call_render_callback));
	}
}

CompositorEffect::~CompositorEffect() {
	RenderingServer *rs = RenderingServer::get_singleton();
	if (rs != nullptr && rid.is_valid()) {
		rs->free_rid(rid);
	}
}

/* Compositor */

void Compositor::_bind_methods() {
	// compositor effects
	ClassDB::bind_method(D_METHOD("set_compositor_effects", "compositor_effects"), &Compositor::set_compositor_effects);
	ClassDB::bind_method(D_METHOD("get_compositor_effects"), &Compositor::get_compositor_effects);

	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "compositor_effects", PROPERTY_HINT_ARRAY_TYPE, MAKE_RESOURCE_TYPE_HINT("CompositorEffect")), "set_compositor_effects", "get_compositor_effects");
}

Compositor::Compositor() {
	RenderingServer *rs = RenderingServer::get_singleton();
	if (rs != nullptr) {
		compositor = rs->compositor_create();
	}
}

Compositor::~Compositor() {
	RenderingServer *rs = RenderingServer::get_singleton();
	if (rs != nullptr && compositor.is_valid()) {
		rs->free_rid(compositor);
	}
}

// Compositor effects
void Compositor::set_compositor_effects(const TypedArray<CompositorEffect> &p_compositor_effects) {
	Array effect_rids;
	effects.clear();

	for (int i = 0; i < p_compositor_effects.size(); i++) {
		// Cast to proper ref, if our object isn't a CompositorEffect resource this will be an empty Ref.
		Ref<CompositorEffect> compositor_effect = p_compositor_effects[i];

		// We add the effect even if this is an empty Ref, this allows the UI to add new entries.
		effects.push_back(compositor_effect);

		// But we only add a rid for valid Refs
		if (compositor_effect.is_valid()) {
			RID rid = compositor_effect->get_rid();
			effect_rids.push_back(rid);
		}
	}

	RenderingServer::get_singleton()->compositor_set_compositor_effects(compositor, effect_rids);
}

TypedArray<CompositorEffect> Compositor::get_compositor_effects() const {
	TypedArray<CompositorEffect> arr;

	for (uint32_t i = 0; i < effects.size(); i++) {
		arr.push_back(effects[i]);
	}

	return arr;
}

/* CompositorGeometryPass */

void CompositorGeometryPass::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_pass_name", "name"), &CompositorGeometryPass::set_pass_name);
	ClassDB::bind_method(D_METHOD("get_pass_name"), &CompositorGeometryPass::get_pass_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "pass_name"), "set_pass_name", "get_pass_name");

	ClassDB::bind_method(D_METHOD("set_cull_mask", "mask"), &CompositorGeometryPass::set_cull_mask);
	ClassDB::bind_method(D_METHOD("get_cull_mask"), &CompositorGeometryPass::get_cull_mask);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cull_mask", PROPERTY_HINT_LAYERS_3D_RENDER), "set_cull_mask", "get_cull_mask");

	ClassDB::bind_method(D_METHOD("set_render_queue", "queue"), &CompositorGeometryPass::set_render_queue);
	ClassDB::bind_method(D_METHOD("get_render_queue"), &CompositorGeometryPass::get_render_queue);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "render_queue", PROPERTY_HINT_ENUM, "Opaque,Transparent,Both"), "set_render_queue", "get_render_queue");

	ClassDB::bind_method(D_METHOD("set_pass_mode", "mode"), &CompositorGeometryPass::set_pass_mode);
	ClassDB::bind_method(D_METHOD("get_pass_mode"), &CompositorGeometryPass::get_pass_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "pass_mode", PROPERTY_HINT_ENUM, "Color,Depth,Depth Normal Roughness,Material"), "set_pass_mode", "get_pass_mode");

	ClassDB::bind_method(D_METHOD("set_override_material", "material"), &CompositorGeometryPass::set_override_material);
	ClassDB::bind_method(D_METHOD("get_override_material"), &CompositorGeometryPass::get_override_material);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "override_material", PROPERTY_HINT_RESOURCE_TYPE, "BaseMaterial3D,ShaderMaterial"), "set_override_material", "get_override_material");

	ClassDB::bind_method(D_METHOD("set_transient_color_name", "name"), &CompositorGeometryPass::set_transient_color_name);
	ClassDB::bind_method(D_METHOD("get_transient_color_name"), &CompositorGeometryPass::get_transient_color_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "transient_color_name"), "set_transient_color_name", "get_transient_color_name");

	ClassDB::bind_method(D_METHOD("set_transient_color_format", "format"), &CompositorGeometryPass::set_transient_color_format);
	ClassDB::bind_method(D_METHOD("get_transient_color_format"), &CompositorGeometryPass::get_transient_color_format);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "transient_color_format"), "set_transient_color_format", "get_transient_color_format");

	ClassDB::bind_method(D_METHOD("set_resolution_scale", "scale"), &CompositorGeometryPass::set_resolution_scale);
	ClassDB::bind_method(D_METHOD("get_resolution_scale"), &CompositorGeometryPass::get_resolution_scale);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "resolution_scale", PROPERTY_HINT_RANGE, "0.125,2.0,0.05"), "set_resolution_scale", "get_resolution_scale");

	ClassDB::bind_method(D_METHOD("set_use_scene_depth", "use"), &CompositorGeometryPass::set_use_scene_depth);
	ClassDB::bind_method(D_METHOD("get_use_scene_depth"), &CompositorGeometryPass::get_use_scene_depth);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_scene_depth"), "set_use_scene_depth", "get_use_scene_depth");

	ClassDB::bind_method(D_METHOD("set_clear_color", "clear"), &CompositorGeometryPass::set_clear_color);
	ClassDB::bind_method(D_METHOD("get_clear_color"), &CompositorGeometryPass::get_clear_color);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clear_color"), "set_clear_color", "get_clear_color");

	ClassDB::bind_method(D_METHOD("set_clear_color_value", "color"), &CompositorGeometryPass::set_clear_color_value);
	ClassDB::bind_method(D_METHOD("get_clear_color_value"), &CompositorGeometryPass::get_clear_color_value);
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "clear_color_value"), "set_clear_color_value", "get_clear_color_value");

	ClassDB::bind_method(D_METHOD("set_clear_depth", "clear"), &CompositorGeometryPass::set_clear_depth);
	ClassDB::bind_method(D_METHOD("get_clear_depth"), &CompositorGeometryPass::get_clear_depth);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clear_depth"), "set_clear_depth", "get_clear_depth");

	ClassDB::bind_method(D_METHOD("set_clear_depth_value", "depth"), &CompositorGeometryPass::set_clear_depth_value);
	ClassDB::bind_method(D_METHOD("get_clear_depth_value"), &CompositorGeometryPass::get_clear_depth_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "clear_depth_value", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_clear_depth_value", "get_clear_depth_value");

	ClassDB::bind_method(D_METHOD("build_pass_config"), &CompositorGeometryPass::build_pass_config);
}

void CompositorGeometryPass::set_pass_name(const String &p_name) {
	pass_name = p_name;
}

String CompositorGeometryPass::get_pass_name() const {
	return pass_name;
}

void CompositorGeometryPass::set_cull_mask(uint32_t p_mask) {
	cull_mask = p_mask;
}

uint32_t CompositorGeometryPass::get_cull_mask() const {
	return cull_mask;
}

void CompositorGeometryPass::set_render_queue(RenderGraphPassConfig::RenderQueue p_queue) {
	render_queue = p_queue;
}

RenderGraphPassConfig::RenderQueue CompositorGeometryPass::get_render_queue() const {
	return render_queue;
}

void CompositorGeometryPass::set_pass_mode(RenderGraphPassConfig::PassMode p_mode) {
	pass_mode = p_mode;
}

RenderGraphPassConfig::PassMode CompositorGeometryPass::get_pass_mode() const {
	return pass_mode;
}

void CompositorGeometryPass::set_override_material(const Ref<Material> &p_material) {
	override_material = p_material;
}

Ref<Material> CompositorGeometryPass::get_override_material() const {
	return override_material;
}

void CompositorGeometryPass::set_transient_color_name(const StringName &p_name) {
	transient_color_name = p_name;
}

StringName CompositorGeometryPass::get_transient_color_name() const {
	return transient_color_name;
}

void CompositorGeometryPass::set_transient_color_format(RenderingDevice::DataFormat p_format) {
	transient_color_format = p_format;
}

RenderingDevice::DataFormat CompositorGeometryPass::get_transient_color_format() const {
	return transient_color_format;
}

void CompositorGeometryPass::set_resolution_scale(float p_scale) {
	resolution_scale = CLAMP(p_scale, 0.125f, 2.0f);
}

float CompositorGeometryPass::get_resolution_scale() const {
	return resolution_scale;
}

void CompositorGeometryPass::set_use_scene_depth(bool p_use) {
	use_scene_depth = p_use;
}

bool CompositorGeometryPass::get_use_scene_depth() const {
	return use_scene_depth;
}

void CompositorGeometryPass::set_clear_color(bool p_clear) {
	clear_color = p_clear;
}

bool CompositorGeometryPass::get_clear_color() const {
	return clear_color;
}

void CompositorGeometryPass::set_clear_color_value(const Color &p_color) {
	clear_color_value = p_color;
}

Color CompositorGeometryPass::get_clear_color_value() const {
	return clear_color_value;
}

void CompositorGeometryPass::set_clear_depth(bool p_clear) {
	clear_depth = p_clear;
}

bool CompositorGeometryPass::get_clear_depth() const {
	return clear_depth;
}

void CompositorGeometryPass::set_clear_depth_value(float p_depth) {
	clear_depth_value = p_depth;
}

float CompositorGeometryPass::get_clear_depth_value() const {
	return clear_depth_value;
}

Ref<RenderGraphPassConfig> CompositorGeometryPass::build_pass_config() const {
	Ref<RenderGraphPassConfig> cfg;
	cfg.instantiate();
	cfg->set_pass_name(pass_name);
	cfg->set_cull_mask(cull_mask);
	cfg->set_render_queue(render_queue);
	cfg->set_pass_mode(pass_mode);
	cfg->set_override_material(override_material.is_valid() ? override_material->get_rid() : RID());
	cfg->set_transient_color_name(transient_color_name);
	cfg->set_transient_color_format(transient_color_format);
	cfg->set_resolution_scale(resolution_scale);
	cfg->set_use_scene_depth(use_scene_depth);
	cfg->set_clear_color(clear_color);
	cfg->set_clear_color_value(clear_color_value);
	cfg->set_clear_depth(clear_depth);
	cfg->set_clear_depth_value(clear_depth_value);
	return cfg;
}

void CompositorGeometryPass::_call_render_callback(int p_effect_callback_type, const RenderData *p_render_data) {
	const RenderDataRD *rd_data = Object::cast_to<RenderDataRD>(p_render_data);
	if (rd_data != nullptr) {
		if (cached_config.is_null()) {
			cached_config.instantiate();
		}
		cached_config->set_pass_name(pass_name);
		cached_config->set_cull_mask(cull_mask);
		cached_config->set_render_queue(render_queue);
		cached_config->set_pass_mode(pass_mode);
		cached_config->set_override_material(override_material.is_valid() ? override_material->get_rid() : RID());
		cached_config->set_transient_color_name(transient_color_name);
		cached_config->set_transient_color_format(transient_color_format);
		cached_config->set_resolution_scale(resolution_scale);
		cached_config->set_use_scene_depth(use_scene_depth);
		cached_config->set_clear_color(clear_color);
		cached_config->set_clear_color_value(clear_color_value);
		cached_config->set_clear_depth(clear_depth);
		cached_config->set_clear_depth_value(clear_depth_value);
		rd_data->execute_geometry_pass(cached_config);
	}
	// Also allow optional script subclass customization after the declarative geometry pass.
	CompositorEffect::_call_render_callback(p_effect_callback_type, p_render_data);
}

CompositorGeometryPass::CompositorGeometryPass() {
	set_effect_callback_type(EFFECT_CALLBACK_TYPE_POST_OPAQUE);
}
