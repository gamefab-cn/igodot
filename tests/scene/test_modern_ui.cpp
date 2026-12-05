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

#include "scene/animation/ui_animator.h"
#include "scene/animation/ui_spring.h"
#include "scene/gui/badge_label.h"
#include "scene/gui/command_palette.h"
#include "scene/gui/constrained_container.h"
#include "scene/gui/control.h"
#include "scene/gui/drawer_container.h"
#include "scene/gui/flex_container.h"
#include "scene/gui/label.h"
#include "scene/gui/navigation_rail.h"
#include "scene/gui/page_stack_container.h"
#include "scene/gui/segmented_control.h"
#include "scene/gui/surface_panel.h"
#include "scene/gui/switch_button.h"
#include "scene/gui/toast_overlay.h"
#include "scene/gui/virtual_list_container.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/resources/style_box_flat.h"
#include "scene/theme/modern_theme.h"
#include "scene/theme/ui_design_tokens.h"
#include "scene/theme/ui_state_store.h"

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

TEST_CASE("[SceneTree][VirtualListContainer] Virtualized range and node pooling") {
	Window *root = SceneTree::get_singleton()->get_root();
	VirtualListContainer *list = memnew(VirtualListContainer);
	root->add_child(list);

	list->set_size(Size2(400, 200));
	list->set_item_height(40.0f);
	list->set_item_gap(0);
	list->set_overscan(1);
	list->set_item_count(10000);

	// Visible rows for height 200 / 40 = 5 rows (+1 overscan -> rows 0..6).
	const Vector2i range0 = list->get_visible_range();
	CHECK(range0.x == 0);
	CHECK(range0.y <= 10);

	// Scroll to index 5000 and verify range advances while staying bounded.
	list->scroll_to_index(5000);
	const Vector2i range5000 = list->get_visible_range();
	CHECK(range5000.x <= 5000);
	CHECK(range5000.y >= 5000);
	CHECK((range5000.y - range5000.x) < 15);

	// Grid mode with 2 columns.
	list->set_columns(2);
	list->scroll_to_index(0);
	const Vector2i grid_range = list->get_visible_range();
	CHECK(grid_range.x == 0);
	CHECK(grid_range.y < 25);

	memdelete(list);
}

TEST_CASE("[SceneTree][Phase2Controls] NavigationRail, BadgeLabel, DrawerContainer, ToastOverlay") {
	Window *root = SceneTree::get_singleton()->get_root();

	// ModernTheme includes Phase 2 control definitions.
	Ref<ModernTheme> theme = ModernTheme::create_preset(UIDesignTokens::STYLE_MACOS, UIDesignTokens::COLOR_MODE_DARK);
	CHECK(theme->has_stylebox("panel", "NavigationRail"));
	CHECK(theme->has_color("primary_bg", "BadgeLabel"));
	CHECK(theme->has_stylebox("panel", "DrawerContainer"));
	CHECK(theme->has_stylebox("panel", "ToastOverlay"));

	// NavigationRail
	NavigationRail *rail = memnew(NavigationRail);
	root->add_child(rail);
	rail->add_item("Home");
	rail->add_item("Inbox", Ref<Texture2D>(), "3");
	rail->add_item("Settings");
	CHECK(rail->get_item_count() == 3);
	CHECK(rail->get_selected_index() == 0);
	CHECK(rail->get_item_badge(1) == "3");
	const float collapsed_w = rail->get_minimum_size().width;
	rail->set_expanded(true);
	const float expanded_w = rail->get_minimum_size().width;
	CHECK(expanded_w > collapsed_w);
	rail->set_selected_index(2);
	CHECK(rail->get_selected_index() == 2);
	memdelete(rail);

	// BadgeLabel
	BadgeLabel *badge = memnew(BadgeLabel("Beta"));
	root->add_child(badge);
	badge->set_variant(BadgeLabel::BADGE_PRIMARY);
	const float w_normal = badge->get_minimum_size().width;
	badge->set_closable(true);
	const float w_closable = badge->get_minimum_size().width;
	CHECK(w_closable > w_normal);
	memdelete(badge);

	// DrawerContainer
	DrawerContainer *drawer = memnew(DrawerContainer);
	root->add_child(drawer);
	drawer->set_size(Size2(800, 600));
	drawer->set_drawer_size(300.0f);
	drawer->set_animate(false);
	drawer->set_side(DrawerContainer::DRAWER_RIGHT);
	CHECK_FALSE(drawer->is_open());
	CHECK(Math::is_equal_approx(drawer->get_open_progress(), 0.0f));
	drawer->open_drawer();
	CHECK(drawer->is_open());
	CHECK(Math::is_equal_approx(drawer->get_open_progress(), 1.0f));
	CHECK(drawer->get_drawer_rect().is_equal_approx(Rect2(500, 0, 300, 600)));
	drawer->close_drawer();
	CHECK_FALSE(drawer->is_open());
	memdelete(drawer);

	// ToastOverlay
	ToastOverlay *toasts = memnew(ToastOverlay);
	root->add_child(toasts);
	toasts->set_max_visible(3);
	const int t1 = toasts->show_toast("Saved", ToastOverlay::TOAST_SUCCESS, 3.0f, "Done");
	const int t2 = toasts->show_toast("Warning", ToastOverlay::TOAST_WARNING);
	const int t3 = toasts->show_toast("Info", ToastOverlay::TOAST_INFO);
	CHECK(toasts->get_active_toast_count() == 3);
	CHECK(t1 < t2);
	CHECK(t2 < t3);
	// Exceeding max_visible evicts oldest.
	toasts->show_toast("Fourth", ToastOverlay::TOAST_DANGER);
	CHECK(toasts->get_active_toast_count() == 3);
	toasts->clear_toasts();
	CHECK(toasts->get_active_toast_count() == 0);
	memdelete(toasts);
}

