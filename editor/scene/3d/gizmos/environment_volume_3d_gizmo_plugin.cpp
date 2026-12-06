/**************************************************************************/
/*  environment_volume_3d_gizmo_plugin.cpp                                */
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

#include "environment_volume_3d_gizmo_plugin.h"

#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/scene/3d/gizmos/gizmo_3d_helper.h"
#include "scene/3d/environment_volume_3d.h"

namespace {

static void _append_box_edges(Vector<Vector3> &r_lines, const Vector3 &p_size) {
	AABB aabb(-p_size * 0.5f, p_size);
	for (int i = 0; i < 12; i++) {
		Vector3 a, b;
		aabb.get_edge(i, a, b);
		r_lines.push_back(a);
		r_lines.push_back(b);
	}
}

static void _append_sphere_rings(Vector<Vector3> &r_lines, float p_radius, int p_segments = 48) {
	for (int i = 0; i < p_segments; i++) {
		float a0 = (float(i) / float(p_segments)) * float(Math::TAU);
		float a1 = (float(i + 1) / float(p_segments)) * float(Math::TAU);
		float c0 = Math::cos(a0) * p_radius;
		float s0 = Math::sin(a0) * p_radius;
		float c1 = Math::cos(a1) * p_radius;
		float s1 = Math::sin(a1) * p_radius;

		// XY ring
		r_lines.push_back(Vector3(c0, s0, 0.0f));
		r_lines.push_back(Vector3(c1, s1, 0.0f));
		// XZ ring
		r_lines.push_back(Vector3(c0, 0.0f, s0));
		r_lines.push_back(Vector3(c1, 0.0f, s1));
		// YZ ring
		r_lines.push_back(Vector3(0.0f, c0, s0));
		r_lines.push_back(Vector3(0.0f, c1, s1));
	}
}

} // namespace

EnvironmentVolume3DGizmoPlugin::EnvironmentVolume3DGizmoPlugin() {
	helper.instantiate();

	create_material("env_volume_inner", Color(0.45f, 0.85f, 1.0f, 0.85f));
	create_material("env_volume_blend", Color(1.0f, 0.78f, 0.35f, 0.45f));

	create_icon_material("env_volume_icon", EditorNode::get_singleton()->get_editor_theme()->get_icon(SNAME("WorldEnvironment"), EditorStringName(EditorIcons)));
	create_handle_material("handles");
}

bool EnvironmentVolume3DGizmoPlugin::has_gizmo(Node3D *p_spatial) {
	return Object::cast_to<EnvironmentVolume3D>(p_spatial) != nullptr;
}

String EnvironmentVolume3DGizmoPlugin::get_gizmo_name() const {
	return "EnvironmentVolume3D";
}

int EnvironmentVolume3DGizmoPlugin::get_priority() const {
	return -1;
}

String EnvironmentVolume3DGizmoPlugin::get_handle_name(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary) const {
	return helper->box_get_handle_name(p_id);
}

Variant EnvironmentVolume3DGizmoPlugin::get_handle_value(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary) const {
	EnvironmentVolume3D *vol = Object::cast_to<EnvironmentVolume3D>(p_gizmo->get_node_3d());
	return vol ? Variant(vol->get_size()) : Variant(Vector3());
}

void EnvironmentVolume3DGizmoPlugin::begin_handle_action(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary) {
	helper->initialize_handle_action(get_handle_value(p_gizmo, p_id, p_secondary), p_gizmo->get_node_3d()->get_global_transform());
}

void EnvironmentVolume3DGizmoPlugin::set_handle(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary, Camera3D *p_camera, const Point2 &p_point) {
	EnvironmentVolume3D *vol = Object::cast_to<EnvironmentVolume3D>(p_gizmo->get_node_3d());
	if (!vol || vol->get_shape() != EnvironmentVolume3D::SHAPE_BOX || vol->is_global()) {
		return;
	}

	Vector3 sg[2];
	helper->get_segment(p_camera, p_point, sg);

	Vector3 size = vol->get_size();
	Vector3 position;
	helper->box_set_handle(sg, p_id, size, position);
	vol->set_size(size);
	vol->set_global_position(position);
}

void EnvironmentVolume3DGizmoPlugin::commit_handle(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary, const Variant &p_restore, bool p_cancel) {
	helper->box_commit_handle(TTR("Change EnvironmentVolume3D Size"), p_cancel, p_gizmo->get_node_3d());
}

void EnvironmentVolume3DGizmoPlugin::redraw(EditorNode3DGizmo *p_gizmo) {
	p_gizmo->clear();

	EnvironmentVolume3D *vol = Object::cast_to<EnvironmentVolume3D>(p_gizmo->get_node_3d());
	if (!vol) {
		return;
	}

	if (!vol->is_global()) {
		Vector<Vector3> inner_lines;
		Vector<Vector3> blend_lines;
		const float bd = vol->get_blend_distance();

		if (vol->get_shape() == EnvironmentVolume3D::SHAPE_BOX) {
			const Vector3 size = vol->get_size();
			_append_box_edges(inner_lines, size);
			if (p_gizmo->is_selected() && bd > CMP_EPSILON) {
				_append_box_edges(blend_lines, size + Vector3(bd, bd, bd) * 2.0f);
			}
		} else {
			const float radius = vol->get_radius();
			_append_sphere_rings(inner_lines, radius);
			if (p_gizmo->is_selected() && bd > CMP_EPSILON) {
				_append_sphere_rings(blend_lines, radius + bd);
			}
		}

		p_gizmo->add_lines(inner_lines, get_material("env_volume_inner", p_gizmo));
		p_gizmo->add_collision_segments(inner_lines);

		if (!blend_lines.is_empty()) {
			p_gizmo->add_lines(blend_lines, get_material("env_volume_blend", p_gizmo));
		}

		if (p_gizmo->is_selected() && vol->get_shape() == EnvironmentVolume3D::SHAPE_BOX) {
			Vector<Vector3> handles = helper->box_get_handles(vol->get_size());
			p_gizmo->add_handles(handles, get_material("handles"));
		}
	}

	Ref<Material> icon = get_material("env_volume_icon", p_gizmo);
	p_gizmo->add_unscaled_billboard(icon, 0.05);
}
