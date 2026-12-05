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
	enum CullFlags : uint32_t {
		CULL_FLAG_FRUSTUM = (1u << 0),
		CULL_FLAG_HIZ = (1u << 1),
		CULL_FLAG_RECORD_PHASE2 = (1u << 2),
	};

	struct CullInstanceData {
		float aabb_min[3];
		uint32_t batch_index;
		float aabb_max[3];
		uint32_t instance_index;
	};

	struct DrawIndexedIndirectCommand {
		uint32_t index_count;
		uint32_t instance_count;
		uint32_t first_index;
		int32_t vertex_offset;
		uint32_t first_instance;
	};

	struct CullParamsUBO {
		float view_proj[16];
		float frustum_planes[6][4];
		int32_t hiz_size[2];
		uint32_t hiz_mip_count;
		uint32_t instance_count;
		uint32_t cull_flags;
		uint32_t pad0;
		uint32_t pad1;
		uint32_t pad2;
	};

	struct BatchInfo {
		uint32_t first_element = 0; // Index in RenderList::elements for representative surface.
		uint32_t instance_offset = 0; // Offset in VisibleInstanceIndexBuffer.
		uint32_t max_instances = 0;
		uint32_t index_count = 0;
	};

	static constexpr uint32_t INSTANCE_INDEX_GPU_DRIVEN_BIT = 0x80000000u;
	static constexpr uint32_t CULL_INST_FLAG_SKIP_HIZ = (1u << 31);
	static constexpr uint32_t CULL_INST_FLAG_SKIP_FRUSTUM = (1u << 30);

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
		CULL_MODE_MAX = 2,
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

	// Per-frame dynamic GPU culling buffers.
	RID params_ubo[2]; // [0] = Phase 1, [1] = Phase 2
	RID cull_instances_buffer;
	uint32_t cull_instances_capacity = 0;

	RID indirect_cmds_buffer[2]; // [0] = Phase 1, [1] = Phase 2
	RID batch_offsets_buffer;
	uint32_t indirect_cmds_capacity = 0;

	RID visible_indices_buffer[2]; // [0] = Phase 1, [1] = Phase 2
	uint32_t visible_indices_capacity = 0;

	RID phase2_dispatch_buffer;
	RID phase2_candidates_buffer;
	uint32_t phase2_candidates_capacity = 0;

	// CPU staging arrays for current frame.
	LocalVector<CullInstanceData> cpu_cull_instances;
	LocalVector<DrawIndexedIndirectCommand> cpu_indirect_cmds;
	LocalVector<uint32_t> cpu_batch_offsets;
	LocalVector<BatchInfo> batches;

	bool active = false;
	bool phase2_enabled = false;

	void _ensure_buffers(uint32_t p_instance_count, uint32_t p_batch_count);
	static void _extract_frustum_planes(const Projection &p_view_proj, float r_planes[6][4]);

public:
	GPUCullingRD();
	~GPUCullingRD();

	void initialize();
	void finalize();

	void begin_frame();
	void add_batch(uint32_t p_first_element, uint32_t p_index_count, uint32_t p_max_instances);
	void add_instance(const AABB &p_world_aabb, uint32_t p_batch_index, uint32_t p_instance_index, bool p_skip_frustum = false, bool p_skip_hiz = false);

	// Builds conservative min-depth Hi-Z pyramid from source depth texture into dest mipmapped R32F texture.
	void build_hiz_pyramid(RID p_source_depth, RID p_dest_hiz, const Vector<RID> &p_dest_hiz_mips, const Size2i &p_size);

	// Runs Phase 1 (Current-Frame Frustum + optional Previous-Frame Hi-Z) culling.
	void dispatch_phase1(const Projection &p_cam_projection, const Transform3D &p_cam_transform, const Projection &p_prev_cam_projection, const Transform3D &p_prev_cam_transform, RID p_prev_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count, bool p_enable_hiz, bool p_record_phase2);

	// Runs Phase 2 (Current-Frame Hi-Z re-test for disoccluded candidates from Phase 1).
	void dispatch_phase2(const Projection &p_cam_projection, const Transform3D &p_cam_transform, RID p_curr_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count);

	_FORCE_INLINE_ bool is_active() const { return active; }
	_FORCE_INLINE_ bool is_phase2_enabled() const { return phase2_enabled; }
	_FORCE_INLINE_ uint32_t get_batch_count() const { return batches.size(); }
	_FORCE_INLINE_ uint32_t get_instance_count() const { return cpu_cull_instances.size(); }
	_FORCE_INLINE_ const BatchInfo &get_batch(uint32_t p_idx) const { return batches[p_idx]; }
	_FORCE_INLINE_ RID get_indirect_buffer(uint32_t p_phase) const { return indirect_cmds_buffer[p_phase]; }
	_FORCE_INLINE_ RID get_visible_indices_buffer(uint32_t p_phase) const { return visible_indices_buffer[p_phase].is_valid() ? visible_indices_buffer[p_phase] : dummy_visible_indices_buffer; }
	_FORCE_INLINE_ RID get_dummy_visible_indices_buffer() const { return dummy_visible_indices_buffer; }
};

} // namespace RendererSceneRenderImplementation