TEST_CASE("[SceneTree][Phase3] PageStackContainer, CommandPalette, and UIStateStore") {
	Window *root = SceneTree::get_singleton()->get_root();

	// ModernTheme includes CommandPalette style.
	Ref<ModernTheme> theme = ModernTheme::create_preset(UIDesignTokens::STYLE_FLUENT, UIDesignTokens::COLOR_MODE_DARK);
	CHECK(theme->has_stylebox("panel", "CommandPalette"));
	CHECK(theme->has_stylebox("item_selected", "CommandPalette"));

	// PageStackContainer
	PageStackContainer *stack = memnew(PageStackContainer);
	root->add_child(stack);
	stack->set_transition_type(PageStackContainer::TRANSITION_NONE);
	stack->set_free_popped_pages(false);
	stack->set_size(Size2(640, 480));

	Control *p1 = memnew(Control);
	Control *p2 = memnew(Control);
	Control *p3 = memnew(Control);
	stack->push_page(p1);
	CHECK(stack->get_stack_depth() == 1);
	CHECK_FALSE(stack->can_pop());
	CHECK(stack->get_current_page() == p1);

	stack->push_page(p2);
	stack->push_page(p3);
	CHECK(stack->get_stack_depth() == 3);
	CHECK(stack->can_pop());
	CHECK(stack->get_current_page() == p3);
	CHECK(p3->is_visible());
	CHECK_FALSE(p1->is_visible());

	Control *popped = stack->pop_page();
	CHECK(popped == p3);
	CHECK(stack->get_stack_depth() == 2);
	CHECK(stack->get_current_page() == p2);

	stack->pop_to_root();
	CHECK(stack->get_stack_depth() == 1);
	CHECK(stack->get_current_page() == p1);

	memdelete(p3);
	memdelete(p2);
	memdelete(p1);
	memdelete(stack);

	// CommandPalette
	CommandPalette *palette = memnew(CommandPalette);
	root->add_child(palette);
	palette->set_size(Size2(800, 600));
	palette->register_command("file.open", "Open File", "File", "Ctrl+O");
	palette->register_command("file.save", "Save Document", "File", "Ctrl+S");
	palette->register_command("view.theme", "Toggle Dark Theme", "View", "Ctrl+T");
	CHECK(palette->get_command_count() == 3);

	palette->open_palette();
	CHECK(palette->is_palette_open());
	CHECK(palette->get_filtered_count() == 3);

	palette->set_search_text("save");
	CHECK(palette->get_filtered_count() == 1);
	CHECK(palette->get_filtered_command_id(0) == "file.save");

	// Fuzzy subsequence match ("tdt" -> "Toggle Dark Theme").
	palette->set_search_text("tdt");
	CHECK(palette->get_filtered_count() == 1);
	CHECK(palette->get_filtered_command_id(0) == "view.theme");

	CHECK(palette->execute_selected());
	CHECK_FALSE(palette->is_palette_open());
	memdelete(palette);

	// UIStateStore reactive property binding & batching
	Ref<UIStateStore> store;
	store.instantiate();

	Label *lbl = memnew(Label);
	SwitchButton *sw = memnew(SwitchButton);
	root->add_child(lbl);
	root->add_child(sw);

	store->set_state("title", "Initial");
	store->bind_property("title", lbl, NodePath("text"));
	CHECK(lbl->get_text() == "Initial");

	store->set_state("title", "Updated");
	CHECK(lbl->get_text() == "Updated");

	store->bind_property("dark_mode", sw, NodePath("button_pressed"));
	store->begin_batch();
	store->set_state("dark_mode", true);
	store->set_state("title", "Batched");
	// Still deferred while batching.
	CHECK(lbl->get_text() == "Updated");
	store->end_batch();
	CHECK(lbl->get_text() == "Batched");
	CHECK(sw->is_pressed());

	store->unbind_object(lbl);
	store->set_state("title", "Detached");
	CHECK(lbl->get_text() == "Batched");

	memdelete(sw);
	memdelete(lbl);
}

