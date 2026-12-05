#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D source_color;
layout(rgba16f, set = 0, binding = 1) uniform image2D dest_color;
#ifdef USE_AUTO_EXPOSURE
layout(set = 0, binding = 2) uniform sampler2D source_auto_exposure;
#endif

layout(push_constant, std430) uniform Params {
	ivec2 dest_size;
	vec2 inv_dest_size;
	float glow_strength;
	float bloom;
	float hdr_bleed_threshold;
	float hdr_bleed_scale;
	float luminance_cap;
	float exposure;
	float auto_exposure_scale;
	float scatter;
	float level_weight; // Weight of the glow level stored in dest (upsample only).
	float lower_weight; // Weight applied to the lower mip contribution (upsample only).
	float pad0;
	float pad1;
}
params;

float karis_weight(vec3 col) {
	float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
	return 1.0 / (1.0 + max(luma, 0.0));
}

vec3 apply_glow_prefilter(vec3 c) {
	c = max(c, vec3(0.0));
	float feedback = max(c.r, max(c.g, c.b));
	float threshold = params.hdr_bleed_threshold;
	float soft = clamp(feedback - threshold, 0.0, params.hdr_bleed_scale);
	float contribution = max(soft, feedback - threshold) / max(feedback, 0.00001);
	vec3 bled = c * contribution;
	vec3 bloomed = c * params.bloom;
	vec3 out_col = max(bled, bloomed);
	float lum = max(out_col.r, max(out_col.g, out_col.b));
	if (lum > params.luminance_cap) {
		out_col *= params.luminance_cap / lum;
	}
	return out_col;
}

void main() {
	ivec2 pixel_pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel_pos, params.dest_size))) {
		return;
	}

	vec2 uv = (vec2(pixel_pos) + 0.5) * params.inv_dest_size;

#ifdef MODE_UPSAMPLE
	// 9-tap tent upsample (Call of Duty: Advanced Warfare / Unity Dual Bloom).
	vec2 d = params.inv_dest_size * 0.5 * max(params.glow_strength, 0.25);

	vec3 s = vec3(0.0);
	s += textureLod(source_color, uv + vec2(-d.x, -d.y), 0.0).rgb * 1.0;
	s += textureLod(source_color, uv + vec2(0.0, -d.y), 0.0).rgb * 2.0;
	s += textureLod(source_color, uv + vec2(d.x, -d.y), 0.0).rgb * 1.0;
	s += textureLod(source_color, uv + vec2(-d.x, 0.0), 0.0).rgb * 2.0;
	s += textureLod(source_color, uv, 0.0).rgb * 4.0;
	s += textureLod(source_color, uv + vec2(d.x, 0.0), 0.0).rgb * 2.0;
	s += textureLod(source_color, uv + vec2(-d.x, d.y), 0.0).rgb * 1.0;
	s += textureLod(source_color, uv + vec2(0.0, d.y), 0.0).rgb * 2.0;
	s += textureLod(source_color, uv + vec2(d.x, d.y), 0.0).rgb * 1.0;
	s /= 16.0;

	vec4 existing = imageLoad(dest_color, pixel_pos);
	// Weighted accumulation of the glow levels. After the full upsample chain, mip 0 holds
	// sum(glow_levels[i] * blur_i), so the tonemapper must only sample mip 0 (no double counting).
	// scatter acts as a gain on lower (wider) mips; 1.0 matches the Gaussian glow energy.
	vec3 combined = existing.rgb * params.level_weight + s * (params.lower_weight * max(params.scatter, 0.0));
	imageStore(dest_color, pixel_pos, vec4(combined, existing.a));

#else
	// 13-tap Jimenez downsample with Karis Average firefly suppression on first pass.
	vec2 d = params.inv_dest_size * 0.5;

	vec3 a = textureLod(source_color, uv + vec2(-2.0 * d.x, -2.0 * d.y), 0.0).rgb;
	vec3 b = textureLod(source_color, uv + vec2(0.0, -2.0 * d.y), 0.0).rgb;
	vec3 c = textureLod(source_color, uv + vec2(2.0 * d.x, -2.0 * d.y), 0.0).rgb;

	vec3 d0 = textureLod(source_color, uv + vec2(-d.x, -d.y), 0.0).rgb;
	vec3 e = textureLod(source_color, uv + vec2(d.x, -d.y), 0.0).rgb;

	vec3 f = textureLod(source_color, uv + vec2(-2.0 * d.x, 0.0), 0.0).rgb;
	vec3 g = textureLod(source_color, uv, 0.0).rgb;
	vec3 h = textureLod(source_color, uv + vec2(2.0 * d.x, 0.0), 0.0).rgb;

	vec3 i = textureLod(source_color, uv + vec2(-d.x, d.y), 0.0).rgb;
	vec3 j = textureLod(source_color, uv + vec2(d.x, d.y), 0.0).rgb;

	vec3 k = textureLod(source_color, uv + vec2(-2.0 * d.x, 2.0 * d.y), 0.0).rgb;
	vec3 l = textureLod(source_color, uv + vec2(0.0, 2.0 * d.y), 0.0).rgb;
	vec3 m = textureLod(source_color, uv + vec2(2.0 * d.x, 2.0 * d.y), 0.0).rgb;

#ifdef MODE_PREFILTER
	float exp_mul = params.exposure;
#ifdef USE_AUTO_EXPOSURE
	exp_mul /= max(texelFetch(source_auto_exposure, ivec2(0, 0), 0).r / params.auto_exposure_scale, 0.0001);
#endif
	a = apply_glow_prefilter(a * exp_mul);
	b = apply_glow_prefilter(b * exp_mul);
	c = apply_glow_prefilter(c * exp_mul);
	d0 = apply_glow_prefilter(d0 * exp_mul);
	e = apply_glow_prefilter(e * exp_mul);
	f = apply_glow_prefilter(f * exp_mul);
	g = apply_glow_prefilter(g * exp_mul);
	h = apply_glow_prefilter(h * exp_mul);
	i = apply_glow_prefilter(i * exp_mul);
	j = apply_glow_prefilter(j * exp_mul);
	k = apply_glow_prefilter(k * exp_mul);
	l = apply_glow_prefilter(l * exp_mul);
	m = apply_glow_prefilter(m * exp_mul);

	// 5 Karis-weighted 2x2 groups to eliminate subpixel HDR fireflies.
	vec3 g0 = (d0 + e + i + j) * 0.25;
	vec3 g1 = (a + b + f + g) * 0.25;
	vec3 g2 = (b + c + g + h) * 0.25;
	vec3 g3 = (f + g + k + l) * 0.25;
	vec3 g4 = (g + h + l + m) * 0.25;

	float w0 = karis_weight(g0) * 0.5;
	float w1 = karis_weight(g1) * 0.125;
	float w2 = karis_weight(g2) * 0.125;
	float w3 = karis_weight(g3) * 0.125;
	float w4 = karis_weight(g4) * 0.125;

	vec3 result = (g0 * w0 + g1 * w1 + g2 * w2 + g3 * w3 + g4 * w4) / max(w0 + w1 + w2 + w3 + w4, 0.0001);
	imageStore(dest_color, pixel_pos, vec4(result, 1.0));
#else
	vec3 result = (d0 + e + i + j) * (0.5 * 0.25) +
			(a + b + f + g) * (0.125 * 0.25) +
			(b + c + g + h) * (0.125 * 0.25) +
			(f + g + k + l) * (0.125 * 0.25) +
			(g + h + l + m) * (0.125 * 0.25);
	imageStore(dest_color, pixel_pos, vec4(result, 1.0));
#endif
#endif
}
