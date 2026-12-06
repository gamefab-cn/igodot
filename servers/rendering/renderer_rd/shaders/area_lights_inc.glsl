// Functions related to area lights

#define M_PI 3.14159265359
#define M_TAU 6.28318530718

float acos_approx(float p_x) {
	float x = abs(p_x);
	float res = -0.156583f * x + (M_PI / 2.0);
	res *= sqrt(1.0f - x);
	return (p_x >= 0) ? res : M_PI - res;
}

vec3 fetch_ltc_lod(vec2 uv, vec4 texture_rect, float lod, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler) {
	float low = min(max(floor(lod), 0.0), max_mipmap - 1.0);
	float high = min(max(floor(lod + 1.0), 1.0), max_mipmap);
	vec2 sample_pos = texture_rect.xy + clamp(uv, 0.0, 1.0) * texture_rect.zw; // take border into account
	vec4 sample_col_low = textureLod(sampler2D(area_light_atlas, texture_sampler), sample_pos, low);
	vec4 sample_col_high = textureLod(sampler2D(area_light_atlas, texture_sampler), sample_pos, high);

	float blend = high - clamp(lod, high - 1.0, high);
	vec4 sample_col = mix(sample_col_high, sample_col_low, blend);
	return sample_col.rgb * sample_col.a; // premultiply alpha channel
}

vec3 integrate_edge_hill(vec3 p0, vec3 p1) {
	// Approximation suggested by Hill and Heitz, calculating the integral of the spherical cosine distribution over the line between p0 and p1.
	// Runs faster than the exact formula of Baum et al. (1989).
	float cosTheta = dot(p0, p1);

	float x = cosTheta;
	float y = abs(x);
	float a = 5.42031 + (3.12829 + 0.0902326 * y) * y;
	float b = 3.45068 + (4.18814 + y) * y;
	float theta_sintheta = a / b;

	if (x < 0.0) {
		theta_sintheta = M_PI * inversesqrt(1.0 - x * x) - theta_sintheta; // original paper: 0.5*inversesqrt(max(1.0 - x*x, 1e-7)) - theta_sintheta
	}
	return theta_sintheta * cross(p0, p1);
}

float integrate_edge(vec3 p_proj0, vec3 p_proj1, vec3 p0, vec3 p1) {
	float epsilon = 0.00001;
	bool opposite_sides = dot(p_proj0, p_proj1) < -1.0 + epsilon;
	if (opposite_sides) {
		// calculate the point on the line p0 to p1 that is closest to the vertex (origin)
		vec3 half_point_t = p0 + normalize(p1 - p0) * dot(p0, normalize(p0 - p1));
		vec3 half_point = normalize(half_point_t);

		// Note: "integrate_edge_hill(p_proj0, half_point).y + integrate_edge_hill(half_point, p_proj1).y" code inlined to work around Adreno 650/660 shader compiler bug. Keep in sync with "modules/lightmapper_rd/lm_area_lights_inc.glsl" and "integrate_edge_hill" method.
		float theta_sintheta = 0.0;
		{
			float cosTheta = dot(p_proj0, half_point);

			float x = cosTheta;
			float y = abs(x);
			float a = 5.42031 + (3.12829 + 0.0902326 * y) * y;
			float b = 3.45068 + (4.18814 + y) * y;
			theta_sintheta = a / b;
			if (x < 0.0) {
				theta_sintheta = M_PI * inversesqrt(1.0 - x * x) - theta_sintheta; // original paper: 0.5*inversesqrt(max(1.0 - x*x, 1e-7)) - theta_sintheta
			}
		}
		float aa = (theta_sintheta * cross(p_proj0, half_point)).y;
		{
			float cosTheta = dot(half_point, p_proj1);

			float x = cosTheta;
			float y = abs(x);
			float a = 5.42031 + (3.12829 + 0.0902326 * y) * y;
			float b = 3.45068 + (4.18814 + y) * y;
			theta_sintheta = a / b;
			if (x < 0.0) {
				theta_sintheta = M_PI * inversesqrt(1.0 - x * x) - theta_sintheta; // original paper: 0.5*inversesqrt(max(1.0 - x*x, 1e-7)) - theta_sintheta
			}
		}
		float bb = (theta_sintheta * cross(half_point, p_proj1)).y;
		return aa + bb;
	} else {
		// Note: "integrate_edge_hill(p_proj0, p_proj1).y" code inlined to work around Adreno 650/660 shader compiler bug. Keep in sync with "modules/lightmapper_rd/lm_area_lights_inc.glsl" and "integrate_edge_hill" method.
		float cosTheta = dot(p_proj0, p_proj1);

		float x = cosTheta;
		float y = abs(x);
		float a = 5.42031 + (3.12829 + 0.0902326 * y) * y;
		float b = 3.45068 + (4.18814 + y) * y;
		float theta_sintheta = a / b;

		if (x < 0.0) {
			theta_sintheta = M_PI * inversesqrt(1.0 - x * x) - theta_sintheta; // original paper: 0.5*inversesqrt(max(1.0 - x*x, 1e-7)) - theta_sintheta
		}
		return (theta_sintheta * cross(p_proj0, p_proj1)).y;
	}
}