TEST_CASE("[SceneTree][Phase4] StyleBoxFlat gradient, SurfacePanel rounded clip, and ModernTheme system sync") {
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	CHECK_FALSE(sb->is_bg_gradient_enabled());
	sb->set_bg_color(Color(0.1f, 0.4f, 0.9f, 1.0f));
	sb->set_bg_gradient_enabled(true);
	sb->set_bg_gradient_color_end(Color(0.5f, 0.2f, 0.8f, 1.0f));
	sb->set_bg_gradient_angle(135.0f);
	CHECK(sb->is_bg_gradient_enabled());
	CHECK(sb->get_bg_gradient_color_end().is_equal_approx(Color(0.5f, 0.2f, 0.8f, 1.0f)));
	CHECK(Math::is_equal_approx(sb->get_bg_gradient_angle(), (real_t)135.0));

	Window *root = SceneTree::get_singleton()->get_root();
	SurfacePanel *card = memnew(SurfacePanel);
	root->add_child(card);
	CHECK_FALSE(card->is_clip_rounded());
	CHECK(card->get_clip_children_mode() == CanvasItem::CLIP_CHILDREN_DISABLED);
	card->set_clip_rounded(true);
	CHECK(card->is_clip_rounded());
	CHECK(card->get_clip_children_mode() == CanvasItem::CLIP_CHILDREN_AND_DRAW);
	card->set_clip_rounded(false);
	CHECK(card->get_clip_children_mode() == CanvasItem::CLIP_CHILDREN_DISABLED);
	memdelete(card);

	Ref<ModernTheme> theme = ModernTheme::create_preset(UIDesignTokens::STYLE_AUTO, UIDesignTokens::COLOR_MODE_AUTO);
	theme->sync_with_system();
	CHECK(theme->has_stylebox("normal", "Button"));
}

