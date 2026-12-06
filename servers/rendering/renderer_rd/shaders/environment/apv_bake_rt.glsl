#[compute]

#version 460

#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require

#VERSION_DEFINES

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer UintBuffer {
	uint data[];
};

struct RTInstanceDesc {
	uvec2 vb_addr;
	uvec2 ib_addr;
	uint geo_flags; // bit 0: compressed positions, bit 1: 16-bit indices, bit 2: has index buffer
	float roughness;
	float metallic;
	uint pad0;
	vec4 albedo; // rgb = linear albedo
	vec4 emission; // rgb = linear emission * energy
};

struct APVBakeLight {
	vec4 pos_type; // xyz = world position, w = type (0 = omni, 1 = spot, 2 = area)
	vec4 dir_range; // xyz = world forward (-Z), w = range
	vec4 color_energy; // rgb = linear color, w = energy
	vec4 params; // x = attenuation, y = cos_spot_angle, z = spot_attenuation / area_half_width, w = radius / area_half_height
	vec4 right_flags; // xyz = world right (+X) for area light, w = packed flags (bit0: cast_shadow, bits 1..2: area_shape)
};

// Output per probe: 12 floats L1 SH (R: L0,L1x,L1y,L1z; G: ...; B: ...) + 4 floats (validity, sky_visibility, backface_ratio, pad) = 64 bytes.
struct APVProbeBakeOutput {
	vec4 sh_r;
	vec4 sh_g;
	vec4 sh_b;
	vec4 validity_pad; // x = validity [0..1], y = sky_visibility [0..1], z = backface_ratio
};

layout(set = 0, binding = 0) uniform accelerationStructureEXT top_level_as;

layout(set = 0, binding = 1, std430) readonly buffer ProbePositionBuffer {
	vec4 positions[]; // xyz = world position, w = brick_size
}
probe_positions;

layout(set = 0, binding = 2, std430) readonly buffer InstanceDescBuffer {
	RTInstanceDesc instances[];
}
instance_descs;

layout(set = 0, binding = 3, std430) writeonly buffer ProbeOutputBuffer {
	APVProbeBakeOutput outputs[];
}
probe_outputs;

layout(set = 0, binding = 4, std140) uniform APVBakeParams {
	vec4 sky_color_bounce; // rgb = linear sky color, w = bounce_intensity
	vec4 ground_color_maxdist; // rgb = linear ground color, w = max_ray_distance
	vec4 sun_dir_energy; // xyz = normalized world dir TOWARD sun, w = sun_energy
	vec4 sun_color_lightcount; // rgb = linear sun color, w = float(local_light_count)
	uint probe_count;
	uint samples_per_probe;
	uint instance_count;
	uint seed;
}
params;

layout(set = 0, binding = 5, std430) readonly buffer BakeLightBuffer {
	APVBakeLight lights[];
}
bake_lights;

#define M_PI 3.14159265359
#define GOLDEN_ANGLE 2.39996322972865332

