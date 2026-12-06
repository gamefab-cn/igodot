#[compute]

#version 460

#extension GL_EXT_ray_query : require

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform accelerationStructureEXT top_level_as;
layout(set = 0, binding = 1) uniform sampler2D source_depth;
layout(set = 0, binding = 2) uniform sampler2D source_normal_roughness;
layout(r8, set = 0, binding = 3) uniform restrict writeonly image2D dest_ao;

layout(set = 0, binding = 4, std140) uniform RTAOParams {
	mat4 inv_view_proj;
	mat4 cam_transform;
	ivec2 screen_size;
	uint frame_index;
	uint sample_count;
	float radius;
	float intensity;
	float normal_bias;
	uint has_normal_roughness;
}
params;

#define M_PI 3.14159265359

float interleaved_gradient_noise(vec2 pos) {
	vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(pos, magic.xy)));
}

void build_orthonormal_basis(vec3 n, out vec3 t, out vec3 b) {
	vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	t = normalize(cross(up, n));
	b = cross(n, t);
}

vec3 sample_cosine_hemisphere(vec3 n, vec2 xi) {
	float r = sqrt(clamp(xi.x, 0.0, 0.9999));
	float phi = 2.0 * M_PI * xi.y;
	float x = r * cos(phi);
	float y = r * sin(phi);
	float z = sqrt(max(0.0, 1.0 - xi.x));
	vec3 t, b;
	build_orthonormal_basis(n, t, b);
	return normalize(t * x + b * y + n * z);
}

void main() {
	ivec2 pixel_pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel_pos, params.screen_size))) {
		return;
	}

	float depth = texelFetch(source_depth, pixel_pos, 0).x;
	if (depth <= 0.0 || params.has_normal_roughness == 0u) {
		imageStore(dest_ao, pixel_pos, vec4(1.0));
		return;
	}

	vec3 nr_raw = texelFetch(source_normal_roughness, pixel_pos, 0).xyz * 2.0 - 1.0;
	float nr_len_sq = dot(nr_raw, nr_raw);
	if (nr_len_sq < 0.05) {
		imageStore(dest_ao, pixel_pos, vec4(1.0));
		return;
	}

	vec3 normal_view = nr_raw * inversesqrt(nr_len_sq);
	vec3 normal_world = normalize(mat3(params.cam_transform) * normal_view);

	vec2 uv = (vec2(pixel_pos) + 0.5) / vec2(params.screen_size);
	vec4 clip = vec4(uv * 2.0 - 1.0, depth, 1.0);
	vec4 world_h = params.inv_view_proj * clip;
	vec3 world_pos = world_h.xyz / max(abs(world_h.w), 1e-6) * sign(world_h.w);

	float radius = max(params.radius, 0.1);
	float bias = max(params.normal_bias, 0.002);
	vec3 ray_origin = world_pos + normal_world * bias;

	uint samples = clamp(params.sample_count, 1u, 8u);
	float occ_sum = 0.0;

	for (uint s = 0u; s < samples; s++) {
		vec2 seed = vec2(pixel_pos) + float((params.frame_index * samples + s) & 127u) * vec2(5.588238, 3.141592);
		vec2 xi = vec2(
				fract(interleaved_gradient_noise(seed) + float(s) / float(samples)),
				interleaved_gradient_noise(seed + vec2(17.13, 31.73)));
		vec3 ray_dir = sample_cosine_hemisphere(normal_world, xi);

		rayQueryEXT rq;
		rayQueryInitializeEXT(
				rq,
				top_level_as,
				gl_RayFlagsOpaqueEXT,
				0xFF,
				ray_origin,
				0.005,
				ray_dir,
				radius);

		while (rayQueryProceedEXT(rq)) {
		}

		if (rayQueryGetIntersectionTypeEXT(rq, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
			float t_hit = rayQueryGetIntersectionTEXT(rq, true);
			float dist_weight = 1.0 - smoothstep(0.0, radius, t_hit);
			occ_sum += dist_weight;
		}
	}

	float ao = clamp(1.0 - occ_sum / float(samples), 0.0, 1.0);
	ao = pow(ao, max(params.intensity, 0.0));
	imageStore(dest_ao, pixel_pos, vec4(ao));
}
