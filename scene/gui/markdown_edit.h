/**************************************************************************/
/*  markdown_edit.h                                                       */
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

#include "core/templates/hash_set.h"
#include "scene/gui/rich_text_document.h"
#include "scene/gui/text_edit.h"

class MarkdownEdit : public TextEdit {
    GDCLASS(MarkdownEdit, TextEdit);

public: 
    //CE - Formatting Completion Kind
    //For enums 
protected: 

    void _notification(int p_what); //idk what this does fully tbh
	static void _bind_methods(); //put all the functions and properties here so they can be used

	/* Text manipulation */

	// Overridable actions
	virtual void _handle_unicode_input_internal(const uint32_t p_unicode, int p_caret) override;
	virtual void _backspace_internal(int p_caret) override;
	virtual void _cut_internal(int p_caret) override;
private: 

    //From RichText Edit
    	enum StyleProperty {
		STYLE_PROPERTY_BOLD,
		STYLE_PROPERTY_ITALIC,
		STYLE_PROPERTY_UNDERLINE,
		STYLE_PROPERTY_STRIKETHROUGH,
		STYLE_PROPERTY_OVERLINE,
		STYLE_PROPERTY_COLOR,
		STYLE_PROPERTY_CLEAR_COLOR,
		STYLE_PROPERTY_BG_COLOR,
		STYLE_PROPERTY_CLEAR_BG_COLOR,
		STYLE_PROPERTY_OUTLINE_COLOR,
		STYLE_PROPERTY_CLEAR_OUTLINE_COLOR,
		STYLE_PROPERTY_OUTLINE_SIZE,
		STYLE_PROPERTY_CLEAR_OUTLINE_SIZE,
		STYLE_PROPERTY_FONT_SIZE,
		STYLE_PROPERTY_CLEAR_FONT_SIZE,
		STYLE_PROPERTY_FONT,
		STYLE_PROPERTY_CLEAR_FONT,
		STYLE_PROPERTY_URL,
		STYLE_PROPERTY_CLEAR_URL,
		STYLE_PROPERTY_URL_TOOLTIP,
		STYLE_PROPERTY_CLEAR_URL_TOOLTIP,
		STYLE_PROPERTY_URL_VISITED,
		STYLE_PROPERTY_CLEAR_URL_VISITED,
		STYLE_PROPERTY_CODE,
		STYLE_PROPERTY_BLOCK_TAG,
	};
    //CE - Brace Pair struct, 
    MarkdownEdit();
	//oid _notification(int p_what);

    //Code Edit
    /* Auto brace completion */
	bool auto_brace_completion_enabled = false;
	bool highlight_matching_braces_enabled = true;

	/* BracePair open_key must be uniquie and ordered by length. */
	struct BracePair {
        //String style_name = "";
		String open_key = "";
		String close_key = "";
        //StyleProperty style_type = STYLE_PROPERTY_BOLD;
	};
	Vector<BracePair> auto_brace_completion_pairs;

	int _get_auto_brace_pair_open_at_pos(int p_line, int p_col);
	int _get_auto_brace_pair_close_at_pos(int p_line, int p_col);
public:
    //Code Edit
    /* Auto brace completion */
	void set_auto_brace_completion_enabled(bool p_enabled);
	bool is_auto_brace_completion_enabled() const;

	void set_highlight_matching_braces_enabled(bool p_enabled);
	bool is_highlight_matching_braces_enabled() const;

	void add_auto_brace_completion_pair(const String &p_open_key, const String &p_close_key/*, const String &key_name, StyleProperty style_type*/);
	void set_auto_brace_completion_pairs(const Dictionary &p_auto_brace_completion_pairs);
	Dictionary get_auto_brace_completion_pairs() const;

	bool has_auto_brace_completion_open_key(const String &p_open_key) const;
	bool has_auto_brace_completion_close_key(const String &p_close_key) const;

	String get_auto_brace_completion_close_key(const String &p_open_key) const;

	/* Text manipulation */
	void move_lines_up();
	void move_lines_down();
	void delete_lines();
	void join_lines(const String &p_line_ending = " ");
	void duplicate_selection();
	void duplicate_lines();
};

//insert style span with markdown keywords