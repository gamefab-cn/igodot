/**************************************************************************/
/*  gpu_culling_rd.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "gpu_culling_rd.h"

#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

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

	for (int i = 0; i < 2; i++) {
		params_ubo[i] = rd->uniform_buffer_create(sizeof(CullParamsUBO));
	}

	{
		uint32_t dispatch_init[4] = { 0, 1, 1, 0 };
		phase2_dispatch_buffer = rd->storage_buffer_create(sizeof(dispatch_init), Span<uint8_t>(reinterpret_cast<uint8_t *>(dispatch_init), sizeof(dispatch_init)), RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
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

	for (int i = 0; i < 2; i++) {
		if (params_ubo[i].is_valid()) {
			rd->free_rid(params_ubo[i]);
			params_ubo[i] = RID();
		}
		if (indirect_cmds_buffer[i].is_valid()) {
			rd->free_rid(indirect_cmds_buffer[i]);
			indirect_cmds_buffer[i] = RID();
		}
		if (visible_indices_buffer[i].is_valid()) {
			rd->free_rid(visible_indices_buffer[i]);
			visible_indices_buffer[i] = RID();
		}
	}

	if (batch_offsets_buffer.is_valid()) {
		rd->free_rid(batch_offsets_buffer);
		batch_offsets_buffer = RID();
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
	visible_indices_capacity = 0;
	phase2_candidates_capacity = 0;
}

void GPUCullingRD::begin_frame() {
	cpu_cull_instances.clear();
	cpu_indirect_cmds.clear();
	cpu_batch_offsets.clear();
	batches.clear();
	active = false;
	phase2_enabled = false;
}

void GPUCullingRD::add_batch(uint32_t p_first_element, uint32_t p_index_count, uint32_t p_max_instances) {
	uint32_t offset = cpu_cull_instances.size();

	BatchInfo info;
	info.first_element = p_first_element;
	info.instance_offset = offset;
	info.max_instances = p_max_instances;
	info.index_count = p_index_count;
	batches.push_back(info);

	DrawIndexedIndirectCommand cmd;
	cmd.index_count = p_index_count;
	cmd.instance_count = 0;
	cmd.first_index = 0;
	cmd.vertex_offset = 0;
	cmd.first_instance = 0; // Keep gl_InstanceIndex 0-based; base offset is passed via push constant & batch_offsets_buffer.
	cpu_indirect_cmds.push_back(cmd);
	cpu_batch_offsets.push_back(offset);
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

void GPUCullingRD::_ensure_buffers(uint32_t p_instance_count, uint32_t p_batch_count) {
	RD *rd = RD::get_singleton();

	if (p_instance_count > cull_instances_capacity) {
		uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_instance_count));
		if (cull_instances_buffer.is_valid()) {
			rd->free_rid(cull_instances_buffer);
		}
		cull_instances_buffer = rd->storage_buffer_create(new_cap * sizeof(CullInstanceData));
		cull_instances_capacity = new_cap;
	}

	if (p_instance_count > visible_indices_capacity) {
		uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_instance_count));
		for (int i = 0; i < 2; i++) {
			if (visible_indices_buffer[i].is_valid()) {
				rd->free_rid(visible_indices_buffer[i]);
			}
			visible_indices_buffer[i] = rd->storage_buffer_create(new_cap * sizeof(uint32_t));
		}
		visible_indices_capacity = new_cap;
	}

	if (p_instance_count > phase2_candidates_capacity) {
		uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_instance_count));
		if (phase2_candidates_buffer.is_valid()) {
			rd->free_rid(phase2_candidates_buffer);
		}
		phase2_candidates_buffer = rd->storage_buffer_create(new_cap * sizeof(uint32_t));
		phase2_candidates_capacity = new_cap;
	}

	if (p_batch_count > indirect_cmds_capacity) {
		uint32_t new_cap = MAX(64u, Math::next_power_of_2(p_batch_count));
		for (int i = 0; i < 2; i++) {
			if (indirect_cmds_buffer[i].is_valid()) {
				rd->free_rid(indirect_cmds_buffer[i]);
			}
			indirect_cmds_buffer[i] = rd->storage_buffer_create(new_cap * sizeof(DrawIndexedIndirectCommand), {}, RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
		}
		if (batch_offsets_buffer.is_valid()) {
			rd->free_rid(batch_offsets_buffer);
		}
		batch_offsets_buffer = rd->storage_buffer_create(new_cap * sizeof(uint32_t));
		indirect_cmds_capacity = new_cap;
	}
}

void GPUCullingRD::_extract_frustum_planes(const Projection &p_view_proj, float r_planes[6][4]) {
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

void GPUCullingRD::dispatch_phase1(const Projection &p_cam_projection, const Transform3D &p_cam_transform, const Projection &p_prev_cam_projection, const Transform3D &p_prev_cam_transform, RID p_prev_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count, bool p_enable_hiz, bool p_record_phase2) {
	uint32_t inst_count = cpu_cull_instances.size();
	uint32_t batch_count = cpu_indirect_cmds.size();
	if (inst_count == 0 || batch_count == 0) {
		active = false;
		phase2_enabled = false;
		return;
	}

	_ensure_buffers(inst_count, batch_count);

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	rd->draw_command_begin_label("GPU Culling Phase 1");

	// Upload instance AABBs, batch offsets, and reset indirect draw commands.
	rd->buffer_update(cull_instances_buffer, 0, inst_count * sizeof(CullInstanceData), cpu_cull_instances.ptr());
	rd->buffer_update(indirect_cmds_buffer[0], 0, batch_count * sizeof(DrawIndexedIndirectCommand), cpu_indirect_cmds.ptr());
	rd->buffer_update(batch_offsets_buffer, 0, batch_count * sizeof(uint32_t), cpu_batch_offsets.ptr());

	if (p_record_phase2) {
		rd->buffer_update(indirect_cmds_buffer[1], 0, batch_count * sizeof(DrawIndexedIndirectCommand), cpu_indirect_cmds.ptr());
		uint32_t dispatch_reset[4] = { 0, 1, 1, 0 };
		rd->buffer_update(phase2_dispatch_buffer, 0, sizeof(dispatch_reset), dispatch_reset);
	}

	Projection dc;
	dc.set_depth_correction(true);
	Projection curr_view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());
	Projection prev_view_proj = (dc * p_prev_cam_projection) * Projection(p_prev_cam_transform.affine_inverse());

	CullParamsUBO ubo = {};
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			ubo.view_proj[i * 4 + j] = float(prev_view_proj.columns[i][j]);
		}
	}
	_extract_frustum_planes(curr_view_proj, ubo.frustum_planes);
	ubo.hiz_size[0] = p_hiz_size.x;
	ubo.hiz_size[1] = p_hiz_size.y;
	ubo.hiz_mip_count = MAX(1u, p_hiz_mip_count);
	ubo.instance_count = inst_count;
	ubo.cull_flags = CULL_FLAG_FRUSTUM;
	if (p_enable_hiz && p_prev_hiz.is_valid()) {
		ubo.cull_flags |= CULL_FLAG_HIZ;
		if (p_record_phase2) {
			ubo.cull_flags |= CULL_FLAG_RECORD_PHASE2;
		}
	}

	rd->buffer_update(params_ubo[0], 0, sizeof(CullParamsUBO), &ubo);

	RID hiz_tex = (p_enable_hiz && p_prev_hiz.is_valid()) ? p_prev_hiz : dummy_hiz_texture;
	RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_PHASE_1);

	RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, params_ubo[0]);
	RD::Uniform u_instances(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, cull_instances_buffer);
	RD::Uniform u_indirect(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, indirect_cmds_buffer[0]);
	RD::Uniform u_visible(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, visible_indices_buffer[0]);
	RD::Uniform u_p2_dispatch(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, phase2_dispatch_buffer);
	RD::Uniform u_p2_cands(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, phase2_candidates_buffer);
	RD::Uniform u_hiz(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 6, Vector<RID>({ nearest_clamp_sampler, hiz_tex }));
	RD::Uniform u_batch_ofs(RD::UNIFORM_TYPE_STORAGE_BUFFER, 7, batch_offsets_buffer);

	RD::ComputeListID cl = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_PHASE_1]);
	rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_instances, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_ofs), 0);
	rd->compute_list_dispatch_threads(cl, inst_count, 1, 1);
	rd->compute_list_end();

	active = true;
	phase2_enabled = (ubo.cull_flags & CULL_FLAG_RECORD_PHASE2) != 0;

	rd->draw_command_end_label();
}

void GPUCullingRD::dispatch_phase2(const Projection &p_cam_projection, const Transform3D &p_cam_transform, RID p_curr_hiz, const Size2i &p_hiz_size, uint32_t p_hiz_mip_count) {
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
	CullParamsUBO ubo = {};
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			ubo.view_proj[i * 4 + j] = float(view_proj.columns[i][j]);
		}
	}
	_extract_frustum_planes(view_proj, ubo.frustum_planes);
	ubo.hiz_size[0] = p_hiz_size.x;
	ubo.hiz_size[1] = p_hiz_size.y;
	ubo.hiz_mip_count = MAX(1u, p_hiz_mip_count);
	ubo.instance_count = cpu_cull_instances.size();
	ubo.cull_flags = CULL_FLAG_HIZ;

	rd->buffer_update(params_ubo[1], 0, sizeof(CullParamsUBO), &ubo);

	RID shader = cull_shader.version_get_shader(cull_shader_version, CULL_MODE_PHASE_2);

	RD::Uniform u_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, params_ubo[1]);
	RD::Uniform u_instances(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, cull_instances_buffer);
	RD::Uniform u_indirect(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, indirect_cmds_buffer[1]);
	RD::Uniform u_visible(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, visible_indices_buffer[1]);
	RD::Uniform u_p2_dispatch(RD::UNIFORM_TYPE_STORAGE_BUFFER, 4, phase2_dispatch_buffer);
	RD::Uniform u_p2_cands(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, phase2_candidates_buffer);
	RD::Uniform u_hiz(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 6, Vector<RID>({ nearest_clamp_sampler, p_curr_hiz }));
	RD::Uniform u_batch_ofs(RD::UNIFORM_TYPE_STORAGE_BUFFER, 7, batch_offsets_buffer);

	RD::ComputeListID cl = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(cl, cull_pipelines[CULL_MODE_PHASE_2]);
	rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_params, u_instances, u_indirect, u_visible, u_p2_dispatch, u_p2_cands, u_hiz, u_batch_ofs), 0);
	rd->compute_list_dispatch_indirect(cl, phase2_dispatch_buffer, 0);
	rd->compute_list_end();

	rd->draw_command_end_label();
}
