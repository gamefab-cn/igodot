/**************************************************************************/
/*  scene_raytracing_rd.h                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/math/projection.h"
#include "core/math/transform_3d.h"
#include "core/templates/local_vector.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/rt_shadows.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/rt_shadows_denoise.glsl.gen.h"
#include "servers/rendering/rendering_device.h"

namespace RendererSceneRenderImplementation {

class SceneRaytracingRD {
private:
	enum DenoiseMode {
		DENOISE_MODE_TEMPORAL = 0,
		DENOISE_MODE_ATROUS = 1,
		DENOISE_MODE_MAX = 2,
	};

	struct RTShadowParamsUBO {
		float inv_view_proj[16];
		float cam_transform[16];
		float light_dir_world[3];
		float soft_angle;
		int32_t screen_size[2];
		uint32_t frame_index;
		float normal_bias;
		uint32_t has_normal_roughness;
		uint32_t pad0;
		uint32_t pad1;
		uint32_t pad2;
	};

	struct RTShadowDenoiseUBO {
		float reprojection[16];
		int32_t screen_size[2];
		uint32_t history_valid;
		uint32_t has_normal_roughness;
		float temporal_blend;
		int32_t step_size;
		float depth_sigma;
		float normal_power;
	};

	bool supported = false;

	RtShadowsShaderRD rt_shadows_shader;
	RID rt_shadows_shader_version;
	RID rt_shadows_pipeline;
	RID rt_shadows_ubo;

	RtShadowsDenoiseShaderRD denoise_shader;
	RID denoise_shader_version;
	RID denoise_pipelines[DENOISE_MODE_MAX];
	RID denoise_ubo[3]; // [0] = Temporal, [1] = A-Trous step 1, [2] = A-Trous step 2

	RID nearest_sampler;
	RID linear_sampler;

	RID tlas;
	uint32_t tlas_capacity = 0;
	LocalVector<RD::AccelerationStructureInstance> tlas_instances;

	uint32_t frame_index = 0;

	void _ensure_tlas(uint32_t p_instance_count);

public:
	SceneRaytracingRD();
	~SceneRaytracingRD();

	void initialize();
	void finalize();

	_FORCE_INLINE_ bool is_supported() const { return supported; }

	void begin_frame();
	void add_instance(RID p_blas, const Transform3D &p_world_transform, uint32_t p_instance_id = 0, uint8_t p_mask = 0xFF);
	bool build_tlas();

	void render_directional_shadows(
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
			float p_normal_bias);
};

} // namespace RendererSceneRenderImplementation