vec3 fetch_ltc_filtered_texture_with_form_factor(vec4 texture_rect, vec3 L[4], float max_mipmap, texture2D area_light_atlas, sampler texture_sampler) {
	vec3 L0 = normalize(L[0]);
	vec3 L1 = normalize(L[1]);
	vec3 L2 = normalize(L[2]);
	vec3 L3 = normalize(L[3]);

	vec3 F = vec3(0.0); // form factor
	F += integrate_edge_hill(L0, L1);
	F += integrate_edge_hill(L1, L2);
	F += integrate_edge_hill(L2, L3);
	F += integrate_edge_hill(L3, L0);

	vec2 uv;
	float lod = 0.0;

	if (dot(F, F) < 1e-16) {
		uv = vec2(0.5);
		lod = max_mipmap;
	} else {
		vec3 lx = L[1] - L[0];
		vec3 ly = L[3] - L[0];
		vec3 ln = cross(lx, ly);

		float dist_x_area = dot(L[0], ln);
		float d = dist_x_area / dot(F, ln);
		vec3 isec = d * F;
		vec3 li = isec - L[0]; // light to intersection

		float dot_lxy = dot(lx, ly);
		float inv_dot_lxlx = 1.0 / dot(lx, lx);
		vec3 ly_ = vec3(ly - lx * dot_lxy * inv_dot_lxlx); // can't be computed with half precision
		uv.y = dot(vec3(li), ly_) / dot(ly_, ly_);
		uv.x = dot(vec3(li), lx) * inv_dot_lxlx - dot_lxy * inv_dot_lxlx * uv.y;

		lod = abs(dist_x_area) / pow(dot(ln, ln), 0.75);
		lod = log(2048.0 * lod) / log(3.0);
	}
	return fetch_ltc_lod(vec2(1.0) - uv, texture_rect, lod, max_mipmap, area_light_atlas, texture_sampler);
}

// Form factor function for area light, taken from Urena, Fajardo, et.al. (2013): An Area-Preserving Parametrization for Spherical Rectangles
float quad_solid_angle(vec3 L[4]) {
	// The solid angle of a spherical rectangle is the difference of the sum of its angles
	// and the sum of the angles of a plane rectangle (2*PI)
	vec3 c1 = cross(L[0], L[1]);
	vec3 c2 = cross(L[1], L[2]);
	vec3 c3 = cross(L[2], L[3]);
	vec3 c4 = cross(L[3], L[0]);
	vec3 n0 = normalize(c1);
	vec3 n1 = normalize(c2);
	vec3 n2 = normalize(c3);
	vec3 n3 = normalize(c4);
	float g0 = acos(clamp(dot(-n0, n1), -1.0, 1.0));
	float g1 = acos(clamp(dot(-n1, n2), -1.0, 1.0));
	float g2 = acos(clamp(dot(-n2, n3), -1.0, 1.0));
	float g3 = acos(clamp(dot(-n3, n0), -1.0, 1.0));

	float angle_sum = g0 + g1 + g2 + g3;

	return clamp(angle_sum - M_TAU, 0.0, M_TAU);
}

