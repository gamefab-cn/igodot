#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D source_depth;
layout(rgba8, set = 0, binding = 1) uniform restrict writeonly image2D dest_shadow_mask;
layout(set = 0, binding = 2, std140) uniform ContactShadowData {
	mat4 projection;
	mat4 inv_projection;
}
cs_data;

layout(push_constant, std430) uniform Params {
	vec3 light_dir_view; // Normalized view-space direction TOWARD the directional light.
	float ray_length;
	ivec2 screen_size;
	float thickness;
	uint steps;
	uint frame_index;
	float fade_distance;
	float pad0;
	float pad1;
}
params;

vec3 reconstruct_view_pos(vec2 uv, float depth) {
	vec4 clip = vec4(uv * 2.0 - 1.0, depth, 1.0);
	vec4 view = cs_data.inv_projection * clip;
	return view.xyz / view.w;
}

float linearize_view_z(vec2 uv, float depth) {
	vec4 clip = vec4(uv * 2.0 - 1.0, depth, 1.0);
	vec4 view = cs_data.inv_projection * clip;
	return view.z / view.w;
}

float interleaved_gradient_noise(vec2 pos) {
	vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(pos, magic.xy)));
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
	vec3 view_pos = reconstruct_view_pos(uv, depth);
	float dist = -view_pos.z;

	if (dist >= params.fade_distance) {
		imageStore(dest_shadow_mask, pixel_pos, vec4(1.0));
		return;
	}

	// Distance-scaled ray length and thickness so contact shadows stay tight near camera and visible at mid-range.
	float adaptive_scale = clamp(dist * 0.12, 0.2, 2.5);
	float total_len = params.ray_length * adaptive_scale;
	float step_len = total_len / float(max(params.steps, 1u));
	float thickness = params.thickness * adaptive_scale;
	float depth_bias = max(0.004 * dist, 0.002);

	float jitter = interleaved_gradient_noise(vec2(pixel_pos) + float(params.frame_index & 63u) * vec2(5.588238, 3.141592));

	float shadow = 1.0;
	for (uint s = 0u; s < params.steps; s++) {
		float t = (float(s) + 0.35 + jitter * 0.65) * step_len;
		vec3 sample_view = view_pos + params.light_dir_view * t;

		vec4 sample_clip = cs_data.projection * vec4(sample_view, 1.0);
		if (sample_clip.w <= 0.0001) {
			break;
		}
		vec2 sample_uv = (sample_clip.xy / sample_clip.w) * 0.5 + 0.5;
		if (any(lessThan(sample_uv, vec2(0.0))) || any(greaterThan(sample_uv, vec2(1.0)))) {
			break;
		}

		float scene_depth = textureLod(source_depth, sample_uv, 0.0).x;
		if (scene_depth <= 0.0) {
			continue;
		}

		float scene_view_z = linearize_view_z(sample_uv, scene_depth);
		// View space looks down -Z: sample_view.z < scene_view_z means the ray passed behind the surface.
		float delta = scene_view_z - sample_view.z;
		if (delta > depth_bias && delta < thickness) {
			float progress_fade = 1.0 - smoothstep(0.7, 1.0, float(s) / float(max(params.steps, 1u)));
			vec2 edge = min(sample_uv, 1.0 - sample_uv);
			float edge_fade = smoothstep(0.0, 0.04, min(edge.x, edge.y));
			float dist_fade = 1.0 - smoothstep(params.fade_distance * 0.75, params.fade_distance, dist);
			shadow = 1.0 - (progress_fade * edge_fade * dist_fade);
			break;
		}
	}

	imageStore(dest_shadow_mask, pixel_pos, vec4(shadow, 1.0, 1.0, 1.0));
}
