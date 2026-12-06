/**************************************************************************/
/*  adaptive_probe_volume_editor_plugin.cpp                               */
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

#include "adaptive_probe_volume_editor_plugin.h"

#include "core/object/callable_mp.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "scene/3d/light_3d.h"
#include "scene/3d/world_environment.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/main/scene_tree.h"
#include "scene/resources/environment.h"

namespace {

void apv_find_scene_lighting(Node *p_node, bool &r_found_sun, Vector3 &r_sun_dir, Color &r_sun_color, float &r_sun_energy, bool &r_found_env, Color &r_sky_color, Color &r_ground_color) {
	if (p_node == nullptr) {
		return;
	}
	if (!r_found_sun) {
		if (DirectionalLight3D *dl = Object::cast_to<DirectionalLight3D>(p_node)) {
			if (dl->is_visible_in_tree()) {
				r_found_sun = true;
				r_sun_dir = -dl->get_global_transform().basis.get_column(2).normalized();
				r_sun_color = dl->get_color();
				r_sun_energy = dl->get_param(Light3D::PARAM_ENERGY);
			}
		}
	}
	if (!r_found_env) {
		if (WorldEnvironment *we = Object::cast_to<WorldEnvironment>(p_node)) {
			Ref<Environment> env = we->get_environment();
			if (env.is_valid()) {
				r_found_env = true;
				Color amb = env->get_ambient_light_color() * env->get_ambient_light_energy();
				Color bg = env->get_bg_color() * env->get_bg_energy_multiplier();
				r_sky_color = Color(MAX(amb.r, bg.r * 0.6f), MAX(amb.g, bg.g * 0.6f), MAX(amb.b, bg.b * 0.6f), 1.0f);
				r_ground_color = Color(r_sky_color.r * 0.4f, r_sky_color.g * 0.4f, r_sky_color.b * 0.4f, 1.0f);
			}
		}
	}
	if (r_found_sun && r_found_env) {
		return;
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		apv_find_scene_lighting(p_node->get_child(i), r_found_sun, r_sun_dir, r_sun_color, r_sun_energy, r_found_env, r_sky_color, r_ground_color);
		if (r_found_sun && r_found_env) {
			return;
		}
	}
}

} // namespace

void AdaptiveProbeVolumeEditorPlugin::_build_bricks() {
	if (!apv) {
		return;
	}
	apv->build_from_scene_tree();
	_update_tooltip();
}

void AdaptiveProbeVolumeEditorPlugin::_bake_probes() {
	if (!apv) {
		return;
	}

	bool found_sun = false;
	Vector3 sun_dir = Vector3(-0.4f, -0.8f, -0.4f).normalized();
	Color sun_color = Color(1.0f, 0.96f, 0.90f, 1.0f);
	float sun_energy = 1.0f;

	bool found_env = false;
	Color sky_color = Color(0.42f, 0.56f, 0.78f, 1.0f);
	Color ground_color = Color(0.18f, 0.16f, 0.14f, 1.0f);

	if (get_tree() && get_tree()->get_edited_scene_root()) {
		apv_find_scene_lighting(get_tree()->get_edited_scene_root(), found_sun, sun_dir, sun_color, sun_energy, found_env, sky_color, ground_color);
	}

	if (apv->get_probe_data().is_null() || apv->get_probe_data()->get_brick_count() == 0) {
		apv->build_from_scene_tree();
	}

	StringName scenario = apv->get_active_scenario();
	if (scenario == StringName()) {
		scenario = StringName("Default");
	}
	apv->bake_raytraced_scenario(scenario, sky_color, ground_color, sun_dir, sun_color, sun_energy, 64, 0.5f, 1, true);
	apv->update_streaming(apv->get_global_position(), -1);
	_update_tooltip();
}

void AdaptiveProbeVolumeEditorPlugin::_update_tooltip() {
	if (!apv || !bake_btn) {
		return;
	}
	Ref<AdaptiveProbeVolumeData> probe_data = apv->get_probe_data();
	int bricks = probe_data.is_valid() ? probe_data->get_brick_count() : 0;
	int cells = probe_data.is_valid() ? probe_data->get_cell_count() : 0;
	Dictionary stats = apv->get_last_bake_stats();

	String text = vformat(TTR("Bricks: %d (%d probes across %d cells)"), bricks, bricks * AdaptiveProbeVolumeData::BRICK_PROBE_COUNT, cells);
	if (!stats.is_empty()) {
		text += "\n" + vformat(TTR("Last Bake: %s | %d tris | %.1f ms"), String(stats.get("backend", "n/a")), int(stats.get("triangle_count", 0)), double(stats.get("elapsed_ms", 0.0)));
	}
	if (bake_btn->get_tooltip(Point2()) != text) {
		bake_btn->set_tooltip_text(text);
	}
}

void AdaptiveProbeVolumeEditorPlugin::edit(Object *p_object) {
	AdaptiveProbeVolume3D *node = Object::cast_to<AdaptiveProbeVolume3D>(p_object);
	if (!node) {
		return;
	}
	apv = node;
	_update_tooltip();
}

bool AdaptiveProbeVolumeEditorPlugin::handles(Object *p_object) const {
	return p_object->is_class("AdaptiveProbeVolume3D");
}

void AdaptiveProbeVolumeEditorPlugin::_notification(int p_what) {
	if (p_what == NOTIFICATION_PROCESS) {
		_update_tooltip();
	}
}

void AdaptiveProbeVolumeEditorPlugin::make_visible(bool p_visible) {
	if (p_visible) {
		toolbar_hb->show();
		set_process(true);
		_update_tooltip();
	} else {
		toolbar_hb->hide();
		set_process(false);
	}
}

AdaptiveProbeVolumeEditorPlugin::AdaptiveProbeVolumeEditorPlugin() {
	toolbar_hb = memnew(HBoxContainer);
	toolbar_hb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	toolbar_hb->hide();

	build_btn = memnew(Button);
	build_btn->set_theme_type_variation(SceneStringName(FlatButton));
	build_btn->set_text(TTR("Build APV Bricks"));
	build_btn->connect(SceneStringName(pressed), callable_mp(this, &AdaptiveProbeVolumeEditorPlugin::_build_bricks));
	toolbar_hb->add_child(build_btn);

	bake_btn = memnew(Button);
	bake_btn->set_theme_type_variation(SceneStringName(FlatButton));
	bake_btn->set_button_icon(EditorNode::get_singleton()->get_editor_theme()->get_icon(SNAME("Bake"), EditorStringName(EditorIcons)));
	bake_btn->set_text(TTR("Bake APV Probes"));
	bake_btn->connect(SceneStringName(pressed), callable_mp(this, &AdaptiveProbeVolumeEditorPlugin::_bake_probes));
	toolbar_hb->add_child(bake_btn);

	add_control_to_container(CONTAINER_SPATIAL_EDITOR_MENU, toolbar_hb);
}