void clip_quad_to_horizon(inout vec3 L[5], out int vertex_count) {
	// detect clipping config
	int config = 0;
	if (L[0].y > 0.0) {
		config += 1;
	}
	if (L[1].y > 0.0) {
		config += 2;
	}
	if (L[2].y > 0.0) {
		config += 4;
	}
	if (L[3].y > 0.0) {
		config += 8;
	}

	// clip
	vertex_count = 0;

	if (config == 0) {
		// clip all
	} else if (config == 1) { // V1 clip V2 V3 V4
		vertex_count = 3;
		L[1] = -L[1].y * L[0] + L[0].y * L[1];
		L[2] = -L[3].y * L[0] + L[0].y * L[3];
	} else if (config == 2) { // V2 clip V1 V3 V4
		vertex_count = 3;
		L[0] = -L[0].y * L[1] + L[1].y * L[0];
		L[2] = -L[2].y * L[1] + L[1].y * L[2];
	} else if (config == 3) { // V1 V2 clip V3 V4
		vertex_count = 4;
		L[2] = -L[2].y * L[1] + L[1].y * L[2];
		L[3] = -L[3].y * L[0] + L[0].y * L[3];
	} else if (config == 4) { // V3 clip V1 V2 V4
		vertex_count = 3;
		L[0] = -L[3].y * L[2] + L[2].y * L[3];
		L[1] = -L[1].y * L[2] + L[2].y * L[1];
	} else if (config == 5) { // V1 V3 clip V2 V4) impossible
		vertex_count = 0;
	} else if (config == 6) { // V2 V3 clip V1 V4
		vertex_count = 4;
		L[0] = -L[0].y * L[1] + L[1].y * L[0];
		L[3] = -L[3].y * L[2] + L[2].y * L[3];
	} else if (config == 7) { // V1 V2 V3 clip V4
		vertex_count = 5;
		L[4] = -L[3].y * L[0] + L[0].y * L[3];
		L[3] = -L[3].y * L[2] + L[2].y * L[3];
	} else if (config == 8) { // V4 clip V1 V2 V3
		vertex_count = 3;
		L[0] = -L[0].y * L[3] + L[3].y * L[0];
		L[1] = -L[2].y * L[3] + L[3].y * L[2];
		L[2] = L[3];
	} else if (config == 9) { // V1 V4 clip V2 V3
		vertex_count = 4;
		L[1] = -L[1].y * L[0] + L[0].y * L[1];
		L[2] = -L[2].y * L[3] + L[3].y * L[2];
	} else if (config == 10) { // V2 V4 clip V1 V3) impossible
		vertex_count = 0;
	} else if (config == 11) { // V1 V2 V4 clip V3
		vertex_count = 5;
		L[4] = L[3];
		L[3] = -L[2].y * L[3] + L[3].y * L[2];
		L[2] = -L[2].y * L[1] + L[1].y * L[2];
	} else if (config == 12) { // V3 V4 clip V1 V2
		vertex_count = 4;
		L[1] = -L[1].y * L[2] + L[2].y * L[1];
		L[0] = -L[0].y * L[3] + L[3].y * L[0];
	} else if (config == 13) { // V1 V3 V4 clip V2
		vertex_count = 5;
		L[4] = L[3];
		L[3] = L[2];
		L[2] = -L[1].y * L[2] + L[2].y * L[1];
		L[1] = -L[1].y * L[0] + L[0].y * L[1];
	} else if (config == 14) { // V2 V3 V4 clip V1
		vertex_count = 5;
		L[4] = -L[0].y * L[3] + L[3].y * L[0];
		L[0] = -L[0].y * L[1] + L[1].y * L[0];
	} else if (config == 15) { // V1 V2 V3 V4
		vertex_count = 4;
	}

	if (vertex_count == 3) {
		L[3] = L[0];
	}
	if (vertex_count == 4) {
		L[4] = L[0];
	}
}

float ltc_integrate_clipped_quad(vec3 L[5], vec3 L_proj[5], int vertices_above_horizon) {
	float I;
	I = integrate_edge(L_proj[0], L_proj[1], L[0], L[1]);
	I += integrate_edge(L_proj[1], L_proj[2], L[1], L[2]);
	I += integrate_edge(L_proj[2], L_proj[3], L[2], L[3]);
	if (vertices_above_horizon >= 4) {
		I += integrate_edge(L_proj[3], L_proj[4], L[3], L[4]);
	}
	if (vertices_above_horizon == 5) {
		I += integrate_edge(L_proj[4], L_proj[0], L[4], L[0]);
	}
	return abs(I);
}

