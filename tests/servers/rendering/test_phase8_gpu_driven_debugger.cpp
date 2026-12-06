/**************************************************************************/
/*  test_phase8_gpu_driven_debugger.cpp                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "tests/test_macros.h"

#include "core/config/project_settings.h"
#include "core/math/projection.h"
#include "core/math/transform_3d.h"
#include "servers/debugger/servers_debugger.h"
#include "servers/rendering/renderer_rd/forward_clustered/gpu_culling_rd.h"

#ifdef TOOLS_ENABLED
#include "editor/debugger/editor_render_graph_debugger.h"
#endif

using RendererSceneRenderImplementation::GPUCullingRD;

namespace TestPhase8GPUDrivenDebugger {

TEST_CASE("[Phase8] GPU-Driven Shadow, MultiMesh, and Dynamic LOD ProjectSettings") {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	REQUIRE(ps != nullptr);

	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/enabled"));
	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/gpu_occlusion_culling"));
	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/shadow_culling"));
	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/multimesh_culling"));
	CHECK(ps->has_setting("rendering/rendering_device/gpu_driven/gpu_lod"));

	CHECK(bool(ps->get_setting("rendering/rendering_device/gpu_driven/shadow_culling")) == true);
	CHECK(bool(ps->get_setting("rendering/rendering_device/gpu_driven/multimesh_culling")) == true);
	CHECK(bool(ps->get_setting("rendering/rendering_device/gpu_driven/gpu_lod")) == true);
}

TEST_CASE("[Phase8] GPUCullingRD ABI layouts and frustum / shadow-pancake plane extraction") {
	CHECK(sizeof(GPUCullingRD::CullInstanceData) == 32);
	CHECK(sizeof(GPUCullingRD::DrawIndexedIndirectCommand) == 20);
	CHECK(sizeof(GPUCullingRD::GPUBatchMeta) == 48);
	CHECK(sizeof(GPUCullingRD::CullParamsUBO) == 320);

	Projection dc;
	dc.set_depth_correction(true);
	Projection ortho = Projection::create_orthogonal(-10.0f, 10.0f, -10.0f, 10.0f, 1.0f, 50.0f);
	Transform3D cam_xform; // Identity at origin looking down -Z.
	Projection vp = (dc * ortho) * Projection(cam_xform.affine_inverse());

	float planes_normal[6][4];
	GPUCullingRD::extract_frustum_planes(vp, planes_normal, false);

	auto test_point = [](const float p_planes[6][4], const Vector3 &p_pt) -> bool {
		for (int i = 0; i < 6; i++) {
			float d = p_planes[i][0] * p_pt.x + p_planes[i][1] * p_pt.y + p_planes[i][2] * p_pt.z + p_planes[i][3];
			if (d < 0.0f) {
				return false;
			}
		}
		return true;
	};

	// Inside shadow ortho box: z in [-50, -1], x/y in [-10, 10].
	CHECK(test_point(planes_normal, Vector3(0.0f, 0.0f, -10.0f)) == true);
	// Outside right plane.
	CHECK(test_point(planes_normal, Vector3(15.0f, 0.0f, -10.0f)) == false);
	// Behind near plane (z = +5 > -1): rejected when pancake is off.
	CHECK(test_point(planes_normal, Vector3(0.0f, 0.0f, 5.0f)) == false);

	// With shadow pancake enabled (ignore near plane), casters behind near plane MUST pass!
	float planes_pancake[6][4];
	GPUCullingRD::extract_frustum_planes(vp, planes_pancake, true);
	CHECK(test_point(planes_pancake, Vector3(0.0f, 0.0f, 5.0f)) == true);
	// Still rejected outside left/right/far planes!
	CHECK(test_point(planes_pancake, Vector3(15.0f, 0.0f, -10.0f)) == false);
	CHECK(test_point(planes_pancake, Vector3(0.0f, 0.0f, -60.0f)) == false);
}

TEST_CASE("[Phase8] GPU Dynamic LOD selection matches Godot screen_size threshold") {
	// Unit cube AABB [0..1]^3 has diagonal sqrt(3).
	const float inv_diag = 1.0f / Math::sqrt(3.0f);
	const float edges[3] = { 0.25f, 0.75f, 2.0f };
	const float threshold = 0.05f;
	const Vector3 cam_pos(0.0f, 0.0f, 0.0f);

	// Very close (dist ~ 1): edge_0 / 1 = 0.25 > 0.05 -> LOD 0.
	AABB near_box(Vector3(-0.5f, -0.5f, -2.0f), Vector3(1.0f, 1.0f, 1.0f));
	CHECK(GPUCullingRD::select_lod_cpu(edges, 4, inv_diag, near_box, cam_pos, 1.0f, threshold) == 0);

	// Medium distance (dist ~ 8): 0.25/8 = 0.031 <= 0.05, 0.75/8 = 0.094 > 0.05 -> LOD 1.
	AABB mid_box(Vector3(-0.5f, -0.5f, -9.0f), Vector3(1.0f, 1.0f, 1.0f));
	CHECK(GPUCullingRD::select_lod_cpu(edges, 4, inv_diag, mid_box, cam_pos, 1.0f, threshold) == 1);

	// Far distance (dist ~ 25): 0.75/25 = 0.03 <= 0.05, 2.0/25 = 0.08 > 0.05 -> LOD 2.
	AABB far_box(Vector3(-0.5f, -0.5f, -26.0f), Vector3(1.0f, 1.0f, 1.0f));
	CHECK(GPUCullingRD::select_lod_cpu(edges, 4, inv_diag, far_box, cam_pos, 1.0f, threshold) == 2);

	// Very far (dist ~ 80): 2.0/80 = 0.025 <= 0.05 -> LOD 3.
	AABB vfar_box(Vector3(-0.5f, -0.5f, -81.0f), Vector3(1.0f, 1.0f, 1.0f));
	CHECK(GPUCullingRD::select_lod_cpu(edges, 4, inv_diag, vfar_box, cam_pos, 1.0f, threshold) == 3);

	// Scaling the object 4x larger at dist=25 boosts model_scale to 4.0 -> 0.25*4/25 = 0.04 <= 0.05, 0.75*4/25 = 0.12 > 0.05 -> LOD 1!
	AABB big_far_box(Vector3(-2.0f, -2.0f, -29.0f), Vector3(4.0f, 4.0f, 4.0f));
	CHECK(GPUCullingRD::select_lod_cpu(edges, 4, inv_diag, big_far_box, cam_pos, 1.0f, threshold) == 1);

	// Disabled threshold (0.0) always picks LOD 0.
	CHECK(GPUCullingRD::select_lod_cpu(edges, 4, inv_diag, vfar_box, cam_pos, 1.0f, 0.0f) == 0);
}

TEST_CASE("[Phase8] MultiMesh Arvo AABB transform matches exact 8-corner world bounds") {
	AABB local_aabb(Vector3(-1.0f, 0.0f, -0.5f), Vector3(2.0f, 3.0f, 1.0f));
	Basis rot = Basis(Vector3(0.3f, 0.8f, -0.5f).normalized(), 1.15f);
	Basis scale = Basis::from_scale(Vector3(2.0f, 0.5f, 3.0f));
	Transform3D world_xf(rot * scale, Vector3(12.0f, -4.0f, 7.5f));

	AABB arvo = GPUCullingRD::transform_local_aabb_arvo(world_xf, local_aabb);
	AABB exact = world_xf.xform(local_aabb);

	CHECK(arvo.position.is_equal_approx(exact.position));
	CHECK(arvo.size.is_equal_approx(exact.size));
}

TEST_CASE("[SceneTree][Phase8] ServersDebugger VRAM telemetry and EditorRenderGraphDebugger ingestion") {
	Dictionary frame_data = ServersDebugger::collect_render_graph_frame_data(false);
	CHECK(frame_data.has("vram"));
	Dictionary vram = frame_data["vram"];
	CHECK(vram.has("rd_textures_bytes"));
	CHECK(vram.has("rd_buffers_bytes"));
	CHECK(vram.has("rd_total_bytes"));
	CHECK(vram.has("resources"));

#ifdef TOOLS_ENABLED
	EditorRenderGraphDebugger *dbg = memnew(EditorRenderGraphDebugger);
	REQUIRE(dbg != nullptr);

	// Feed synthetic frame with timestamps, Phase 8 GPU culling counters, and VRAM resources.
	Dictionary synth;
	synth["gpu_name"] = "Test GPU";
	synth["api_name"] = "Vulkan";
	synth["frame_number"] = 42;
	synth["total_gpu_msec"] = 10.5;
	synth["total_cpu_msec"] = 4.2;

	Array ts;
	{
		Dictionary t1;
		t1["name"] = "Opaque Pass";
		t1["gpu_msec"] = 5.2;
		t1["cpu_msec"] = 1.8;
		ts.push_back(t1);
		Dictionary t2;
		t2["name"] = "Shadow Render";
		t2["gpu_msec"] = 3.1;
		t2["cpu_msec"] = 1.1;
		ts.push_back(t2);
		Dictionary t3;
		t3["name"] = "Post Process";
		t3["gpu_msec"] = 2.2;
		t3["cpu_msec"] = 1.3;
		ts.push_back(t3);
	}
	synth["timestamps"] = ts;

	Dictionary stats;
	stats["gpu_driven_enabled"] = true;
	stats["gpu_occlusion_culling_enabled"] = true;
	stats["gpu_cull_batches"] = 16;
	stats["gpu_cull_instances"] = 1024;
	stats["gpu_shadow_cull_batches"] = 8;
	stats["gpu_shadow_cull_instances"] = 512;
	stats["gpu_multimesh_batches"] = 3;
	stats["gpu_multimesh_instances"] = 600;
	stats["gpu_lod_batches"] = 5;
	synth["pipeline_stats"] = stats;

	Dictionary svram;
	svram["rd_textures_bytes"] = uint64_t(64 * 1024 * 1024);
	svram["rd_buffers_bytes"] = uint64_t(16 * 1024 * 1024);
	svram["rd_total_bytes"] = uint64_t(96 * 1024 * 1024);
	svram["rs_video_mem"] = uint64_t(80 * 1024 * 1024);
	svram["texture_count"] = 2;
	svram["mesh_count"] = 1;
	Array res;
	{
		Dictionary r1;
		r1["path"] = "res://albedo.png";
		r1["category"] = "Texture";
		r1["type"] = "Texture2D";
		r1["format"] = "2048x2048 RGBA8";
		r1["bytes"] = uint64_t(16 * 1024 * 1024);
		res.push_back(r1);
		Dictionary r2;
		r2["path"] = "res://hero.tres";
		r2["category"] = "Mesh";
		r2["type"] = "Mesh";
		r2["format"] = "32000 verts (LOD 128 KiB)";
		r2["bytes"] = uint64_t(4 * 1024 * 1024);
		res.push_back(r2);
	}
	svram["resources"] = res;
	synth["vram"] = svram;

	dbg->apply_frame_data(synth);
	dbg->clear();
	memdelete(dbg);
#endif
}

} // namespace TestPhase8GPUDrivenDebugger

TEST_FORCE_LINK(test_phase8_gpu_driven_debugger)
