/**************************************************************************/
/*  modern_theme.h                                                        */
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

#include "scene/resources/theme.h"
#include "scene/theme/ui_design_tokens.h"

class ModernTheme : public Theme {
	GDCLASS(ModernTheme, Theme);

	Ref<UIDesignTokens> tokens;
	bool rebuilding = false;

	void _on_tokens_changed();
	void _populate_from_tokens();

protected:
	static void _bind_methods();

public:
	void set_tokens(const Ref<UIDesignTokens> &p_tokens);
	Ref<UIDesignTokens> get_tokens() const;

	void rebuild();
	void sync_with_system();

	static Ref<ModernTheme> create_preset(
			UIDesignTokens::StylePreset p_preset = UIDesignTokens::STYLE_AUTO,
			UIDesignTokens::ColorMode p_color_mode = UIDesignTokens::COLOR_MODE_AUTO,
			const Color &p_seed_color = Color(0.0f, 0.471f, 0.831f, 1.0f));

	ModernTheme();
	~ModernTheme();
};