void ltc_evaluate(vec3 normal, vec3 eye_vec, mat3 M_inv, vec3 points[4], vec4 texture_rect, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler, out float integral, out vec3 tex_color) {
	// default is white
	tex_color = vec3(1.0);
	// construct the orthonormal basis around the normal vector
	vec3 x, z;
	z = -normalize(eye_vec - normal * dot(eye_vec, normal)); // expanding the angle between view and normal vector to 90 degrees, this gives a normal vector
	x = cross(normal, z);

	// rotate area light in (T1, normal, T2) basis
	M_inv = M_inv * transpose(mat3(x, normal, z));

	vec3 L[5];
	L[0] = M_inv * points[0];
	L[1] = M_inv * points[1];
	L[2] = M_inv * points[2];
	L[3] = M_inv * points[3];

	vec3 L_unclipped[4];
	L_unclipped[0] = L[0];
	L_unclipped[1] = L[1];
	L_unclipped[2] = L[2];
	L_unclipped[3] = L[3];

	int n;
	clip_quad_to_horizon(L, n);
	if (n == 0) {
		integral = 0.0;
		return;
	}

	// project onto unit sphere
	vec3 L_proj[5];
	L_proj[0] = normalize(L[0]);
	L_proj[1] = normalize(L[1]);
	L_proj[2] = normalize(L[2]);
	L_proj[3] = normalize(L[3]);
	L_proj[4] = normalize(L[4]);

	if (texture_rect != vec4(0.0)) {
		tex_color = vec3(fetch_ltc_filtered_texture_with_form_factor(texture_rect, L_unclipped, max_mipmap, area_light_atlas, texture_sampler));
	}

	// Prevent abnormal values when the light goes through (or close to) the fragment
	vec3 pnorm = normalize(cross(L_proj[0] - L_proj[1], L_proj[2] - L_proj[1]));
	if (abs(dot(pnorm, L_proj[0])) < 1e-10) {
		// we could just return black, but that would lead to some black pixels in front of the light.
		// Better, we check if the fragment is on the light, and return white if so.
		vec3 r10 = points[0] - points[1];
		vec3 r12 = points[2] - points[1];
		float alpha = -dot(points[1], r10) / dot(r10, r10);
		float beta = -dot(points[1], r12) / dot(r12, r12);
		if (0.0 < alpha && alpha < 1.0 && 0.0 < beta && beta < 1.0) { // fragment is on light {
			integral = 1.0;
			return;
		} else {
			integral = 0.0;
			return;
		}
	}

	float I = ltc_integrate_clipped_quad(L, L_proj, n);
	integral = I / (2.0 * M_PI);
}

void ltc_evaluate_specular(vec3 normal, vec3 eye_vec, float roughness, vec3 points[4], vec4 texture_rect, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler, sampler2D ltc_lut1, sampler2D ltc_lut2, out float ltc_specular, out vec2 fresnel, out vec3 ltc_specular_tex_color) {
	float theta = acos_approx(dot(normal, eye_vec));
	const float LTC_LUT_SIZE = float(64.0);
	vec2 lut_pos = vec2(max(roughness, float(0.02)), theta / float(0.5 * M_PI));
	vec2 lut_uv = vec2(lut_pos * (float(63.0) / LTC_LUT_SIZE) + vec2(float(0.5) / LTC_LUT_SIZE)); // offset by 1 pixel
	vec4 M_brdf_abcd = texture(ltc_lut1, lut_uv);
	vec3 M_brdf_e_mag_fres = texture(ltc_lut2, lut_uv).xyz;
	float scale = 1.0 / (M_brdf_abcd.x * M_brdf_e_mag_fres.x - M_brdf_abcd.y * M_brdf_abcd.w);

	mat3 M_inv = mat3(
			vec3(0, 0, 1.0 / M_brdf_abcd.z),
			vec3(-M_brdf_abcd.w * scale, M_brdf_abcd.x * scale, 0),
			vec3(-M_brdf_e_mag_fres.x * scale, M_brdf_abcd.y * scale, 0));

	ltc_evaluate(normal, eye_vec, M_inv, points, texture_rect, max_mipmap, area_light_atlas, texture_sampler, ltc_specular, ltc_specular_tex_color);
	fresnel = vec2(M_brdf_e_mag_fres.yz);
}

