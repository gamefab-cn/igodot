/**************************************************************************/
/*  scene_raytracing_rd.cpp                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "scene_raytracing_rd.h"

#include "core/config/project_settings.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

using namespace RendererSceneRenderImplementation;

SceneRaytracingRD::SceneRaytracingRD() {
}

SceneRaytracingRD::~SceneRaytracingRD() {
	finalize();
}

void SceneRaytracingRD::initialize() {
	RD *rd = RD::get_singleton();
	if (!rd) {
		return;
	}

	supported = rd->has_feature(RD::SUPPORTS_RAY_QUERY) && rd->has_feature(RD::SUPPORTS_BUFFER_DEVICE_ADDRESS);
	if (!supported) {
		return;
	}

	{
		Vector<String> modes;
		modes.push_back("\n");
		rt_shadows_shader.initialize(modes);
		rt_shadows_shader_version = rt_shadows_shader.version_create();
		rt_shadows_pipeline = rd->compute_pipeline_create(rt_shadows_shader.version_get_shader(rt_shadows_shader_version, 0));
		rt_shadows_ubo = rd->uniform_buffer_create(sizeof(RTShadowParamsUBO));
	}

	{
		Vector<String> ao_modes;
		ao_modes.push_back("\n");
		rt_ao_shader.initialize(ao_modes);
		rt_ao_shader_version = rt_ao_shader.version_create();
		rt_ao_pipeline = rd->compute_pipeline_create(rt_ao_shader.version_get_shader(rt_ao_shader_version, 0));
		rt_ao_ubo = rd->uniform_buffer_create(sizeof(RTAOParamsUBO));
	}

	{
		Vector<String> denoise_modes;
		denoise_modes.push_back("\n#define MODE_TEMPORAL\n"); // DENOISE_MODE_TEMPORAL (rgba8)
		denoise_modes.push_back("\n#define MODE_ATROUS\n"); // DENOISE_MODE_ATROUS (rgba8)
		denoise_modes.push_back("\n#define MODE_TEMPORAL\n#define MODE_SINGLE_CHANNEL\n"); // DENOISE_MODE_TEMPORAL_R8 (r8)
		denoise_modes.push_back("\n#define MODE_ATROUS\n#define MODE_SINGLE_CHANNEL\n"); // DENOISE_MODE_ATROUS_R8 (r8)
		denoise_shader.initialize(denoise_modes);
		denoise_shader_version = denoise_shader.version_create();
		for (int i = 0; i < DENOISE_MODE_MAX; i++) {
			denoise_pipelines[i] = rd->compute_pipeline_create(denoise_shader.version_get_shader(denoise_shader_version, i));
		}
		for (int i = 0; i < 3; i++) {
			denoise_ubo[i] = rd->uniform_buffer_create(sizeof(RTShadowDenoiseUBO));
			ao_denoise_ubo[i] = rd->uniform_buffer_create(sizeof(RTShadowDenoiseUBO));
		}
	}

	{
		Vector<String> rtr_modes;
		rtr_modes.push_back("\n");
		rt_reflections_shader.initialize(rtr_modes);
		rt_reflections_shader_version = rt_reflections_shader.version_create();
		rt_reflections_pipeline = rd->compute_pipeline_create(rt_reflections_shader.version_get_shader(rt_reflections_shader_version, 0));
		rt_reflections_ubo = rd->uniform_buffer_create(sizeof(RTReflectionParamsUBO));
	}

	{
		Vector<String> apv_modes;
		apv_modes.push_back("\n");
		apv_bake_shader.initialize(apv_modes);
		apv_bake_shader_version = apv_bake_shader.version_create();
		apv_bake_pipeline = rd->compute_pipeline_create(apv_bake_shader.version_get_shader(apv_bake_shader_version, 0));
		apv_bake_ubo = rd->uniform_buffer_create(sizeof(APVBakeParamsUBO));
	}

	{
		RD::SamplerState sampler_state;
		sampler_state.mag_filter = RD::SAMPLER_FILTER_NEAREST;
		sampler_state.min_filter = RD::SAMPLER_FILTER_NEAREST;
		sampler_state.mip_filter = RD::SAMPLER_FILTER_NEAREST;
		sampler_state.repeat_u = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
		sampler_state.repeat_v = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
		sampler_state.repeat_w = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
		nearest_sampler = rd->sampler_create(sampler_state);

		sampler_state.mag_filter = RD::SAMPLER_FILTER_LINEAR;
		sampler_state.min_filter = RD::SAMPLER_FILTER_LINEAR;
		linear_sampler = rd->sampler_create(sampler_state);
	}
}

void SceneRaytracingRD::finalize() {
	RD *rd = RD::get_singleton();
	if (!rd) {
		return;
	}

	if (rt_shadows_pipeline.is_valid()) {
		rd->free_rid(rt_shadows_pipeline);
		rt_shadows_pipeline = RID();
	}
	if (rt_shadows_shader_version.is_valid()) {
		rt_shadows_shader.version_free(rt_shadows_shader_version);
		rt_shadows_shader_version = RID();
	}
	if (rt_shadows_ubo.is_valid()) {
		rd->free_rid(rt_shadows_ubo);
		rt_shadows_ubo = RID();
	}

	if (rt_ao_pipeline.is_valid()) {
		rd->free_rid(rt_ao_pipeline);
		rt_ao_pipeline = RID();
	}
	if (rt_ao_shader_version.is_valid()) {
		rt_ao_shader.version_free(rt_ao_shader_version);
		rt_ao_shader_version = RID();
	}
	if (rt_ao_ubo.is_valid()) {
		rd->free_rid(rt_ao_ubo);
		rt_ao_ubo = RID();
	}

	for (int i = 0; i < DENOISE_MODE_MAX; i++) {
		if (denoise_pipelines[i].is_valid()) {
			rd->free_rid(denoise_pipelines[i]);
			denoise_pipelines[i] = RID();
		}
	}
	if (denoise_shader_version.is_valid()) {
		denoise_shader.version_free(denoise_shader_version);
		denoise_shader_version = RID();
	}
	for (int i = 0; i < 3; i++) {
		if (denoise_ubo[i].is_valid()) {
			rd->free_rid(denoise_ubo[i]);
			denoise_ubo[i] = RID();
		}
		if (ao_denoise_ubo[i].is_valid()) {
			rd->free_rid(ao_denoise_ubo[i]);
			ao_denoise_ubo[i] = RID();
		}
	}

	if (rt_reflections_pipeline.is_valid()) {
		rd->free_rid(rt_reflections_pipeline);
		rt_reflections_pipeline = RID();
	}
	if (rt_reflections_shader_version.is_valid()) {
		rt_reflections_shader.version_free(rt_reflections_shader_version);
		rt_reflections_shader_version = RID();
	}
	if (rt_reflections_ubo.is_valid()) {
		rd->free_rid(rt_reflections_ubo);
		rt_reflections_ubo = RID();
	}

	if (apv_bake_pipeline.is_valid()) {
		rd->free_rid(apv_bake_pipeline);
		apv_bake_pipeline = RID();
	}
	if (apv_bake_shader_version.is_valid()) {
		apv_bake_shader.version_free(apv_bake_shader_version);
		apv_bake_shader_version = RID();
	}
	if (apv_bake_ubo.is_valid()) {
		rd->free_rid(apv_bake_ubo);
		apv_bake_ubo = RID();
	}

	if (nearest_sampler.is_valid()) {
		rd->free_rid(nearest_sampler);
		nearest_sampler = RID();
	}
	if (linear_sampler.is_valid()) {
		rd->free_rid(linear_sampler);
		linear_sampler = RID();
	}
	if (tlas.is_valid()) {
		rd->free_rid(tlas);
		tlas = RID();
	}
	if (instance_desc_buffer.is_valid()) {
		rd->free_rid(instance_desc_buffer);
		instance_desc_buffer = RID();
	}

	tlas_capacity = 0;
	instance_desc_capacity = 0;
	tlas_instances.clear();
	tlas_instance_descs.clear();
	tlas_built_this_frame = false;
	supported = false;
}

void SceneRaytracingRD::begin_frame() {
	tlas_instances.clear();
	tlas_instance_descs.clear();
	tlas_built_this_frame = false;
}

void SceneRaytracingRD::add_instance(
		RID p_blas,
		const Transform3D &p_world_transform,
		uint32_t p_instance_id,
		uint64_t p_vb_addr,
		uint64_t p_ib_addr,
		uint32_t p_geo_flags,
		const Color &p_albedo,
		const Color &p_emission,
		float p_roughness,
		float p_metallic,
		uint8_t p_mask) {
	if (!supported || !p_blas.is_valid()) {
		return;
	}

	const uint32_t dense_index = uint32_t(tlas_instance_descs.size());
	(void)p_instance_id;

	RD::AccelerationStructureInstance inst;
	inst.transform = p_world_transform;
	inst.id = dense_index; // 1:1 dense index into instance_desc_buffer SSBO.
	inst.mask = p_mask;
	inst.hit_sbt_range = 0;
	inst.flags.set_flag(RD::ACCELERATION_STRUCTURE_INSTANCE_FORCE_OPAQUE_BIT);
	inst.blas = p_blas;
	tlas_instances.push_back(inst);

	RTInstanceDesc desc = {};
	desc.vb_addr_lo = uint32_t(p_vb_addr & 0xFFFFFFFFull);
	desc.vb_addr_hi = uint32_t((p_vb_addr >> 32u) & 0xFFFFFFFFull);
	desc.ib_addr_lo = uint32_t(p_ib_addr & 0xFFFFFFFFull);
	desc.ib_addr_hi = uint32_t((p_ib_addr >> 32u) & 0xFFFFFFFFull);
	desc.geo_flags = p_geo_flags;
	desc.roughness = CLAMP(p_roughness, 0.0f, 1.0f);
	desc.metallic = CLAMP(p_metallic, 0.0f, 1.0f);
	desc.albedo[0] = MAX(0.0f, p_albedo.r);
	desc.albedo[1] = MAX(0.0f, p_albedo.g);
	desc.albedo[2] = MAX(0.0f, p_albedo.b);
	desc.albedo[3] = 1.0f;
	desc.emission[0] = MAX(0.0f, p_emission.r);
	desc.emission[1] = MAX(0.0f, p_emission.g);
	desc.emission[2] = MAX(0.0f, p_emission.b);
	desc.emission[3] = 0.0f;
	tlas_instance_descs.push_back(desc);
}

void SceneRaytracingRD::_ensure_tlas(uint32_t p_instance_count) {
	if (p_instance_count <= tlas_capacity && tlas.is_valid()) {
		return;
	}

	RD *rd = RD::get_singleton();
	if (tlas.is_valid()) {
		rd->free_rid(tlas);
	}
	uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_instance_count));
	tlas = rd->tlas_create(new_cap, RD::ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT);
	tlas_capacity = tlas.is_valid() ? new_cap : 0;
}

void SceneRaytracingRD::_ensure_instance_desc_buffer(uint32_t p_instance_count) {
	if (p_instance_count <= instance_desc_capacity && instance_desc_buffer.is_valid()) {
		return;
	}

	RD *rd = RD::get_singleton();
	if (instance_desc_buffer.is_valid()) {
		rd->free_rid(instance_desc_buffer);
	}
	uint32_t new_cap = MAX(256u, Math::next_power_of_2(p_instance_count));
	instance_desc_buffer = rd->storage_buffer_create(new_cap * sizeof(RTInstanceDesc));
	instance_desc_capacity = instance_desc_buffer.is_valid() ? new_cap : 0;
}

bool SceneRaytracingRD::build_tlas() {
	if (!supported || tlas_instances.is_empty()) {
		tlas_built_this_frame = false;
		return false;
	}

	_ensure_tlas(tlas_instances.size());
	_ensure_instance_desc_buffer(tlas_instance_descs.size());
	if (!tlas.is_valid() || !instance_desc_buffer.is_valid()) {
		tlas_built_this_frame = false;
		return false;
	}

	RD *rd = RD::get_singleton();
	rd->draw_command_begin_label("Build Scene TLAS");
	rd->buffer_update(instance_desc_buffer, 0, tlas_instance_descs.size() * sizeof(RTInstanceDesc), tlas_instance_descs.ptr());
	Error err = rd->tlas_build(tlas, Span<RD::AccelerationStructureInstance>(tlas_instances.ptr(), tlas_instances.size()));
	rd->draw_command_end_label();
	tlas_built_this_frame = (err == OK);
	return tlas_built_this_frame;
}

void SceneRaytracingRD::render_directional_shadows(
		RID p_depth_texture,
		RID p_normal_roughness_texture,
		RID p_dest_shadow_mask,
		RID p_raw_shadow_texture,
		RID p_prev_history_texture,
		RID p_curr_history_texture,
		RID p_temp_shadow_texture,
		bool p_history_valid,
		const Size2i &p_screen_size,
		const Projection &p_cam_projection,
		const Transform3D &p_cam_transform,
		const Projection &p_prev_cam_projection,
		const Transform3D &p_prev_cam_transform,
		bool p_has_directional_shadow,
		const Vector3 &p_light_dir_world,
		float p_soft_angle,
		float p_normal_bias,
		const LocalVector<RendererRD::LightStorage::RTLocalShadowLight> &p_local_lights) {
	if (!supported || !tlas.is_valid() || !rt_shadows_pipeline.is_valid()) {
		return;
	}
	if (!p_has_directional_shadow && p_local_lights.is_empty()) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	const bool use_denoise = bool(GLOBAL_GET_CACHED(bool, "rendering/raytracing/shadows/denoise")) &&
			p_raw_shadow_texture.is_valid() && p_prev_history_texture.is_valid() &&
			p_curr_history_texture.is_valid() && p_temp_shadow_texture.is_valid();
	const bool has_nr = p_normal_roughness_texture.is_valid();
	RID nr_tex = has_nr ? p_normal_roughness_texture : p_depth_texture;

	if (!p_local_lights.is_empty()) {
		rd->draw_command_begin_label("Ray-Traced Directional + Local Shadows");
	} else {
		rd->draw_command_begin_label("Ray-Traced Directional Shadows");
	}

	Projection dc;
	dc.set_depth_correction(true);
	Projection view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());
	Projection inv_view_proj = view_proj.inverse();
	Projection cam_xform_proj(p_cam_transform);

	// Step 1: 1-spp Inline Ray-Query Shadow Trace (RGBA8: .r=directional, .g/.b/.a=top-3 local lights).
	{
		RTShadowParamsUBO ubo = {};
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				ubo.inv_view_proj[i * 4 + j] = float(inv_view_proj.columns[i][j]);
				ubo.cam_transform[i * 4 + j] = float(cam_xform_proj.columns[i][j]);
			}
		}
		Vector3 dir = p_light_dir_world.length_squared() > 1e-8f ? p_light_dir_world.normalized() : Vector3(0.0f, 1.0f, 0.0f);
		ubo.light_dir_world[0] = float(dir.x);
		ubo.light_dir_world[1] = float(dir.y);
		ubo.light_dir_world[2] = float(dir.z);
		ubo.soft_angle = MAX(0.0f, p_soft_angle);
		ubo.screen_size[0] = p_screen_size.x;
		ubo.screen_size[1] = p_screen_size.y;
		ubo.frame_index = frame_index++;
		ubo.normal_bias = MAX(0.001f, p_normal_bias);
		ubo.has_normal_roughness = has_nr ? 1u : 0u;
		ubo.has_directional_shadow = p_has_directional_shadow ? 1u : 0u;
		uint32_t local_count = MIN<uint32_t>(p_local_lights.size(), 3u);
		ubo.local_light_count = local_count;
		for (uint32_t li = 0; li < local_count; li++) {
			const RendererRD::LightStorage::RTLocalShadowLight &src = p_local_lights[li];
			RTLocalShadowLightGPU &dst = ubo.local_lights[li];
			dst.pos_type[0] = float(src.position.x);
			dst.pos_type[1] = float(src.position.y);
			dst.pos_type[2] = float(src.position.z);
			dst.pos_type[3] = float(src.type);
			dst.dir_range[0] = float(src.direction.x);
			dst.dir_range[1] = float(src.direction.y);
			dst.dir_range[2] = float(src.direction.z);
			dst.dir_range[3] = MAX(0.01f, src.range);
			dst.right_width[0] = float(src.right.x);
			dst.right_width[1] = float(src.right.y);
			dst.right_width[2] = float(src.right.z);
			dst.right_width[3] = src.width_or_radius;
			dst.up_height[0] = float(src.up.x);
			dst.up_height[1] = float(src.up.y);
			dst.up_height[2] = float(src.up.z);
			dst.up_height[3] = src.height_or_cos_angle;
			dst.shape_pad[0] = src.area_shape;
		}

		rd->buffer_update(rt_shadows_ubo, 0, sizeof(RTShadowParamsUBO), &ubo);

		RID shader = rt_shadows_shader.version_get_shader(rt_shadows_shader_version, 0);
		RID trace_dst = use_denoise ? p_raw_shadow_texture : p_dest_shadow_mask;

		RD::Uniform u_tlas(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 0, tlas);
		RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_depth_texture }));
		RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, nr_tex }));
		RD::Uniform u_dest(RD::UNIFORM_TYPE_IMAGE, 3, trace_dst);
		RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 4, rt_shadows_ubo);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, rt_shadows_pipeline);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_tlas, u_depth, u_nr, u_dest, u_ubo), 0);
		rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
		rd->compute_list_end();
	}

	if (use_denoise) {
		const bool prev_proj_valid = (p_prev_cam_projection.columns[0][0] != 0.0f) && (p_prev_cam_projection.columns[1][1] != 0.0f);
		Projection prev_view_proj = (dc * p_prev_cam_projection) * Projection(p_prev_cam_transform.affine_inverse());
		Projection reproj = prev_view_proj * inv_view_proj;

		float temporal_blend = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/shadows/temporal_blend")), 0.0f, 0.95f);

		RTShadowDenoiseUBO base_ubo = {};
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				base_ubo.reprojection[i * 4 + j] = float(reproj.columns[i][j]);
			}
		}
		base_ubo.screen_size[0] = p_screen_size.x;
		base_ubo.screen_size[1] = p_screen_size.y;
		base_ubo.history_valid = (p_history_valid && prev_proj_valid) ? 1u : 0u;
		base_ubo.has_normal_roughness = has_nr ? 1u : 0u;
		base_ubo.temporal_blend = temporal_blend;
		base_ubo.depth_sigma = 0.015f;
		base_ubo.normal_power = 32.0f;

		// Step 2: Temporal Reprojection + Variance Clamping (raw -> curr_history).
		{
			base_ubo.step_size = 1;
			rd->buffer_update(denoise_ubo[0], 0, sizeof(RTShadowDenoiseUBO), &base_ubo);

			RID shader = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_TEMPORAL);
			RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_raw_shadow_texture }));
			RD::Uniform u_hist(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ linear_sampler, p_prev_history_texture }));
			RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
			RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, nr_tex }));
			RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, p_curr_history_texture);
			RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, denoise_ubo[0]);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, denoise_pipelines[DENOISE_MODE_TEMPORAL]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_hist, u_depth, u_nr, u_dst, u_ubo), 0);
			rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
			rd->compute_list_end();
		}

		// Step 3: Edge-Stopping A-Trous Bilateral Pass 1 (step=1, curr_history -> temp).
		{
			base_ubo.step_size = 1;
			rd->buffer_update(denoise_ubo[1], 0, sizeof(RTShadowDenoiseUBO), &base_ubo);

			RID shader = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_ATROUS);
			RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_curr_history_texture }));
			RD::Uniform u_hist(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_curr_history_texture }));
			RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
			RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, nr_tex }));
			RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, p_temp_shadow_texture);
			RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, denoise_ubo[1]);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, denoise_pipelines[DENOISE_MODE_ATROUS]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_hist, u_depth, u_nr, u_dst, u_ubo), 0);
			rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
			rd->compute_list_end();
		}

		// Step 4: Edge-Stopping A-Trous Bilateral Pass 2 (step=2, temp -> dest_shadow_mask).
		{
			base_ubo.step_size = 2;
			rd->buffer_update(denoise_ubo[2], 0, sizeof(RTShadowDenoiseUBO), &base_ubo);

			RID shader = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_ATROUS);
			RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_temp_shadow_texture }));
			RD::Uniform u_hist(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_temp_shadow_texture }));
			RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
			RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, nr_tex }));
			RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, p_dest_shadow_mask);
			RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, denoise_ubo[2]);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, denoise_pipelines[DENOISE_MODE_ATROUS]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_hist, u_depth, u_nr, u_dst, u_ubo), 0);
			rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
			rd->compute_list_end();
		}
	}

	rd->draw_command_end_label();
}

void SceneRaytracingRD::render_ao(
		RID p_depth_texture,
		RID p_normal_roughness_texture,
		RID p_dest_ao_texture,
		RID p_raw_ao_texture,
		RID p_prev_history_texture,
		RID p_curr_history_texture,
		RID p_temp_ao_texture,
		bool p_history_valid,
		const Size2i &p_screen_size,
		const Projection &p_cam_projection,
		const Transform3D &p_cam_transform,
		const Projection &p_prev_cam_projection,
		const Transform3D &p_prev_cam_transform) {
	if (!supported || !tlas_built_this_frame || !tlas.is_valid() || !rt_ao_pipeline.is_valid()) {
		return;
	}
	if (!p_depth_texture.is_valid() || !p_dest_ao_texture.is_valid()) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	const bool use_denoise = bool(GLOBAL_GET_CACHED(bool, "rendering/raytracing/ao/denoise")) &&
			p_raw_ao_texture.is_valid() && p_prev_history_texture.is_valid() &&
			p_curr_history_texture.is_valid() && p_temp_ao_texture.is_valid();
	const bool has_nr = p_normal_roughness_texture.is_valid();
	RID nr_tex = has_nr ? p_normal_roughness_texture : p_depth_texture;

	rd->draw_command_begin_label("Ray-Traced Ambient Occlusion (RTAO)");

	Projection dc;
	dc.set_depth_correction(true);
	Projection view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());
	Projection inv_view_proj = view_proj.inverse();
	Projection cam_xform_proj(p_cam_transform);

	// Step 1: Inline Ray-Query Cosine Hemisphere RTAO Trace.
	{
		RTAOParamsUBO ubo = {};
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				ubo.inv_view_proj[i * 4 + j] = float(inv_view_proj.columns[i][j]);
				ubo.cam_transform[i * 4 + j] = float(cam_xform_proj.columns[i][j]);
			}
		}
		ubo.screen_size[0] = p_screen_size.x;
		ubo.screen_size[1] = p_screen_size.y;
		ubo.frame_index = ao_frame_index++;
		ubo.sample_count = uint32_t(CLAMP(int(GLOBAL_GET_CACHED(int, "rendering/raytracing/ao/samples")), 1, 8));
		ubo.radius = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/ao/radius")), 0.1f, 10.0f);
		ubo.intensity = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/ao/intensity")), 0.0f, 4.0f);
		ubo.normal_bias = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/shadows/normal_bias")), 0.001f, 0.5f);
		ubo.has_normal_roughness = has_nr ? 1u : 0u;

		rd->buffer_update(rt_ao_ubo, 0, sizeof(RTAOParamsUBO), &ubo);

		RID shader = rt_ao_shader.version_get_shader(rt_ao_shader_version, 0);
		RID trace_dst = use_denoise ? p_raw_ao_texture : p_dest_ao_texture;

		RD::Uniform u_tlas(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 0, tlas);
		RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_depth_texture }));
		RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, nr_tex }));
		RD::Uniform u_dest(RD::UNIFORM_TYPE_IMAGE, 3, trace_dst);
		RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 4, rt_ao_ubo);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, rt_ao_pipeline);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_tlas, u_depth, u_nr, u_dest, u_ubo), 0);
		rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
		rd->compute_list_end();
	}

	if (use_denoise) {
		const bool prev_proj_valid = (p_prev_cam_projection.columns[0][0] != 0.0f) && (p_prev_cam_projection.columns[1][1] != 0.0f);
		Projection prev_view_proj = (dc * p_prev_cam_projection) * Projection(p_prev_cam_transform.affine_inverse());
		Projection reproj = prev_view_proj * inv_view_proj;

		float temporal_blend = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/shadows/temporal_blend")), 0.0f, 0.95f);

		RTShadowDenoiseUBO base_ubo = {};
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				base_ubo.reprojection[i * 4 + j] = float(reproj.columns[i][j]);
			}
		}
		base_ubo.screen_size[0] = p_screen_size.x;
		base_ubo.screen_size[1] = p_screen_size.y;
		base_ubo.history_valid = (p_history_valid && prev_proj_valid) ? 1u : 0u;
		base_ubo.has_normal_roughness = has_nr ? 1u : 0u;
		base_ubo.temporal_blend = temporal_blend;
		base_ubo.depth_sigma = 0.015f;
		base_ubo.normal_power = 32.0f;

		// Step 2: Temporal Reprojection (R8).
		{
			base_ubo.step_size = 1;
			rd->buffer_update(ao_denoise_ubo[0], 0, sizeof(RTShadowDenoiseUBO), &base_ubo);

			RID shader = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_TEMPORAL_R8);
			RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_raw_ao_texture }));
			RD::Uniform u_hist(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ linear_sampler, p_prev_history_texture }));
			RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
			RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, nr_tex }));
			RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, p_curr_history_texture);
			RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, ao_denoise_ubo[0]);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, denoise_pipelines[DENOISE_MODE_TEMPORAL_R8]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_hist, u_depth, u_nr, u_dst, u_ubo), 0);
			rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
			rd->compute_list_end();
		}

		// Step 3: Edge-Stopping A-Trous Bilateral Pass 1 (step=1, R8).
		{
			base_ubo.step_size = 1;
			rd->buffer_update(ao_denoise_ubo[1], 0, sizeof(RTShadowDenoiseUBO), &base_ubo);

			RID shader = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_ATROUS_R8);
			RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_curr_history_texture }));
			RD::Uniform u_hist(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_curr_history_texture }));
			RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
			RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, nr_tex }));
			RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, p_temp_ao_texture);
			RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, ao_denoise_ubo[1]);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, denoise_pipelines[DENOISE_MODE_ATROUS_R8]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_hist, u_depth, u_nr, u_dst, u_ubo), 0);
			rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
			rd->compute_list_end();
		}

		// Step 4: Edge-Stopping A-Trous Bilateral Pass 2 (step=2, R8).
		{
			base_ubo.step_size = 2;
			rd->buffer_update(ao_denoise_ubo[2], 0, sizeof(RTShadowDenoiseUBO), &base_ubo);

			RID shader = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_ATROUS_R8);
			RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_temp_ao_texture }));
			RD::Uniform u_hist(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_temp_ao_texture }));
			RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
			RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, nr_tex }));
			RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, p_dest_ao_texture);
			RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, ao_denoise_ubo[2]);

			RD::ComputeListID cl = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(cl, denoise_pipelines[DENOISE_MODE_ATROUS_R8]);
			rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_src, u_hist, u_depth, u_nr, u_dst, u_ubo), 0);
			rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
			rd->compute_list_end();
		}
	}

	rd->draw_command_end_label();
}

void SceneRaytracingRD::render_reflections(
		RID p_depth_texture,
		RID p_normal_roughness_texture,
		RID p_last_frame_texture,
		RID p_ssr_image,
		RID p_mip_level_image,
		const Size2i &p_screen_size,
		uint32_t p_mipmaps,
		bool p_hybrid_with_ssr,
		const Projection &p_cam_projection,
		const Transform3D &p_cam_transform,
		const Projection &p_prev_cam_projection,
		const Transform3D &p_prev_cam_transform,
		const Vector3 &p_dir_light_world,
		const Color &p_dir_light_color,
		float p_dir_light_energy,
		const Color &p_sky_color,
		const Color &p_ground_color) {
	if (!supported || !tlas_built_this_frame || !tlas.is_valid() || !instance_desc_buffer.is_valid() || !rt_reflections_pipeline.is_valid()) {
		return;
	}
	if (!p_depth_texture.is_valid() || !p_normal_roughness_texture.is_valid() || !p_ssr_image.is_valid() || !p_mip_level_image.is_valid()) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);

	if (p_hybrid_with_ssr) {
		rd->draw_command_begin_label("Hybrid SSR + Ray-Traced Reflections");
	} else {
		rd->draw_command_begin_label("Ray-Traced Reflections");
	}

	Projection dc;
	dc.set_depth_correction(true);
	Projection view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());
	Projection inv_view_proj = view_proj.inverse();
	const bool prev_proj_valid = (p_prev_cam_projection.columns[0][0] != 0.0f) && (p_prev_cam_projection.columns[1][1] != 0.0f);
	Projection prev_view_proj = prev_proj_valid ? ((dc * p_prev_cam_projection) * Projection(p_prev_cam_transform.affine_inverse())) : view_proj;
	Projection cam_xform_proj(p_cam_transform);

	float max_roughness = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/reflections/max_roughness")), 0.05f, 1.0f);
	float max_distance = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/reflections/max_distance")), 1.0f, 500.0f);
	float normal_bias = CLAMP(float(GLOBAL_GET_CACHED(double, "rendering/raytracing/reflections/normal_bias")), 0.001f, 0.5f);

	RTReflectionParamsUBO ubo = {};
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			ubo.inv_view_proj[i * 4 + j] = float(inv_view_proj.columns[i][j]);
			ubo.view_proj[i * 4 + j] = float(view_proj.columns[i][j]);
			ubo.prev_view_proj[i * 4 + j] = float(prev_view_proj.columns[i][j]);
			ubo.cam_transform[i * 4 + j] = float(cam_xform_proj.columns[i][j]);
		}
	}

	Vector3 ldir = p_dir_light_world.length_squared() > 1e-8f ? p_dir_light_world.normalized() : Vector3(0.0f, 1.0f, 0.0f);
	ubo.dir_light_dir_bias[0] = float(ldir.x);
	ubo.dir_light_dir_bias[1] = float(ldir.y);
	ubo.dir_light_dir_bias[2] = float(ldir.z);
	ubo.dir_light_dir_bias[3] = normal_bias;

	ubo.dir_light_color_energy[0] = MAX(0.0f, p_dir_light_color.r);
	ubo.dir_light_color_energy[1] = MAX(0.0f, p_dir_light_color.g);
	ubo.dir_light_color_energy[2] = MAX(0.0f, p_dir_light_color.b);
	ubo.dir_light_color_energy[3] = MAX(0.0f, p_dir_light_energy);

	ubo.sky_color_roughness[0] = MAX(0.0f, p_sky_color.r);
	ubo.sky_color_roughness[1] = MAX(0.0f, p_sky_color.g);
	ubo.sky_color_roughness[2] = MAX(0.0f, p_sky_color.b);
	ubo.sky_color_roughness[3] = max_roughness;

	ubo.ground_color_maxdist[0] = MAX(0.0f, p_ground_color.r);
	ubo.ground_color_maxdist[1] = MAX(0.0f, p_ground_color.g);
	ubo.ground_color_maxdist[2] = MAX(0.0f, p_ground_color.b);
	ubo.ground_color_maxdist[3] = max_distance;

	ubo.screen_size[0] = p_screen_size.x;
	ubo.screen_size[1] = p_screen_size.y;
	ubo.frame_index = reflection_frame_index++;
	uint32_t flags = 0u;
	if (p_hybrid_with_ssr) {
		flags |= 1u;
	}
	if (p_last_frame_texture.is_valid()) {
		flags |= 2u;
	}
	if (p_cam_projection.is_orthogonal()) {
		flags |= 4u;
	}
	ubo.flags = flags;
	ubo.mipmaps = MAX(1u, p_mipmaps);
	ubo.instance_count = uint32_t(tlas_instance_descs.size());

	rd->buffer_update(rt_reflections_ubo, 0, sizeof(RTReflectionParamsUBO), &ubo);

	RID shader = rt_reflections_shader.version_get_shader(rt_reflections_shader_version, 0);
	RID last_frame_tex = p_last_frame_texture.is_valid() ? p_last_frame_texture : p_depth_texture;

	RD::Uniform u_tlas(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 0, tlas);
	RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_depth_texture }));
	RD::Uniform u_nr(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_normal_roughness_texture }));
	RD::Uniform u_last_frame(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ linear_sampler, last_frame_tex }));
	RD::Uniform u_ssr_img(RD::UNIFORM_TYPE_IMAGE, 4, p_ssr_image);
	RD::Uniform u_mip_img(RD::UNIFORM_TYPE_IMAGE, 5, p_mip_level_image);
	RD::Uniform u_descs(RD::UNIFORM_TYPE_STORAGE_BUFFER, 6, instance_desc_buffer);
	RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 7, rt_reflections_ubo);

	RD::ComputeListID cl = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(cl, rt_reflections_pipeline);
	rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_tlas, u_depth, u_nr, u_last_frame, u_ssr_img, u_mip_img, u_descs, u_ubo), 0);
	rd->compute_list_dispatch_threads(cl, p_screen_size.x, p_screen_size.y, 1);
	rd->compute_list_end();

	rd->draw_command_end_label();
}

Dictionary SceneRaytracingRD::bake_apv_probes_gpu(const Dictionary &p_request) {
	Dictionary result;
	result["ok"] = false;

	if (!supported || !apv_bake_pipeline.is_valid()) {
		result["error"] = "Vulkan ray query / buffer device address is not supported on this device.";
		return result;
	}

	PackedVector3Array probe_positions = p_request.get("probe_positions", PackedVector3Array());
	Array surfaces = p_request.get("surfaces", Array());
	if (probe_positions.is_empty() || surfaces.is_empty()) {
		result["error"] = "Empty probe positions or surface geometry.";
		return result;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL_V(uniform_set_cache, result);

	Vector<RID> temp_vbs;
	Vector<RID> temp_blases;
	LocalVector<RD::AccelerationStructureInstance> bake_instances;
	LocalVector<RTInstanceDesc> bake_descs;

	BitField<RD::BufferCreationBits> vb_bits;
	vb_bits.set_flag(RD::BUFFER_CREATION_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT);
	vb_bits.set_flag(RD::BUFFER_CREATION_DEVICE_ADDRESS_BIT);

	for (int s_idx = 0; s_idx < surfaces.size(); s_idx++) {
		Dictionary sdict = surfaces[s_idx];
		PackedVector3Array verts = sdict.get("vertices", PackedVector3Array());
		int vert_count = (verts.size() / 3) * 3;
		if (vert_count < 3) {
			continue;
		}

		Vector<uint8_t> vb_bytes;
		vb_bytes.resize(vert_count * 3 * sizeof(float));
		float *dst_f = reinterpret_cast<float *>(vb_bytes.ptrw());
		const Vector3 *src_v = verts.ptr();
		for (int v = 0; v < vert_count; v++) {
			dst_f[v * 3 + 0] = float(src_v[v].x);
			dst_f[v * 3 + 1] = float(src_v[v].y);
			dst_f[v * 3 + 2] = float(src_v[v].z);
		}

		RID vb = rd->vertex_buffer_create(vb_bytes.size(), vb_bytes, vb_bits);
		if (!vb.is_valid()) {
			continue;
		}
		temp_vbs.push_back(vb);

		RD::AccelerationStructureGeometry geom;
		geom.flags.set_flag(RD::ACCELERATION_STRUCTURE_GEOMETRY_OPAQUE_BIT);
		geom.vertex_buffer = vb;
		geom.vertex_offset = 0;
		geom.vertex_stride = sizeof(float) * 3;
		geom.vertex_count = uint32_t(vert_count);
		geom.vertex_format = RD::DATA_FORMAT_R32G32B32_SFLOAT;

		RID blas = rd->blas_create(Span<RD::AccelerationStructureGeometry>(&geom, 1), RD::ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT);
		if (!blas.is_valid()) {
			continue;
		}
		rd->blas_build(blas);
		temp_blases.push_back(blas);

		const uint32_t dense_id = uint32_t(bake_descs.size());
		RD::AccelerationStructureInstance inst;
		inst.transform = Transform3D();
		inst.id = dense_id;
		inst.mask = 0xFF;
		inst.hit_sbt_range = 0;
		inst.flags.set_flag(RD::ACCELERATION_STRUCTURE_INSTANCE_FORCE_OPAQUE_BIT);
		inst.blas = blas;
		bake_instances.push_back(inst);

		Color albedo = sdict.get("albedo", Color(0.8f, 0.8f, 0.8f, 1.0f));
		Color emission = sdict.get("emission", Color(0.0f, 0.0f, 0.0f, 0.0f));
		float roughness = CLAMP(float(sdict.get("roughness", 0.5f)), 0.0f, 1.0f);
		float metallic = CLAMP(float(sdict.get("metallic", 0.0f)), 0.0f, 1.0f);
		uint64_t vb_addr = rd->buffer_get_device_address(vb);

		RTInstanceDesc desc = {};
		desc.vb_addr_lo = uint32_t(vb_addr & 0xFFFFFFFFull);
		desc.vb_addr_hi = uint32_t((vb_addr >> 32u) & 0xFFFFFFFFull);
		desc.geo_flags = 0u; // Uncompressed float3, non-indexed.
		desc.roughness = roughness;
		desc.metallic = metallic;
		desc.albedo[0] = MAX(0.0f, albedo.r);
		desc.albedo[1] = MAX(0.0f, albedo.g);
		desc.albedo[2] = MAX(0.0f, albedo.b);
		desc.albedo[3] = 1.0f;
		desc.emission[0] = MAX(0.0f, emission.r);
		desc.emission[1] = MAX(0.0f, emission.g);
		desc.emission[2] = MAX(0.0f, emission.b);
		desc.emission[3] = 0.0f;
		bake_descs.push_back(desc);
	}

	auto cleanup_temp = [&]() {
		for (int i = 0; i < temp_blases.size(); i++) {
			rd->free_rid(temp_blases[i]);
		}
		for (int i = 0; i < temp_vbs.size(); i++) {
			rd->free_rid(temp_vbs[i]);
		}
	};

	if (bake_instances.is_empty()) {
		cleanup_temp();
		result["error"] = "No valid triangle geometry to build bake TLAS.";
		return result;
	}

	RID bake_tlas = rd->tlas_create(bake_instances.size(), RD::ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT);
	if (!bake_tlas.is_valid() || rd->tlas_build(bake_tlas, Span<RD::AccelerationStructureInstance>(bake_instances.ptr(), bake_instances.size())) != OK) {
		if (bake_tlas.is_valid()) {
			rd->free_rid(bake_tlas);
		}
		cleanup_temp();
		result["error"] = "Failed to build bake TLAS.";
		return result;
	}

	const uint32_t probe_count = uint32_t(probe_positions.size());
	Vector<uint8_t> pos_bytes;
	pos_bytes.resize(probe_count * 4 * sizeof(float));
	float *pos_f = reinterpret_cast<float *>(pos_bytes.ptrw());
	for (uint32_t i = 0; i < probe_count; i++) {
		pos_f[i * 4 + 0] = float(probe_positions[i].x);
		pos_f[i * 4 + 1] = float(probe_positions[i].y);
		pos_f[i * 4 + 2] = float(probe_positions[i].z);
		pos_f[i * 4 + 3] = 1.0f;
	}

	Vector<uint8_t> desc_bytes;
	desc_bytes.resize(bake_descs.size() * sizeof(RTInstanceDesc));
	memcpy(desc_bytes.ptrw(), bake_descs.ptr(), desc_bytes.size());

	RID pos_ssbo = rd->storage_buffer_create(pos_bytes.size(), pos_bytes);
	RID desc_ssbo = rd->storage_buffer_create(desc_bytes.size(), desc_bytes);
	RID out_ssbo = rd->storage_buffer_create(probe_count * sizeof(APVProbeBakeOutput));

	Array lights_arr = p_request.get("lights", Array());
	LocalVector<APVBakeLightGPU> bake_lights_vec;
	uint32_t valid_light_count = 0;
	for (int li = 0; li < lights_arr.size() && valid_light_count < 64u; li++) {
		Dictionary ldict = lights_arr[li];
		Vector3 lpos = ldict.get("position", Vector3());
		Vector3 ldir = ldict.get("direction", Vector3(0, 0, -1));
		Vector3 lright = ldict.get("right", Vector3(1, 0, 0));
		Color lcol = ldict.get("color_linear", Color(1, 1, 1, 1));
		int ltype = int(ldict.get("type", 0));
		float range = MAX(0.01f, float(ldict.get("range", 5.0f)));
		float energy = MAX(0.0f, float(ldict.get("energy", 1.0f)));
		float attenuation = MAX(0.1f, float(ldict.get("attenuation", 1.0f)));
		float cos_spot = float(ldict.get("cos_spot_angle", 0.5f));
		float spot_atten_or_hw = float(ldict.get("spot_atten_or_hw", 1.0f));
		float radius_or_hh = float(ldict.get("radius_or_hh", 0.5f));
		uint32_t area_shape = uint32_t(CLAMP(int(ldict.get("area_shape", 0)), 0, 3));
		bool cast_shadow = bool(ldict.get("cast_shadow", true));

		APVBakeLightGPU gl = {};
		gl.pos_type[0] = float(lpos.x);
		gl.pos_type[1] = float(lpos.y);
		gl.pos_type[2] = float(lpos.z);
		gl.pos_type[3] = float(ltype);
		Vector3 ldir_n = ldir.length_squared() > 1e-8f ? ldir.normalized() : Vector3(0, 0, -1);
		gl.dir_range[0] = float(ldir_n.x);
		gl.dir_range[1] = float(ldir_n.y);
		gl.dir_range[2] = float(ldir_n.z);
		gl.dir_range[3] = range;
		gl.color_energy[0] = MAX(0.0f, lcol.r);
		gl.color_energy[1] = MAX(0.0f, lcol.g);
		gl.color_energy[2] = MAX(0.0f, lcol.b);
		gl.color_energy[3] = energy;
		gl.params[0] = attenuation;
		gl.params[1] = cos_spot;
		gl.params[2] = spot_atten_or_hw;
		gl.params[3] = radius_or_hh;
		Vector3 lright_n = lright.length_squared() > 1e-8f ? lright.normalized() : Vector3(1, 0, 0);
		gl.right_flags[0] = float(lright_n.x);
		gl.right_flags[1] = float(lright_n.y);
		gl.right_flags[2] = float(lright_n.z);
		uint32_t packed_flags = (cast_shadow ? 1u : 0u) | ((area_shape & 3u) << 1u);
		gl.right_flags[3] = float(packed_flags);
		bake_lights_vec.push_back(gl);
		valid_light_count++;
	}
	if (bake_lights_vec.is_empty()) {
		APVBakeLightGPU dummy = {};
		bake_lights_vec.push_back(dummy);
	}
	Vector<uint8_t> light_bytes;
	light_bytes.resize(bake_lights_vec.size() * sizeof(APVBakeLightGPU));
	memcpy(light_bytes.ptrw(), bake_lights_vec.ptr(), light_bytes.size());
	RID lights_ssbo = rd->storage_buffer_create(light_bytes.size(), light_bytes);

	Color sky_lin = p_request.get("sky_color_linear", Color(0.3f, 0.45f, 0.7f, 1.0f));
	Color ground_lin = p_request.get("ground_color_linear", Color(0.15f, 0.13f, 0.11f, 1.0f));
	Color sun_lin = p_request.get("sun_color_linear", Color(1.0f, 0.95f, 0.85f, 1.0f));
	Vector3 sun_to_light = p_request.get("sun_to_light", Vector3(0.0f, 1.0f, 0.0f));
	float sun_energy = MAX(0.0f, float(p_request.get("sun_energy", 1.0f)));
	float bounce_intensity = MAX(0.0f, float(p_request.get("bounce_intensity", 0.5f)));
	float max_distance = MAX(1.0f, float(p_request.get("max_distance", 100.0f)));
	uint32_t samples_per_probe = uint32_t(CLAMP(int(p_request.get("samples_per_probe", 64)), 8, 512));

	APVBakeParamsUBO ubo = {};
	ubo.sky_color_bounce[0] = MAX(0.0f, sky_lin.r);
	ubo.sky_color_bounce[1] = MAX(0.0f, sky_lin.g);
	ubo.sky_color_bounce[2] = MAX(0.0f, sky_lin.b);
	ubo.sky_color_bounce[3] = bounce_intensity;
	ubo.ground_color_maxdist[0] = MAX(0.0f, ground_lin.r);
	ubo.ground_color_maxdist[1] = MAX(0.0f, ground_lin.g);
	ubo.ground_color_maxdist[2] = MAX(0.0f, ground_lin.b);
	ubo.ground_color_maxdist[3] = max_distance;
	Vector3 sdir = sun_to_light.length_squared() > 1e-8f ? sun_to_light.normalized() : Vector3(0.0f, 1.0f, 0.0f);
	ubo.sun_dir_energy[0] = float(sdir.x);
	ubo.sun_dir_energy[1] = float(sdir.y);
	ubo.sun_dir_energy[2] = float(sdir.z);
	ubo.sun_dir_energy[3] = sun_energy;
	ubo.sun_color_lightcount[0] = MAX(0.0f, sun_lin.r);
	ubo.sun_color_lightcount[1] = MAX(0.0f, sun_lin.g);
	ubo.sun_color_lightcount[2] = MAX(0.0f, sun_lin.b);
	ubo.sun_color_lightcount[3] = float(valid_light_count);
	ubo.probe_count = probe_count;
	ubo.samples_per_probe = samples_per_probe;
	ubo.instance_count = uint32_t(bake_descs.size());
	ubo.seed = 0x9E3779B9u;

	rd->buffer_update(apv_bake_ubo, 0, sizeof(APVBakeParamsUBO), &ubo);

	RID shader = apv_bake_shader.version_get_shader(apv_bake_shader_version, 0);
	RD::Uniform u_tlas(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 0, bake_tlas);
	RD::Uniform u_pos(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, pos_ssbo);
	RD::Uniform u_descs(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, desc_ssbo);
	RD::Uniform u_out(RD::UNIFORM_TYPE_STORAGE_BUFFER, 3, out_ssbo);
	RD::Uniform u_ubo(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 4, apv_bake_ubo);
	RD::Uniform u_lights(RD::UNIFORM_TYPE_STORAGE_BUFFER, 5, lights_ssbo);

	rd->draw_command_begin_label("GPU Ray-Traced APV Probe Bake");
	RD::ComputeListID cl = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(cl, apv_bake_pipeline);
	rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(shader, 0, u_tlas, u_pos, u_descs, u_out, u_ubo, u_lights), 0);
	rd->compute_list_dispatch_threads(cl, probe_count, 1, 1);
	rd->compute_list_end();
	rd->draw_command_end_label();

	Vector<uint8_t> out_bytes = rd->buffer_get_data(out_ssbo);

	rd->free_rid(lights_ssbo);
	rd->free_rid(out_ssbo);
	rd->free_rid(desc_ssbo);
	rd->free_rid(pos_ssbo);
	rd->free_rid(bake_tlas);
	cleanup_temp();

	if (out_bytes.size() == int(probe_count * sizeof(APVProbeBakeOutput))) {
		PackedFloat32Array sh_out;
		sh_out.resize(probe_count * 12);
		float *sh_w = sh_out.ptrw();

		PackedByteArray val_out;
		val_out.resize(probe_count);
		uint8_t *val_w = val_out.ptrw();

		PackedByteArray sky_vis_out;
		sky_vis_out.resize(probe_count);
		uint8_t *sky_vis_w = sky_vis_out.ptrw();

		const APVProbeBakeOutput *src_out = reinterpret_cast<const APVProbeBakeOutput *>(out_bytes.ptr());
		for (uint32_t i = 0; i < probe_count; i++) {
			const APVProbeBakeOutput &o = src_out[i];
			float *dst = sh_w + i * 12;
			for (int k = 0; k < 4; k++) {
				dst[0 + k] = o.sh_r[k];
				dst[4 + k] = o.sh_g[k];
				dst[8 + k] = o.sh_b[k];
			}
			val_w[i] = uint8_t(CLAMP(Math::round(o.validity_pad[0] * 255.0f), 0.0f, 255.0f));
			sky_vis_w[i] = uint8_t(CLAMP(Math::round(o.validity_pad[1] * 255.0f), 0.0f, 255.0f));
		}

		result["ok"] = true;
		result["sh_data"] = sh_out;
		result["validity"] = val_out;
		result["sky_visibility"] = sky_vis_out;
		result["probe_count"] = int(probe_count);
	} else {
		result["error"] = "GPU readback size mismatch during APV probe bake.";
	}

	return result;
}