uint hash_uint(uint x) {
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

uint read_index(UintBuffer ib, uint idx, bool is_16bit) {
	if (is_16bit) {
		uint word = ib.data[idx >> 1u];
		return ((idx & 1u) != 0u) ? (word >> 16u) : (word & 0xFFFFu);
	}
	return ib.data[idx];
}

vec3 read_vertex_pos(UintBuffer vb, uint idx, bool compressed) {
	if (compressed) {
		uint u0 = vb.data[idx * 2u + 0u];
		uint u1 = vb.data[idx * 2u + 1u];
		return vec3(
				float(u0 & 0xFFFFu),
				float(u0 >> 16u),
				float(u1 & 0xFFFFu)) *
				(1.0 / 65535.0);
	}
	return vec3(
			uintBitsToFloat(vb.data[idx * 3u + 0u]),
			uintBitsToFloat(vb.data[idx * 3u + 1u]),
			uintBitsToFloat(vb.data[idx * 3u + 2u]));
}

vec3 compute_triangle_normal(RTInstanceDesc desc, uint prim_id, mat4x3 obj_to_world) {
	if (desc.vb_addr.x == 0u && desc.vb_addr.y == 0u) {
		return vec3(0.0, 1.0, 0.0);
	}

	bool compressed = (desc.geo_flags & 1u) != 0u;
	bool is_16bit = (desc.geo_flags & 2u) != 0u;
	bool has_ib = (desc.geo_flags & 4u) != 0u && (desc.ib_addr.x != 0u || desc.ib_addr.y != 0u);

	uint i0 = prim_id * 3u;
	uint i1 = i0 + 1u;
	uint i2 = i0 + 2u;
	if (has_ib) {
		UintBuffer ib = UintBuffer(desc.ib_addr);
		i0 = read_index(ib, i0, is_16bit);
		i1 = read_index(ib, i1, is_16bit);
		i2 = read_index(ib, i2, is_16bit);
	}

	UintBuffer vb = UintBuffer(desc.vb_addr);
	vec3 p0 = read_vertex_pos(vb, i0, compressed);
	vec3 p1 = read_vertex_pos(vb, i1, compressed);
	vec3 p2 = read_vertex_pos(vb, i2, compressed);

	vec3 wp0 = obj_to_world * vec4(p0, 1.0);
	vec3 wp1 = obj_to_world * vec4(p1, 1.0);
	vec3 wp2 = obj_to_world * vec4(p2, 1.0);

	// Godot uses clockwise front-face winding in right-handed space, so (p2 - p0) x (p1 - p0) is the outward normal.
	vec3 n = cross(wp2 - wp0, wp1 - wp0);
	float len_sq = dot(n, n);
	return len_sq > 1e-12 ? (n * inversesqrt(len_sq)) : vec3(0.0, 1.0, 0.0);
}

float trace_shadow_ray(vec3 origin, vec3 dir, float t_min, float t_max) {
	if (t_max <= t_min) {
		return 1.0;
	}
	rayQueryEXT shadow_rq;
	rayQueryInitializeEXT(
			shadow_rq,
			top_level_as,
			gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT,
			0xFF,
			origin,
			t_min,
			dir,
			t_max);
	while (rayQueryProceedEXT(shadow_rq)) {
	}
	return (rayQueryGetIntersectionTypeEXT(shadow_rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) ? 1.0 : 0.0;
}

float compute_distance_attenuation(float dist, float range, float atten_exp) {
	float nd = clamp(dist / max(range, 0.001), 0.0, 1.0);
	float falloff = pow(max(1.0 - nd * nd, 0.0), max(atten_exp, 0.1));
	return falloff / (1.0 + dist * dist * 0.25);
}

vec3 evaluate_local_lights(vec3 hit_pos, vec3 hit_normal, vec3 base_albedo, float bounce_intensity, uint light_count) {
	vec3 accum = vec3(0.0);
	for (uint li = 0u; li < light_count; li++) {
		APVBakeLight light = bake_lights.lights[li];
		float energy = light.color_energy.w;
		if (energy <= 0.0001) {
			continue;
		}

		vec3 to_light = light.pos_type.xyz - hit_pos;
		float dist = length(to_light);
		float range = max(light.dir_range.w, 0.01);
		if (dist > range || dist < 0.002) {
			continue;
		}
		vec3 ldir = to_light / dist;
		float ndl = max(dot(hit_normal, ldir), 0.0);
		if (ndl <= 0.001) {
			continue;
		}

		uint ltype = uint(light.pos_type.w + 0.5);
		uint flags = uint(light.right_flags.w + 0.5);
		float atten = compute_distance_attenuation(dist, range, light.params.x);

		if (ltype == 1u) {
			// SpotLight3D cone attenuation.
			vec3 spot_fwd = normalize(light.dir_range.xyz);
			float cos_angle = dot(spot_fwd, -ldir);
			float cos_limit = light.params.y;
			if (cos_angle <= cos_limit) {
				continue;
			}
			float spot_t = clamp((cos_angle - cos_limit) / max(1.0 - cos_limit, 0.001), 0.0, 1.0);
			atten *= pow(spot_t, max(light.params.z, 0.1));
		} else if (ltype == 2u) {
			// AreaLight3D: single-sided check for Rectangle (0) / Disk (1), omnidirectional for Sphere (2) / Tube (3).
			uint shape = (flags >> 1u) & 3u;
			if (shape <= 1u) {
				vec3 area_fwd = normalize(light.dir_range.xyz);
				float emit_cos = dot(area_fwd, -ldir);
				if (emit_cos <= 0.001) {
					continue;
				}
				atten *= emit_cos;
			}
		}

		if (atten <= 0.0001) {
			continue;
		}

		float shadow = 1.0;
		if ((flags & 1u) != 0u) {
			shadow = trace_shadow_ray(hit_pos + hit_normal * 0.01, ldir, 0.005, max(0.01, dist - 0.02));
		}
		accum += base_albedo * light.color_energy.rgb * (energy * atten * ndl * shadow * bounce_intensity);
	}
	return accum;
}

void main() {
	uint probe_idx = gl_GlobalInvocationID.x;
	if (probe_idx >= params.probe_count) {
		return;
	}

	vec4 pos_size = probe_positions.positions[probe_idx];
	vec3 probe_pos = pos_size.xyz;
	uint sample_count = max(params.samples_per_probe, 8u);
	float max_dist = max(params.ground_color_maxdist.w, 1.0);
	float bounce_intensity = max(params.sky_color_bounce.w, 0.0);
	uint light_count = uint(max(params.sun_color_lightcount.w, 0.0) + 0.5);

	vec3 sun_dir = length(params.sun_dir_energy.xyz) > 1e-5 ? normalize(params.sun_dir_energy.xyz) : vec3(0.0, 1.0, 0.0);
	float sun_energy = max(params.sun_dir_energy.w, 0.0);

	float phi_offset = float(hash_uint(probe_idx ^ params.seed) & 0xFFFFu) * (2.0 * M_PI / 65536.0);

	vec4 sh_r = vec4(0.0);
	vec4 sh_g = vec4(0.0);
	vec4 sh_b = vec4(0.0);
	uint backface_hits = 0u;
	uint upper_rays = 0u;
	uint upper_sky_misses = 0u;

	for (uint s = 0u; s < sample_count; s++) {
		// Stratified Fibonacci sphere direction.
		float y = 1.0 - (2.0 * (float(s) + 0.5)) / float(sample_count);
		float r = sqrt(max(0.0, 1.0 - y * y));
		float phi = GOLDEN_ANGLE * float(s) + phi_offset;
		vec3 dir = vec3(cos(phi) * r, y, sin(phi) * r);

		if (dir.y >= 0.0) {
			upper_rays++;
		}

		rayQueryEXT rq;
		rayQueryInitializeEXT(
				rq,
				top_level_as,
				gl_RayFlagsOpaqueEXT,
				0xFF,
				probe_pos,
				0.002,
				dir,
				max_dist);

		while (rayQueryProceedEXT(rq)) {
		}

		vec3 radiance = vec3(0.0);
		if (rayQueryGetIntersectionTypeEXT(rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) {
			if (dir.y >= 0.0) {
				upper_sky_misses++;
			}
			// Sky / ground hemisphere radiance on miss.
			radiance = (dir.y >= 0.0) ? params.sky_color_bounce.rgb : params.ground_color_maxdist.rgb;
			if (sun_energy > 0.0001) {
				float sun_cos = max(dot(dir, sun_dir), 0.0);
				radiance += params.sun_color_lightcount.rgb * (sun_energy * 0.5 * pow(sun_cos, 8.0));
			}
		} else {
			float t_hit = rayQueryGetIntersectionTEXT(rq, true);
			vec3 hit_pos = probe_pos + dir * t_hit;
			uint inst_idx = rayQueryGetIntersectionInstanceCustomIndexEXT(rq, true);
			uint prim_id = uint(rayQueryGetIntersectionPrimitiveIndexEXT(rq, true));
			mat4x3 obj_to_world = rayQueryGetIntersectionObjectToWorldEXT(rq, true);

			RTInstanceDesc desc;
			if (inst_idx < params.instance_count) {
				desc = instance_descs.instances[inst_idx];
			} else {
				desc.vb_addr = uvec2(0u);
				desc.ib_addr = uvec2(0u);
				desc.geo_flags = 0u;
				desc.roughness = 0.5;
				desc.metallic = 0.0;
				desc.pad0 = 0u;
				desc.albedo = vec4(0.8, 0.8, 0.8, 1.0);
				desc.emission = vec4(0.0);
			}

			vec3 hit_normal = compute_triangle_normal(desc, prim_id, obj_to_world);
			bool front_face = dot(hit_normal, dir) < 0.0;
			if (!front_face) {
				backface_hits++;
			} else {
				vec3 base_albedo = desc.albedo.rgb * (1.0 - desc.metallic * 0.5);
				// Emissive surface contribution + ambient hemisphere bounce.
				vec3 amb = mix(params.ground_color_maxdist.rgb, params.sky_color_bounce.rgb, hit_normal.y * 0.5 + 0.5);
				radiance = desc.emission.rgb + base_albedo * amb * (0.35 * bounce_intensity);

				// 1st-bounce direct sunlight with secondary RT shadow ray.
				if (sun_energy > 0.0001) {
					float ndl = max(dot(hit_normal, sun_dir), 0.0);
					if (ndl > 0.001) {
						float shadow = trace_shadow_ray(hit_pos + hit_normal * 0.01, sun_dir, 0.005, max_dist);
						radiance += base_albedo * params.sun_color_lightcount.rgb * (sun_energy * ndl * shadow * bounce_intensity);
					}
				}

				// 1st-bounce local lights (Omni / Spot / Area) with secondary shadow rays.
				if (light_count > 0u) {
					radiance += evaluate_local_lights(hit_pos, hit_normal, base_albedo, bounce_intensity, light_count);
				}
			}
		}

		// Pre-convolved Lambertian irradiance L1 SH projection matching apv_resolve.glsl:
		// L0 = (1/N) * sum(L), L1 = (2/N) * sum(L * dir).
		vec4 basis = vec4(1.0, 2.0 * dir.x, 2.0 * dir.y, 2.0 * dir.z);
		sh_r += basis * radiance.r;
		sh_g += basis * radiance.g;
		sh_b += basis * radiance.b;
	}

	float inv_n = 1.0 / float(sample_count);
	float backface_ratio = float(backface_hits) * inv_n;
	// Probes seeing >50% backfaces are inside solid geometry (validity -> 0).
	float validity = clamp(1.0 - backface_ratio * 2.0, 0.0, 1.0);
	float sky_visibility = clamp(float(upper_sky_misses) / float(max(upper_rays, 1u)), 0.0, 1.0);

	probe_outputs.outputs[probe_idx].sh_r = sh_r * inv_n;
	probe_outputs.outputs[probe_idx].sh_g = sh_g * inv_n;
	probe_outputs.outputs[probe_idx].sh_b = sh_b * inv_n;
	probe_outputs.outputs[probe_idx].validity_pad = vec4(validity, sky_visibility, backface_ratio, 0.0);
}
