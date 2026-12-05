#[compute]

#version 460

#extension GL_EXT_ray_query : require

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform accelerationStructureEXT top_level_as;
layout(set = 0, binding = 1) uniform sampler2D source_depth;
layout(set = 0, binding = 2) uniform sampler2D source_normal_roughness;
layout(r8, set = 0, binding = 3) uniform restrict writeonly image2D dest_shadow_mask;

layout(set = 0, binding = 4, std140) uniform RTShadowParams {
	mat4 inv_view_proj;
	mat4 cam_transform; // Camera-to-world transform (for converting view-space normals to world space).
	vec3 light_dir_world; // Normalized world-space direction TOWARD the directional light.
	float soft_angle;
	ivec2 screen_size;
	uint frame_index;
	float normal_bias;
	uint has_normal_roughness;
	uint pad0;
	uint pad1;
	uint pad2;
}
params;

float interleaved_gradient_noise(vec2 pos) {
	vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(pos, magic.xy)));
}

vec3 sample_cone_direction(vec3 dir, float half_angle, vec2 xi) {
	if (half_angle <= 0.0001) {
		return dir;
	}
	float cos_max = cos(min(half_angle, 0.25));
	float cos_theta = mix(cos_max, 1.0, xi.x);
	float sin_theta = sqrt(max(0.0, 1.0 - cos_theta * cos_theta));
	float phi = 6.28318530718 * xi.y;

	vec3 up = abs(dir.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	vec3 tangent = normalize(cross(up, dir));
	vec3 bitangent = cross(dir, tangent);
	return normalize(tangent * (cos(phi) * sin_theta) + bitangent * (sin(phi) * sin_theta) + dir * cos_theta);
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
	vec3 world_pos = world_h.xyz / world_h.w;

	vec2 jitter_seed = vec2(pixel_pos) + float(params.frame_index & 63u) * vec2(5.588238, 3.141592);
	vec2 xi = vec2(
			interleaved_gradient_noise(jitter_seed),
			interleaved_gradient_noise(jitter_seed + vec2(17.13, 29.41)));

	vec3 light_dir = normalize(params.light_dir_world);
	vec3 ray_dir = sample_cone_direction(light_dir, params.soft_angle, xi);

	// Surface-normal-aware ray origin offset to prevent grazing-angle self-intersection acne.
	vec3 bias_offset = ray_dir * params.normal_bias;
	if (params.has_normal_roughness != 0u) {
		vec3 nr_enc = texelFetch(source_normal_roughness, pixel_pos, 0).xyz;
		vec3 normal_view = normalize(nr_enc * 2.0 - 1.0);
		vec3 normal_world = normalize(mat3(params.cam_transform) * normal_view);
		// Early-out backfacing surfaces relative to the directional light (with soft-angle margin).
		if (dot(normal_world, light_dir) < -sin(min(params.soft_angle, 0.25)) - 0.02) {
			imageStore(dest_shadow_mask, pixel_pos, vec4(0.0));
			return;
		}
		bias_offset = normal_world * params.normal_bias + ray_dir * (params.normal_bias * 0.5);
	}

	vec3 ray_origin = world_pos + bias_offset;

	rayQueryEXT rq;
	rayQueryInitializeEXT(
			rq,
			top_level_as,
			gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT,
			0xFF,
			ray_origin,
			0.005,
			ray_dir,
			1000.0);

	while (rayQueryProceedEXT(rq)) {
	}

	float shadow = (rayQueryGetIntersectionTypeEXT(rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) ? 1.0 : 0.0;
	imageStore(dest_shadow_mask, pixel_pos, vec4(shadow));
}
