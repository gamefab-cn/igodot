/**************************************************************************/
/*  ui_design_tokens.cpp                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "ui_design_tokens.h"

#include "core/object/class_db.h"
#include "core/os/os.h"
#include "servers/display/display_server.h"

static float _srgb_channel_to_linear(float p_c) {
	return (p_c <= 0.04045f) ? (p_c / 12.92f) : Math::pow((p_c + 0.055f) / 1.055f, 2.4f);
}

static float _relative_luminance(const Color &p_color) {
	return 0.2126f * _srgb_channel_to_linear(CLAMP(p_color.r, 0.0f, 1.0f)) +
			0.7152f * _srgb_channel_to_linear(CLAMP(p_color.g, 0.0f, 1.0f)) +
			0.0722f * _srgb_channel_to_linear(CLAMP(p_color.b, 0.0f, 1.0f));
}

float UIDesignTokens::compute_contrast_ratio(const Color &p_fg, const Color &p_bg) {
	const float l1 = _relative_luminance(p_fg);
	const float l2 = _relative_luminance(p_bg);
	const float lighter = MAX(l1, l2);
	const float darker = MIN(l1, l2);
	return (lighter + 0.05f) / (darker + 0.05f);
}

Color UIDesignTokens::pick_contrasting_text(const Color &p_bg, const Color &p_light, const Color &p_dark) {
	const float light_contrast = compute_contrast_ratio(p_light, p_bg);
	const float dark_contrast = compute_contrast_ratio(p_dark, p_bg);
	return (light_contrast >= dark_contrast) ? p_light : p_dark;
}

UIDesignTokens::StylePreset UIDesignTokens::get_effective_style_preset() const {
	if (style_preset != STYLE_AUTO) {
		return style_preset;
	}
	if (OS::get_singleton() && OS::get_singleton()->get_name() == "macOS") {
		return STYLE_MACOS;
	}
	return STYLE_FLUENT;
}

bool UIDesignTokens::is_dark_effective() const {
	if (color_mode == COLOR_MODE_DARK) {
		return true;
	}
	if (color_mode == COLOR_MODE_LIGHT) {
		return false;
	}
	if (DisplayServer::get_singleton() && DisplayServer::get_singleton()->is_dark_mode_supported()) {
		return DisplayServer::get_singleton()->is_dark_mode();
	}
	return true;
}

Color UIDesignTokens::get_effective_seed_color() const {
	if (follow_system_accent && DisplayServer::get_singleton()) {
		Color sys_accent = DisplayServer::get_singleton()->get_accent_color();
		if (sys_accent.a > 0.01f) {
			sys_accent.a = 1.0f;
			return sys_accent;
		}
	}
	return seed_color;
}

void UIDesignTokens::_ensure_built() const {
	if (dirty) {
		const_cast<UIDesignTokens *>(this)->_rebuild_tokens();
	}
}

void UIDesignTokens::_rebuild_tokens() {
	const StylePreset preset = get_effective_style_preset();
	const bool dark = is_dark_effective();
	const Color seed = get_effective_seed_color();

	const float hue = seed.get_ok_hsl_h();
	const float sat = CLAMP(seed.get_ok_hsl_s(), 0.25f, 0.92f);

	// Primary role derivation via perceptually uniform OKHSL.
	Color primary;
	Color primary_hover;
	Color primary_pressed;
	Color primary_container;

	if (dark) {
		if (preset == STYLE_MATERIAL3) {
			primary = Color::from_ok_hsl(hue, sat * 0.85f, 0.78f);
			primary_hover = Color::from_ok_hsl(hue, sat * 0.88f, 0.84f);
			primary_pressed = Color::from_ok_hsl(hue, sat * 0.82f, 0.70f);
			primary_container = Color::from_ok_hsl(hue, sat * 0.60f, 0.30f);
		} else {
			// Fluent & macOS keep saturated mid-bright accents in dark mode.
			primary = Color::from_ok_hsl(hue, sat, 0.62f);
			primary_hover = Color::from_ok_hsl(hue, sat, 0.68f);
			primary_pressed = Color::from_ok_hsl(hue, sat, 0.54f);
			primary_container = Color::from_ok_hsl(hue, sat * 0.50f, 0.26f);
		}
	} else {
		if (preset == STYLE_MATERIAL3) {
			primary = Color::from_ok_hsl(hue, sat * 0.90f, 0.45f);
			primary_hover = Color::from_ok_hsl(hue, sat * 0.92f, 0.40f);
			primary_pressed = Color::from_ok_hsl(hue, sat * 0.92f, 0.34f);
			primary_container = Color::from_ok_hsl(hue, sat * 0.75f, 0.90f);
		} else {
			primary = Color::from_ok_hsl(hue, sat, 0.48f);
			primary_hover = Color::from_ok_hsl(hue, sat, 0.43f);
			primary_pressed = Color::from_ok_hsl(hue, sat, 0.37f);
			primary_container = Color::from_ok_hsl(hue, sat * 0.65f, 0.92f);
		}
	}

	resolved_colors[COLOR_PRIMARY] = primary;
	resolved_colors[COLOR_ON_PRIMARY] = pick_contrasting_text(primary);
	resolved_colors[COLOR_PRIMARY_HOVER] = primary_hover;
	resolved_colors[COLOR_PRIMARY_PRESSED] = primary_pressed;
	resolved_colors[COLOR_PRIMARY_CONTAINER] = primary_container;
	resolved_colors[COLOR_ON_PRIMARY_CONTAINER] = pick_contrasting_text(primary_container);

	// Surface & neutral tint derivation.
	// Material 3 tints neutrals slightly with seed hue; macOS uses crisp cool neutral; Fluent uses pure/warm neutral.
	float neutral_h = hue;
	float neutral_s = 0.0f;
	if (preset == STYLE_MATERIAL3) {
		neutral_s = 0.08f;
	} else if (preset == STYLE_MACOS) {
		neutral_h = 0.60f;
		neutral_s = 0.03f;
	} else {
		neutral_s = 0.015f;
	}

	if (dark) {
		resolved_colors[COLOR_SURFACE_CANVAS] = Color::from_ok_hsl(neutral_h, neutral_s, preset == STYLE_MACOS ? 0.13f : 0.12f);
		resolved_colors[COLOR_SURFACE_BASE] = Color::from_ok_hsl(neutral_h, neutral_s, preset == STYLE_MACOS ? 0.17f : 0.16f);
		resolved_colors[COLOR_SURFACE_ELEVATED] = Color::from_ok_hsl(neutral_h, neutral_s * 1.1f, preset == STYLE_MATERIAL3 ? 0.22f : 0.20f);
		resolved_colors[COLOR_SURFACE_OVERLAY] = Color::from_ok_hsl(neutral_h, neutral_s * 1.1f, 0.24f);
		resolved_colors[COLOR_SURFACE_INPUT] = Color::from_ok_hsl(neutral_h, neutral_s, 0.14f);
		resolved_colors[COLOR_SURFACE_HOVER] = Color::from_ok_hsl(neutral_h, neutral_s * 1.2f, 0.25f);
		resolved_colors[COLOR_SURFACE_PRESSED] = Color::from_ok_hsl(neutral_h, neutral_s, 0.18f);
		resolved_colors[COLOR_SURFACE_DISABLED] = Color::from_ok_hsl(neutral_h, neutral_s * 0.5f, 0.16f, 0.55f);

		resolved_colors[COLOR_TEXT_PRIMARY] = Color(0.95f, 0.95f, 0.97f, 1.0f);
		resolved_colors[COLOR_TEXT_SECONDARY] = Color(0.70f, 0.71f, 0.75f, 1.0f);
		resolved_colors[COLOR_TEXT_DISABLED] = Color(0.50f, 0.51f, 0.54f, 0.70f);

		resolved_colors[COLOR_BORDER_SUBTLE] = Color(1.0f, 1.0f, 1.0f, preset == STYLE_MATERIAL3 ? 0.08f : 0.07f);
		resolved_colors[COLOR_BORDER_DEFAULT] = Color(1.0f, 1.0f, 1.0f, preset == STYLE_FLUENT ? 0.14f : 0.12f);
		resolved_colors[COLOR_BORDER_STRONG] = Color(1.0f, 1.0f, 1.0f, 0.24f);
		resolved_colors[COLOR_SHADOW] = Color(0.0f, 0.0f, 0.0f, preset == STYLE_MACOS ? 0.45f : 0.35f);
	} else {
		resolved_colors[COLOR_SURFACE_CANVAS] = Color::from_ok_hsl(neutral_h, neutral_s, preset == STYLE_FLUENT ? 0.955f : 0.965f);
		resolved_colors[COLOR_SURFACE_BASE] = Color::from_ok_hsl(neutral_h, neutral_s * 0.5f, 0.99f);
		resolved_colors[COLOR_SURFACE_ELEVATED] = Color::from_ok_hsl(neutral_h, neutral_s * 0.4f, 1.0f);
		resolved_colors[COLOR_SURFACE_OVERLAY] = Color::from_ok_hsl(neutral_h, neutral_s * 0.4f, 1.0f);
		resolved_colors[COLOR_SURFACE_INPUT] = Color(1.0f, 1.0f, 1.0f, 1.0f);
		resolved_colors[COLOR_SURFACE_HOVER] = Color::from_ok_hsl(neutral_h, neutral_s * 1.1f, 0.93f);
		resolved_colors[COLOR_SURFACE_PRESSED] = Color::from_ok_hsl(neutral_h, neutral_s * 1.1f, 0.89f);
		resolved_colors[COLOR_SURFACE_DISABLED] = Color::from_ok_hsl(neutral_h, neutral_s * 0.5f, 0.94f, 0.70f);

		resolved_colors[COLOR_TEXT_PRIMARY] = Color(0.10f, 0.10f, 0.12f, 1.0f);
		resolved_colors[COLOR_TEXT_SECONDARY] = Color(0.36f, 0.37f, 0.41f, 1.0f);
		resolved_colors[COLOR_TEXT_DISABLED] = Color(0.55f, 0.56f, 0.60f, 0.75f);

		resolved_colors[COLOR_BORDER_SUBTLE] = Color(0.0f, 0.0f, 0.0f, 0.06f);
		resolved_colors[COLOR_BORDER_DEFAULT] = Color(0.0f, 0.0f, 0.0f, preset == STYLE_FLUENT ? 0.13f : 0.11f);
		resolved_colors[COLOR_BORDER_STRONG] = Color(0.0f, 0.0f, 0.0f, 0.24f);
		resolved_colors[COLOR_SHADOW] = Color(0.0f, 0.0f, 0.0f, preset == STYLE_MACOS ? 0.16f : 0.12f);
	}

	resolved_colors[COLOR_FOCUS_RING] = Color(primary.r, primary.g, primary.b, dark ? 0.85f : 0.75f);

	// Semantic status roles.
	const float status_l = dark ? 0.64f : 0.46f;
	const float status_container_l = dark ? 0.25f : 0.92f;

	const Color success = Color::from_ok_hsl(0.40f, 0.65f, status_l);
	const Color warning = Color::from_ok_hsl(0.15f, 0.82f, dark ? 0.70f : 0.52f);
	const Color danger = Color::from_ok_hsl(0.04f, 0.75f, status_l);
	const Color info = Color::from_ok_hsl(0.62f, 0.72f, status_l);

	resolved_colors[COLOR_SUCCESS] = success;
	resolved_colors[COLOR_ON_SUCCESS] = pick_contrasting_text(success);
	resolved_colors[COLOR_SUCCESS_CONTAINER] = Color::from_ok_hsl(0.40f, 0.45f, status_container_l);

	resolved_colors[COLOR_WARNING] = warning;
	resolved_colors[COLOR_ON_WARNING] = pick_contrasting_text(warning);
	resolved_colors[COLOR_WARNING_CONTAINER] = Color::from_ok_hsl(0.15f, 0.55f, status_container_l);

	resolved_colors[COLOR_DANGER] = danger;
	resolved_colors[COLOR_ON_DANGER] = pick_contrasting_text(danger);
	resolved_colors[COLOR_DANGER_CONTAINER] = Color::from_ok_hsl(0.04f, 0.50f, status_container_l);

	resolved_colors[COLOR_INFO] = info;
	resolved_colors[COLOR_ON_INFO] = pick_contrasting_text(info);
	resolved_colors[COLOR_INFO_CONTAINER] = Color::from_ok_hsl(0.62f, 0.45f, status_container_l);

	dirty = false;
}

void UIDesignTokens::set_style_preset(StylePreset p_preset) {
	if (style_preset == p_preset) {
		return;
	}
	style_preset = p_preset;
	dirty = true;
	emit_changed();
}

UIDesignTokens::StylePreset UIDesignTokens::get_style_preset() const {
	return style_preset;
}

void UIDesignTokens::set_color_mode(ColorMode p_mode) {
	if (color_mode == p_mode) {
		return;
	}
	color_mode = p_mode;
	dirty = true;
	emit_changed();
}

UIDesignTokens::ColorMode UIDesignTokens::get_color_mode() const {
	return color_mode;
}

void UIDesignTokens::set_density(Density p_density) {
	if (density == p_density) {
		return;
	}
	density = p_density;
	dirty = true;
	emit_changed();
}

UIDesignTokens::Density UIDesignTokens::get_density() const {
	return density;
}

void UIDesignTokens::set_seed_color(const Color &p_color) {
	if (seed_color == p_color) {
		return;
	}
	seed_color = p_color;
	dirty = true;
	emit_changed();
}

Color UIDesignTokens::get_seed_color() const {
	return seed_color;
}

void UIDesignTokens::set_follow_system_accent(bool p_follow) {
	if (follow_system_accent == p_follow) {
		return;
	}
	follow_system_accent = p_follow;
	dirty = true;
	emit_changed();
}

bool UIDesignTokens::is_following_system_accent() const {
	return follow_system_accent;
}

void UIDesignTokens::set_base_font_size(int p_size) {
	const int clamped = CLAMP(p_size, 8, 48);
	if (base_font_size == clamped) {
		return;
	}
	base_font_size = clamped;
	dirty = true;
	emit_changed();
}

int UIDesignTokens::get_base_font_size() const {
	return base_font_size;
}

void UIDesignTokens::set_corner_radius_scale(float p_scale) {
	const float clamped = CLAMP(p_scale, 0.0f, 3.0f);
	if (Math::is_equal_approx(corner_radius_scale, clamped)) {
		return;
	}
	corner_radius_scale = clamped;
	dirty = true;
	emit_changed();
}

float UIDesignTokens::get_corner_radius_scale() const {
	return corner_radius_scale;
}

void UIDesignTokens::set_scale_factor(float p_scale) {
	const float clamped = CLAMP(p_scale, 0.5f, 4.0f);
	if (Math::is_equal_approx(scale_factor, clamped)) {
		return;
	}
	scale_factor = clamped;
	dirty = true;
	emit_changed();
}

float UIDesignTokens::get_scale_factor() const {
	return scale_factor;
}

Color UIDesignTokens::get_color(ColorRole p_role) const {
	ERR_FAIL_INDEX_V(p_role, COLOR_ROLE_MAX, Color());
	_ensure_built();
	return resolved_colors[p_role];
}

int UIDesignTokens::get_spacing(SpacingStep p_step) const {
	float density_mul = 1.0f;
	if (density == DENSITY_COMPACT) {
		density_mul = 0.75f;
	} else if (density == DENSITY_COMFORTABLE) {
		density_mul = 1.25f;
	}

	int base = 8;
	switch (p_step) {
		case SPACING_XS:
			base = 4;
			break;
		case SPACING_SM:
			base = 8;
			break;
		case SPACING_MD:
			base = 12;
			break;
		case SPACING_LG:
			base = 16;
			break;
		case SPACING_XL:
			base = 24;
			break;
	}
	return MAX(1, (int)Math::round(base * density_mul * scale_factor));
}

int UIDesignTokens::get_radius(RadiusStep p_step) const {
	const StylePreset preset = get_effective_style_preset();
	int base = 6;
	switch (preset) {
		case STYLE_FLUENT:
			switch (p_step) {
				case RADIUS_SM:
					base = 4;
					break;
				case RADIUS_MD:
					base = 6;
					break;
				case RADIUS_LG:
					base = 8;
					break;
				case RADIUS_PILL:
					base = 999;
					break;
			}
			break;
		case STYLE_MACOS:
			switch (p_step) {
				case RADIUS_SM:
					base = 5;
					break;
				case RADIUS_MD:
					base = 7;
					break;
				case RADIUS_LG:
					base = 10;
					break;
				case RADIUS_PILL:
					base = 999;
					break;
			}
			break;
		case STYLE_MATERIAL3:
		default:
			switch (p_step) {
				case RADIUS_SM:
					base = 8;
					break;
				case RADIUS_MD:
					base = 12;
					break;
				case RADIUS_LG:
					base = 16;
					break;
				case RADIUS_PILL:
					base = 999;
					break;
			}
			break;
	}
	if (p_step == RADIUS_PILL) {
		return (corner_radius_scale <= 0.001f) ? 0 : base;
	}
	return (int)Math::round(base * corner_radius_scale * scale_factor);
}

int UIDesignTokens::get_font_size(FontSizeStep p_step) const {
	float ratio = 1.0f;
	switch (p_step) {
		case FONT_SIZE_CAPTION:
			ratio = 0.85f;
			break;
		case FONT_SIZE_BODY:
			ratio = 1.0f;
			break;
		case FONT_SIZE_SUBTITLE:
			ratio = 1.15f;
			break;
		case FONT_SIZE_TITLE:
			ratio = 1.45f;
			break;
		case FONT_SIZE_DISPLAY:
			ratio = 2.0f;
			break;
	}
	return MAX(8, (int)Math::round(base_font_size * ratio * scale_factor));
}

int UIDesignTokens::get_control_height() const {
	int base = 32;
	if (density == DENSITY_COMPACT) {
		base = 26;
	} else if (density == DENSITY_COMFORTABLE) {
		base = 38;
	}
	return MAX(16, (int)Math::round(base * scale_factor));
}

int UIDesignTokens::get_border_width() const {
	return MAX(1, (int)Math::round(1.0f * scale_factor));
}

void UIDesignTokens::refresh() {
	dirty = true;
	_rebuild_tokens();
	emit_changed();
}

void UIDesignTokens::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_style_preset", "preset"), &UIDesignTokens::set_style_preset);
	ClassDB::bind_method(D_METHOD("get_style_preset"), &UIDesignTokens::get_style_preset);
	ClassDB::bind_method(D_METHOD("get_effective_style_preset"), &UIDesignTokens::get_effective_style_preset);

	ClassDB::bind_method(D_METHOD("set_color_mode", "mode"), &UIDesignTokens::set_color_mode);
	ClassDB::bind_method(D_METHOD("get_color_mode"), &UIDesignTokens::get_color_mode);
	ClassDB::bind_method(D_METHOD("is_dark_effective"), &UIDesignTokens::is_dark_effective);

	ClassDB::bind_method(D_METHOD("set_density", "density"), &UIDesignTokens::set_density);
	ClassDB::bind_method(D_METHOD("get_density"), &UIDesignTokens::get_density);

	ClassDB::bind_method(D_METHOD("set_seed_color", "color"), &UIDesignTokens::set_seed_color);
	ClassDB::bind_method(D_METHOD("get_seed_color"), &UIDesignTokens::get_seed_color);
	ClassDB::bind_method(D_METHOD("get_effective_seed_color"), &UIDesignTokens::get_effective_seed_color);

	ClassDB::bind_method(D_METHOD("set_follow_system_accent", "follow"), &UIDesignTokens::set_follow_system_accent);
	ClassDB::bind_method(D_METHOD("is_following_system_accent"), &UIDesignTokens::is_following_system_accent);

	ClassDB::bind_method(D_METHOD("set_base_font_size", "size"), &UIDesignTokens::set_base_font_size);
	ClassDB::bind_method(D_METHOD("get_base_font_size"), &UIDesignTokens::get_base_font_size);

	ClassDB::bind_method(D_METHOD("set_corner_radius_scale", "scale"), &UIDesignTokens::set_corner_radius_scale);
	ClassDB::bind_method(D_METHOD("get_corner_radius_scale"), &UIDesignTokens::get_corner_radius_scale);

	ClassDB::bind_method(D_METHOD("set_scale_factor", "scale"), &UIDesignTokens::set_scale_factor);
	ClassDB::bind_method(D_METHOD("get_scale_factor"), &UIDesignTokens::get_scale_factor);

	ClassDB::bind_method(D_METHOD("get_color", "role"), &UIDesignTokens::get_color);
	ClassDB::bind_method(D_METHOD("get_spacing", "step"), &UIDesignTokens::get_spacing);
	ClassDB::bind_method(D_METHOD("get_radius", "step"), &UIDesignTokens::get_radius);
	ClassDB::bind_method(D_METHOD("get_font_size", "step"), &UIDesignTokens::get_font_size);
	ClassDB::bind_method(D_METHOD("get_control_height"), &UIDesignTokens::get_control_height);
	ClassDB::bind_method(D_METHOD("get_border_width"), &UIDesignTokens::get_border_width);
	ClassDB::bind_method(D_METHOD("refresh"), &UIDesignTokens::refresh);

	ClassDB::bind_static_method("UIDesignTokens", D_METHOD("compute_contrast_ratio", "fg", "bg"), &UIDesignTokens::compute_contrast_ratio);
	ClassDB::bind_static_method("UIDesignTokens", D_METHOD("pick_contrasting_text", "bg", "light", "dark"), &UIDesignTokens::pick_contrasting_text, DEFVAL(Color(1.0f, 1.0f, 1.0f, 1.0f)), DEFVAL(Color(0.08f, 0.08f, 0.10f, 1.0f)));

	ADD_PROPERTY(PropertyInfo(Variant::INT, "style_preset", PROPERTY_HINT_ENUM, "Fluent,macOS,Material 3,Auto"), "set_style_preset", "get_style_preset");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "color_mode", PROPERTY_HINT_ENUM, "Auto,Light,Dark"), "set_color_mode", "get_color_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "density", PROPERTY_HINT_ENUM, "Compact,Standard,Comfortable"), "set_density", "get_density");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "seed_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_seed_color", "get_seed_color");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "follow_system_accent"), "set_follow_system_accent", "is_following_system_accent");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "base_font_size", PROPERTY_HINT_RANGE, "8,48,1,suffix:px"), "set_base_font_size", "get_base_font_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "corner_radius_scale", PROPERTY_HINT_RANGE, "0.0,3.0,0.05"), "set_corner_radius_scale", "get_corner_radius_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scale_factor", PROPERTY_HINT_RANGE, "0.5,4.0,0.05"), "set_scale_factor", "get_scale_factor");

	BIND_ENUM_CONSTANT(STYLE_FLUENT);
	BIND_ENUM_CONSTANT(STYLE_MACOS);
	BIND_ENUM_CONSTANT(STYLE_MATERIAL3);
	BIND_ENUM_CONSTANT(STYLE_AUTO);

	BIND_ENUM_CONSTANT(COLOR_MODE_AUTO);
	BIND_ENUM_CONSTANT(COLOR_MODE_LIGHT);
	BIND_ENUM_CONSTANT(COLOR_MODE_DARK);

	BIND_ENUM_CONSTANT(DENSITY_COMPACT);
	BIND_ENUM_CONSTANT(DENSITY_STANDARD);
	BIND_ENUM_CONSTANT(DENSITY_COMFORTABLE);

	BIND_ENUM_CONSTANT(COLOR_PRIMARY);
	BIND_ENUM_CONSTANT(COLOR_ON_PRIMARY);
	BIND_ENUM_CONSTANT(COLOR_PRIMARY_HOVER);
	BIND_ENUM_CONSTANT(COLOR_PRIMARY_PRESSED);
	BIND_ENUM_CONSTANT(COLOR_PRIMARY_CONTAINER);
	BIND_ENUM_CONSTANT(COLOR_ON_PRIMARY_CONTAINER);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_CANVAS);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_BASE);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_ELEVATED);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_OVERLAY);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_INPUT);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_HOVER);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_PRESSED);
	BIND_ENUM_CONSTANT(COLOR_SURFACE_DISABLED);
	BIND_ENUM_CONSTANT(COLOR_TEXT_PRIMARY);
	BIND_ENUM_CONSTANT(COLOR_TEXT_SECONDARY);
	BIND_ENUM_CONSTANT(COLOR_TEXT_DISABLED);
	BIND_ENUM_CONSTANT(COLOR_BORDER_SUBTLE);
	BIND_ENUM_CONSTANT(COLOR_BORDER_DEFAULT);
	BIND_ENUM_CONSTANT(COLOR_BORDER_STRONG);
	BIND_ENUM_CONSTANT(COLOR_FOCUS_RING);
	BIND_ENUM_CONSTANT(COLOR_SUCCESS);
	BIND_ENUM_CONSTANT(COLOR_ON_SUCCESS);
	BIND_ENUM_CONSTANT(COLOR_SUCCESS_CONTAINER);
	BIND_ENUM_CONSTANT(COLOR_WARNING);
	BIND_ENUM_CONSTANT(COLOR_ON_WARNING);
	BIND_ENUM_CONSTANT(COLOR_WARNING_CONTAINER);
	BIND_ENUM_CONSTANT(COLOR_DANGER);
	BIND_ENUM_CONSTANT(COLOR_ON_DANGER);
	BIND_ENUM_CONSTANT(COLOR_DANGER_CONTAINER);
	BIND_ENUM_CONSTANT(COLOR_INFO);
	BIND_ENUM_CONSTANT(COLOR_ON_INFO);
	BIND_ENUM_CONSTANT(COLOR_INFO_CONTAINER);
	BIND_ENUM_CONSTANT(COLOR_SHADOW);

	BIND_ENUM_CONSTANT(SPACING_XS);
	BIND_ENUM_CONSTANT(SPACING_SM);
	BIND_ENUM_CONSTANT(SPACING_MD);
	BIND_ENUM_CONSTANT(SPACING_LG);
	BIND_ENUM_CONSTANT(SPACING_XL);

	BIND_ENUM_CONSTANT(RADIUS_SM);
	BIND_ENUM_CONSTANT(RADIUS_MD);
	BIND_ENUM_CONSTANT(RADIUS_LG);
	BIND_ENUM_CONSTANT(RADIUS_PILL);

	BIND_ENUM_CONSTANT(FONT_SIZE_CAPTION);
	BIND_ENUM_CONSTANT(FONT_SIZE_BODY);
	BIND_ENUM_CONSTANT(FONT_SIZE_SUBTITLE);
	BIND_ENUM_CONSTANT(FONT_SIZE_TITLE);
	BIND_ENUM_CONSTANT(FONT_SIZE_DISPLAY);
}

UIDesignTokens::UIDesignTokens() {
	_rebuild_tokens();
}
