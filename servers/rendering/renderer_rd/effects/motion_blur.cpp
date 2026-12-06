/**************************************************************************/
/*  motion_blur.cpp                                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "motion_blur.h"

#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

using namespace RendererRD;

static const StringName RB_SCOPE_MOTION_BLUR("MotionBlur");
static const StringName RB_TEX_TILE_MAX("tile_max");
static const StringName RB_TEX_NEIGHBOR_MAX("neighbor_max");
static const StringName RB_TEX_MB_TEMP("mb_temp");

MotionBlur::MotionBlur() {
	Vector<String> modes;
	modes.push_back("\n#define MODE_TILE_MAX\n");
	modes.push_back("\n#define MODE_NEIGHBOR_MAX\n");
	modes.push_back("\n#define MODE_RECONSTRUCT\n");
	modes.push_back("\n#define MODE_COPY_BACK\n");

	shader.initialize(modes);
	shader_version = shader.version_create();

	RD *rd = RD::get_singleton();
	for (int i = 0; i < MODE_MAX; i++) {
		pipelines[i] = rd->compute_pipeline_create(shader.version_get_shader(shader_version, i));
	}
}

MotionBlur::~MotionBlur() {
	RD *rd = RD::get_singleton();
	for (int i = 0; i < MODE_MAX; i++) {
		if (pipelines[i].is_valid()) {
			rd->free_rid(pipelines[i]);
			pipelines[i] = RID();
		}
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
		shader_version = RID();
	}
}

void MotionBlur::process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_color_texture, RID p_velocity_texture, RID p_depth_texture, const Size2i &p_size, float p_intensity, int p_samples, float p_max_velocity, float p_z_near, float p_z_far, bool p_orthogonal) {
	if (p_render_buffers.is_null() || !p_color_texture.is_valid() || !p_velocity_texture.is_valid() || !p_depth_texture.is_valid() || p_size.x < 8 || p_size.y < 8 || p_intensity <= 0.0001f) {
		return;
	}

	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	ERR_FAIL_NULL(material_storage);

	const int tile_w = MAX(1, (p_size.x + 15) / 16);
	const int tile_h = MAX(1, (p_size.y + 15) / 16);
	const Size2i tile_size(tile_w, tile_h);

	const uint32_t usage = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT;

	if (!p_render_buffers->has_texture(RB_SCOPE_MOTION_BLUR, RB_TEX_TILE_MAX) || p_render_buffers->get_texture_format(RB_SCOPE_MOTION_BLUR, RB_TEX_TILE_MAX).width != uint32_t(tile_w) || p_render_buffers->get_texture_format(RB_SCOPE_MOTION_BLUR, RB_TEX_TILE_MAX).height != uint32_t(tile_h)) {
		p_render_buffers->clear_context(RB_SCOPE_MOTION_BLUR);
	}
	if (!p_render_buffers->has_texture(RB_SCOPE_MOTION_BLUR, RB_TEX_MB_TEMP) || p_render_buffers->get_texture_format(RB_SCOPE_MOTION_BLUR, RB_TEX_MB_TEMP).width != uint32_t(p_size.x) || p_render_buffers->get_texture_format(RB_SCOPE_MOTION_BLUR, RB_TEX_MB_TEMP).height != uint32_t(p_size.y)) {
		p_render_buffers->clear_context(RB_SCOPE_MOTION_BLUR);
	}

	RID tile_max_tex = p_render_buffers->create_texture(RB_SCOPE_MOTION_BLUR, RB_TEX_TILE_MAX, RD::DATA_FORMAT_R16G16_SFLOAT, usage, RD::TEXTURE_SAMPLES_1, tile_size, 1, 1, true, true);
	RID neighbor_max_tex = p_render_buffers->create_texture(RB_SCOPE_MOTION_BLUR, RB_TEX_NEIGHBOR_MAX, RD::DATA_FORMAT_R16G16_SFLOAT, usage, RD::TEXTURE_SAMPLES_1, tile_size, 1, 1, true, true);
	RID temp_color_tex = p_render_buffers->create_texture(RB_SCOPE_MOTION_BLUR, RB_TEX_MB_TEMP, RD::DATA_FORMAT_R16G16B16A16_SFLOAT, usage, RD::TEXTURE_SAMPLES_1, p_size, 1, 1, true, true);

	RID linear_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID nearest_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	frame_counter = (frame_counter + 1u) & 63u;

	PushConstant pc = {};
	pc.resolution[0] = p_size.x;
	pc.resolution[1] = p_size.y;
	pc.tile_resolution[0] = tile_w;
	pc.tile_resolution[1] = tile_h;
	pc.intensity = p_intensity;
	pc.max_velocity = p_max_velocity;
	pc.sample_count = CLAMP(p_samples, 2, 32);
	pc.flags = p_orthogonal ? 1u : 0u;
	pc.z_near = p_z_near;
	pc.z_far = p_z_far;
	pc.frame_jitter = float(frame_counter);

	rd->draw_command_begin_label("Physical Motion Blur");

	// Pass 1: 16x16 Tile Max Velocity
	{
		RID s = shader.version_get_shader(shader_version, MODE_TILE_MAX);
		RD::Uniform u_vel(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, p_velocity_texture }));
		RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 1, tile_max_tex);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, pipelines[MODE_TILE_MAX]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(s, 0, u_vel, u_dst), 0);
		rd->compute_list_set_push_constant(cl, &pc, sizeof(PushConstant));
		rd->compute_list_dispatch_threads(cl, tile_w, tile_h, 1);
		rd->compute_list_end();
	}

	// Pass 2: 3x3 Neighborhood Max Velocity Dilation
	{
		RID s = shader.version_get_shader(shader_version, MODE_NEIGHBOR_MAX);
		RD::Uniform u_tile(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, tile_max_tex }));
		RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 1, neighbor_max_tex);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, pipelines[MODE_NEIGHBOR_MAX]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(s, 0, u_tile, u_dst), 0);
		rd->compute_list_set_push_constant(cl, &pc, sizeof(PushConstant));
		rd->compute_list_dispatch_threads(cl, tile_w, tile_h, 1);
		rd->compute_list_end();
	}

	// Pass 3: Depth-Aware Gathering Reconstruction
	{
		RID s = shader.version_get_shader(shader_version, MODE_RECONSTRUCT);
		RD::Uniform u_col(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ linear_sampler, p_color_texture }));
		RD::Uniform u_vel(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ nearest_sampler, p_velocity_texture }));
		RD::Uniform u_dep(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth_texture }));
		RD::Uniform u_nmax(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ nearest_sampler, neighbor_max_tex }));
		RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 4, temp_color_tex);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, pipelines[MODE_RECONSTRUCT]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(s, 0, u_col, u_vel, u_dep, u_nmax, u_dst), 0);
		rd->compute_list_set_push_constant(cl, &pc, sizeof(PushConstant));
		rd->compute_list_dispatch_threads(cl, p_size.x, p_size.y, 1);
		rd->compute_list_end();
	}

	// Pass 4: Copy reconstructed HDR buffer back into source color storage texture
	{
		RID s = shader.version_get_shader(shader_version, MODE_COPY_BACK);
		RD::Uniform u_src(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, temp_color_tex }));
		RD::Uniform u_dst(RD::UNIFORM_TYPE_IMAGE, 1, p_color_texture);

		RD::ComputeListID cl = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(cl, pipelines[MODE_COPY_BACK]);
		rd->compute_list_bind_uniform_set(cl, uniform_set_cache->get_cache(s, 0, u_src, u_dst), 0);
		rd->compute_list_set_push_constant(cl, &pc, sizeof(PushConstant));
		rd->compute_list_dispatch_threads(cl, p_size.x, p_size.y, 1);
		rd->compute_list_end();
	}

	rd->draw_command_end_label();
}
