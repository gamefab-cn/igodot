/**************************************************************************/
/*  scene_raytracing_rd.h                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/math/color.h"
#include "core/math/projection.h"
#include "core/math/transform_3d.h"
#include "core/templates/local_vector.h"
#include "core/variant/dictionary.h"
#include "servers/rendering/renderer_rd/shaders/environment/apv_bake_rt.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/rt_ao.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/rt_reflections.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/rt_shadows.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/rt_shadows_denoise.glsl.gen.h"
#include "servers/rendering/renderer_rd/storage_rd/light_storage.h"
#include "servers/rendering/rendering_device.h"

namespace RendererSceneRenderImplementation {

class SceneRaytracingRD {
private:
	enum DenoiseMode {
		DENOISE_MODE_TEMPORAL = 0,
		DENOISE_MODE_ATROUS = 1,
		DENOISE_MODE_TEMPORAL_R8 = 2,
		DENOISE_MODE_ATROUS_R8 = 3,
		DENOISE_MODE_MAX = 4,
	};

	struct RTInstanceDesc {
		uint32_t vb_addr_lo;
		uint32_t vb_addr_hi;
		uint32_t ib_addr_lo;
		uint32_t ib_addr_hi;
		uint32_t geo_flags;
		float roughness;
		float metallic;
		uint32_t pad0;
		float albedo[4];
		float emission[4];
	};
	static_assert(sizeof(RTInstanceDesc) == 64, "RTInstanceDesc must be 64 bytes (std430).");

	struct RTLocalShadowLightGPU {
		float pos_type[4];
		float dir_range[4];
		float right_width[4];
		float up_height[4];
		uint32_t shape_pad[4];
	};
	static_assert(sizeof(RTLocalShadowLightGPU) == 80, "RTLocalShadowLightGPU must be 80 bytes (std140).");

	struct RTShadowParamsUBO {
		float inv_view_proj[16];
		float cam_transform[16];
		float light_dir_world[3];
		float soft_angle;
		int32_t screen_size[2];
		uint32_t frame_index;
		float normal_bias;
		uint32_t has_normal_roughness;
		uint32_t has_directional_shadow;
		uint32_t local_light_count;
		uint32_t pad0;
		RTLocalShadowLightGPU local_lights[3];
	};
	static_assert(sizeof(RTShadowParamsUBO) == 416, "RTShadowParamsUBO must match std140 layout.");

	struct RTAOParamsUBO {
		float inv_view_proj[16];
		float cam_transform[16];
		int32_t screen_size[2];
		uint32_t frame_index;
		uint32_t sample_count;
		float radius;
		float intensity;
		float normal_bias;
		uint32_t has_normal_roughness;
	};
	static_assert(sizeof(RTAOParamsUBO) == 160, "RTAOParamsUBO must match std140 layout.");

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

	struct RTReflectionParamsUBO {
		float inv_view_proj[16];
		float view_proj[16];
		float prev_view_proj[16];
		float cam_transform[16];
		float dir_light_dir_bias[4];
		float dir_light_color_energy[4];
		float sky_color_roughness[4];
		float ground_color_maxdist[4];
		int32_t screen_size[2];
		uint32_t frame_index;
		uint32_t flags;
		uint32_t mipmaps;
		uint32_t instance_count;
		uint32_t pad0;
		uint32_t pad1;
	};
	static_assert(sizeof(RTReflectionParamsUBO) == 352, "RTReflectionParamsUBO must match std140 layout.");

	struct APVBakeLightGPU {
		float pos_type[4];
		float dir_range[4];
		float color_energy[4];
		float params[4];
		float right_flags[4];
	};
	static_assert(sizeof(APVBakeLightGPU) == 80, "APVBakeLightGPU must be 80 bytes (std430).");

	struct APVBakeParamsUBO {
		float sky_color_bounce[4];
		float ground_color_maxdist[4];
		float sun_dir_energy[4];
		float sun_color_lightcount[4];
		uint32_t probe_count;
		uint32_t samples_per_probe;
		uint32_t instance_count;
		uint32_t seed;
	};
	static_assert(sizeof(APVBakeParamsUBO) == 80, "APVBakeParamsUBO must match std140 layout.");

	struct APVProbeBakeOutput {
		float sh_r[4];
		float sh_g[4];
		float sh_b[4];
		float validity_pad[4];
	};
	static_assert(sizeof(APVProbeBakeOutput) == 64, "APVProbeBakeOutput must be 64 bytes (std430).");

	bool supported = false;
	bool tlas_built_this_frame = false;

	RtShadowsShaderRD rt_shadows_shader;
	RID rt_shadows_shader_version;
	RID rt_shadows_pipeline;
	RID rt_shadows_ubo;

	RtAoShaderRD rt_ao_shader;
	RID rt_ao_shader_version;
	RID rt_ao_pipeline;
	RID rt_ao_ubo;

	RtShadowsDenoiseShaderRD denoise_shader;
	RID denoise_shader_version;
	RID denoise_pipelines[DENOISE_MODE_MAX];
	RID denoise_ubo[3]; // [0] = Temporal, [1] = A-Trous step 1, [2] = A-Trous step 2
	RID ao_denoise_ubo[3];

	RtReflectionsShaderRD rt_reflections_shader;
	RID rt_reflections_shader_version;
	RID rt_reflections_pipeline;
	RID rt_reflections_ubo;

	ApvBakeRtShaderRD apv_bake_shader;
	RID apv_bake_shader_version;
	RID apv_bake_pipeline;
	RID apv_bake_ubo;

	RID nearest_sampler;
	RID linear_sampler;

	RID tlas;
	uint32_t tlas_capacity = 0;
	LocalVector<RD::AccelerationStructureInstance> tlas_instances;

	RID instance_desc_buffer;
	uint32_t instance_desc_capacity = 0;
	LocalVector<RTInstanceDesc> tlas_instance_descs;

	uint32_t frame_index = 0;
	uint32_t ao_frame_index = 0;
	uint32_t reflection_frame_index = 0;

	void _ensure_tlas(uint32_t p_instance_count);
	void _ensure_instance_desc_buffer(uint32_t p_instance_count);

public:
	SceneRaytracingRD();
	~SceneRaytracingRD();

	void initialize();
	void finalize();

	_FORCE_INLINE_ bool is_supported() const { return supported; }
	_FORCE_INLINE_ bool has_tlas() const { return supported && tlas_built_this_frame && tlas.is_valid(); }
	_FORCE_INLINE_ uint32_t get_tlas_instance_count() const { return tlas_built_this_frame ? uint32_t(tlas_instances.size()) : 0u; }

	void begin_frame();
	void add_instance(
			RID p_blas,
			const Transform3D &p_world_transform,
			uint32_t p_instance_id = 0,
			uint64_t p_vb_addr = 0,
			uint64_t p_ib_addr = 0,
			uint32_t p_geo_flags = 0,
			const Color &p_albedo = Color(0.8f, 0.8f, 0.8f, 1.0f),
			const Color &p_emission = Color(0.0f, 0.0f, 0.0f, 0.0f),
			float p_roughness = 0.5f,
			float p_metallic = 0.0f,
			uint8_t p_mask = 0xFF);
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
			bool p_has_directional_shadow,
			const Vector3 &p_light_dir_world,
			float p_soft_angle,
			float p_normal_bias,
			const LocalVector<RendererRD::LightStorage::RTLocalShadowLight> &p_local_lights);

	void render_ao(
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
			const Transform3D &p_prev_cam_transform);

	void render_reflections(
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
			const Color &p_ground_color);

	Dictionary bake_apv_probes_gpu(const Dictionary &p_request);
};

} // namespace RendererSceneRenderImplementation
