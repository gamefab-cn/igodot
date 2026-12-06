/**************************************************************************/
/*  adaptive_probe_volume_gizmo_plugin.cpp                                */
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

#include "adaptive_probe_volume_gizmo_plugin.h"

#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/scene/3d/gizmos/gizmo_3d_helper.h"
#include "scene/3d/adaptive_probe_volume_3d.h"

AdaptiveProbeVolumeGizmoPlugin::AdaptiveProbeVolumeGizmoPlugin() {
	helper.instantiate();

	create_material("apv_bounds_material", Color(0.25f, 0.88f, 1.0f, 0.9f));
	create_material("apv_brick_l0", Color(0.20f, 0.95f, 1.0f, 0.35f));
	create_material("apv_brick_l1", Color(0.30f, 0.92f, 0.55f, 0.28f));
	create_material("apv_brick_l2", Color(1.0f, 0.80f, 0.30f, 0.22f));
	create_material("apv_probe_valid", Color(0.25f, 1.0f, 0.45f, 0.75f));
	create_material("apv_probe_invalid", Color(1.0f, 0.25f, 0.20f, 0.85f));
	create_material("apv_stream_radius", Color(0.55f, 0.80f, 1.0f, 0.35f));

	create_icon_material("apv_icon", EditorNode::get_singleton()->get_editor_theme()->get_icon(SNAME("GizmoVoxelGI"), EditorStringName(EditorIcons)));
	create_handle_material("handles");
}

bool AdaptiveProbeVolumeGizmoPlugin::has_gizmo(Node3D *p_spatial) {
	return Object::cast_to<AdaptiveProbeVolume3D>(p_spatial) != nullptr;
}

String AdaptiveProbeVolumeGizmoPlugin::get_gizmo_name() const {
	return "AdaptiveProbeVolume3D";
}

int AdaptiveProbeVolumeGizmoPlugin::get_priority() const {
	return -1;
}

String AdaptiveProbeVolumeGizmoPlugin::get_handle_name(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary) const {
	return helper->box_get_handle_name(p_id);
}

Variant AdaptiveProbeVolumeGizmoPlugin::get_handle_value(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary) const {
	AdaptiveProbeVolume3D *vol = Object::cast_to<AdaptiveProbeVolume3D>(p_gizmo->get_node_3d());
	return vol->get_size();
}

void AdaptiveProbeVolumeGizmoPlugin::begin_handle_action(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary) {
	helper->initialize_handle_action(get_handle_value(p_gizmo, p_id, p_secondary), p_gizmo->get_node_3d()->get_global_transform());
}

void AdaptiveProbeVolumeGizmoPlugin::set_handle(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary, Camera3D *p_camera, const Point2 &p_point) {
	AdaptiveProbeVolume3D *vol = Object::cast_to<AdaptiveProbeVolume3D>(p_gizmo->get_node_3d());

	Vector3 sg[2];
	helper->get_segment(p_camera, p_point, sg);

	Vector3 size = vol->get_size();
	Vector3 position;
	helper->box_set_handle(sg, p_id, size, position);
	vol->set_size(size);
	vol->set_global_position(position);
}

void AdaptiveProbeVolumeGizmoPlugin::commit_handle(const EditorNode3DGizmo *p_gizmo, int p_id, bool p_secondary, const Variant &p_restore, bool p_cancel) {
	helper->box_commit_handle(TTR("Change AdaptiveProbeVolume Size"), p_cancel, p_gizmo->get_node_3d());
}