void ltc_evaluate_diff(vec3 normal, vec3 points[4], vec4 texture_rect, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler, out float integral, out vec3 tex_color) {
	// default is white
	tex_color = vec3(1.0);
	// construct the orthonormal basis around the normal vector
	vec3 x, z;
	vec3 eye_vec = abs(normal.z) < 0.7 ? vec3(0.0, 0.0, -1.0) : vec3(1.0, 0.0, 0.0);
	z = -normalize(eye_vec - normal * dot(eye_vec, normal)); // expanding the angle between view and normal vector to 90 degrees, this gives a normal vector
	x = cross(normal, z);

	// rotate area light in (T1, normal, T2) basis
	mat3 M_inv = transpose(mat3(x, normal, z));

	vec3 L[5];
	L[0] = M_inv * points[0];
	L[1] = M_inv * points[1];
	L[2] = M_inv * points[2];
	L[3] = M_inv * points[3];

	vec3 L_unclipped[4];
	L_unclipped[0] = L[0];
	L_unclipped[1] = L[1];
	L_unclipped[2] = L[2];
	L_unclipped[3] = L[3];

	int n;
	clip_quad_to_horizon(L, n);
	if (n == 0) {
		integral = 0.0;
		return;
	}

	// project onto unit sphere
	vec3 L_proj[5];
	L_proj[0] = normalize(L[0]);
	L_proj[1] = normalize(L[1]);
	L_proj[2] = normalize(L[2]);
	L_proj[3] = normalize(L[3]);
	L_proj[4] = normalize(L[4]);

	// Prevent abnormal values when the light goes through (or close to) the fragment
	vec3 pnorm = normalize(cross(L_proj[0] - L_proj[1], L_proj[2] - L_proj[1]));
	if (abs(dot(pnorm, L_proj[0])) < 1e-10) {
		// we could just return black, but that would lead to some black pixels in front of the light.
		// for global illumination that shouldn't cause any visual artifacts
		integral = 0.0;
		return;
	}

	if (texture_rect != vec4(0.0)) {
		tex_color = fetch_ltc_filtered_texture_with_form_factor(texture_rect, L_unclipped, max_mipmap, area_light_atlas, texture_sampler);
	}

	float I = ltc_integrate_clipped_quad(L, L_proj, n);
	integral = I; // no division by (2.0 * M_PI) for GI calculations
}

#ifndef AREA_LIGHT_SHAPE_RECTANGLE
#define AREA_LIGHT_SHAPE_RECTANGLE 0u
#define AREA_LIGHT_SHAPE_DISK 1u
#define AREA_LIGHT_SHAPE_SPHERE 2u
#define AREA_LIGHT_SHAPE_TUBE 3u
#endif

// Solve real symmetric 3x3 characteristic cubic c.w*x^3 + c.z*x^2 + c.y*x + c.x = 0.
// Returns roots sorted in descending order: (l1 >= l2 >= l3).
vec3 ltc_solve_cubic(vec4 c) {
	c.xyz /= c.w;
	c.z /= 3.0;
	float a = c.y - 3.0 * c.z * c.z;
	float b = c.x - c.y * c.z + 2.0 * c.z * c.z * c.z;
	float p = a / 3.0;
	float q = b * 0.5;
	float r = sqrt(max(-p, 0.0));
	if (r < 1e-7) {
		float t = -c.z;
		return vec3(t);
	}
	float r3 = max(r * r * r, 1e-12);
	float phi = acos(clamp(-q / r3, -1.0, 1.0)) / 3.0;
	float t0 = 2.0 * r * cos(phi) - c.z;
	float t1 = 2.0 * r * cos(phi - 2.0 * M_PI / 3.0) - c.z;
	float t2 = 2.0 * r * cos(phi + 2.0 * M_PI / 3.0) - c.z;

	// Sort descending: l1 >= l2 >= l3.
	float hi = max(t0, max(t1, t2));
	float lo = min(t0, min(t1, t2));
	float mid = (t0 + t1 + t2) - hi - lo;
	return vec3(hi, mid, lo);
}

// Exact analytical horizon-clipped cosine irradiance / PI for a spherical cap of solid angle sin_sigma^2
// whose cone axis has cosine h = dot(avg_dir, N) relative to the shading normal.
float ltc_horizon_clip_sphere(float h, float sin_sigma_sqr) {
	sin_sigma_sqr = clamp(sin_sigma_sqr, 0.0, 1.0);
	if (sin_sigma_sqr <= 1e-8) {
		return 0.0;
	}
	float sin_sigma = sqrt(sin_sigma_sqr);
	if (h >= sin_sigma) {
		return sin_sigma_sqr * h;
	}
	if (h <= -sin_sigma) {
		return 0.0;
	}
	float a = sqrt(max(0.0, 1.0 - sin_sigma_sqr));
	float b = sqrt(max(1e-8, 1.0 - h * h));
	float y = clamp(-h * a / (sin_sigma * b), -1.0, 1.0);
	float z = clamp(a / b, -1.0, 1.0);
	return max(0.0, (sin_sigma_sqr * h * acos(y) + acos(z) - a * sqrt(max(0.0, sin_sigma_sqr - h * h))) / M_PI);
}

