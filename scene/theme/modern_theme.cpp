/**************************************************************************/
/*  modern_theme.cpp                                                      */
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

#include "modern_theme.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/resources/style_box_flat.h"
#include "scene/resources/style_box_line.h"
#include "scene/scene_string_names.h"

static Ref<StyleBoxFlat> _make_box(
		const Color &p_bg,
		const Color &p_border,
		int p_border_width,
		int p_radius,
		float p_margin_h,
		float p_margin_v,
		int p_shadow_size = 0,
		const Color &p_shadow_color = Color(0, 0, 0, 0),
		const Point2 &p_shadow_offset = Point2()) {
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(p_bg);
	sb->set_border_color(p_border);
	sb->set_border_width_all(p_border_width);
	sb->set_corner_radius_all(p_radius);
	sb->set_corner_detail(8);
	sb->set_anti_aliased(true);
	sb->set_content_margin_individual(p_margin_h, p_margin_v, p_margin_h, p_margin_v);
	if (p_shadow_size > 0) {
		sb->set_shadow_size(p_shadow_size);
		sb->set_shadow_color(p_shadow_color);
		sb->set_shadow_offset(p_shadow_offset);
	}
	return sb;
}

static Ref<StyleBoxFlat> _make_focus_ring(const Color &p_color, int p_radius, int p_width) {
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_draw_center(false);
	sb->set_border_color(p_color);
	sb->set_border_width_all(p_width);
	sb->set_corner_radius_all(p_radius + p_width);
	sb->set_expand_margin_all(p_width);
	sb->set_anti_aliased(true);
	return sb;
}

void ModernTheme::_on_tokens_changed() {
	rebuild();
}

