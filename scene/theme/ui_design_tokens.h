/**************************************************************************/
/*  ui_design_tokens.h                                                    */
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

#pragma once

#include "core/io/resource.h"
#include "core/math/color.h"

class UIDesignTokens : public Resource {
	GDCLASS(UIDesignTokens, Resource);

public:
	enum StylePreset {
		STYLE_FLUENT,
		STYLE_MACOS,
		STYLE_MATERIAL3,
		STYLE_AUTO,
	};

	enum ColorMode {
		COLOR_MODE_AUTO,
		COLOR_MODE_LIGHT,
		COLOR_MODE_DARK,
	};

	enum Density {
		DENSITY_COMPACT,
		DENSITY_STANDARD,
		DENSITY_COMFORTABLE,
	};

	enum ColorRole {
		COLOR_PRIMARY,
		COLOR_ON_PRIMARY,
		COLOR_PRIMARY_HOVER,
		COLOR_PRIMARY_PRESSED,
		COLOR_PRIMARY_CONTAINER,
		COLOR_ON_PRIMARY_CONTAINER,

		COLOR_SURFACE_CANVAS,
		COLOR_SURFACE_BASE,
		COLOR_SURFACE_ELEVATED,
		COLOR_SURFACE_OVERLAY,
		COLOR_SURFACE_INPUT,
		COLOR_SURFACE_HOVER,
		COLOR_SURFACE_PRESSED,
		COLOR_SURFACE_DISABLED,

		COLOR_TEXT_PRIMARY,
		COLOR_TEXT_SECONDARY,
		COLOR_TEXT_DISABLED,

		COLOR_BORDER_SUBTLE,
		COLOR_BORDER_DEFAULT,
		COLOR_BORDER_STRONG,
		COLOR_FOCUS_RING,

		COLOR_SUCCESS,
		COLOR_ON_SUCCESS,
		COLOR_SUCCESS_CONTAINER,
		COLOR_WARNING,
		COLOR_ON_WARNING,
		COLOR_WARNING_CONTAINER,
		COLOR_DANGER,
		COLOR_ON_DANGER,
		COLOR_DANGER_CONTAINER,
		COLOR_INFO,
		COLOR_ON_INFO,
		COLOR_INFO_CONTAINER,

		COLOR_SHADOW,
		COLOR_ROLE_MAX,
	};

	enum SpacingStep {
		SPACING_XS,
		SPACING_SM,
		SPACING_MD,
		SPACING_LG,
		SPACING_XL,
	};

	enum RadiusStep {
		RADIUS_SM,
		RADIUS_MD,
		RADIUS_LG,
		RADIUS_PILL,
	};

	enum FontSizeStep {
		FONT_SIZE_CAPTION,
		FONT_SIZE_BODY,
		FONT_SIZE_SUBTITLE,
		FONT_SIZE_TITLE,
		FONT_SIZE_DISPLAY,
	};

private:
	StylePreset style_preset = STYLE_FLUENT;
	ColorMode color_mode = COLOR_MODE_AUTO;
	Density density = DENSITY_STANDARD;
	Color seed_color = Color(0.0f, 0.471f, 0.831f, 1.0f); // #0078D4
	bool follow_system_accent = true;
	int base_font_size = 14;
	float corner_radius_scale = 1.0f;
	float scale_factor = 1.0f;

	Color resolved_colors[COLOR_ROLE_MAX];
	bool dirty = true;

	void _ensure_built() const;
	void _rebuild_tokens();

protected:
	static void _bind_methods();

public:
	void set_style_preset(StylePreset p_preset);
	StylePreset get_style_preset() const;
	StylePreset get_effective_style_preset() const;

	void set_color_mode(ColorMode p_mode);
	ColorMode get_color_mode() const;
	bool is_dark_effective() const;

	void set_density(Density p_density);
	Density get_density() const;

	void set_seed_color(const Color &p_color);
	Color get_seed_color() const;
	Color get_effective_seed_color() const;

	void set_follow_system_accent(bool p_follow);
	bool is_following_system_accent() const;

	void set_base_font_size(int p_size);
	int get_base_font_size() const;

	void set_corner_radius_scale(float p_scale);
	float get_corner_radius_scale() const;

	void set_scale_factor(float p_scale);
	float get_scale_factor() const;

	Color get_color(ColorRole p_role) const;
	int get_spacing(SpacingStep p_step) const;
	int get_radius(RadiusStep p_step) const;
	int get_font_size(FontSizeStep p_step) const;
	int get_control_height() const;
	int get_border_width() const;

	void refresh();

	static float compute_contrast_ratio(const Color &p_fg, const Color &p_bg);
	static Color pick_contrasting_text(const Color &p_bg, const Color &p_light = Color(1.0f, 1.0f, 1.0f, 1.0f), const Color &p_dark = Color(0.08f, 0.08f, 0.10f, 1.0f));

	UIDesignTokens();
};

VARIANT_ENUM_CAST(UIDesignTokens::StylePreset);
VARIANT_ENUM_CAST(UIDesignTokens::ColorMode);
VARIANT_ENUM_CAST(UIDesignTokens::Density);
VARIANT_ENUM_CAST(UIDesignTokens::ColorRole);
VARIANT_ENUM_CAST(UIDesignTokens::SpacingStep);
VARIANT_ENUM_CAST(UIDesignTokens::RadiusStep);
VARIANT_ENUM_CAST(UIDesignTokens::FontSizeStep);
