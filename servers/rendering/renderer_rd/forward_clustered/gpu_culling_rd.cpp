/**************************************************************************/
/*  gpu_culling_rd.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "gpu_culling_rd.h"

#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

#include <cstring>

using namespace RendererSceneRenderImplementation;

GPUCullingRD::GPUCullingRD() {
}

GPUCullingRD::~GPUCullingRD() {
	finalize();
}

void GPUCullingRD::initialize() {
	RD *rd = RD::get_singleton();

	{
		Vector<String> hiz_modes;
		hiz_modes.push_back("\n#define MODE_COPY_DEPTH\n"); // HIZ_MODE_COPY_DEPTH
		hiz_modes.push_back("\n"); // HIZ_MODE_DOWNSAMPLE_DEFAULT
		hiz_modes.push_back("\n#define MODE_ODD_WIDTH\n"); // HIZ_MODE_DOWNSAMPLE_ODD_WIDTH
		hiz_modes.push_back("\n#define MODE_ODD_HEIGHT\n"); // HIZ_MODE_DOWNSAMPLE_ODD_HEIGHT
		hiz_modes.push_back("\n#define MODE_ODD_WIDTH\n#define MODE_ODD_HEIGHT\n"); // HIZ_MODE_DOWNSAMPLE_ODD_WIDTH_AND_HEIGHT

		hiz_shader.initialize(hiz_modes);
		hiz_shader_version = hiz_shader.version_create();

		for (int i = 0; i < HIZ_MODE_MAX; i++) {
			hiz_pipelines[i] = rd->compute_pipeline_create(hiz_shader.version_get_shader(hiz_shader_version, i));
		}
	}

	{
		Vector<String> cull_modes;
		cull_modes.push_back("\n"); // CULL_MODE_PHASE_1
		cull_modes.push_back("\n#define MODE_PHASE_2\n"); // CULL_MODE_PHASE_2
		cull_modes.push_back("\n#define MODE_MULTIMESH\n"); // CULL_MODE_MULTIMESH_PHASE_1
		cull_modes.push_back("\n#define MODE_MULTIMESH\n#define MODE_PHASE_2\n"); // CULL_MODE_MULTIMESH_PHASE_2

		cull_shader.initialize(cull_modes);
		cull_shader_version = cull_shader.version_create();

		for (int i = 0; i < CULL_MODE_MAX; i++) {
			cull_pipelines[i] = rd->compute_pipeline_create(cull_shader.version_get_shader(cull_shader_version, i));
		}
	}

	{
		RD::SamplerState sampler_state;
		sampler_state.mag_filter = RD::SAMPLER_FILTER_NEAREST;
		sampler_state.min_filter = RD::SAMPLER_FILTER_NEAREST;
		sampler_state.mip_filter = RD::SAMPLER_FILTER_NEAREST;
		sampler_state.repeat_u = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
		sampler_state.repeat_v = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
		sampler_state.repeat_w = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
		nearest_clamp_sampler = rd->sampler_create(sampler_state);
	}

	{
		uint32_t zero = 0;
		dummy_visible_indices_buffer = rd->storage_buffer_create(sizeof(uint32_t), Span<uint8_t>(reinterpret_cast<uint8_t *>(&zero), sizeof(uint32_t)));
	}

	{
		RD::TextureFormat tf;
		tf.format = RD::DATA_FORMAT_R32_SFLOAT;
		tf.width = 1;
		tf.height = 1;
		tf.mipmaps = 1;
		tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_UPDATE_BIT;
		Vector<uint8_t> init_data;
		init_data.resize(sizeof(float));
		float zero_depth = 0.0f;
		memcpy(init_data.ptrw(), &zero_depth, sizeof(float));
		Vector<Vector<uint8_t>> slices;
		slices.push_back(init_data);
		dummy_hiz_texture = rd->texture_create(tf, RD::TextureView(), slices);
	}

	{
		uint32_t dispatch_init[4] = { 0, 1, 1, 0 };
		phase2_dispatch_buffer = rd->storage_buffer_create(sizeof(dispatch_init), Span<uint8_t>(reinterpret_cast<uint8_t *>(dispatch_init), sizeof(dispatch_init)), RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
		phase2_dispatch_capacity = 1;
	}
}

void GPUCullingRD::finalize() {
	RD *rd = RD::get_singleton();
	if (!rd) {
		return;
	}

	for (int i = 0; i < HIZ_MODE_MAX; i++) {
		if (hiz_pipelines[i].is_valid()) {
			rd->free_rid(hiz_pipelines[i]);
			hiz_pipelines[i] = RID();
		}
	}
	if (hiz_shader_version.is_valid()) {
		hiz_shader.version_free(hiz_shader_version);
		hiz_shader_version = RID();
	}

	for (int i = 0; i < CULL_MODE_MAX; i++) {
		if (cull_pipelines[i].is_valid()) {
			rd->free_rid(cull_pipelines[i]);
			cull_pipelines[i] = RID();
		}
	}
	if (cull_shader_version.is_valid()) {
		cull_shader.version_free(cull_shader_version);
		cull_shader_version = RID();
	}

	if (nearest_clamp_sampler.is_valid()) {
		rd->free_rid(nearest_clamp_sampler);
		nearest_clamp_sampler = RID();
	}
	if (dummy_visible_indices_buffer.is_valid()) {
		rd->free_rid(dummy_visible_indices_buffer);
		dummy_visible_indices_buffer = RID();
	}
	if (dummy_hiz_texture.is_valid()) {
		rd->free_rid(dummy_hiz_texture);
		dummy_hiz_texture = RID();
	}

	for (uint32_t i = 0; i < params_ubo_pool.size(); i++) {
		if (params_ubo_pool[i].is_valid()) {
			rd->free_rid(params_ubo_pool[i]);
		}
	}
	params_ubo_pool.clear();
	params_ubo_used = 0;

	for (int i = 0; i < 2; i++) {
		if (indirect_cmds_buffer[i].is_valid()) {
			rd->free_rid(indirect_cmds_buffer[i]);
			indirect_cmds_buffer[i] = RID();
		}
		if (visible_indices_buffer[i].is_valid()) {
			rd->free_rid(visible_indices_buffer[i]);
			visible_indices_buffer[i] = RID();
		}
	}

	if (batch_meta_buffer.is_valid()) {
		rd->free_rid(batch_meta_buffer);
		batch_meta_buffer = RID();
	}
	if (cull_instances_buffer.is_valid()) {
		rd->free_rid(cull_instances_buffer);
		cull_instances_buffer = RID();
	}
	if (phase2_dispatch_buffer.is_valid()) {
		rd->free_rid(phase2_dispatch_buffer);
		phase2_dispatch_buffer = RID();
	}
	if (phase2_candidates_buffer.is_valid()) {
		rd->free_rid(phase2_candidates_buffer);
		phase2_candidates_buffer = RID();
	}

	cull_instances_capacity = 0;
	indirect_cmds_capacity = 0;
	batch_meta_capacity = 0;
	visible_indices_capacity = 0;
	phase2_dispatch_capacity = 0;
	phase2_candidates_capacity = 0;
}

RID GPUCullingRD::_acquire_params_ubo() {
	if (params_ubo_used >= params_ubo_pool.size()) {
		params_ubo_pool.push_back(RD::get_singleton()->uniform_buffer_create(sizeof(CullParamsUBO)));
	}
	return params_ubo_pool[params_ubo_used++];
}

void GPUCullingRD::begin_frame() {
	cpu_cull_instances.clear();
	cpu_indirect_cmds.clear();
	cpu_batch_meta.clear();
	batches.clear();
	multimesh_jobs.clear();
	total_visible_slots = 0;
	total_multimesh_instances = 0;
	lod_batch_count = 0;
	params_ubo_used = 0;
	active = false;
	phase2_enabled = false;
}

uint32_t GPUCullingRD::add_batch(uint32_t p_first_element, uint32_t p_max_instances, uint32_t p_lod_count, const uint32_t p_lod_indices[MAX_GPU_LODS], const uint32_t p_lod_index_counts[MAX_GPU_LODS], const float p_lod_edges[3], float p_inv_aabb_diag) {
	uint32_t lod_count = CLAMP(p_lod_count, 1u, MAX_GPU_LODS);
	uint32_t batch_idx = batches.size();
	uint32_t cmd_base = cpu_indirect_cmds.size();
	uint32_t vis_base = total_visible_slots;
	uint32_t vis_stride = MAX(1u, p_max_instances);
	total_visible_slots += lod_count * vis_stride;

	BatchInfo info;
	info.first_element = p_first_element;
	info.cmd_base = cmd_base;
	info.vis_base = vis_base;
	info.vis_lod_stride = vis_stride;
	info.max_instances = p_max_instances;
	info.lod_count = lod_count;
	info.is_multimesh = false;
	for (uint32_t l = 0; l < lod_count; l++) {
		info.lod_indices[l] = p_lod_indices[l];
		DrawIndexedIndirectCommand cmd = {};
		cmd.index_count = p_lod_index_counts[l];
		cmd.instance_count = 0;
		cmd.first_index = 0;
		cmd.vertex_offset = 0;
		cmd.first_instance = 0;
		cpu_indirect_cmds.push_back(cmd);
	}
	batches.push_back(info);

	GPUBatchMeta meta = {};
	meta.cmd_base = cmd_base;
	meta.vis_base = vis_base;
	meta.vis_lod_stride = vis_stride;
	meta.lod_count_flags = lod_count;
	meta.lod_edges_inv_diag[0] = p_lod_edges[0];
	meta.lod_edges_inv_diag[1] = p_lod_edges[1];
	meta.lod_edges_inv_diag[2] = p_lod_edges[2];
	meta.lod_edges_inv_diag[3] = p_inv_aabb_diag;
	meta.multimesh_element = 0;
	cpu_batch_meta.push_back(meta);

	if (lod_count > 1) {
		lod_batch_count++;
	}
	return batch_idx;
}

uint32_t GPUCullingRD::add_multimesh_batch(uint32_t p_element_index, RID p_transform_buffer, const Transform3D &p_owner_transform, const AABB &p_local_aabb, uint32_t p_instance_count, uint32_t p_stride_vec4, uint32_t p_base_offset, uint32_t p_lod_count, const uint32_t p_lod_indices[MAX_GPU_LODS], const uint32_t p_lod_index_counts[MAX_GPU_LODS], const float p_lod_edges[3], float p_inv_aabb_diag, bool p_skip_frustum, bool p_skip_hiz) {
	uint32_t lod_count = CLAMP(p_lod_count, 1u, MAX_GPU_LODS);
	uint32_t batch_idx = batches.size();
	uint32_t cmd_base = cpu_indirect_cmds.size();
	uint32_t vis_base = total_visible_slots;
	uint32_t vis_stride = p_instance_count + 1u; // Slot 0 = owner element_index, slots 1..N = compacted MultiMesh sub-instance IDs.
	total_visible_slots += lod_count * vis_stride;
	total_multimesh_instances += p_instance_count;

	BatchInfo info;
	info.first_element = p_element_index;
	info.cmd_base = cmd_base;
	info.vis_base = vis_base;
	info.vis_lod_stride = vis_stride;
	info.max_instances = p_instance_count;
	info.lod_count = lod_count;
	info.is_multimesh = true;
	for (uint32_t l = 0; l < lod_count; l++) {
		info.lod_indices[l] = p_lod_indices[l];
		DrawIndexedIndirectCommand cmd = {};
		cmd.index_count = p_lod_index_counts[l];
		cmd.instance_count = 0;
		cmd.first_index = 0;
		cmd.vertex_offset = 0;
		cmd.first_instance = 0;
		cpu_indirect_cmds.push_back(cmd);
	}
	batches.push_back(info);

	GPUBatchMeta meta = {};
	meta.cmd_base = cmd_base;
	meta.vis_base = vis_base;
	meta.vis_lod_stride = vis_stride;
	meta.lod_count_flags = lod_count | BATCH_FLAG_MULTIMESH;
	meta.lod_edges_inv_diag[0] = p_lod_edges[0];
	meta.lod_edges_inv_diag[1] = p_lod_edges[1];
	meta.lod_edges_inv_diag[2] = p_lod_edges[2];
	meta.lod_edges_inv_diag[3] = p_inv_aabb_diag;
	meta.multimesh_element = p_element_index;
	cpu_batch_meta.push_back(meta);

	MultiMeshCullJob job;
	job.transform_buffer = p_transform_buffer;
	job.owner_transform = p_owner_transform;
	job.local_aabb = p_local_aabb;
	job.batch_index = batch_idx;
	job.instance_count = p_instance_count;
	job.stride_vec4 = p_stride_vec4;
	job.base_offset = p_base_offset;
	job.skip_flags = (p_skip_frustum ? CULL_INST_FLAG_SKIP_FRUSTUM : 0u) | (p_skip_hiz ? CULL_INST_FLAG_SKIP_HIZ : 0u);
	multimesh_jobs.push_back(job);

	if (lod_count > 1) {
		lod_batch_count++;
	}
	return batch_idx;
}

void GPUCullingRD::add_instance(const AABB &p_world_aabb, uint32_t p_batch_index, uint32_t p_instance_index, bool p_skip_frustum, bool p_skip_hiz) {
	CullInstanceData data;
	Vector3 aabb_min = p_world_aabb.position;
	Vector3 aabb_max = p_world_aabb.position + p_world_aabb.size;
	data.aabb_min[0] = float(aabb_min.x);
	data.aabb_min[1] = float(aabb_min.y);
	data.aabb_min[2] = float(aabb_min.z);
	data.batch_index = p_batch_index;
	data.aabb_max[0] = float(aabb_max.x);
	data.aabb_max[1] = float(aabb_max.y);
	data.aabb_max[2] = float(aabb_max.z);
	uint32_t packed_index = p_instance_index & 0x3FFFFFFFu;
	if (p_skip_frustum) {
		packed_index |= CULL_INST_FLAG_SKIP_FRUSTUM;
	}
	if (p_skip_hiz) {
		packed_index |= CULL_INST_FLAG_SKIP_HIZ;
	}
	data.instance_index = packed_index;
	cpu_cull_instances.push_back(data);
}

void GPUCullingRD::_ensure_buffers(uint32_t p_static_instance_count, uint32_t p_cmd_count, uint32_t p_batch_count, uint32_t p_visible_slots, uint32_t p_p2_candidates, uint32_t p_p2_dispatch_slots) {
	RD *rd = RD::get_singleton();

	if (p_static_instance_count > cull_instances_capacity) {
		uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_static_instance_count));
		if (cull_instances_buffer.is_valid()) {
			rd->free_rid(cull_instances_buffer);
		}
		cull_instances_buffer = rd->storage_buffer_create(new_cap * sizeof(CullInstanceData));
		cull_instances_capacity = new_cap;
	}

	if (p_visible_slots > visible_indices_capacity) {
		uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_visible_slots));
		for (int i = 0; i < 2; i++) {
			if (visible_indices_buffer[i].is_valid()) {
				rd->free_rid(visible_indices_buffer[i]);
			}
			visible_indices_buffer[i] = rd->storage_buffer_create(new_cap * sizeof(uint32_t));
		}
		visible_indices_capacity = new_cap;
	}

	if (p_p2_candidates > phase2_candidates_capacity) {
		uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_p2_candidates));
		if (phase2_candidates_buffer.is_valid()) {
			rd->free_rid(phase2_candidates_buffer);
		}
		phase2_candidates_buffer = rd->storage_buffer_create(new_cap * sizeof(uint32_t));
		phase2_candidates_capacity = new_cap;
	}

	if (p_p2_dispatch_slots > phase2_dispatch_capacity) {
		uint32_t new_cap = MAX(16u, Math::next_power_of_2(p_p2_dispatch_slots));
		if (phase2_dispatch_buffer.is_valid()) {
			rd->free_rid(phase2_dispatch_buffer);
		}
		phase2_dispatch_buffer = rd->storage_buffer_create(new_cap * sizeof(uint32_t) * 4, {}, RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
		phase2_dispatch_capacity = new_cap;
	}

	if (p_cmd_count > indirect_cmds_capacity) {
		uint32_t new_cap = MAX(64u, Math::next_power_of_2(p_cmd_count));
		for (int i = 0; i < 2; i++) {
			if (indirect_cmds_buffer[i].is_valid()) {
				rd->free_rid(indirect_cmds_buffer[i]);
			}
			indirect_cmds_buffer[i] = rd->storage_buffer_create(new_cap * sizeof(DrawIndexedIndirectCommand), {}, RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
		}
		indirect_cmds_capacity = new_cap;
	}

	if (p_batch_count > batch_meta_capacity) {
		uint32_t new_cap = MAX(64u, Math::next_power_of_2(p_batch_count));
		if (batch_meta_buffer.is_valid()) {
			rd->free_rid(batch_meta_buffer);
		}
		batch_meta_buffer = rd->storage_buffer_create(new_cap * sizeof(GPUBatchMeta));
		batch_meta_capacity = new_cap;
	}
}

void GPUCullingRD::extract_frustum_planes(const Projection &p_view_proj, float r_planes[6][4], bool p_ignore_near_plane) {
	// Extract inward-facing frustum planes from Vulkan depth-corrected clip-space matrix (Reverse-Z in [0, 1]).
	const Vector4 row0(p_view_proj.columns[0][0], p_view_proj.columns[1][0], p_view_proj.columns[2][0], p_view_proj.columns[3][0]);
	const Vector4 row1(p_view_proj.columns[0][1], p_view_proj.columns[1][1], p_view_proj.columns[2][1], p_view_proj.columns[3][1]);
	const Vector4 row2(p_view_proj.columns[0][2], p_view_proj.columns[1][2], p_view_proj.columns[2][2], p_view_proj.columns[3][2]);
	const Vector4 row3(p_view_proj.columns[0][3], p_view_proj.columns[1][3], p_view_proj.columns[2][3], p_view_proj.columns[3][3]);

	Vector4 raw_planes[6] = {
		row3 + row0, // Left:   x + w >= 0
		row3 - row0, // Right:  w - x >= 0
		row3 + row1, // Bottom: y + w >= 0
		row3 - row1, // Top:    w - y >= 0
		row2, // Far (Reverse-Z):  z >= 0
		row3 - row2, // Near (Reverse-Z): w - z >= 0
	};

	for (int i = 0; i < 6; i++) {
		if (i == 5 && p_ignore_near_plane) {
			// Shadow pancake allows casters behind the near plane to project onto the near plane.
			r_planes[i][0] = 0.0f;
			r_planes[i][1] = 0.0f;
			r_planes[i][2] = 0.0f;
			r_planes[i][3] = 1.0f;
			continue;
		}
		float len = Vector3(raw_planes[i].x, raw_planes[i].y, raw_planes[i].z).length();
		if (len > 1e-6f) {
			raw_planes[i] /= len;
		}
		r_planes[i][0] = raw_planes[i].x;
		r_planes[i][1] = raw_planes[i].y;
		r_planes[i][2] = raw_planes[i].z;
		r_planes[i][3] = raw_planes[i].w;
	}
}

uint32_t GPUCullingRD::select_lod_cpu(const float p_lod_edges[3], uint32_t p_lod_count, float p_inv_aabb_diag, const AABB &p_world_aabb, const Vector3 &p_cam_pos, float p_lod_distance_mult, float p_lod_threshold) {
	if (p_lod_count <= 1 || p_lod_threshold <= 0.0f) {
		return 0;
	}
	Vector3 aabb_min = p_world_aabb.position;
	Vector3 aabb_max = p_world_aabb.position + p_world_aabb.size;
	Vector3 closest(
			CLAMP(p_cam_pos.x, aabb_min.x, aabb_max.x),
			CLAMP(p_cam_pos.y, aabb_min.y, aabb_max.y),
			CLAMP(p_cam_pos.z, aabb_min.z, aabb_max.z));
	float dist = MAX(float((closest - p_cam_pos).length()) * MAX(p_lod_distance_mult, 1e-4f), 0.001f);
	float world_diag = float(p_world_aabb.size.max(Vector3()).length());
	float model_scale = MAX(world_diag * p_inv_aabb_diag, 1e-4f);

	uint32_t chosen = 0;
	uint32_t max_extra = MIN(p_lod_count - 1u, 3u);
	for (uint32_t l = 0; l < max_extra; l++) {
		float screen_size = (p_lod_edges[l] * model_scale) / dist;
		if (screen_size > p_lod_threshold) {
			break;
		}
		chosen = l + 1u;
	}
	return chosen;
}

AABB GPUCullingRD::transform_local_aabb_arvo(const Transform3D &p_world_xform, const AABB &p_local_aabb) {
	Vector3 local_min = p_local_aabb.position;
	Vector3 local_max = p_local_aabb.position + p_local_aabb.size;
	Vector3 local_center = 0.5f * (local_min + local_max);
	Vector3 local_extent = 0.5f * (local_max - local_min).max(Vector3());
	Vector3 world_center = p_world_xform.xform(local_center);
	Vector3 c0 = p_world_xform.basis.get_column(0).abs();
	Vector3 c1 = p_world_xform.basis.get_column(1).abs();
	Vector3 c2 = p_world_xform.basis.get_column(2).abs();
	Vector3 world_extent = c0 * local_extent.x + c1 * local_extent.y + c2 * local_extent.z;
	return AABB(world_center - world_extent, world_extent * 2.0f);
}

void GPUCullingRD::build_hiz_pyramid(RID p_source_depth, RID p_dest_hiz, const Vector<RID> &p_dest_hiz_mips, const Size2i &p_size) {
	ERR_FAIL_COND(p_dest_hiz_mips.is_empty());

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	rd->draw_command_begin_label("Build Hi-Z Occlusion Pyramid");

	// Mip 0: copy source depth buffer into Hi-Z mip 0.
	{
		RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_clamp_sampler, p_source_depth }));
		RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 1, p_dest_hiz_mips[0]);
		RID shader = hiz_shader.version_get_shader(hiz_shader_version, HIZ_MODE_COPY_DEPTH);

		HiZPushConstant pc;
		pc.dest_size[0] = p_size.x;
		pc.dest_size[1] = p_size.y;
		pc.src_size[0] = p_size.x;
		pc.src_size[1] = p_size.y;

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, hiz_pipelines[HIZ_MODE_COPY_DEPTH]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_dst), 0);
		rd->compute_list_set_push_constant(cl, &pc, sizeof(HiZPushConstant));
		rd->compute_list_dispatch_threads(cl, p_size.x, p_size.y, 1);
		rd->compute_list_end();
	}

	// Mip 1..N-1: conservative min-depth reduction.
	Size2i src_size = p_size;
	for (int mip = 1; mip < p_dest_hiz_mips.size(); mip++) {
		Size2i dst_size(MAX(1, src_size.x >> 1), MAX(1, src_size.y >> 1));

		bool odd_w = (src_size.x > 1) && ((src_size.x & 1) != 0);
		bool odd_h = (src_size.y > 1) && ((src_size.y & 1) != 0);
		HiZMode mode = HIZ_MODE_DOWNSAMPLE_DEFAULT;
		if (odd_w && odd_h) {
			mode = HIZ_MODE_DOWNSAMPLE_ODD_WIDTH_AND_HEIGHT;
		} else if (odd_w) {
			mode = HIZ_MODE_DOWNSAMPLE_ODD_WIDTH;
		} else if (odd_h) {
			mode = HIZ_MODE_DOWNSAMPLE_ODD_HEIGHT;
		}

		RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_clamp_sampler, p_dest_hiz_mips[mip - 1] }));
		RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 1, p_dest_hiz_mips[mip]);
		RID shader = hiz_shader.version_get_shader(hiz_shader_version, mode);

		HiZPushConstant pc;
		pc.dest_size[0] = dst_size.x;
		pc.dest_size[1] = dst_size.y;
		pc.src_size[0] = src_size.x;
		pc.src_size[1] = src_size.y;

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, hiz_pipelines[mode]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_dst), 0);
		rd->compute_list_set_push_constant(cl, &pc, sizeof(HiZPushConstant));
		rd->compute_list_dispatch_threads(cl, dst_size.x, dst_size.y, 1);
		rd->compute_list_end();

		src_size = dst_size;
	}

	rd->draw_command_end_label();
}

bool GPUCullingRD::upload_staging_buffers(bool p_prepare_phase2) {
	uint32_t static_count = cpu_cull_instances.size();
	uint32_t mm_job_count = multimesh_jobs.size();
	uint32_t cmd_count = cpu_indirect_cmds.size();
	uint32_t batch_count = cpu_batch_meta.size();

	if ((static_count == 0 && mm_job_count == 0) || cmd_count == 0 || batch_count == 0) {
		active = false;
		phase2_enabled = false;
		return false;
	}

	uint32_t running_cand = static_count;
	for (uint32_t m = 0; m < mm_job_count; m++) {
		multimesh_jobs[m].p2_cand_offset = running_cand;
		running_cand += multimesh_jobs[m].instance_count;
	}

	uint32_t p2_dispatch_slots = 1u + mm_job_count;
	_ensure_buffers(MAX(1u, static_count), cmd_count, batch_count, MAX(1u, total_visible_slots), MAX(1u, running_cand), p2_dispatch_slots);

	RD *rd = RD::get_singleton();
	if (static_count > 0) {
		rd->buffer_update(cull_instances_buffer, 0, static_count * sizeof(CullInstanceData), cpu_cull_instances.ptr());
	}
	rd->buffer_update(indirect_cmds_buffer[0], 0, cmd_count * sizeof(DrawIndexedIndirectCommand), cpu_indirect_cmds.ptr());
	rd->buffer_update(batch_meta_buffer, 0, batch_count * sizeof(GPUBatchMeta), cpu_batch_meta.ptr());

	if (p_prepare_phase2) {
		rd->buffer_update(indirect_cmds_buffer[1], 0, cmd_count * sizeof(DrawIndexedIndirectCommand), cpu_indirect_cmds.ptr());
		LocalVector<uint32_t> dispatch_reset;
		dispatch_reset.resize(p2_dispatch_slots * 4);
		for (uint32_t s = 0; s < p2_dispatch_slots; s++) {
			dispatch_reset[s * 4 + 0] = 0;
			dispatch_reset[s * 4 + 1] = 1;
			dispatch_reset[s * 4 + 2] = 1;
			dispatch_reset[s * 4 + 3] = 0;
		}
		rd->buffer_update(phase2_dispatch_buffer, 0, dispatch_reset.size() * sizeof(uint32_t), dispatch_reset.ptr());
	}

	active = true;
	return true;
}

static void _fill_mm_ubo(GPUCullingRD::CullParamsUBO &r_ubo, const GPUCullingRD::MultiMeshCullJob &p_job, uint32_t p_dispatch_slot) {
	Projection owner_proj(p_job.owner_transform);
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			r_ubo.mm_owner_transform[i * 4 + j] = float(owner_proj.columns[i][j]);
		}
	}
	Vector3 lmin = p_job.local_aabb.position;
	Vector3 lmax = p_job.local_aabb.position + p_job.local_aabb.size;
	r_ubo.mm_aabb_min_batch[0] = float(lmin.x);
	r_ubo.mm_aabb_min_batch[1] = float(lmin.y);
	r_ubo.mm_aabb_min_batch[2] = float(lmin.z);
	memcpy(&r_ubo.mm_aabb_min_batch[3], &p_job.batch_index, sizeof(uint32_t));

	r_ubo.mm_aabb_max_stride[0] = float(lmax.x);
	r_ubo.mm_aabb_max_stride[1] = float(lmax.y);
	r_ubo.mm_aabb_max_stride[2] = float(lmax.z);
	memcpy(&r_ubo.mm_aabb_max_stride[3], &p_job.stride_vec4, sizeof(uint32_t));

	r_ubo.instance_count = p_job.instance_count;
	r_ubo.instance_offset = 0;
	r_ubo.dispatch_slot = p_dispatch_slot;
	r_ubo.mm_base_offset = p_job.base_offset;
	r_ubo.mm_p2_cand_offset = p_job.p2_cand_offset;
	r_ubo.mm_skip_flags = p_job.skip_flags;
}

void GPUCullingRD::dispatch_frustum_slice(const Projection &p_view_projection, const Transform3D &p_view_transform, bool p_ignore_near_plane, const Vector3 &p_lod_cam_pos, float p_lod_distance_mult, float p_lod_threshold, bool p_enable_dynamic_lod, uint32_t p_static_offset, uint32_t p_static_count, uint32_t p_mm_job_from, uint32_t p_mm_job_count) {
	if (!active || (p_static_count == 0 && p_mm_job_count == 0)) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	Projection dc;
	dc.set_depth_correction(true);
	Projection view_proj = (dc * p_view_projection) * Projection(p_view_transform.affine_inverse());

	CullParamsUBO base_ubo = {};
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			base_ubo.hiz_view_proj[i * 4 + j] = float(view_proj.columns[i][j]);
		}
	}
	extract_frustum_planes(view_proj, base_ubo.frustum_planes, p_ignore_near_plane);
	base_ubo.cam_pos_lod_mult[0] = float(p_lod_cam_pos.x);
	base_ubo.cam_pos_lod_mult[1] = float(p_lod_cam_pos.y);
	base_ubo.cam_pos_lod_mult[2] = float(p_lod_cam_pos.z);
	base_ubo.cam_pos_lod_mult[3] = p_lod_distance_mult;
	base_ubo.hiz_size[0] = 1;
	base_ubo.hiz_size[1] = 1;
	base_ubo.hiz_mip_count = 1;
	base_ubo.cull_flags = CULL_FLAG_FRUSTUM | (p_enable_dynamic_lod ? CULL_FLAG_DYNAMIC_LOD : 0u);
	base_ubo.lod_threshold = p_lod_threshold;

	RD::Uniform u_indirect(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, indirect_cmds_buffer[0]);
	RD::Uniform u_visible(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, visible_indices_buffer[0]);
	RD::Uniform u_p2_dispatch(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, phase2_dispatch_buffer);
	RD::Uniform u_p2_cands(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, phase2_candidates_buffer);
	RD::Uniform u_hiz(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 6, Vector<RID>({ nearest_clamp_sampler, dummy_hiz_texture }));
	RD::Uniform u_batch_meta(RD::UNIFORM_TYPE_STORAGE_BUFFER, 7, batch_meta_buffer);

	if (p_static_count > 0) {
		CullParamsUBO ubo = base_ubo;
		ubo.instance_count = p_static_count;
		ubo.instance_offset = p_static_offset;
		ubo.dispatch_slot = 0;
		RID ubo_rid = _acquire_params_ubo();
		rd->buffer_update(ubo_rid, 0, sizeof(CullParamsUBO), &ubo);

		RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_PHASE_1);
		RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, ubo_rid);
		RD::Uniform u_instances(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, cull_instances_buffer);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_PHASE_1]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_instances, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_meta), 0);
		rd->compute_list_dispatch_threads(cl, p_static_count, 1, 1);
		rd->compute_list_end();
	}

	if (p_mm_job_count > 0) {
		RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_MULTIMESH_PHASE_1);
		for (uint32_t j = 0; j < p_mm_job_count; j++) {
			uint32_t job_idx = p_mm_job_from + j;
			const MultiMeshCullJob &job = multimesh_jobs[job_idx];
			if (job.instance_count == 0 || !job.transform_buffer.is_valid()) {
				continue;
			}
			CullParamsUBO ubo = base_ubo;
			_fill_mm_ubo(ubo, job, 1u + job_idx);
			RID ubo_rid = _acquire_params_ubo();
			rd->buffer_update(ubo_rid, 0, sizeof(CullParamsUBO), &ubo);

			RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, ubo_rid);
			RD::Uniform u_mm_buf(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, job.transform_buffer);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_MULTIMESH_PHASE_1]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_mm_buf, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_meta), 0);
			rd->compute_list_dispatch_threads(cl, job.instance_count, 1, 1);
			rd->compute_list_end();
		}
	}
}

void GPUCullingRD::dispatch_phase1(const Projection &p_cam_projection, const Transform3D &p_cam_transform, const Projection &p_prev_cam_projection, const Transform3D &p_prev_cam_transform, RID p_prev_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count, bool p_enable_hiz, bool p_record_phase2, const Vector3 &p_lod_cam_pos, float p_lod_distance_mult, float p_lod_threshold, bool p_enable_dynamic_lod) {
	if (!upload_staging_buffers(p_record_phase2)) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	rd->draw_command_begin_label("GPU Culling Phase 1");

	Projection dc;
	dc.set_depth_correction(true);
	Projection curr_view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());
	Projection prev_view_proj = (dc * p_prev_cam_projection) * Projection(p_prev_cam_transform.affine_inverse());

	CullParamsUBO base_ubo = {};
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			base_ubo.hiz_view_proj[i * 4 + j] = float(prev_view_proj.columns[i][j]);
		}
	}
	extract_frustum_planes(curr_view_proj, base_ubo.frustum_planes, false);
	base_ubo.cam_pos_lod_mult[0] = float(p_lod_cam_pos.x);
	base_ubo.cam_pos_lod_mult[1] = float(p_lod_cam_pos.y);
	base_ubo.cam_pos_lod_mult[2] = float(p_lod_cam_pos.z);
	base_ubo.cam_pos_lod_mult[3] = p_lod_distance_mult;
	base_ubo.hiz_size[0] = p_hiz_size.x;
	base_ubo.hiz_size[1] = p_hiz_size.y;
	base_ubo.hiz_mip_count = MAX(1u, p_hiz_mip_count);
	base_ubo.cull_flags = CULL_FLAG_FRUSTUM | (p_enable_dynamic_lod ? CULL_FLAG_DYNAMIC_LOD : 0u);
	base_ubo.lod_threshold = p_lod_threshold;
	if (p_enable_hiz && p_prev_hiz.is_valid()) {
		base_ubo.cull_flags |= CULL_FLAG_HIZ;
		if (p_record_phase2) {
			base_ubo.cull_flags |= CULL_FLAG_RECORD_PHASE2;
		}
	}

	RID hiz_tex = (p_enable_hiz && p_prev_hiz.is_valid()) ? p_prev_hiz : dummy_hiz_texture;
	RD::Uniform u_indirect(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, indirect_cmds_buffer[0]);
	RD::Uniform u_visible(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, visible_indices_buffer[0]);
	RD::Uniform u_p2_dispatch(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, phase2_dispatch_buffer);
	RD::Uniform u_p2_cands(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, phase2_candidates_buffer);
	RD::Uniform u_hiz(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 6, Vector<RID>({ nearest_clamp_sampler, hiz_tex }));
	RD::Uniform u_batch_meta(RD::UNIFORM_TYPE_STORAGE_BUFFER, 7, batch_meta_buffer);

	uint32_t static_count = cpu_cull_instances.size();
	if (static_count > 0) {
		CullParamsUBO ubo = base_ubo;
		ubo.instance_count = static_count;
		ubo.instance_offset = 0;
		ubo.dispatch_slot = 0;
		RID ubo_rid = _acquire_params_ubo();
		rd->buffer_update(ubo_rid, 0, sizeof(CullParamsUBO), &ubo);

		RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_PHASE_1);
		RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, ubo_rid);
		RD::Uniform u_instances(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, cull_instances_buffer);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_PHASE_1]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_instances, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_meta), 0);
		rd->compute_list_dispatch_threads(cl, static_count, 1, 1);
		rd->compute_list_end();
	}

	if (!multimesh_jobs.is_empty()) {
		RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_MULTIMESH_PHASE_1);
		for (uint32_t m = 0; m < multimesh_jobs.size(); m++) {
			const MultiMeshCullJob &job = multimesh_jobs[m];
			if (job.instance_count == 0 || !job.transform_buffer.is_valid()) {
				continue;
			}
			CullParamsUBO ubo = base_ubo;
			_fill_mm_ubo(ubo, job, 1u + m);
			RID ubo_rid = _acquire_params_ubo();
			rd->buffer_update(ubo_rid, 0, sizeof(CullParamsUBO), &ubo);

			RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, ubo_rid);
			RD::Uniform u_mm_buf(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, job.transform_buffer);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_MULTIMESH_PHASE_1]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_mm_buf, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_meta), 0);
			rd->compute_list_dispatch_threads(cl, job.instance_count, 1, 1);
			rd->compute_list_end();
		}
	}

	phase2_enabled = (base_ubo.cull_flags & CULL_FLAG_RECORD_PHASE2) != 0;
	rd->draw_command_end_label();
}

void GPUCullingRD::dispatch_phase2(const Projection &p_cam_projection, const Transform3D &p_cam_transform, RID p_curr_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count, const Vector3 &p_lod_cam_pos, float p_lod_distance_mult, float p_lod_threshold, bool p_enable_dynamic_lod) {
	if (!active || !phase2_enabled || !p_curr_hiz.is_valid()) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	rd->draw_command_begin_label("GPU Culling Phase 2 (Disocclusion)");

	Projection dc;
	dc.set_depth_correction(true);
	Projection view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());

	CullParamsUBO base_ubo = {};
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			base_ubo.hiz_view_proj[i * 4 + j] = float(view_proj.columns[i][j]);
		}
	}
	extract_frustum_planes(view_proj, base_ubo.frustum_planes, false);
	base_ubo.cam_pos_lod_mult[0] = float(p_lod_cam_pos.x);
	base_ubo.cam_pos_lod_mult[1] = float(p_lod_cam_pos.y);
	base_ubo.cam_pos_lod_mult[2] = float(p_lod_cam_pos.z);
	base_ubo.cam_pos_lod_mult[3] = p_lod_distance_mult;
	base_ubo.hiz_size[0] = p_hiz_size.x;
	base_ubo.hiz_size[1] = p_hiz_size.y;
	base_ubo.hiz_mip_count = MAX(1u, p_hiz_mip_count);
	base_ubo.cull_flags = CULL_FLAG_HIZ | (p_enable_dynamic_lod ? CULL_FLAG_DYNAMIC_LOD : 0u);
	base_ubo.lod_threshold = p_lod_threshold;

	RD::Uniform u_indirect(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, indirect_cmds_buffer[1]);
	RD::Uniform u_visible(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, visible_indices_buffer[1]);
	RD::Uniform u_p2_dispatch(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, phase2_dispatch_buffer);
	RD::Uniform u_p2_cands(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, phase2_candidates_buffer);
	RD::Uniform u_hiz(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 6, Vector<RID>({ nearest_clamp_sampler, p_curr_hiz }));
	RD::Uniform u_batch_meta(RD::UNIFORM_TYPE_STORAGE_BUFFER, 7, batch_meta_buffer);

	if (!cpu_cull_instances.is_empty()) {
		CullParamsUBO ubo = base_ubo;
		ubo.instance_count = cpu_cull_instances.size();
		ubo.instance_offset = 0;
		ubo.dispatch_slot = 0;
		RID ubo_rid = _acquire_params_ubo();
		rd->buffer_update(ubo_rid, 0, sizeof(CullParamsUBO), &ubo);

		RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_PHASE_2);
		RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, ubo_rid);
		RD::Uniform u_instances(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, cull_instances_buffer);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_PHASE_2]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_instances, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_meta), 0);
		rd->compute_list_dispatch_indirect(cl, phase2_dispatch_buffer, 0);
		rd->compute_list_end();
	}

	if (!multimesh_jobs.is_empty()) {
		RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_MULTIMESH_PHASE_2);
		for (uint32_t m = 0; m < multimesh_jobs.size(); m++) {
			const MultiMeshCullJob &job = multimesh_jobs[m];
			if (job.instance_count == 0 || !job.transform_buffer.is_valid()) {
				continue;
			}
			uint32_t slot = 1u + m;
			CullParamsUBO ubo = base_ubo;
			_fill_mm_ubo(ubo, job, slot);
			RID ubo_rid = _acquire_params_ubo();
			rd->buffer_update(ubo_rid, 0, sizeof(CullParamsUBO), &ubo);

			RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, ubo_rid);
			RD::Uniform u_mm_buf(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, job.transform_buffer);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_MULTIMESH_PHASE_2]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_mm_buf, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_meta), 0);
			rd->compute_list_dispatch_indirect(cl, phase2_dispatch_buffer, slot * sizeof(uint32_t) * 4);
			rd->compute_list_end();
		}
	}

	rd->draw_command_end_label();
}