// Analytic Heitz & Hill LTC evaluation for an elliptical/circular disk centered at `center_rel`
// with half-axis vectors `axis_x` and `axis_y` (relative to the shading point).
// Note: Godot's LTC tangent frame uses Y as the shading normal axis: mat3(x, normal, z).
void ltc_evaluate_disk(vec3 normal, vec3 eye_vec, mat3 M_inv, vec3 center_rel, vec3 axis_x, vec3 axis_y, vec4 texture_rect, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler, out float integral, out vec3 tex_color) {
	tex_color = vec3(1.0);
	vec3 x, z;
	z = -normalize(eye_vec - normal * dot(eye_vec, normal));
	x = cross(normal, z);

	M_inv = M_inv * transpose(mat3(x, normal, z));

	vec3 C = M_inv * center_rel;
	vec3 V1 = M_inv * axis_x;
	vec3 V2 = M_inv * axis_y;

	if (texture_rect != vec4(0.0)) {
		vec3 L_unclipped[4];
		L_unclipped[0] = C - V1 - V2;
		L_unclipped[1] = C + V1 - V2;
		L_unclipped[2] = C + V1 + V2;
		L_unclipped[3] = C - V1 + V2;
		tex_color = vec3(fetch_ltc_filtered_texture_with_form_factor(texture_rect, L_unclipped, max_mipmap, area_light_atlas, texture_sampler));
	}

	// Diagonalize the ellipse axes (V1, V2) into orthogonal unit vectors + inverse squared semi-axis lengths (a, b).
	float d11 = dot(V1, V1);
	float d22 = dot(V2, V2);
	float d12 = dot(V1, V2);
	if (d11 < 1e-12 || d22 < 1e-12) {
		integral = 0.0;
		return;
	}

	float a, b;
	if (abs(d12) / sqrt(max(d11 * d22, 1e-16)) > 1e-4) {
		float tr = d11 + d22;
		float det = sqrt(max(0.0, d11 * d22 - d12 * d12));
		float u = 0.5 * sqrt(max(0.0, tr - 2.0 * det));
		float v = 0.5 * sqrt(max(0.0, tr + 2.0 * det));
		float e_max = (u + v) * (u + v);
		float e_min = (u - v) * (u - v);

		vec3 V1_, V2_;
		if (d11 > d22) {
			V1_ = d12 * V1 + (e_max - d11) * V2;
			V2_ = d12 * V1 + (e_min - d11) * V2;
		} else {
			V1_ = d12 * V2 + (e_max - d22) * V1;
			V2_ = d12 * V2 + (e_min - d22) * V1;
		}
		if (e_min < 1e-12 || e_max < 1e-12) {
			integral = 0.0;
			return;
		}
		a = 1.0 / e_max;
		b = 1.0 / e_min;
		V1 = normalize(V1_);
		V2 = normalize(V2_);
	} else {
		a = 1.0 / d11;
		b = 1.0 / d22;
		V1 *= sqrt(a);
		V2 *= sqrt(b);
	}

	vec3 V3 = cross(V1, V2);
	if (dot(C, V3) < 0.0) {
		V3 = -V3;
	}

	float L = dot(V3, C);
	if (abs(L) < 1e-6) {
		// Fragment lies on the disk plane: check whether inside the ellipse.
		float u_rel = dot(center_rel, axis_x) / max(dot(axis_x, axis_x), 1e-8);
		float v_rel = dot(center_rel, axis_y) / max(dot(axis_y, axis_y), 1e-8);
		integral = (u_rel * u_rel + v_rel * v_rel <= 1.0) ? 1.0 : 0.0;
		return;
	}

	float x0 = dot(V1, C) / L;
	float y0 = dot(V2, C) / L;
	a *= L * L;
	b *= L * L;

	float c0 = a * b;
	float c1 = a * b * (1.0 + x0 * x0 + y0 * y0) - a - b;
	float c2 = 1.0 - a * (1.0 + x0 * x0) - b * (1.0 + y0 * y0);
	vec3 roots = ltc_solve_cubic(vec4(c0, c1, c2, 1.0));
	float l1 = roots.x;
	float l2 = roots.y;
	float l3 = roots.z;

	// Cone axis eigenvector for negative eigenvalue l3 (a - l3 > 0 and b - l3 > 0 strictly).
	vec3 n_local = normalize(vec3(x0 * a / (a - l3), y0 * b / (b - l3), 1.0));
	vec3 avg_dir = normalize(n_local.x * V1 + n_local.y * V2 + n_local.z * V3);
	if (dot(avg_dir, C) < 0.0) {
		avg_dir = -avg_dir;
	}

	float sin_sigma_sqr = (-l3) / sqrt(max((l1 - l3) * (l2 - l3), 1e-16));
	// Horizon plane is y = 0 in Godot's (x, normal, z) LTC frame.
	integral = ltc_horizon_clip_sphere(avg_dir.y, sin_sigma_sqr);
}