void AdaptiveProbeVolumeGizmoPlugin::redraw(EditorNode3DGizmo *p_gizmo) {
	p_gizmo->clear();

	AdaptiveProbeVolume3D *vol = Object::cast_to<AdaptiveProbeVolume3D>(p_gizmo->get_node_3d());
	if (!vol) {
		return;
	}

	if (p_gizmo->is_selected()) {
		Vector3 size = vol->get_size();
		AABB bounds_aabb(-size * 0.5f, size);

		Vector<Vector3> bounds_lines;
		bounds_lines.resize(24);
		for (int i = 0; i < 12; i++) {
			Vector3 a, b;
			bounds_aabb.get_edge(i, a, b);
			bounds_lines.write[i * 2 + 0] = a;
			bounds_lines.write[i * 2 + 1] = b;
		}
		p_gizmo->add_lines(bounds_lines, get_material("apv_bounds_material", p_gizmo));

		// Draw streaming radius indicator ring on local XZ plane when streaming is enabled.
		if (vol->is_streaming_enabled()) {
			const float radius = vol->get_streaming_radius();
			const int segs = 48;
			Vector<Vector3> ring_lines;
			ring_lines.resize(segs * 2);
			for (int i = 0; i < segs; i++) {
				float a0 = (float(i) / float(segs)) * float(Math::TAU);
				float a1 = (float(i + 1) / float(segs)) * float(Math::TAU);
				ring_lines.write[i * 2 + 0] = Vector3(Math::cos(a0) * radius, 0.0f, Math::sin(a0) * radius);
				ring_lines.write[i * 2 + 1] = Vector3(Math::cos(a1) * radius, 0.0f, Math::sin(a1) * radius);
			}
			p_gizmo->add_lines(ring_lines, get_material("apv_stream_radius", p_gizmo));
		}

		// Visualize adaptive brick octree wireframes & sampled valid/invalid probes.
		Ref<AdaptiveProbeVolumeData> data = vol->get_probe_data();
		if (data.is_valid() && data->get_brick_count() > 0) {
			const Transform3D inv_xform = vol->is_inside_tree() ? vol->get_global_transform().affine_inverse() : Transform3D();
			const int brick_count = data->get_brick_count();
			const int brick_stride = MAX(1, brick_count / 512);

			Vector<Vector3> l0_lines;
			Vector<Vector3> l1_lines;
			Vector<Vector3> l2_lines;
			Vector<Vector3> valid_probe_lines;
			Vector<Vector3> invalid_probe_lines;

			const int max_probe_bricks = MIN(brick_count, 24);
			const int probe_brick_stride = MAX(1, brick_count / max_probe_bricks);

			for (int b = 0; b < brick_count; b += brick_stride) {
				AABB wb = data->get_brick_world_aabb(b);
				int level = data->get_brick_level(b);
				Vector<Vector3> &target = (level <= 0) ? l0_lines : ((level == 1) ? l1_lines : l2_lines);
				for (int e = 0; e < 12; e++) {
					Vector3 a, c;
					wb.get_edge(e, a, c);
					target.push_back(inv_xform.xform(a));
					target.push_back(inv_xform.xform(c));
				}
			}

			for (int b = 0; b < brick_count; b += probe_brick_stride) {
				AABB wb = data->get_brick_world_aabb(b);
				PackedByteArray val = data->get_brick_validity(b);
				float cross_r = CLAMP(wb.get_shortest_axis_size() * 0.035f, 0.03f, 0.25f);
				for (int pz = 0; pz < 4; pz++) {
					for (int py = 0; py < 4; py++) {
						for (int px = 0; px < 4; px++) {
							int pi = (pz * 4 + py) * 4 + px;
							Vector3 wp = wb.position + Vector3(float(px) / 3.0f, float(py) / 3.0f, float(pz) / 3.0f) * wb.size;
							Vector3 lp = inv_xform.xform(wp);
							bool is_valid = (pi < val.size()) ? (val[pi] >= 128) : true;
							Vector<Vector3> &dst = is_valid ? valid_probe_lines : invalid_probe_lines;
							dst.push_back(lp - Vector3(cross_r, 0, 0));
							dst.push_back(lp + Vector3(cross_r, 0, 0));
							dst.push_back(lp - Vector3(0, cross_r, 0));
							dst.push_back(lp + Vector3(0, cross_r, 0));
							dst.push_back(lp - Vector3(0, 0, cross_r));
							dst.push_back(lp + Vector3(0, 0, cross_r));
						}
					}
				}
			}

			if (!l0_lines.is_empty()) {
				p_gizmo->add_lines(l0_lines, get_material("apv_brick_l0", p_gizmo));
			}
			if (!l1_lines.is_empty()) {
				p_gizmo->add_lines(l1_lines, get_material("apv_brick_l1", p_gizmo));
			}
			if (!l2_lines.is_empty()) {
				p_gizmo->add_lines(l2_lines, get_material("apv_brick_l2", p_gizmo));
			}
			if (!valid_probe_lines.is_empty()) {
				p_gizmo->add_lines(valid_probe_lines, get_material("apv_probe_valid", p_gizmo));
			}
			if (!invalid_probe_lines.is_empty()) {
				p_gizmo->add_lines(invalid_probe_lines, get_material("apv_probe_invalid", p_gizmo));
			}
		}

		Vector<Vector3> handles = helper->box_get_handles(size);
		p_gizmo->add_handles(handles, get_material("handles"));
	}

	Ref<Material> icon = get_material("apv_icon", p_gizmo);
	p_gizmo->add_unscaled_billboard(icon, 0.05);
}
