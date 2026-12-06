/**************************************************************************/
/*  motion_blur.h                                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "servers/rendering/renderer_rd/pipeline_cache_rd.h"
#include "servers/rendering/renderer_rd/shaders/effects/motion_blur.glsl.gen.h"
#include "servers/rendering/renderer_rd/storage_rd/render_scene_buffers_rd.h"

namespace RendererRD {

class MotionBlur {
private:
	enum Mode {
		MODE_TILE_MAX = 0,
		MODE_NEIGHBOR_MAX = 1,
		MODE_RECONSTRUCT = 2,
		MODE_COPY_BACK = 3,
		MODE_MAX = 4,
	};

	struct PushConstant {
		int32_t resolution[2];
		int32_t tile_resolution[2];
		float intensity;
		float max_velocity;
		int32_t sample_count;
		uint32_t flags;
		float z_near;
		float z_far;
		float frame_jitter;
		float pad;
	};
	static_assert(sizeof(PushConstant) == 48);

	MotionBlurShaderRD shader;
	RID shader_version;
	RID pipelines[MODE_MAX];
	uint32_t frame_counter = 0;

public:
	MotionBlur();
	~MotionBlur();

	void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_color_texture, RID p_velocity_texture, RID p_depth_texture, const Size2i &p_size, float p_intensity, int p_samples, float p_max_velocity, float p_z_near, float p_z_far, bool p_orthogonal);
};

} // namespace RendererRD
