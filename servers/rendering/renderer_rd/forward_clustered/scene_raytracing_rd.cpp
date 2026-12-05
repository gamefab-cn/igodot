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
	GLOBAL_DEF_BASIC("rendering/raytracing/enabled", false);
	GLOBAL_DEF_BASIC("rendering/raytracing/shadows/enabled", true);
	GLOBAL_DEF_BASIC("rendering/raytracing/shadows/denoise", true);
	GLOBAL_DEF_BASIC(PropertyInfo(Variant::FLOAT, "rendering/raytracing/shadows/normal_bias", PROPERTY_HINT_RANGE, "0.001,0.5,0.001"), 0.02f);
	GLOBAL_DEF_BASIC(PropertyInfo(Variant::FLOAT, "rendering/raytracing/shadows/temporal_blend", PROPERTY_HINT_RANGE, "0.0,0.95,0.01"), 0.85f);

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
		Vector<String> denoise_modes;
		denoise_modes.push_back("\n#define MODE_TEMPORAL\n"); // DENOISE_MODE_TEMPORAL
		denoise_modes.push_back("\n#define MODE_ATROUS\n"); // DENOISE_MODE_ATROUS
		denoise_shader.initialize(denoise_modes);
		denoise_shader_version = denoise_shader.version_create();
		for (int i = 0; i < DENOISE_MODE_MAX; i++) {
			denoise_pipelines[i] = rd->compute_pipeline_create(denoise_shader.version_get_shader(denoise_shader_version, i));
		}
		for (int i = 0; i < 3; i++) {
			denoise_ubo[i] = rd->uniform_buffer_create(sizeof(RTShadowDenoiseUBO));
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

	tlas_capacity = 0;
	tlas_instances.clear();
	supported = false;
}

void SceneRaytracingRD::begin_frame() {
	tlas_instances.clear();
}

void SceneRaytracingRD::add_instance(RID p_blas, const Transform3D &p_world_transform, uint32_t p_instance_id, uint8_t p_mask) {
	if (!supported || !p_blas.is_valid()) {
		return;
	}

	RD::AccelerationStructureInstance inst;
	inst.transform = p_world_transform;
	inst.id = p_instance_id;
	inst.mask = p_mask;
	inst.hit_sbt_range = 0;
	inst.flags.set_flag(RD::ACCELERATION_STRUCTURE_INSTANCE_FORCE_OPAQUE_BIT);
	inst.blas = p_blas;
	tlas_instances.push_back(inst);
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

bool SceneRaytracingRD::build_tlas() {
	if (!supported || tlas_instances.is_empty()) {
		return false;
	}

	_ensure_tlas(tlas_instances.size());
	if (!tlas.is_valid()) {
		return false;
	}

	RD *rd = RD::get_singleton();
	rd->draw_command_begin_label("Build Scene TLAS");
	Error err = rd->tlas_build(tlas, Span<RD::AccelerationStructureInstance>(tlas_instances.ptr(), tlas_instances.size()));
	rd->draw_command_end_label();
	return err == OK;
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
		const Vector3 &p_light_dir_world,
		float p_soft_angle,
		float p_normal_bias) {
	if (!supported || !tlas.is_valid() || !rt_shadows_pipeline.is_valid()) {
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

	rd->draw_command_begin_label("Ray-Traced Directional Shadows");

	Projection dc;
	dc.set_depth_correction(true);
	Projection view_proj = (dc * p_cam_projection) * Projection(p_cam_transform.affine_inverse());
	Projection inv_view_proj = view_proj.inverse();
	Projection cam_xform_proj(p_cam_transform);

	// Step 1: 1-spp Inline Ray-Query Shadow Trace.
	{
		RTShadowParamsUBO ubo = {};
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				ubo.inv_view_proj[i * 4 + j] = float(inv_view_proj.columns[i][j]);
				ubo.cam_transform[i * 4 + j] = float(cam_xform_proj.columns[i][j]);
			}
		}
		Vector3 dir = p_light_dir_world.normalized();
		ubo.light_dir_world[0] = float(dir.x);
		ubo.light_dir_world[1] = float(dir.y);
		ubo.light_dir_world[2] = float(dir.z);
		ubo.soft_angle = MAX(0.0f, p_soft_angle);
		ubo.screen_size[0] = p_screen_size.x;
		ubo.screen_size[1] = p_screen_size.y;
		ubo.frame_index = frame_index++;
		ubo.normal_bias = MAX(0.001f, p_normal_bias);
		ubo.has_normal_roughness = has_nr ? 1u : 0u;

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