void ModernTheme::_populate_from_tokens() {
	if (tokens.is_null()) {
		return;
	}

	const UIDesignTokens::StylePreset preset = tokens->get_effective_style_preset();
	const bool is_m3 = (preset == UIDesignTokens::STYLE_MATERIAL3);
	const bool is_macos = (preset == UIDesignTokens::STYLE_MACOS);
	const bool is_fluent = (preset == UIDesignTokens::STYLE_FLUENT);

	const Color primary = tokens->get_color(UIDesignTokens::COLOR_PRIMARY);
	const Color on_primary = tokens->get_color(UIDesignTokens::COLOR_ON_PRIMARY);
	const Color primary_hover = tokens->get_color(UIDesignTokens::COLOR_PRIMARY_HOVER);
	const Color primary_pressed = tokens->get_color(UIDesignTokens::COLOR_PRIMARY_PRESSED);
	const Color primary_container = tokens->get_color(UIDesignTokens::COLOR_PRIMARY_CONTAINER);
	const Color on_primary_container = tokens->get_color(UIDesignTokens::COLOR_ON_PRIMARY_CONTAINER);

	const Color surface_canvas = tokens->get_color(UIDesignTokens::COLOR_SURFACE_CANVAS);
	const Color surface_base = tokens->get_color(UIDesignTokens::COLOR_SURFACE_BASE);
	const Color surface_elevated = tokens->get_color(UIDesignTokens::COLOR_SURFACE_ELEVATED);
	const Color surface_overlay = tokens->get_color(UIDesignTokens::COLOR_SURFACE_OVERLAY);
	const Color surface_input = tokens->get_color(UIDesignTokens::COLOR_SURFACE_INPUT);
	const Color surface_hover = tokens->get_color(UIDesignTokens::COLOR_SURFACE_HOVER);
	const Color surface_pressed = tokens->get_color(UIDesignTokens::COLOR_SURFACE_PRESSED);
	const Color surface_disabled = tokens->get_color(UIDesignTokens::COLOR_SURFACE_DISABLED);

	const Color text_primary = tokens->get_color(UIDesignTokens::COLOR_TEXT_PRIMARY);
	const Color text_secondary = tokens->get_color(UIDesignTokens::COLOR_TEXT_SECONDARY);
	const Color text_disabled = tokens->get_color(UIDesignTokens::COLOR_TEXT_DISABLED);

	const Color border_subtle = tokens->get_color(UIDesignTokens::COLOR_BORDER_SUBTLE);
	const Color border_default = tokens->get_color(UIDesignTokens::COLOR_BORDER_DEFAULT);
	const Color border_strong = tokens->get_color(UIDesignTokens::COLOR_BORDER_STRONG);
	const Color focus_ring = tokens->get_color(UIDesignTokens::COLOR_FOCUS_RING);
	const Color danger = tokens->get_color(UIDesignTokens::COLOR_DANGER);
	const Color on_danger = tokens->get_color(UIDesignTokens::COLOR_ON_DANGER);
	const Color shadow_color = tokens->get_color(UIDesignTokens::COLOR_SHADOW);

	const int sp_xs = tokens->get_spacing(UIDesignTokens::SPACING_XS);
	const int sp_sm = tokens->get_spacing(UIDesignTokens::SPACING_SM);
	const int sp_md = tokens->get_spacing(UIDesignTokens::SPACING_MD);
	const int sp_lg = tokens->get_spacing(UIDesignTokens::SPACING_LG);

	const int rad_sm = tokens->get_radius(UIDesignTokens::RADIUS_SM);
	const int rad_md = tokens->get_radius(UIDesignTokens::RADIUS_MD);
	const int rad_lg = tokens->get_radius(UIDesignTokens::RADIUS_LG);
	const int rad_pill = tokens->get_radius(UIDesignTokens::RADIUS_PILL);
	const int bw = tokens->get_border_width();
	const int focus_bw = MAX(2, bw * 2);

	const int fs_caption = tokens->get_font_size(UIDesignTokens::FONT_SIZE_CAPTION);
	const int fs_body = tokens->get_font_size(UIDesignTokens::FONT_SIZE_BODY);
	const int fs_subtitle = tokens->get_font_size(UIDesignTokens::FONT_SIZE_SUBTITLE);
	const int fs_title = tokens->get_font_size(UIDesignTokens::FONT_SIZE_TITLE);
	const int fs_display = tokens->get_font_size(UIDesignTokens::FONT_SIZE_DISPLAY);

	const int btn_radius = is_m3 ? rad_pill : rad_sm;
	const float btn_pad_h = is_m3 ? sp_lg : sp_md;
	const float btn_pad_v = sp_sm * 0.75f;
	const int btn_border = is_m3 ? 0 : bw;

	set_default_font_size(fs_body);
	set_default_base_scale(tokens->get_scale_factor());

	// -------------------------------------------------------------------------
	// Button (Default: Secondary / Standard Desktop Button)
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> btn_normal = _make_box(surface_elevated, border_default, bw, btn_radius, btn_pad_h, btn_pad_v, is_macos ? 1 : 0, shadow_color, Point2(0, 1));
	Ref<StyleBoxFlat> btn_hover = _make_box(surface_hover, border_strong, bw, btn_radius, btn_pad_h, btn_pad_v);
	Ref<StyleBoxFlat> btn_pressed = _make_box(surface_pressed, border_default, bw, btn_radius, btn_pad_h, btn_pad_v);
	Ref<StyleBoxFlat> btn_disabled = _make_box(surface_disabled, border_subtle, bw, btn_radius, btn_pad_h, btn_pad_v);
	Ref<StyleBoxFlat> btn_focus = _make_focus_ring(focus_ring, btn_radius, focus_bw);

	set_stylebox(CoreStringName(normal), "Button", btn_normal);
	set_stylebox(SceneStringName(hover), "Button", btn_hover);
	set_stylebox(SceneStringName(pressed), "Button", btn_pressed);
	set_stylebox("hover_pressed", "Button", btn_pressed);
	set_stylebox("disabled", "Button", btn_disabled);
	set_stylebox("focus", "Button", btn_focus);
	set_color(SceneStringName(font_color), "Button", text_primary);
	set_color("font_hover_color", "Button", text_primary);
	set_color("font_hover_pressed_color", "Button", text_primary);
	set_color("font_pressed_color", "Button", text_primary);
	set_color("font_focus_color", "Button", text_primary);
	set_color("font_disabled_color", "Button", text_disabled);
	set_color("icon_normal_color", "Button", text_primary);
	set_color("icon_hover_color", "Button", text_primary);
	set_color("icon_pressed_color", "Button", text_primary);
	set_color("icon_disabled_color", "Button", text_disabled);
	set_constant("h_separation", "Button", sp_sm);

	// Button Variations: PrimaryButton
	set_type_variation("PrimaryButton", "Button");
	set_stylebox(CoreStringName(normal), "PrimaryButton", _make_box(primary, Color(0, 0, 0, 0), btn_border, btn_radius, btn_pad_h, btn_pad_v, is_macos ? 2 : 0, shadow_color, Point2(0, 1)));
	set_stylebox(SceneStringName(hover), "PrimaryButton", _make_box(primary_hover, Color(0, 0, 0, 0), btn_border, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(pressed), "PrimaryButton", _make_box(primary_pressed, Color(0, 0, 0, 0), btn_border, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox("hover_pressed", "PrimaryButton", _make_box(primary_pressed, Color(0, 0, 0, 0), btn_border, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox("disabled", "PrimaryButton", btn_disabled);
	set_stylebox("focus", "PrimaryButton", btn_focus);
	set_color(SceneStringName(font_color), "PrimaryButton", on_primary);
	set_color("font_hover_color", "PrimaryButton", on_primary);
	set_color("font_pressed_color", "PrimaryButton", on_primary);
	set_color("font_focus_color", "PrimaryButton", on_primary);
	set_color("font_hover_pressed_color", "PrimaryButton", on_primary);
	set_color("icon_normal_color", "PrimaryButton", on_primary);
	set_color("icon_hover_color", "PrimaryButton", on_primary);
	set_color("icon_pressed_color", "PrimaryButton", on_primary);

	// Button Variations: SecondaryButton (alias of standard elevated outlined)
	set_type_variation("SecondaryButton", "Button");

	// Button Variations: TonalButton (Material 3 Filled Tonal / Fluent Accent Tint)
	set_type_variation("TonalButton", "Button");
	set_stylebox(CoreStringName(normal), "TonalButton", _make_box(primary_container, Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(hover), "TonalButton", _make_box(primary_container.lerp(primary, 0.12f), Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(pressed), "TonalButton", _make_box(primary_container.lerp(primary, 0.22f), Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox("disabled", "TonalButton", btn_disabled);
	set_stylebox("focus", "TonalButton", btn_focus);
	set_color(SceneStringName(font_color), "TonalButton", on_primary_container);
	set_color("font_hover_color", "TonalButton", on_primary_container);
	set_color("font_pressed_color", "TonalButton", on_primary_container);
	set_color("font_focus_color", "TonalButton", on_primary_container);

	// Button Variations: GhostButton (Transparent subtle button)
	set_type_variation("GhostButton", "Button");
	set_stylebox(CoreStringName(normal), "GhostButton", _make_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(hover), "GhostButton", _make_box(surface_hover, Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(pressed), "GhostButton", _make_box(surface_pressed, Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox("disabled", "GhostButton", _make_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox("focus", "GhostButton", btn_focus);

	// Button Variations: DangerButton
	set_type_variation("DangerButton", "Button");
	set_stylebox(CoreStringName(normal), "DangerButton", _make_box(danger, Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(hover), "DangerButton", _make_box(danger.lightened(0.08f), Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox(SceneStringName(pressed), "DangerButton", _make_box(danger.darkened(0.12f), Color(0, 0, 0, 0), 0, btn_radius, btn_pad_h, btn_pad_v));
	set_stylebox("disabled", "DangerButton", btn_disabled);
	set_stylebox("focus", "DangerButton", _make_focus_ring(danger, btn_radius, focus_bw));
	set_color(SceneStringName(font_color), "DangerButton", on_danger);
	set_color("font_hover_color", "DangerButton", on_danger);
	set_color("font_pressed_color", "DangerButton", on_danger);
	set_color("font_focus_color", "DangerButton", on_danger);

	// Button Variations: IconButton
	set_type_variation("IconButton", "Button");
	set_stylebox(CoreStringName(normal), "IconButton", _make_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, rad_sm, sp_sm, sp_sm));
	set_stylebox(SceneStringName(hover), "IconButton", _make_box(surface_hover, Color(0, 0, 0, 0), 0, rad_sm, sp_sm, sp_sm));
	set_stylebox(SceneStringName(pressed), "IconButton", _make_box(surface_pressed, Color(0, 0, 0, 0), 0, rad_sm, sp_sm, sp_sm));
	set_stylebox("focus", "IconButton", _make_focus_ring(focus_ring, rad_sm, focus_bw));

	// -------------------------------------------------------------------------
	// Label & Typography Variations
	// -------------------------------------------------------------------------
	set_color(SceneStringName(font_color), "Label", text_primary);
	set_font_size(SceneStringName(font_size), "Label", fs_body);

	set_type_variation("TitleLarge", "Label");
	set_font_size(SceneStringName(font_size), "TitleLarge", fs_display);
	set_color(SceneStringName(font_color), "TitleLarge", text_primary);

	set_type_variation("TitleMedium", "Label");
	set_font_size(SceneStringName(font_size), "TitleMedium", fs_title);
	set_color(SceneStringName(font_color), "TitleMedium", text_primary);

	set_type_variation("Subtitle", "Label");
	set_font_size(SceneStringName(font_size), "Subtitle", fs_subtitle);
	set_color(SceneStringName(font_color), "Subtitle", text_primary);

	set_type_variation("Caption", "Label");
	set_font_size(SceneStringName(font_size), "Caption", fs_caption);
	set_color(SceneStringName(font_color), "Caption", text_secondary);

	set_type_variation("MutedLabel", "Label");
	set_font_size(SceneStringName(font_size), "MutedLabel", fs_body);
	set_color(SceneStringName(font_color), "MutedLabel", text_secondary);

	// RichTextLabel
	set_color("default_color", "RichTextLabel", text_primary);
	set_color("selection_color", "RichTextLabel", Color(primary.r, primary.g, primary.b, 0.35f));

	// -------------------------------------------------------------------------
	// Panel & PanelContainer (+ Variations)
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> panel_base = _make_box(surface_base, border_subtle, bw, rad_md, 0, 0);
	set_stylebox(SceneStringName(panel), "Panel", panel_base);
	set_stylebox(SceneStringName(panel), "PanelContainer", panel_base);

	set_type_variation("CardPanel", "PanelContainer");
	set_stylebox(SceneStringName(panel), "CardPanel", _make_box(surface_elevated, border_default, bw, rad_lg, sp_lg, sp_lg));

	set_type_variation("ElevatedCard", "PanelContainer");
	set_stylebox(SceneStringName(panel), "ElevatedCard", _make_box(surface_elevated, border_subtle, bw, rad_lg, sp_lg, sp_lg, is_macos ? 10 : 8, shadow_color, Point2(0, 3)));

	set_type_variation("SidebarPanel", "PanelContainer");
	Ref<StyleBoxFlat> sidebar_sb = _make_box(surface_canvas, border_subtle, 0, 0, sp_sm, sp_sm);
	sidebar_sb->set_border_width(SIDE_RIGHT, bw);
	set_stylebox(SceneStringName(panel), "SidebarPanel", sidebar_sb);

	set_type_variation("ToolbarPanel", "PanelContainer");
	Ref<StyleBoxFlat> toolbar_sb = _make_box(surface_base, border_subtle, 0, 0, sp_md, sp_xs);
	toolbar_sb->set_border_width(SIDE_BOTTOM, bw);
	set_stylebox(SceneStringName(panel), "ToolbarPanel", toolbar_sb);

	// -------------------------------------------------------------------------
	// LineEdit & TextEdit
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> input_normal = _make_box(surface_input, border_default, bw, rad_sm, sp_sm, sp_sm * 0.7f);
	if (is_fluent) {
		// Fluent 2 signature subtle stronger bottom border on inputs.
		input_normal->set_border_width(SIDE_BOTTOM, bw);
	}
	Ref<StyleBoxFlat> input_focus = _make_box(surface_input, primary, focus_bw, rad_sm, sp_sm, sp_sm * 0.7f);
	Ref<StyleBoxFlat> input_readonly = _make_box(surface_disabled, border_subtle, bw, rad_sm, sp_sm, sp_sm * 0.7f);

	set_stylebox(CoreStringName(normal), "LineEdit", input_normal);
	set_stylebox("focus", "LineEdit", input_focus);
	set_stylebox("read_only", "LineEdit", input_readonly);
	set_color(SceneStringName(font_color), "LineEdit", text_primary);
	set_color("font_placeholder_color", "LineEdit", text_secondary);
	set_color("font_uneditable_color", "LineEdit", text_disabled);
	set_color("font_selected_color", "LineEdit", on_primary);
	set_color("selection_color", "LineEdit", primary);
	set_color("caret_color", "LineEdit", primary);

	set_type_variation("SearchEdit", "LineEdit");
	set_stylebox(CoreStringName(normal), "SearchEdit", _make_box(surface_input, border_default, bw, rad_pill, sp_md, sp_sm * 0.7f));
	set_stylebox("focus", "SearchEdit", _make_box(surface_input, primary, focus_bw, rad_pill, sp_md, sp_sm * 0.7f));

	set_stylebox(CoreStringName(normal), "TextEdit", input_normal);
	set_stylebox("focus", "TextEdit", input_focus);
	set_stylebox("read_only", "TextEdit", input_readonly);
	set_color(SceneStringName(font_color), "TextEdit", text_primary);
	set_color("font_placeholder_color", "TextEdit", text_secondary);
	set_color("font_readonly_color", "TextEdit", text_disabled);
	set_color("selection_color", "TextEdit", Color(primary.r, primary.g, primary.b, 0.35f));
	set_color("caret_color", "TextEdit", primary);

	// -------------------------------------------------------------------------
	// CheckBox / CheckButton / OptionButton / SpinBox
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> empty_pad = _make_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, rad_sm, sp_xs, sp_xs);
	Ref<StyleBoxFlat> hover_subtle = _make_box(surface_hover, Color(0, 0, 0, 0), 0, rad_sm, sp_xs, sp_xs);

	for (const char *cls : { "CheckBox", "CheckButton" }) {
		set_stylebox(CoreStringName(normal), cls, empty_pad);
		set_stylebox(SceneStringName(hover), cls, hover_subtle);
		set_stylebox(SceneStringName(pressed), cls, empty_pad);
		set_stylebox("hover_pressed", cls, hover_subtle);
		set_stylebox("disabled", cls, empty_pad);
		set_stylebox("focus", cls, _make_focus_ring(focus_ring, rad_sm, focus_bw));
		set_color(SceneStringName(font_color), cls, text_primary);
		set_color("font_hover_color", cls, text_primary);
		set_color("font_pressed_color", cls, text_primary);
		set_color("font_focus_color", cls, text_primary);
		set_color("font_disabled_color", cls, text_disabled);
	}

	set_stylebox(CoreStringName(normal), "OptionButton", btn_normal);
	set_stylebox(SceneStringName(hover), "OptionButton", btn_hover);
	set_stylebox(SceneStringName(pressed), "OptionButton", btn_pressed);
	set_stylebox("disabled", "OptionButton", btn_disabled);
	set_stylebox("focus", "OptionButton", btn_focus);
	set_color(SceneStringName(font_color), "OptionButton", text_primary);
	set_color("font_hover_color", "OptionButton", text_primary);
	set_color("font_pressed_color", "OptionButton", text_primary);
	set_color("font_disabled_color", "OptionButton", text_disabled);

	// -------------------------------------------------------------------------
	// Sliders & ProgressBar
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> slider_track = _make_box(border_default, Color(0, 0, 0, 0), 0, rad_pill, 0, 2);
	Ref<StyleBoxFlat> slider_fill = _make_box(primary, Color(0, 0, 0, 0), 0, rad_pill, 0, 2);
	Ref<StyleBoxFlat> slider_fill_hi = _make_box(primary_hover, Color(0, 0, 0, 0), 0, rad_pill, 0, 2);

	set_stylebox("slider", "HSlider", slider_track);
	set_stylebox("grabber_area", "HSlider", slider_fill);
	set_stylebox("grabber_area_highlight", "HSlider", slider_fill_hi);

	Ref<StyleBoxFlat> vslider_track = _make_box(border_default, Color(0, 0, 0, 0), 0, rad_pill, 2, 0);
	Ref<StyleBoxFlat> vslider_fill = _make_box(primary, Color(0, 0, 0, 0), 0, rad_pill, 2, 0);
	set_stylebox("slider", "VSlider", vslider_track);
	set_stylebox("grabber_area", "VSlider", vslider_fill);
	set_stylebox("grabber_area_highlight", "VSlider", _make_box(primary_hover, Color(0, 0, 0, 0), 0, rad_pill, 2, 0));

	set_stylebox("background", "ProgressBar", _make_box(surface_hover, border_subtle, bw, rad_pill, 2, 2));
	set_stylebox("fill", "ProgressBar", _make_box(primary, Color(0, 0, 0, 0), 0, rad_pill, 2, 2));
	set_color(SceneStringName(font_color), "ProgressBar", text_primary);

	// -------------------------------------------------------------------------
	// TabBar & TabContainer
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> tab_unselected = _make_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, rad_sm, sp_md, sp_sm);
	Ref<StyleBoxFlat> tab_hovered = _make_box(surface_hover, Color(0, 0, 0, 0), 0, rad_sm, sp_md, sp_sm);
	Ref<StyleBoxFlat> tab_selected = _make_box(surface_elevated, border_default, bw, rad_sm, sp_md, sp_sm);
	if (is_fluent || is_m3) {
		tab_selected->set_border_width_all(0);
		tab_selected->set_border_width(SIDE_BOTTOM, MAX(2, bw * 2));
		tab_selected->set_border_color(primary);
	}

	for (const char *cls : { "TabBar", "TabContainer" }) {
		set_stylebox("tab_unselected", cls, tab_unselected);
		set_stylebox("tab_hovered", cls, tab_hovered);
		set_stylebox("tab_selected", cls, tab_selected);
		set_stylebox("tab_disabled", cls, tab_unselected);
		set_stylebox("tab_focus", cls, _make_focus_ring(focus_ring, rad_sm, focus_bw));
		set_color("font_selected_color", cls, text_primary);
		set_color("font_hovered_color", cls, text_primary);
		set_color("font_unselected_color", cls, text_secondary);
		set_color("font_disabled_color", cls, text_disabled);
	}
	set_stylebox(SceneStringName(panel), "TabContainer", _make_box(surface_base, border_subtle, bw, rad_md, sp_md, sp_md));
	set_stylebox("tabbar_background", "TabContainer", _make_box(surface_canvas, Color(0, 0, 0, 0), 0, 0, sp_xs, sp_xs));

	// -------------------------------------------------------------------------
	// PopupMenu / PopupPanel / Tooltip
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> popup_bg = _make_box(surface_overlay, border_default, bw, rad_md, sp_xs, sp_xs, 12, shadow_color, Point2(0, 4));
	Ref<StyleBoxFlat> popup_hover = _make_box(is_macos ? primary : surface_hover, Color(0, 0, 0, 0), 0, rad_sm, sp_sm, sp_xs);
	set_stylebox(SceneStringName(panel), "PopupMenu", popup_bg);
	set_stylebox(SceneStringName(hover), "PopupMenu", popup_hover);
	set_color(SceneStringName(font_color), "PopupMenu", text_primary);
	set_color("font_hover_color", "PopupMenu", is_macos ? on_primary : text_primary);
	set_color("font_disabled_color", "PopupMenu", text_disabled);
	set_color("font_accelerator_color", "PopupMenu", text_secondary);
	set_constant("v_separation", "PopupMenu", sp_xs);

	set_stylebox(SceneStringName(panel), "PopupPanel", popup_bg);

	set_stylebox(SceneStringName(panel), "TooltipPanel", _make_box(surface_overlay, border_default, bw, rad_sm, sp_sm, sp_xs, 6, shadow_color, Point2(0, 2)));
	set_color(SceneStringName(font_color), "TooltipLabel", text_primary);
	set_font_size(SceneStringName(font_size), "TooltipLabel", fs_caption);

	// -------------------------------------------------------------------------
	// Tree & ItemList
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> list_panel = _make_box(surface_base, border_subtle, bw, rad_md, sp_xs, sp_xs);
	Ref<StyleBoxFlat> list_selected = _make_box(primary_container, Color(0, 0, 0, 0), 0, rad_sm, sp_sm, sp_xs);
	Ref<StyleBoxFlat> list_selected_focus = _make_box(primary, Color(0, 0, 0, 0), 0, rad_sm, sp_sm, sp_xs);

	set_stylebox(SceneStringName(panel), "Tree", list_panel);
	set_stylebox("focus", "Tree", _make_focus_ring(focus_ring, rad_md, focus_bw));
	set_stylebox("selected", "Tree", list_selected);
	set_stylebox("selected_focus", "Tree", list_selected_focus);
	set_color(SceneStringName(font_color), "Tree", text_primary);
	set_color("font_selected_color", "Tree", on_primary);
	set_color("title_button_color", "Tree", text_secondary);
	set_color("guide_color", "Tree", border_subtle);
	set_constant("v_separation", "Tree", sp_xs);

	set_stylebox(SceneStringName(panel), "ItemList", list_panel);
	set_stylebox("focus", "ItemList", _make_focus_ring(focus_ring, rad_md, focus_bw));
	set_stylebox("selected", "ItemList", list_selected);
	set_stylebox("selected_focus", "ItemList", list_selected_focus);
	set_color(SceneStringName(font_color), "ItemList", text_primary);
	set_color("font_selected_color", "ItemList", on_primary);

	// -------------------------------------------------------------------------
	// ScrollBars (Sleek Desktop Pill Scrollbars)
	// -------------------------------------------------------------------------
	Ref<StyleBoxFlat> sb_track = _make_box(Color(0, 0, 0, 0), Color(0, 0, 0, 0), 0, rad_pill, 2, 2);
	Ref<StyleBoxFlat> sb_grabber = _make_box(border_strong, Color(0, 0, 0, 0), 0, rad_pill, 3, 3);
	Ref<StyleBoxFlat> sb_grabber_hi = _make_box(text_secondary, Color(0, 0, 0, 0), 0, rad_pill, 3, 3);

	for (const char *cls : { "HScrollBar", "VScrollBar" }) {
		set_stylebox("scroll", cls, sb_track);
		set_stylebox("scroll_focus", cls, sb_track);
		set_stylebox("grabber", cls, sb_grabber);
		set_stylebox("grabber_highlight", cls, sb_grabber_hi);
		set_stylebox("grabber_pressed", cls, sb_grabber_hi);
	}

	// -------------------------------------------------------------------------
	// Separators & Window / AcceptDialog
	// -------------------------------------------------------------------------
	Ref<StyleBoxLine> hsep;
	hsep.instantiate();
	hsep->set_color(border_subtle);
	hsep->set_thickness(bw);
	set_stylebox("separator", "HSeparator", hsep);

	Ref<StyleBoxLine> vsep;
	vsep.instantiate();
	vsep->set_color(border_subtle);
	vsep->set_thickness(bw);
	vsep->set_vertical(true);
	set_stylebox("separator", "VSeparator", vsep);

	set_stylebox("embedded_border", "Window", _make_box(surface_overlay, border_default, bw, rad_lg, sp_md, sp_md, 16, shadow_color, Point2(0, 6)));
	set_color("title_color", "Window", text_primary);
	set_stylebox(SceneStringName(panel), "AcceptDialog", _make_box(surface_base, Color(0, 0, 0, 0), 0, 0, sp_lg, sp_lg));

	// -------------------------------------------------------------------------
	// New Phase 1 Modern Controls: SurfacePanel, SwitchButton, SegmentedControl
	// -------------------------------------------------------------------------
	set_stylebox("surface_canvas", "SurfacePanel", _make_box(surface_canvas, Color(0, 0, 0, 0), 0, 0, 0, 0));
	set_stylebox("surface_base", "SurfacePanel", _make_box(surface_base, border_subtle, bw, rad_md, 0, 0));
	set_stylebox("surface_elevated", "SurfacePanel", _make_box(surface_elevated, border_subtle, bw, rad_lg, 0, 0, is_macos ? 10 : 8, shadow_color, Point2(0, 3)));
	set_stylebox("surface_outlined", "SurfacePanel", _make_box(surface_base, border_default, bw, rad_md, 0, 0));
	set_stylebox("surface_tonal", "SurfacePanel", _make_box(primary_container, Color(0, 0, 0, 0), 0, rad_md, 0, 0));

	// SwitchButton
	set_color("track_off_color", "SwitchButton", is_m3 ? surface_hover : border_default);
	set_color("track_on_color", "SwitchButton", primary);
	set_color("track_hover_off_color", "SwitchButton", border_strong);
	set_color("track_hover_on_color", "SwitchButton", primary_hover);
	set_color("track_disabled_color", "SwitchButton", surface_disabled);
	set_color("track_border_color", "SwitchButton", border_strong);
	set_color("thumb_off_color", "SwitchButton", is_m3 ? text_secondary : Color(1.0f, 1.0f, 1.0f, 1.0f));
	set_color("thumb_on_color", "SwitchButton", on_primary);
	set_color("thumb_disabled_color", "SwitchButton", text_disabled);
	set_color("focus_color", "SwitchButton", focus_ring);
	set_color(SceneStringName(font_color), "SwitchButton", text_primary);
	set_color("font_disabled_color", "SwitchButton", text_disabled);
	set_constant("track_width", "SwitchButton", (int)Math::round((is_m3 ? 46 : 40) * tokens->get_scale_factor()));
	set_constant("track_height", "SwitchButton", (int)Math::round((is_m3 ? 26 : 22) * tokens->get_scale_factor()));
	set_constant("h_separation", "SwitchButton", sp_sm);

	// SegmentedControl
	set_stylebox(SceneStringName(panel), "SegmentedControl", _make_box(surface_canvas, border_subtle, bw, is_m3 ? rad_pill : rad_md, sp_xs * 0.5f, sp_xs * 0.5f));
	set_stylebox("segment_selected", "SegmentedControl", _make_box(is_m3 ? primary_container : surface_elevated, is_m3 ? Color(0, 0, 0, 0) : border_default, is_m3 ? 0 : bw, is_m3 ? rad_pill : rad_sm, sp_md, sp_xs, is_macos ? 2 : 0, shadow_color, Point2(0, 1)));
	set_stylebox("segment_hover", "SegmentedControl", _make_box(surface_hover, Color(0, 0, 0, 0), 0, is_m3 ? rad_pill : rad_sm, sp_md, sp_xs));
	set_stylebox("focus", "SegmentedControl", _make_focus_ring(focus_ring, is_m3 ? rad_pill : rad_md, focus_bw));
	set_color(SceneStringName(font_color), "SegmentedControl", text_secondary);
	set_color("font_hover_color", "SegmentedControl", text_primary);
	set_color("font_selected_color", "SegmentedControl", is_m3 ? on_primary_container : text_primary);
	set_color("font_disabled_color", "SegmentedControl", text_disabled);
	set_color("separator_color", "SegmentedControl", border_subtle);
	set_constant("segment_padding_h", "SegmentedControl", sp_md);
	set_constant("segment_padding_v", "SegmentedControl", (int)Math::round(sp_sm * 0.7f));
	set_constant("icon_separation", "SegmentedControl", sp_xs);

	// -------------------------------------------------------------------------
	// New Phase 2 Modern Controls: NavigationRail, BadgeLabel, DrawerContainer, ToastOverlay
	// -------------------------------------------------------------------------
	const Color success = tokens->get_color(UIDesignTokens::COLOR_SUCCESS);
	const Color success_container = tokens->get_color(UIDesignTokens::COLOR_SUCCESS_CONTAINER);
	const Color warning = tokens->get_color(UIDesignTokens::COLOR_WARNING);
	const Color warning_container = tokens->get_color(UIDesignTokens::COLOR_WARNING_CONTAINER);
	const Color danger_container = tokens->get_color(UIDesignTokens::COLOR_DANGER_CONTAINER);
	const Color info = tokens->get_color(UIDesignTokens::COLOR_INFO);
	const Color info_container = tokens->get_color(UIDesignTokens::COLOR_INFO_CONTAINER);

	// NavigationRail
	Ref<StyleBoxFlat> nav_panel = _make_box(surface_canvas, border_subtle, 0, 0, 0, 0);
	nav_panel->set_border_width(SIDE_RIGHT, bw);
	set_stylebox(SceneStringName(panel), "NavigationRail", nav_panel);
	set_stylebox("item_selected", "NavigationRail", _make_box(is_m3 ? primary_container : surface_hover, Color(0, 0, 0, 0), 0, is_m3 ? rad_pill : rad_sm, 0, 0));
	set_stylebox("item_hover", "NavigationRail", _make_box(surface_hover, Color(0, 0, 0, 0), 0, is_m3 ? rad_pill : rad_sm, 0, 0));
	set_stylebox("focus", "NavigationRail", _make_focus_ring(focus_ring, rad_sm, focus_bw));
	set_color(SceneStringName(font_color), "NavigationRail", text_secondary);
	set_color("font_hover_color", "NavigationRail", text_primary);
	set_color("font_selected_color", "NavigationRail", is_m3 ? on_primary_container : text_primary);
	set_color("font_disabled_color", "NavigationRail", text_disabled);
	set_color("indicator_color", "NavigationRail", primary);
	set_color("badge_bg_color", "NavigationRail", primary);
	set_color("badge_font_color", "NavigationRail", on_primary);

	// BadgeLabel
	set_font_size(SceneStringName(font_size), "BadgeLabel", fs_caption);
	set_color("neutral_bg", "BadgeLabel", surface_hover);
	set_color("neutral_fg", "BadgeLabel", text_primary);
	set_color("primary_bg", "BadgeLabel", primary_container);
	set_color("primary_fg", "BadgeLabel", on_primary_container);
	set_color("success_bg", "BadgeLabel", success_container);
	set_color("success_fg", "BadgeLabel", UIDesignTokens::pick_contrasting_text(success_container));
	set_color("warning_bg", "BadgeLabel", warning_container);
	set_color("warning_fg", "BadgeLabel", UIDesignTokens::pick_contrasting_text(warning_container));
	set_color("danger_bg", "BadgeLabel", danger_container);
	set_color("danger_fg", "BadgeLabel", UIDesignTokens::pick_contrasting_text(danger_container));
	set_color("info_bg", "BadgeLabel", info_container);
	set_color("info_fg", "BadgeLabel", UIDesignTokens::pick_contrasting_text(info_container));
	set_color("border_color", "BadgeLabel", border_default);

	// DrawerContainer
	set_stylebox(SceneStringName(panel), "DrawerContainer", _make_box(surface_overlay, border_default, bw, 0, 0, 0, 16, shadow_color, Point2(0, 4)));

	// ToastOverlay
	set_stylebox(SceneStringName(panel), "ToastOverlay", _make_box(surface_overlay, border_default, bw, rad_md, 0, 0, 12, shadow_color, Point2(0, 4)));
	set_color("title_color", "ToastOverlay", text_primary);
	set_color("message_color", "ToastOverlay", text_secondary);
	set_color("info_color", "ToastOverlay", info);
	set_color("success_color", "ToastOverlay", success);
	set_color("warning_color", "ToastOverlay", warning);
	set_color("danger_color", "ToastOverlay", danger);

	// CommandPalette
	set_stylebox(SceneStringName(panel), "CommandPalette", _make_box(surface_overlay, border_default, bw, rad_lg, 0, 0, 18, shadow_color, Point2(0, 6)));
	set_stylebox("item_selected", "CommandPalette", _make_box(is_m3 ? primary_container : Color(primary.r, primary.g, primary.b, 0.24f), Color(0, 0, 0, 0), 0, rad_sm, 0, 0));
	set_stylebox("item_hover", "CommandPalette", _make_box(surface_hover, Color(0, 0, 0, 0), 0, rad_sm, 0, 0));
	set_color(SceneStringName(font_color), "CommandPalette", text_primary);
	set_color("font_selected_color", "CommandPalette", is_m3 ? on_primary_container : text_primary);
	set_color("category_color", "CommandPalette", text_secondary);
	set_color("shortcut_color", "CommandPalette", text_secondary);
	set_color("separator_color", "CommandPalette", border_subtle);
}

void ModernTheme::set_tokens(const Ref<UIDesignTokens> &p_tokens) {
	if (tokens == p_tokens) {
		return;
	}
	if (tokens.is_valid()) {
		tokens->disconnect_changed(callable_mp(this, &ModernTheme::_on_tokens_changed));
	}
	tokens = p_tokens;
	if (tokens.is_valid()) {
		tokens->connect_changed(callable_mp(this, &ModernTheme::_on_tokens_changed));
	}
	rebuild();
}

Ref<UIDesignTokens> ModernTheme::get_tokens() const {
	return tokens;
}

void ModernTheme::rebuild() {
	if (rebuilding) {
		return;
	}
	rebuilding = true;
	_freeze_change_propagation();
	clear();
	_populate_from_tokens();
	_unfreeze_and_propagate_changes();
	rebuilding = false;
}

void ModernTheme::sync_with_system() {
	if (tokens.is_valid()) {
		tokens->refresh();
	}
}

Ref<ModernTheme> ModernTheme::create_preset(UIDesignTokens::StylePreset p_preset, UIDesignTokens::ColorMode p_color_mode, const Color &p_seed_color) {
	Ref<UIDesignTokens> t;
	t.instantiate();
	t->set_style_preset(p_preset);
	t->set_color_mode(p_color_mode);
	t->set_seed_color(p_seed_color);

	Ref<ModernTheme> theme;
	theme.instantiate();
	theme->set_tokens(t);
	return theme;
}

void ModernTheme::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_tokens", "tokens"), &ModernTheme::set_tokens);
	ClassDB::bind_method(D_METHOD("get_tokens"), &ModernTheme::get_tokens);
	ClassDB::bind_method(D_METHOD("rebuild"), &ModernTheme::rebuild);
	ClassDB::bind_method(D_METHOD("sync_with_system"), &ModernTheme::sync_with_system);

	ClassDB::bind_static_method("ModernTheme", D_METHOD("create_preset", "preset", "color_mode", "seed_color"), &ModernTheme::create_preset, DEFVAL(UIDesignTokens::STYLE_AUTO), DEFVAL(UIDesignTokens::COLOR_MODE_AUTO), DEFVAL(Color(0.0f, 0.471f, 0.831f, 1.0f)));

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "tokens", PROPERTY_HINT_RESOURCE_TYPE, "UIDesignTokens"), "set_tokens", "get_tokens");
}

ModernTheme::ModernTheme() {
	tokens.instantiate();
	tokens->connect_changed(callable_mp(this, &ModernTheme::_on_tokens_changed));
	rebuild();
}

ModernTheme::~ModernTheme() {
	if (tokens.is_valid()) {
		tokens->disconnect_changed(callable_mp(this, &ModernTheme::_on_tokens_changed));
	}
}
