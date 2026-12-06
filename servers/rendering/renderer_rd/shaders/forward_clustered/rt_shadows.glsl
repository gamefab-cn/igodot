#[compute]

#version 460

#extension GL_EXT_ray_query : require

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform accelerationStructureEXT top_level_as;
layout(set = 0, binding = 1) uniform sampler2D source_depth;
layout(set = 0, binding = 2) uniform sampler2D source_normal_roughness;
layout(rgba8, set = 0, binding = 3) uniform restrict writeonly image2D dest_shadow_mask;

struct RTLocalShadowLight {
	vec4 pos_type; // xyz = world position, w = type (0 = omni, 1 = spot, 2 = area)
	vec4 dir_range; // xyz = world forward (-Z), w = max range
	vec4 right_width; // xyz = world right (+X) for area light, w = radius (omni/spot) or area half-width
	vec4 up_height; // xyz = world up (+Y) for area light, w = cos_spot_angle (spot) or area half-height
	uvec4 shape_pad; // x = area_shape (0=rect, 1=disk, 2=sphere, 3=tube)
};

layout(set = 0, binding = 4, std140) uniform RTShadowParams {
	mat4 inv_view_proj;
	mat4 cam_transform; // Camera-to-world transform (for converting view-space normals to world space).
	vec3 light_dir_world; // Normalized world-space direction TOWARD the directional light.
	float soft_angle;
	ivec2 screen_size;
	uint frame_index;
	float normal_bias;
	uint has_normal_roughness;
	uint has_directional_shadow;
	uint local_light_count; // 0..3 -> channels .g, .b, .a
	uint pad0;
	RTLocalShadowLight local_lights[3];
}
params;

#define M_PI 3.14159265359

float interleaved_gradient_noise(vec2 pos) {
	vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(pos, magic.xy)));
}