TEST_CASE("[UISpring] Analytical spring regimes, deceleration, rubber-band, and cubic bezier") {
	// Critically damped (Smooth): converges without overshoot.
	Ref<UISpring> smooth = UISpring::create_preset(UISpring::PRESET_SMOOTH);
	float v = 0.0f;
	float vel = 0.0f;
	float max_v = 0.0f;
	bool settled = false;
	for (int i = 0; i < 180; i++) {
		settled = smooth->step_scalar(v, vel, 100.0f, 1.0f / 60.0f);
		max_v = MAX(max_v, v);
		if (settled) {
			break;
		}
	}
	CHECK(settled);
	CHECK(Math::is_equal_approx(v, 100.0f, 0.01f));
	CHECK(max_v <= 100.05f);

	// Underdamped (Bouncy): overshoots target then settles.
	Ref<UISpring> bouncy = UISpring::create_preset(UISpring::PRESET_BOUNCY);
	v = 0.0f;
	vel = 0.0f;
	max_v = 0.0f;
	settled = false;
	for (int i = 0; i < 240; i++) {
		settled = bouncy->step_scalar(v, vel, 100.0f, 1.0f / 60.0f);
		max_v = MAX(max_v, v);
		if (settled) {
			break;
		}
	}
	CHECK(settled);
	CHECK(max_v > 102.0f);
	CHECK(Math::is_equal_approx(v, 100.0f, 0.01f));

	// Overdamped: converges smoothly.
	Ref<UISpring> over;
	over.instantiate(0.35f, 1.4f, 1.0f);
	v = 0.0f;
	vel = 0.0f;
	settled = false;
	for (int i = 0; i < 300; i++) {
		settled = over->step_scalar(v, vel, 100.0f, 1.0f / 60.0f);
		if (settled) {
			break;
		}
	}
	CHECK(settled);
	CHECK(Math::is_equal_approx(v, 100.0f, 0.01f));

	// Fluid Interfaces deceleration & rubber-banding.
	CHECK(UISpring::project_deceleration(1000.0f, 0.998f) == doctest::Approx(499.0f));
	const float rb = UISpring::rubber_band(200.0f, 400.0f, 0.55f);
	CHECK(rb > 0.0f);
	CHECK(rb < 200.0f);
	CHECK(Math::is_equal_approx(UISpring::rubber_band(-200.0f, 400.0f, 0.55f), -rb));

	// Cubic bezier endpoints and monotonicity.
	CHECK(Math::is_equal_approx(UISpring::eval_cubic_bezier(0.0f), 0.0f));
	CHECK(Math::is_equal_approx(UISpring::eval_cubic_bezier(1.0f), 1.0f));
	CHECK(UISpring::eval_cubic_bezier(0.5f) > 0.5f);
}

TEST_CASE("[SceneTree][UIAnimator] Interruptible spring retargeting, easing, and press_scale") {
	Window *root = SceneTree::get_singleton()->get_root();
	UIAnimator *anim = UIAnimator::get_singleton();
	REQUIRE(anim != nullptr);
	anim->stop_all();

	Control *ctrl = memnew(Control);
	ctrl->set_size(Size2(120, 40));
	ctrl->set_position(Vector2(0, 0));
	root->add_child(ctrl);

	// Spring animation + mid-flight retargeting preserves single track.
	anim->spring_to_preset(ctrl, NodePath("position"), Vector2(200, 0), UISpring::PRESET_SNAPPY);
	CHECK(anim->is_animating(ctrl, NodePath("position")));
	CHECK(anim->get_active_track_count() == 1);

	for (int i = 0; i < 6; i++) {
		anim->step(1.0f / 60.0f);
	}
	CHECK(ctrl->get_position().x > 10.0f);
	CHECK(ctrl->get_position().x < 200.0f);

	// Retarget back to (0, 0) mid-flight.
	anim->spring_to_preset(ctrl, NodePath("position"), Vector2(0, 0), UISpring::PRESET_SMOOTH);
	CHECK(anim->get_active_track_count() == 1);
	for (int i = 0; i < 180; i++) {
		anim->step(1.0f / 60.0f);
	}
	CHECK(ctrl->get_position().is_equal_approx(Vector2(0, 0)));
	CHECK_FALSE(anim->is_animating(ctrl, NodePath("position")));

	// Press scale auto-centers pivot and animates scale.
	anim->press_scale(ctrl, true, 0.94f);
	CHECK(ctrl->get_pivot_offset().is_equal_approx(Vector2(60, 20)));
	for (int i = 0; i < 120; i++) {
		anim->step(1.0f / 60.0f);
	}
	CHECK(ctrl->get_scale().is_equal_approx(Vector2(0.94f, 0.94f)));

	// Ease Color animation.
	anim->ease_to(ctrl, NodePath("modulate"), Color(1, 1, 1, 0.5f), 0.2f);
	for (int i = 0; i < 20; i++) {
		anim->step(1.0f / 60.0f);
	}
	CHECK(Math::is_equal_approx(ctrl->get_modulate().a, 0.5f, 0.01f));

	anim->stop_all();
	memdelete(ctrl);
}

} // namespace TestModernUI