// Compute the exact visible silhouette disk of a sphere (center_rel, radius) as seen from the origin.
// Returns false if the shading point is inside the sphere.
bool ltc_sphere_apparent_disk(vec3 center_rel, float radius, out vec3 disk_center, out vec3 disk_ax, out vec3 disk_ay) {
	float d2 = dot(center_rel, center_rel);
	float r2 = radius * radius;
	if (d2 <= r2 * 1.0002) {
		disk_center = vec3(0.0);
		disk_ax = vec3(0.0);
		disk_ay = vec3(0.0);
		return false;
	}
	float d = sqrt(d2);
	vec3 dir = center_rel / d;
	float app_r = radius * sqrt(max(1.0 - r2 / d2, 1e-5));
	disk_center = center_rel - dir * (r2 / d);
	vec3 up = abs(dir.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	vec3 t1 = normalize(cross(up, dir));
	vec3 t2 = cross(dir, t1);
	disk_ax = t1 * app_r;
	disk_ay = t2 * app_r;
	return true;
}

// Unified LTC shape evaluator supporting Rectangle, Disk, Sphere, and Tube (Capsule).
void ltc_evaluate_shape(uint area_shape, vec3 normal, vec3 eye_vec, mat3 M_inv, vec3 center_rel, vec3 h_area_width, vec3 h_area_height, vec4 texture_rect, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler, out float integral, out vec3 tex_color) {
	tex_color = vec3(1.0);
	integral = 0.0;

	if (area_shape == AREA_LIGHT_SHAPE_DISK) {
		ltc_evaluate_disk(normal, eye_vec, M_inv, center_rel, h_area_width, h_area_height, texture_rect, max_mipmap, area_light_atlas, texture_sampler, integral, tex_color);
		return;
	}

	if (area_shape == AREA_LIGHT_SHAPE_SPHERE) {
		float radius = max(length(h_area_width), length(h_area_height));
		vec3 disk_c, disk_ax, disk_ay;
		if (!ltc_sphere_apparent_disk(center_rel, radius, disk_c, disk_ax, disk_ay)) {
			integral = 1.0;
			return;
		}
		ltc_evaluate_disk(normal, eye_vec, M_inv, disk_c, disk_ax, disk_ay, vec4(0.0), max_mipmap, area_light_atlas, texture_sampler, integral, tex_color);
		return;
	}

	if (area_shape == AREA_LIGHT_SHAPE_TUBE) {
		float radius = length(h_area_height);
		vec3 p0 = center_rel - h_area_width;
		vec3 p1 = center_rel + h_area_width;
		vec3 seg = p1 - p0;
		float seg_len = length(seg);

		if (seg_len < 1e-5) {
			vec3 disk_c, disk_ax, disk_ay;
			if (!ltc_sphere_apparent_disk(center_rel, radius, disk_c, disk_ax, disk_ay)) {
				integral = 1.0;
				return;
			}
			ltc_evaluate_disk(normal, eye_vec, M_inv, disk_c, disk_ax, disk_ay, vec4(0.0), max_mipmap, area_light_atlas, texture_sampler, integral, tex_color);
			return;
		}

		vec3 axis_t = seg / seg_len;
		float t_cl = clamp(-dot(p0, axis_t), 0.0, seg_len);
		vec3 p_cl = p0 + axis_t * t_cl;
		if (dot(p_cl, p_cl) <= radius * radius * 1.0002) {
			integral = 1.0;
			return;
		}

		// 1. Cylinder body silhouette billboard quad.
		float body_integral = 0.0;
		vec3 body_tex = vec3(1.0);
		vec3 side_cross = cross(p_cl, axis_t);
		float d_perp = length(side_cross);
		if (d_perp > 1e-5) {
			vec3 side_dir = side_cross / d_perp;
			float app_r = radius;
			vec3 radial_shift = vec3(0.0);
			if (d_perp > radius * 1.001) {
				float r2_over_d2 = (radius * radius) / (d_perp * d_perp);
				app_r = radius * sqrt(max(1.0 - r2_over_d2, 1e-5));
				vec3 perp_vec = p_cl - axis_t * dot(p_cl, axis_t);
				radial_shift = normalize(perp_vec) * ((radius * radius) / d_perp);
			}
			vec3 q_pts[4];
			q_pts[0] = p0 - radial_shift - side_dir * app_r;
			q_pts[1] = p1 - radial_shift - side_dir * app_r;
			q_pts[2] = p1 - radial_shift + side_dir * app_r;
			q_pts[3] = p0 - radial_shift + side_dir * app_r;
			ltc_evaluate(normal, eye_vec, M_inv, q_pts, texture_rect, max_mipmap, area_light_atlas, texture_sampler, body_integral, body_tex);
		}

		// 2. Smoothly weighted hemispherical endcap spheres (side-on: 0.5+0.5, end-on: 1.0+0.0).
		vec3 p_near = (dot(p0, p0) <= dot(p1, p1)) ? p0 : p1;
		vec3 p_far = (dot(p0, p0) <= dot(p1, p1)) ? p1 : p0;
		float u = abs(dot(normalize(p_cl), axis_t));
		float w_near = 0.5 + 0.5 * u;
		float w_far = 0.5 - 0.5 * u;

		float cap_integral = 0.0;
		vec3 dummy_tex = vec3(1.0);
		vec3 dc, dax, day;
		if (ltc_sphere_apparent_disk(p_near, radius, dc, dax, day)) {
			float i_near = 0.0;
			ltc_evaluate_disk(normal, eye_vec, M_inv, dc, dax, day, vec4(0.0), max_mipmap, area_light_atlas, texture_sampler, i_near, dummy_tex);
			cap_integral += w_near * i_near;
		} else {
			cap_integral += w_near;
		}
		if (w_far > 0.01) {
			if (ltc_sphere_apparent_disk(p_far, radius, dc, dax, day)) {
				float i_far = 0.0;
				ltc_evaluate_disk(normal, eye_vec, M_inv, dc, dax, day, vec4(0.0), max_mipmap, area_light_atlas, texture_sampler, i_far, dummy_tex);
				cap_integral += w_far * i_far;
			} else {
				cap_integral += w_far;
			}
		}

		integral = clamp(body_integral + cap_integral, 0.0, 1.0);
		if (texture_rect != vec4(0.0) && body_integral + cap_integral > 1e-6) {
			tex_color = mix(vec3(1.0), body_tex, body_integral / (body_integral + cap_integral));
		}
		return;
	}

	// Default: Rectangle.
	vec3 points[4];
	points[0] = center_rel - h_area_width - h_area_height;
	points[1] = center_rel + h_area_width - h_area_height;
	points[2] = center_rel + h_area_width + h_area_height;
	points[3] = center_rel - h_area_width + h_area_height;
	ltc_evaluate(normal, eye_vec, M_inv, points, texture_rect, max_mipmap, area_light_atlas, texture_sampler, integral, tex_color);
}

void ltc_evaluate_shape_specular(uint area_shape, vec3 normal, vec3 eye_vec, float roughness, vec3 center_rel, vec3 h_area_width, vec3 h_area_height, vec4 texture_rect, float max_mipmap, texture2D area_light_atlas, sampler texture_sampler, sampler2D ltc_lut1, sampler2D ltc_lut2, out float ltc_specular, out vec2 fresnel, out vec3 ltc_specular_tex_color) {
	float theta = acos_approx(dot(normal, eye_vec));
	const float LTC_LUT_SIZE = float(64.0);
	vec2 lut_pos = vec2(max(roughness, float(0.02)), theta / float(0.5 * M_PI));
	vec2 lut_uv = vec2(lut_pos * (float(63.0) / LTC_LUT_SIZE) + vec2(float(0.5) / LTC_LUT_SIZE));
	vec4 M_brdf_abcd = texture(ltc_lut1, lut_uv);
	vec3 M_brdf_e_mag_fres = texture(ltc_lut2, lut_uv).xyz;
	float scale = 1.0 / (M_brdf_abcd.x * M_brdf_e_mag_fres.x - M_brdf_abcd.y * M_brdf_abcd.w);

	mat3 M_inv = mat3(
			vec3(0, 0, 1.0 / M_brdf_abcd.z),
			vec3(-M_brdf_abcd.w * scale, M_brdf_abcd.x * scale, 0),
			vec3(-M_brdf_e_mag_fres.x * scale, M_brdf_abcd.y * scale, 0));

	ltc_evaluate_shape(area_shape, normal, eye_vec, M_inv, center_rel, h_area_width, h_area_height, texture_rect, max_mipmap, area_light_atlas, texture_sampler, ltc_specular, ltc_specular_tex_color);
	fresnel = vec2(M_brdf_e_mag_fres.yz);
}
