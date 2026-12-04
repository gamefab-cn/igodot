/**************************************************************************/
/*  test_modern_ui.cpp                                                    */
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

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_modern_ui)

#include "scene/gui/constrained_container.h"
#include "scene/gui/control.h"
#include "scene/gui/flex_container.h"
#include "scene/gui/segmented_control.h"
#include "scene/gui/surface_panel.h"
#include "scene/gui/switch_button.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/theme/modern_theme.h"
#include "scene/theme/ui_design_tokens.h"

namespace TestModernUI {

TEST_CASE("[UIDesignTokens] Contrast ratio and palette accessibility") {
	CHECK(Math::is_equal_approx(UIDesignTokens::compute_contrast_ratio(Color(1, 1, 1), Color(0, 0, 0)), 21.0f, 0.05f));
	CHECK(Math::is_equal_approx(UIDesignTokens::compute_contrast_ratio(Color(0.5, 0.5, 0.5), Color(0.5, 0.5, 0.5)), 1.0f, 0.01f));

	const UIDesignTokens::StylePreset presets[] = {
		UIDesignTokens::STYLE_FLUENT,
		UIDesignTokens::STYLE_MACOS,
		UIDesignTokens::STYLE_MATERIAL3,
	};
	const UIDesignTokens::ColorMode modes[] = {
		UIDesignTokens::COLOR_MODE_LIGHT,
		UIDesignTokens::COLOR_MODE_DARK,
	};

	for (UIDesignTokens::StylePreset preset : presets) {
		for (UIDesignTokens::ColorMode mode : modes) {
			Ref<UIDesignTokens> tokens;
			tokens.instantiate();
			tokens->set_follow_system_accent(false);
			tokens->set_style_preset(preset);
			tokens->set_color_mode(mode);
			tokens->set_seed_color(Color(0.0f, 0.471f, 0.831f));

			const Color text = tokens->get_color(UIDesignTokens::COLOR_TEXT_PRIMARY);
			const Color surface = tokens->get_color(UIDesignTokens::COLOR_SURFACE_BASE);
			CHECK(UIDesignTokens::compute_contrast_ratio(text, surface) >= 7.0f);

			const Color on_primary = tokens->get_color(UIDesignTokens::COLOR_ON_PRIMARY);
			const Color primary = tokens->get_color(UIDesignTokens::COLOR_PRIMARY);
			CHECK(UIDesignTokens::compute_contrast_ratio(on_primary, primary) >= 4.5f);
		}
	}

	Ref<UIDesignTokens> density_tokens;
	density_tokens.instantiate();
	density_tokens->set_density(UIDesignTokens::DENSITY_COMPACT);
	const int compact_h = density_tokens->get_control_height();
	density_tokens->set_density(UIDesignTokens::DENSITY_STANDARD);
	const int standard_h = density_tokens->get_control_height();
	density_tokens->set_density(UIDesignTokens::DENSITY_COMFORTABLE);
	const int comfortable_h = density_tokens->get_control_height();
	CHECK(compact_h < standard_h);
	CHECK(standard_h < comfortable_h);
}

TEST_CASE("[ModernTheme] Preset generation and reactive token updates") {
	Ref<ModernTheme> theme = ModernTheme::create_preset(UIDesignTokens::STYLE_FLUENT, UIDesignTokens::COLOR_MODE_DARK);
	REQUIRE(theme.is_valid());
	REQUIRE(theme->get_tokens().is_valid());

	CHECK(theme->has_stylebox("normal", "Button"));
	CHECK(theme->has_stylebox("normal", "PrimaryButton"));
	CHECK(theme->has_stylebox("normal", "TonalButton"));
	CHECK(theme->has_stylebox("panel", "CardPanel"));
	CHECK(theme->has_stylebox("surface_elevated", "SurfacePanel"));
	CHECK(theme->has_color("track_on_color", "SwitchButton"));
	CHECK(theme->has_stylebox("segment_selected", "SegmentedControl"));
	CHECK(theme->get_type_variation_base("PrimaryButton") == StringName("Button"));
	CHECK(theme->get_type_variation_base("TitleLarge") == StringName("Label"));

	const Color dark_text = theme->get_color("font_color", "Label");
	theme->get_tokens()->set_color_mode(UIDesignTokens::COLOR_MODE_LIGHT);
	const Color light_text = theme->get_color("font_color", "Label");
	CHECK(dark_text != light_text);
}

TEST_CASE("[SceneTree][ConstrainedContainer] Max width constraint, centering, and padding") {
	ConstrainedContainer *container = memnew(ConstrainedContainer);
	Window *root = SceneTree::get_singleton()->get_root();
	root->add_child(container);

	Control *child = memnew(Control);
	child->set_custom_minimum_size(Size2(100, 40));
	container->add_child(child);

	container->set_max_content_size(Size2(400, -1));
	container->set_padding_all(20);
	container->set_horizontal_alignment(ConstrainedContainer::ALIGNMENT_CENTER);
	container->set_vertical_alignment(ConstrainedContainer::ALIGNMENT_FILL);
	container->set_size(Size2(800, 200));

	SceneTree::get_singleton()->process(0);

	CHECK(child->get_size().is_equal_approx(Size2(400, 160)));
	CHECK(child->get_position().is_equal_approx(Point2(200, 20)));

	memdelete(child);
	memdelete(container);
}

TEST_CASE("[SceneTree][FlexContainer] SpaceBetween, stretch ratio, and wrap") {
	FlexContainer *flex = memnew(FlexContainer);
	Window *root = SceneTree::get_singleton()->get_root();
	root->add_child(flex);

	Control *c1 = memnew(Control);
	Control *c2 = memnew(Control);
	c1->set_custom_minimum_size(Size2(60, 30));
	c2->set_custom_minimum_size(Size2(60, 30));
	flex->add_child(c1);
	flex->add_child(c2);

	flex->set_direction(FlexContainer::DIRECTION_ROW);
	flex->set_main_axis_alignment(FlexContainer::MAIN_AXIS_SPACE_BETWEEN);
	flex->set_cross_axis_alignment(FlexContainer::CROSS_AXIS_CENTER);
	flex->set_main_gap(0);
	flex->set_size(Size2(300, 100));

	SceneTree::get_singleton()->process(0);

	CHECK(c1->get_position().is_equal_approx(Point2(0, 35)));
	CHECK(c2->get_position().is_equal_approx(Point2(240, 35)));

	// Test proportional stretch_ratio (1:2).
	c1->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	c2->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	c1->set_stretch_ratio(1.0f);
	c2->set_stretch_ratio(2.0f);
	SceneTree::get_singleton()->process(0);

	// Base min = 60 + 60 = 120, remaining = 180 -> +60 (120) and +120 (180).
	CHECK(c1->get_size().width == doctest::Approx(120.0f));
	CHECK(c2->get_size().width == doctest::Approx(180.0f));

	// Test wrap onto second line.
	c1->set_h_size_flags(Control::SIZE_FILL);
	c2->set_h_size_flags(Control::SIZE_FILL);
	flex->set_wrap(true);
	flex->set_main_axis_alignment(FlexContainer::MAIN_AXIS_START);
	flex->set_cross_axis_alignment(FlexContainer::CROSS_AXIS_START);
	flex->set_cross_gap(10);
	flex->set_size(Size2(100, 200));
	SceneTree::get_singleton()->process(0);

	CHECK(c1->get_position().is_equal_approx(Point2(0, 0)));
	CHECK(c2->get_position().is_equal_approx(Point2(0, 40)));

	memdelete(c2);
	memdelete(c1);
	memdelete(flex);
}

TEST_CASE("[SceneTree][ModernControls] SurfacePanel, SwitchButton, and SegmentedControl") {
	Window *root = SceneTree::get_singleton()->get_root();

	// SurfacePanel
	SurfacePanel *panel = memnew(SurfacePanel);
	root->add_child(panel);
	panel->set_surface_variant(SurfacePanel::SURFACE_ELEVATED);
	panel->set_padding_all(16);
	Control *inner = memnew(Control);
	inner->set_custom_minimum_size(Size2(50, 20));
	panel->add_child(inner);
	panel->set_size(Size2(200, 100));
	SceneTree::get_singleton()->process(0);
	CHECK(panel->get_minimum_size().width >= 82.0f);
	CHECK(inner->get_position().x >= 16.0f);
	memdelete(inner);
	memdelete(panel);

	// SwitchButton
	SwitchButton *sw = memnew(SwitchButton("Dark Mode"));
	root->add_child(sw);
	CHECK(sw->is_toggle_mode());
	sw->set_animate(false);
	sw->set_pressed(true);
	CHECK(sw->is_pressed());
	CHECK(Math::is_equal_approx(sw->get_thumb_progress(), 1.0f));
	sw->set_pressed(false);
	CHECK(Math::is_equal_approx(sw->get_thumb_progress(), 0.0f));
	memdelete(sw);

	// SegmentedControl
	SegmentedControl *seg = memnew(SegmentedControl);
	root->add_child(seg);
	seg->add_segment("Day");
	seg->add_segment("Week");
	seg->add_segment("Month");
	CHECK(seg->get_segment_count() == 3);
	CHECK(seg->get_selected_index() == 0);
	seg->set_selected_index(2);
	CHECK(seg->get_selected_index() == 2);
	CHECK(seg->is_segment_selected(2));
	CHECK_FALSE(seg->is_segment_selected(0));

	seg->set_multi_select(true);
	seg->set_segment_selected(0, true);
	PackedInt32Array selected = seg->get_selected_indices();
	CHECK(selected.size() == 2);
	memdelete(seg);
}

} // namespace TestModernUI
