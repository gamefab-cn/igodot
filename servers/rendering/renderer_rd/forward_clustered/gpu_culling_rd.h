/**************************************************************************/
/*  gpu_culling_rd.h                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/math/aabb.h"
#include "core/math/plane.h"
#include "core/math/projection.h"
#include "core/math/transform_3d.h"
#include "core/templates/local_vector.h"
#include "servers/rendering/renderer_rd/pipeline_cache_rd.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/gpu_cull.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/hiz_pyramid.glsl.gen.h"
#include "servers/rendering/rendering_device.h"

namespace RendererSceneRenderImplementation {

class GPUCullingRD {
public:
	static constexpr uint32_t MAX_GPU_LODS = 4;

	enum CullFlags : uint32_t {
		CULL_FLAG_FRUSTUM = (1u << 0),
		CULL_FLAG_HIZ = (1u << 1),
		CULL_FLAG_RECORD_PHASE2 = (1u << 2),
		CULL_FLAG_DYNAMIC_LOD = (1u << 3),
	};

	struct CullInstanceData {
		float aabb_min[3];
		uint32_t batch_index;
		float aabb_max[3];
		uint32_t instance_index;
	};
	static_assert(sizeof(CullInstanceData) == 32);

	struct DrawIndexedIndirectCommand {
		uint32_t index_count;
		uint32_t instance_count;
		uint32_t first_index;
		int32_t vertex_offset;
		uint32_t first_instance;
	};
	static_assert(sizeof(DrawIndexedIndirectCommand) == 20);

	struct GPUBatchMeta {
		uint32_t cmd_base;
		uint32_t vis_base;
		uint32_t vis_lod_stride;
		uint32_t lod_count_flags; // bits 0..3: lod_count (1..4), bit 31: is_multimesh
		float lod_edges_inv_diag[4]; // .xyz = edge_length for LOD 1..3, .w = 1.0 / max(aabb_diag, 1e-4)
		uint32_t multimesh_element;
		uint32_t pad0;
		uint32_t pad1;
		uint32_t pad2;
	};
	static_assert(sizeof(GPUBatchMeta) == 48);

	struct CullParamsUBO {
		float hiz_view_proj[16];
		float frustum_planes[6][4];
		float cam_pos_lod_mult[4];
		int32_t hiz_size[2];
		uint32_t hiz_mip_count;
		uint32_t instance_count;
		uint32_t cull_flags;
		float lod_threshold;
		uint32_t instance_offset;
		uint32_t dispatch_slot;
		float mm_owner_transform[16];
		float mm_aabb_min_batch[4];
		float mm_aabb_max_stride[4];
		uint32_t mm_base_offset;
		uint32_t mm_p2_cand_offset;
		uint32_t mm_skip_flags;
		uint32_t pad0;
	};
	static_assert(sizeof(CullParamsUBO) == 320);

	struct BatchInfo {
		uint32_t first_element = 0; // Index in RenderList::elements for representative surface.
		uint32_t cmd_base = 0; // First index in indirect_cmds_buffer.
		uint32_t vis_base = 0; // Base index in VisibleInstanceIndexBuffer.
		uint32_t vis_lod_stride = 0; // Stride per LOD slice (max_instances for static, max_instances + 1 for MultiMesh).
		uint32_t max_instances = 0;
		uint32_t lod_count = 1;
		uint32_t lod_indices[MAX_GPU_LODS] = { 0, 0, 0, 0 };
		bool is_multimesh = false;
	};

	struct MultiMeshCullJob {
		RID transform_buffer;
		Transform3D owner_transform;
		AABB local_aabb;
		uint32_t batch_index = 0;
		uint32_t instance_count = 0;
		uint32_t stride_vec4 = 3;
		uint32_t base_offset = 0;
		uint32_t skip_flags = 0;
		uint32_t p2_cand_offset = 0;
	};

	static constexpr uint32_t INSTANCE_INDEX_GPU_DRIVEN_BIT = 0x80000000u;
	static constexpr uint32_t CULL_INST_FLAG_SKIP_HIZ = (1u << 31);
	static constexpr uint32_t CULL_INST_FLAG_SKIP_FRUSTUM = (1u << 30);
	static constexpr uint32_t BATCH_FLAG_MULTIMESH = 0x80000000u;

private:
	enum HiZMode {
		HIZ_MODE_COPY_DEPTH = 0,
		HIZ_MODE_DOWNSAMPLE_DEFAULT = 1,
		HIZ_MODE_DOWNSAMPLE_ODD_WIDTH = 2,
		HIZ_MODE_DOWNSAMPLE_ODD_HEIGHT = 3,
		HIZ_MODE_DOWNSAMPLE_ODD_WIDTH_AND_HEIGHT = 4,
		HIZ_MODE_MAX = 5,
	};

	enum CullMode {
		CULL_MODE_PHASE_1 = 0,
		CULL_MODE_PHASE_2 = 1,
		CULL_MODE_MULTIMESH_PHASE_1 = 2,
		CULL_MODE_MULTIMESH_PHASE_2 = 3,
		CULL_MODE_MAX = 4,
	};

	struct HiZPushConstant {
		int32_t dest_size[2];
		int32_t src_size[2];
	};

	HizPyramidShaderRD hiz_shader;
	RID hiz_shader_version;
	RID hiz_pipelines[HIZ_MODE_MAX];

	GpuCullShaderRD cull_shader;
	RID cull_shader_version;
	RID cull_pipelines[CULL_MODE_MAX];

	RID nearest_clamp_sampler;
	RID dummy_visible_indices_buffer;
	RID dummy_hiz_texture;

	// Per-frame growable UBO pool so multiple compute dispatches (MultiMesh jobs, shadow passes) never alias a single UBO.
	LocalVector<RID> params_ubo_pool;
	uint32_t params_ubo_used = 0;

	RID cull_instances_buffer;
	uint32_t cull_instances_capacity = 0;

	RID indirect_cmds_buffer[2]; // [0] = Phase 1 / Shadow, [1] = Phase 2
	uint32_t indirect_cmds_capacity = 0;

	RID batch_meta_buffer;
	uint32_t batch_meta_capacity = 0;

	RID visible_indices_buffer[2]; // [0] = Phase 1 / Shadow, [1] = Phase 2
	uint32_t visible_indices_capacity = 0;

	RID phase2_dispatch_buffer;
	uint32_t phase2_dispatch_capacity = 0; // Number of uvec4 entries.
	RID phase2_candidates_buffer;
	uint32_t phase2_candidates_capacity = 0;

	// CPU staging arrays for current frame.
	LocalVector<CullInstanceData> cpu_cull_instances;
	LocalVector<DrawIndexedIndirectCommand> cpu_indirect_cmds;
	LocalVector<GPUBatchMeta> cpu_batch_meta;
	LocalVector<BatchInfo> batches;
	LocalVector<MultiMeshCullJob> multimesh_jobs;
	uint32_t total_visible_slots = 0;
	uint32_t total_multimesh_instances = 0;
	uint32_t lod_batch_count = 0;

	bool active = false;
	bool phase2_enabled = false;

	RID _acquire_params_ubo();
	void _ensure_buffers(uint32_t p_static_instance_count, uint32_t p_cmd_count, uint32_t p_batch_count, uint32_t p_visible_slots, uint32_t p_p2_candidates, uint32_t p_p2_dispatch_slots);

public:
	GPUCullingRD();
	~GPUCullingRD();

	void initialize();
	void finalize();

	void begin_frame();
	uint32_t add_batch(uint32_t p_first_element, uint32_t p_max_instances, uint32_t p_lod_count, const uint32_t p_lod_indices[MAX_GPU_LODS], const uint32_t p_lod_index_counts[MAX_GPU_LODS], const float p_lod_edges[3], float p_inv_aabb_diag);
	uint32_t add_multimesh_batch(uint32_t p_element_index, RID p_transform_buffer, const Transform3D &p_owner_transform, const AABB &p_local_aabb, uint32_t p_instance_count, uint32_t p_stride_vec4, uint32_t p_base_offset, uint32_t p_lod_count, const uint32_t p_lod_indices[MAX_GPU_LODS], const uint32_t p_lod_index_counts[MAX_GPU_LODS], const float p_lod_edges[3], float p_inv_aabb_diag, bool p_skip_frustum = false, bool p_skip_hiz = false);
	void add_instance(const AABB &p_world_aabb, uint32_t p_batch_index, uint32_t p_instance_index, bool p_skip_frustum = false, bool p_skip_hiz = false);

	// Builds conservative min-depth Hi-Z pyramid from source depth texture into dest mipmapped R32F texture.
	void build_hiz_pyramid(RID p_source_depth, RID p_dest_hiz, const Vector<RID> &p_dest_hiz_mips, const Size2i &p_size);

	// Uploads staging buffers for multi-slice frustum culling (used by Shadow Pass GPU Culling).
	bool upload_staging_buffers(bool p_prepare_phase2);

	// Runs frustum + optional dynamic LOD culling for a slice of static instances and MultiMesh jobs (Shadow Passes).
	void dispatch_frustum_slice(const Projection &p_view_projection, const Transform3D &p_view_transform, bool p_ignore_near_plane, const Vector3 &p_lod_cam_pos, float p_lod_distance_mult, float p_lod_threshold, bool p_enable_dynamic_lod, uint32_t p_static_offset, uint32_t p_static_count, uint32_t p_mm_job_from, uint32_t p_mm_job_count);

	// Runs Phase 1 (Current-Frame Frustum + optional Previous-Frame Hi-Z + optional GPU Dynamic LOD) for static & MultiMesh batches.
	void dispatch_phase1(const Projection &p_cam_projection, const Transform3D &p_cam_transform, const Projection &p_prev_cam_projection, const Transform3D &p_prev_cam_transform, RID p_prev_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count, bool p_enable_hiz, bool p_record_phase2, const Vector3 &p_lod_cam_pos, float p_lod_distance_mult, float p_lod_threshold, bool p_enable_dynamic_lod);

	// Runs Phase 2 (Current-Frame Hi-Z re-test for disoccluded candidates from Phase 1) for static & MultiMesh batches.
	void dispatch_phase2(const Projection &p_cam_projection, const Transform3D &p_cam_transform, RID p_curr_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count, const Vector3 &p_lod_cam_pos, float p_lod_distance_mult, float p_lod_threshold, bool p_enable_dynamic_lod);

	// Pure math helpers matching gpu_cull.glsl (also covered by unit tests).
	static void extract_frustum_planes(const Projection &p_view_proj, float r_planes[6][4], bool p_ignore_near_plane = false);
	static uint32_t select_lod_cpu(const float p_lod_edges[3], uint32_t p_lod_count, float p_inv_aabb_diag, const AABB &p_world_aabb, const Vector3 &p_cam_pos, float p_lod_distance_mult, float p_lod_threshold);
	static AABB transform_local_aabb_arvo(const Transform3D &p_world_xform, const AABB &p_local_aabb);

	_FORCE_INLINE_ bool is_active() const { return active; }
	_FORCE_INLINE_ bool is_phase2_enabled() const { return phase2_enabled; }
	_FORCE_INLINE_ uint32_t get_batch_count() const { return batches.size(); }
	_FORCE_INLINE_ uint32_t get_static_instance_count() const { return cpu_cull_instances.size(); }
	_FORCE_INLINE_ uint32_t get_multimesh_job_count() const { return multimesh_jobs.size(); }
	_FORCE_INLINE_ uint32_t get_multimesh_instance_count() const { return total_multimesh_instances; }
	_FORCE_INLINE_ uint32_t get_instance_count() const { return cpu_cull_instances.size() + total_multimesh_instances; }
	_FORCE_INLINE_ uint32_t get_lod_batch_count() const { return lod_batch_count; }
	_FORCE_INLINE_ const BatchInfo &get_batch(uint32_t p_idx) const { return batches[p_idx]; }
	_FORCE_INLINE_ RID get_indirect_buffer(uint32_t p_phase) const { return indirect_cmds_buffer[p_phase]; }
	_FORCE_INLINE_ RID get_visible_indices_buffer(uint32_t p_phase) const { return visible_indices_buffer[p_phase].is_valid() ? visible_indices_buffer[p_phase] : dummy_visible_indices_buffer; }
	_FORCE_INLINE_ RID get_dummy_visible_indices_buffer() const { return dummy_visible_indices_buffer; }
};

} // namespace RendererSceneRenderImplementation