void build_basis(vec3 dir, out vec3 t, out vec3 b) {
	vec3 up = abs(dir.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	t = normalize(cross(up, dir));
	b = cross(dir, t);
}

vec3 sample_cone_direction(vec3 dir, float half_angle, vec2 xi) {
	if (half_angle <= 0.0001) {
		return dir;
	}
	float cos_max = cos(min(half_angle, 0.25));
	float cos_theta = mix(cos_max, 1.0, xi.x);
	float sin_theta = sqrt(max(0.0, 1.0 - cos_theta * cos_theta));
	float phi = 6.28318530718 * xi.y;

	vec3 tangent, bitangent;
	build_basis(dir, tangent, bitangent);
	return normalize(tangent * (cos(phi) * sin_theta) + bitangent * (sin(phi) * sin_theta) + dir * cos_theta);
}

float trace_shadow_ray(vec3 origin, vec3 dir, float t_min, float t_max) {
	if (t_max <= t_min) {
		return 1.0;
	}
	rayQueryEXT rq;
	rayQueryInitializeEXT(
			rq,
			top_level_as,
			gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT,
			0xFF,
			origin,
			t_min,
			dir,
			t_max);

	while (rayQueryProceedEXT(rq)) {
	}

	return (rayQueryGetIntersectionTypeEXT(rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) ? 1.0 : 0.0;
}

float trace_local_light_shadow(RTLocalShadowLight light, vec3 world_pos, vec3 normal_world, bool has_nr, float normal_bias, vec2 xi) {
	vec3 light_pos = light.pos_type.xyz;
	uint ltype = uint(light.pos_type.w + 0.5);
	float range = max(light.dir_range.w, 0.01);

	vec3 to_center = light_pos - world_pos;
	float dist_center = length(to_center);
	if (dist_center > range + max(light.right_width.w, light.up_height.w) + 0.5) {
		return 1.0;
	}

	vec3 target_pos = light_pos;
	if (ltype == 0u) {
		// OmniLight3D: sample disk perpendicular to light vector with light radius.
		float radius = max(light.right_width.w, 0.0);
		if (radius > 0.001 && dist_center > 0.01) {
			vec3 t, b;
			build_basis(to_center / dist_center, t, b);
			float r = radius * sqrt(xi.x);
			float phi = 2.0 * M_PI * xi.y;
			target_pos = light_pos + t * (r * cos(phi)) + b * (r * sin(phi));
		}
	} else if (ltype == 1u) {
		// SpotLight3D: early-out outside spot cone, jitter across light radius.
		vec3 spot_dir = normalize(light.dir_range.xyz);
		vec3 light_to_surf = (dist_center > 1e-5) ? (-to_center / dist_center) : spot_dir;
		float cos_angle = light.up_height.w;
		if (dot(spot_dir, light_to_surf) < cos_angle - 0.05) {
			return 1.0;
		}
		float radius = max(light.right_width.w, 0.0);
		if (radius > 0.001 && dist_center > 0.01) {
			vec3 t, b;
			build_basis(to_center / dist_center, t, b);
			float r = radius * sqrt(xi.x);
			float phi = 2.0 * M_PI * xi.y;
			target_pos = light_pos + t * (r * cos(phi)) + b * (r * sin(phi));
		}
	} else {
		// AreaLight3D: sample physical surface based on area_shape (0=rect, 1=disk, 2=sphere, 3=tube).
		uint shape = light.shape_pad.x;
		vec3 right = light.right_width.xyz;
		vec3 up = light.up_height.xyz;
		float hw = max(light.right_width.w, 0.01);
		float hh = max(light.up_height.w, 0.01);
		vec3 area_fwd = normalize(light.dir_range.xyz);

		if (shape == 0u) {
			// Rectangle: single-sided along area_fwd.
			if (dot(area_fwd, world_pos - light_pos) < -0.05) {
				return 1.0;
			}
			target_pos = light_pos + right * ((xi.x * 2.0 - 1.0) * hw) + up * ((xi.y * 2.0 - 1.0) * hh);
		} else if (shape == 1u) {
			// Disk/Ellipse: single-sided along area_fwd.
			if (dot(area_fwd, world_pos - light_pos) < -0.05) {
				return 1.0;
			}
			float r = sqrt(xi.x);
			float phi = 2.0 * M_PI * xi.y;
			target_pos = light_pos + right * (r * cos(phi) * hw) + up * (r * sin(phi) * hh);
		} else if (shape == 2u) {
			// Omnidirectional Sphere: sample disk facing shading point.
			float radius = 0.5 * (hw + hh);
			vec3 t, b;
			build_basis((dist_center > 1e-5) ? (to_center / dist_center) : vec3(0.0, 1.0, 0.0), t, b);
			float r = radius * sqrt(xi.x);
			float phi = 2.0 * M_PI * xi.y;
			target_pos = light_pos + t * (r * cos(phi)) + b * (r * sin(phi));
		} else {
			// Omnidirectional Tube/Capsule: sample along axis + perpendicular radius.
			float half_len = max(hw - hh, 0.0);
			float radius = hh;
			vec3 seg_pt = light_pos + right * ((xi.x * 2.0 - 1.0) * half_len);
			vec3 to_seg = seg_pt - world_pos;
			float d_seg = length(to_seg);
			vec3 t, b;
			build_basis((d_seg > 1e-5) ? (to_seg / d_seg) : vec3(0.0, 1.0, 0.0), t, b);
			float phi = 2.0 * M_PI * xi.y;
			target_pos = seg_pt + (t * cos(phi) + b * sin(phi)) * (radius * 0.75);
		}
	}

	vec3 ray_vec = target_pos - world_pos;
	float ray_dist = length(ray_vec);
	if (ray_dist <= 0.02) {
		return 1.0;
	}
	vec3 ray_dir = ray_vec / ray_dist;

	if (has_nr && dot(normal_world, ray_dir) < -0.05) {
		return 0.0;
	}

	vec3 bias_offset = has_nr ? (normal_world * normal_bias + ray_dir * (normal_bias * 0.5)) : (ray_dir * normal_bias);
	return trace_shadow_ray(world_pos + bias_offset, ray_dir, 0.005, max(0.01, ray_dist - 0.02));
}

void main() {
	ivec2 pixel_pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel_pos, params.screen_size))) {
		return;
	}

	float depth = texelFetch(source_depth, pixel_pos, 0).x;
	if (depth <= 0.0) {
		imageStore(dest_shadow_mask, pixel_pos, vec4(1.0));
		return;
	}

	vec2 uv = (vec2(pixel_pos) + 0.5) / vec2(params.screen_size);
	vec4 clip = vec4(uv * 2.0 - 1.0, depth, 1.0);
	vec4 world_h = params.inv_view_proj * clip;
	vec3 world_pos = world_h.xyz / max(abs(world_h.w), 1e-6) * sign(world_h.w);

	bool has_nr = (params.has_normal_roughness != 0u);
	vec3 normal_world = vec3(0.0, 1.0, 0.0);
	if (has_nr) {
		vec3 nr_enc = texelFetch(source_normal_roughness, pixel_pos, 0).xyz * 2.0 - 1.0;
		float len_sq = dot(nr_enc, nr_enc);
		if (len_sq > 0.05) {
			vec3 normal_view = nr_enc * inversesqrt(len_sq);
			normal_world = normalize(mat3(params.cam_transform) * normal_view);
		} else {
			has_nr = false;
		}
	}

	vec2 jitter_seed = vec2(pixel_pos) + float(params.frame_index & 63u) * vec2(5.588238, 3.141592);
	vec4 shadow_mask = vec4(1.0);

	// Channel .r: Primary DirectionalLight3D RT soft shadow.
	if (params.has_directional_shadow != 0u) {
		vec2 xi = vec2(
				interleaved_gradient_noise(jitter_seed),
				interleaved_gradient_noise(jitter_seed + vec2(17.13, 29.41)));

		vec3 light_dir = normalize(params.light_dir_world);
		vec3 ray_dir = sample_cone_direction(light_dir, params.soft_angle, xi);

		if (has_nr && dot(normal_world, light_dir) < -sin(min(params.soft_angle, 0.25)) - 0.02) {
			shadow_mask.r = 0.0;
		} else {
			vec3 bias_offset = has_nr ? (normal_world * params.normal_bias + ray_dir * (params.normal_bias * 0.5)) : (ray_dir * params.normal_bias);
			shadow_mask.r = trace_shadow_ray(world_pos + bias_offset, ray_dir, 0.005, 1000.0);
		}
	}

	// Channels .g, .b, .a: Up to 3 closest shadow-casting local lights (Omni / Spot / Area).
	uint local_count = min(params.local_light_count, 3u);
	for (uint li = 0u; li < local_count; li++) {
		vec2 xi = vec2(
				interleaved_gradient_noise(jitter_seed + vec2(float(li + 1u) * 23.17, float(li + 1u) * 11.43)),
				interleaved_gradient_noise(jitter_seed + vec2(float(li + 1u) * 41.29, float(li + 1u) * 37.91)));
		float s = trace_local_light_shadow(params.local_lights[li], world_pos, normal_world, has_nr, params.normal_bias, xi);
		if (li == 0u) {
			shadow_mask.g = s;
		} else if (li == 1u) {
			shadow_mask.b = s;
		} else {
			shadow_mask.a = s;
		}
	}

	imageStore(dest_shadow_mask, pixel_pos, shadow_mask);
}
