/**************************************************************************/
/*  markdown_edit.cpp                                                     */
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
#include "markdown_edit.h"
#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/os/keyboard.h"
#include "core/os/os.h"
#include "core/string/string_builder.h"
#include "core/string/translation_server.h"
#include "core/string/ustring.h"
#include "scene/theme/theme_db.h"
#include "servers/display/accessibility_server.h"
#include "servers/rendering/rendering_server.h"



/* Auto brace completion */
int MarkdownEdit::_get_auto_brace_pair_open_at_pos(int p_line, int p_col) {
	const String &line = get_line(p_line);
	int caret_col = MIN(p_col, line.length());

	/* Should be fast enough, expecting low amount of pairs... */
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		const String &open_key = auto_brace_completion_pairs[i].open_key;
		if (caret_col < open_key.length()) {
			continue;
		}

		bool is_match = true;
		for (int j = 0; j < open_key.length(); j++) {
			if (line[(caret_col - 1) - j] != open_key[(open_key.length() - 1) - j]) {
				is_match = false;
				break;
			}
		}

		if (is_match) {
			return i;
		}
	}
	return -1;
}

int MarkdownEdit::_get_auto_brace_pair_close_at_pos(int p_line, int p_col) {
	const String &line = get_line(p_line);

	/* Should be fast enough, expecting low amount of pairs... */
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (p_col + auto_brace_completion_pairs[i].close_key.length() > line.length()) {
			continue;
		}

		bool is_match = true;
		for (int j = 0; j < auto_brace_completion_pairs[i].close_key.length(); j++) {
			if (line[p_col + j] != auto_brace_completion_pairs[i].close_key[j]) {
				is_match = false;
				break;
			}
		}

		if (is_match) {
			return i;
		}
	}
	return -1;
}
/* Text manipulation */

// Overridable actions
void MarkdownEdit::_handle_unicode_input_internal(const uint32_t p_unicode, int p_caret) {
	start_action(EditAction::ACTION_TYPING);
	begin_multicaret_edit();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_caret != -1 && p_caret != i) {
			continue;
		}
		if (p_caret == -1 && multicaret_edit_ignore_caret(i)) {
			continue;
		}

		bool had_selection = has_selection(i);
		String selection_text = (had_selection ? get_selected_text(i) : "");

		if (had_selection) {
			delete_selection(i);
		}

		// Remove the old character if in overtype mode and no selection.
		if (is_overtype_mode_enabled() && !had_selection) {
			// Make sure we don't try and remove empty space.
			if (get_caret_column(i) < get_line(get_caret_line(i)).length()) {
				remove_text(get_caret_line(i), get_caret_column(i), get_caret_line(i), get_caret_column(i) + 1);
			}
		}

		const char32_t chr[2] = { (char32_t)p_unicode, 0 };

		if (auto_brace_completion_enabled) {
			int cl = get_caret_line(i);
			int cc = get_caret_column(i);

			if (had_selection) {
				insert_text_at_caret(chr, i);

				String close_key = get_auto_brace_completion_close_key(chr);
				if (!close_key.is_empty()) {
					insert_text_at_caret(selection_text + close_key, i);
					set_caret_column(get_caret_column(i) - 1, i == 0, i);
				}
			} else {
				int caret_move_offset = 1;

				int post_brace_pair = cc < get_line(cl).length() ? _get_auto_brace_pair_close_at_pos(cl, cc) : -1;

				if (cc < get_line(cl).length() && !is_symbol(get_line(cl)[cc])) {
					insert_text_at_caret(chr, i);
				} else if (post_brace_pair != -1 && auto_brace_completion_pairs[post_brace_pair].close_key[0] == chr[0]) {
					caret_move_offset = auto_brace_completion_pairs[post_brace_pair].close_key.length();
				} else {
					insert_text_at_caret(chr, i);

					int pre_brace_pair = _get_auto_brace_pair_open_at_pos(cl, cc + 1);
					if (pre_brace_pair != -1) {
						insert_text_at_caret(auto_brace_completion_pairs[pre_brace_pair].close_key, i);
					}
				}
				set_caret_column(cc + caret_move_offset, i == 0, i);
			}
		} else {
			insert_text_at_caret(chr, i);
		}
	}
	end_multicaret_edit();
	end_action();
}

void MarkdownEdit::_backspace_internal(int p_caret) {
	if (!is_editable()) {
		return;
	}

	if (has_selection(p_caret)) {
		delete_selection(p_caret);
		return;
	}

	begin_complex_operation();
	begin_multicaret_edit();
	for (int i = 0; i < get_caret_count(); i++) {
		if (p_caret != -1 && p_caret != i) {
			continue;
		}
		if (p_caret == -1 && multicaret_edit_ignore_caret(i)) {
			continue;
		}

		int to_line = get_caret_line(i);
		int to_column = get_caret_column(i);

		if (to_column == 0 && to_line == 0) {
			continue;
		}

		// if (to_line > 0 && to_column == 0 && _is_line_hidden(to_line - 1)) {
		// 	unfold_line(to_line - 1);
		// }

		int from_line = to_column > 0 ? to_line : to_line - 1;
		int from_column = 0;
		if (to_column == 0) {
			from_column = get_line(to_line - 1).length();
		} else if (TextEdit::is_caret_mid_grapheme_enabled() || !TextEdit::is_backspace_deletes_composite_character_enabled()) {
			from_column = to_column - 1;
		} else {
			from_column = TextEdit::get_previous_composite_character_column(to_line, to_column);
		}

		merge_gutters(from_line, to_line);

		if (auto_brace_completion_enabled && to_column > 0) {
			int idx = _get_auto_brace_pair_open_at_pos(to_line, to_column);
			if (idx != -1) {
				from_column = to_column - auto_brace_completion_pairs[idx].open_key.length();

				if (_get_auto_brace_pair_close_at_pos(to_line, to_column) == idx) {
					to_column += auto_brace_completion_pairs[idx].close_key.length();
				}
			}
		}

		// For space indentation we need to do a basic unindent if there are no chars to the left, acting the same way as tabs.
		// if (indent_using_spaces && to_column != 0) {
		// 	if (get_first_non_whitespace_column(to_line) >= to_column) {
		// 		from_column = to_column - _calculate_spaces_till_next_left_indent(to_column);
		// 		from_line = to_line;
		// 	}
		// }

		remove_text(from_line, from_column, to_line, to_column);

		set_caret_line(from_line, false, true, -1, i);
		set_caret_column(from_column, i == 0, i);
	}

	end_multicaret_edit();
	end_complex_operation();
}

void MarkdownEdit::_cut_internal(int p_caret) {
	// Overridden to unfold lines.
	_copy_internal(p_caret);

	if (!is_editable()) {
		return;
	}

	if (has_selection(p_caret)) {
		delete_selection(p_caret);
		return;
	}
	if (!is_empty_selection_clipboard_enabled()) {
		return;
	}
	if (p_caret == -1) {
		delete_lines();
	} else {
		//unfold_line(get_caret_line(p_caret));
		remove_line_at(get_caret_line(p_caret));
	}
}

/* Auto brace completion */
void MarkdownEdit::set_auto_brace_completion_enabled(bool p_enabled) {
	auto_brace_completion_enabled = p_enabled;
}

bool MarkdownEdit::is_auto_brace_completion_enabled() const {
	return auto_brace_completion_enabled;
}

void MarkdownEdit::set_highlight_matching_braces_enabled(bool p_enabled) {
	highlight_matching_braces_enabled = p_enabled;
	queue_redraw();
}

bool MarkdownEdit::is_highlight_matching_braces_enabled() const {
	return highlight_matching_braces_enabled;
}

void MarkdownEdit::add_auto_brace_completion_pair(const String &p_open_key, const String &p_close_key/*, const String &key_name, StyleProperty style_type*/) {
	ERR_FAIL_COND_MSG(p_open_key.is_empty(), "auto brace completion open key cannot be empty");
	ERR_FAIL_COND_MSG(p_close_key.is_empty(), "auto brace completion close key cannot be empty");

	for (int i = 0; i < p_open_key.length(); i++) {
		ERR_FAIL_COND_MSG(!is_symbol(p_open_key[i]), "auto brace completion open key must be a symbol");
	}
	for (int i = 0; i < p_close_key.length(); i++) {
		ERR_FAIL_COND_MSG(!is_symbol(p_close_key[i]), "auto brace completion close key must be a symbol");
	}

	int at = 0;
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		ERR_FAIL_COND_MSG(auto_brace_completion_pairs[i].open_key == p_open_key, "auto brace completion open key '" + p_open_key + "' already exists.");
		if (p_open_key.length() < auto_brace_completion_pairs[i].open_key.length()) {
			at++;
		}
	}

	BracePair brace_pair;
	brace_pair.open_key = p_open_key;
	brace_pair.close_key = p_close_key;
    //brace_pair.style_name = key_name;
    //brace_pair.style_type = style_type;
	auto_brace_completion_pairs.insert(at, brace_pair);
}

void MarkdownEdit::set_auto_brace_completion_pairs(const Dictionary &p_auto_brace_completion_pairs) {
	auto_brace_completion_pairs.clear();

	for (const KeyValue<Variant,Variant> &kv : p_auto_brace_completion_pairs) {
		add_auto_brace_completion_pair(kv.key, kv.value);
	}
}

Dictionary MarkdownEdit::get_auto_brace_completion_pairs() const {
	Dictionary brace_pairs;
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		brace_pairs[auto_brace_completion_pairs[i].open_key] = auto_brace_completion_pairs[i].close_key;
	}
	return brace_pairs;
}

bool MarkdownEdit::has_auto_brace_completion_open_key(const String &p_open_key) const {
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (auto_brace_completion_pairs[i].open_key == p_open_key) {
			return true;
		}
	}
	return false;
}

bool MarkdownEdit::has_auto_brace_completion_close_key(const String &p_close_key) const {
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (auto_brace_completion_pairs[i].close_key == p_close_key) {
			return true;
		}
	}
	return false;
}

String MarkdownEdit::get_auto_brace_completion_close_key(const String &p_open_key) const {
	for (int i = 0; i < auto_brace_completion_pairs.size(); i++) {
		if (auto_brace_completion_pairs[i].open_key == p_open_key) {
			return auto_brace_completion_pairs[i].close_key;
		}
	}
	return String();
}

void MarkdownEdit::_notification(int p_what) {
    return;
}


/* Text manipulation */
void MarkdownEdit::move_lines_up() {
	begin_complex_operation();
	begin_multicaret_edit();

	// Move lines up by swapping each line with the one above it.
	Vector<Point2i> line_ranges = get_line_ranges_from_carets();
	for (Point2i line_range : line_ranges) {
		if (line_range.x == 0) {
			continue;
		}
		//unfold_line(line_range.x - 1);
		for (int line = line_range.x; line <= line_range.y; line++) {
			//unfold_line(line);
			swap_lines(line - 1, line);
		}
		// Fix selection if the last one ends at column 0, since it wasn't moved.
		for (int i = 0; i < get_caret_count(); i++) {
			if (has_selection(i) && get_selection_to_column(i) == 0 && get_selection_to_line(i) == line_range.y + 1) {
				if (is_caret_after_selection_origin(i)) {
					set_caret_line(get_caret_line(i) - 1, false, true, -1, i);
				} else {
					set_selection_origin_line(get_selection_origin_line(i) - 1, true, -1, i);
				}
				break;
			}
		}
	}
	adjust_viewport_to_caret();

	end_multicaret_edit();
	end_complex_operation();
}

void MarkdownEdit::move_lines_down() {
	begin_complex_operation();
	begin_multicaret_edit();

	// Move lines down by swapping each line with the one below it.
	Vector<Point2i> line_ranges = get_line_ranges_from_carets();
	// Reverse in case line ranges are adjacent, if the first ends at column 0.
	line_ranges.reverse();
	for (Point2i line_range : line_ranges) {
		if (line_range.y == get_line_count() - 1) {
			continue;
		}
		// Fix selection if the last one ends at column 0, since it won't be moved.
		bool selection_to_line_at_end = false;
		for (int i = 0; i < get_caret_count(); i++) {
			if (has_selection(i) && get_selection_to_column(i) == 0 && get_selection_to_line(i) == line_range.y + 1) {
				selection_to_line_at_end = get_selection_to_line(i) == get_line_count() - 1;
				if (selection_to_line_at_end) {
					break;
				}
				if (is_caret_after_selection_origin(i)) {
					set_caret_line(get_caret_line(i) + 1, false, true, -1, i);
				} else {
					set_selection_origin_line(get_selection_origin_line(i) + 1, true, -1, i);
				}
				break;
			}
		}
		if (selection_to_line_at_end) {
			continue;
		}

		//unfold_line(line_range.y + 1);
		for (int line = line_range.y; line >= line_range.x; line--) {
			//unfold_line(line);
			swap_lines(line + 1, line);
		}
	}
	adjust_viewport_to_caret();

	end_multicaret_edit();
	end_complex_operation();
}

void MarkdownEdit::delete_lines() {
	begin_complex_operation();
	begin_multicaret_edit();

	Vector<Point2i> line_ranges = get_line_ranges_from_carets();
	int line_offset = 0;
	for (Point2i line_range : line_ranges) {
		// Remove last line of range separately to preserve carets.
		//unfold_line(line_range.y + line_offset);
		remove_line_at(line_range.y + line_offset);
		if (line_range.x != line_range.y) {
			remove_text(line_range.x + line_offset, 0, line_range.y + line_offset, 0);
		}
		line_offset += line_range.x - line_range.y - 1;
	}

	// Deselect all.
	deselect();

	end_multicaret_edit();
	end_complex_operation();
}

void MarkdownEdit::join_lines(const String &p_line_ending) {
	ERR_FAIL_COND_MSG(p_line_ending.contains_char('\n'), "Cannot join lines with a newline.");

	begin_complex_operation();
	begin_multicaret_edit();

	Vector<Point2i> line_ranges = get_line_ranges_from_carets();
	int line_offset = 0;
	for (const Point2i &line_range : line_ranges) {
		for (int32_t line_index = line_range.x; line_index <= line_range.y; line_index++) {
			int32_t real_line = line_index + line_offset;
			if (real_line + 1 >= get_line_count()) {
				break;
			}
			//unfold_line(real_line);
			String line = get_line(real_line);
			int line_length = line.length();
			int next_line_leading_whitespace_length = get_first_non_whitespace_column(real_line + 1);
			int next_line_length = get_line(real_line + 1).length();
			int corrected_line_length = line_length - 1;
			for (; corrected_line_length >= 0; corrected_line_length--) {
				if (!is_whitespace(line[corrected_line_length])) {
					break;
				}
			}
			corrected_line_length++;
			remove_text(real_line, corrected_line_length, real_line + 1, next_line_leading_whitespace_length);
			if (next_line_leading_whitespace_length != next_line_length && corrected_line_length != 0) {
				insert_text(p_line_ending, real_line, corrected_line_length);
			}
			line_offset--;
		}
	}

	end_multicaret_edit();
	end_complex_operation();
}

void MarkdownEdit::duplicate_selection() {
	begin_complex_operation();
	begin_multicaret_edit();

	// Duplicate lines from carets without selections first.
	for (int i = 0; i < get_caret_count(); i++) {
		if (multicaret_edit_ignore_caret(i)) {
			continue;
		}
		for (int l = get_selection_from_line(i); l <= get_selection_to_line(i); l++) {
			//unfold_line(l);
		}
		if (has_selection(i)) {
			continue;
		}

		String text_to_insert = get_line(get_caret_line(i)) + "\n";
		// Insert new text before the line, so the caret is on the second one.
		insert_text(text_to_insert, get_caret_line(i), 0);
	}

	// Duplicate selections.
	for (int i = 0; i < get_caret_count(); i++) {
		if (multicaret_edit_ignore_caret(i)) {
			continue;
		}
		if (!has_selection(i)) {
			continue;
		}

		// Insert new text before the selection, so the caret is on the second one.
		insert_text(get_selected_text(i), get_selection_from_line(i), get_selection_from_column(i));
	}

	end_multicaret_edit();
	end_complex_operation();
}

void MarkdownEdit::duplicate_lines() {
	begin_complex_operation();
	begin_multicaret_edit();

	Vector<Point2i> line_ranges = get_line_ranges_from_carets(false, false);
	int line_offset = 0;
	for (Point2i line_range : line_ranges) {
		// The text that will be inserted. All lines in one string.
		String text_to_insert;

		for (int i = line_range.x + line_offset; i <= line_range.y + line_offset; i++) {
			text_to_insert += get_line(i) + "\n";
			//unfold_line(i);
		}

		// Insert new text before the line.
		insert_text(text_to_insert, line_range.x + line_offset, 0);
		line_offset += line_range.y - line_range.x + 1;
	}

	end_multicaret_edit();
	end_complex_operation();
}


void MarkdownEdit::_bind_methods() {
	/* Auto brace completion */
	ClassDB::bind_method(D_METHOD("set_auto_brace_completion_enabled", "enable"), &MarkdownEdit::set_auto_brace_completion_enabled);
	ClassDB::bind_method(D_METHOD("is_auto_brace_completion_enabled"), &MarkdownEdit::is_auto_brace_completion_enabled);

	ClassDB::bind_method(D_METHOD("set_highlight_matching_braces_enabled", "enable"), &MarkdownEdit::set_highlight_matching_braces_enabled);
	ClassDB::bind_method(D_METHOD("is_highlight_matching_braces_enabled"), &MarkdownEdit::is_highlight_matching_braces_enabled);

	ClassDB::bind_method(D_METHOD("add_auto_brace_completion_pair", "start_key", "end_key"), &MarkdownEdit::add_auto_brace_completion_pair);
	ClassDB::bind_method(D_METHOD("set_auto_brace_completion_pairs", "pairs"), &MarkdownEdit::set_auto_brace_completion_pairs);
	ClassDB::bind_method(D_METHOD("get_auto_brace_completion_pairs"), &MarkdownEdit::get_auto_brace_completion_pairs);

	ClassDB::bind_method(D_METHOD("has_auto_brace_completion_open_key", "open_key"), &MarkdownEdit::has_auto_brace_completion_open_key);
	ClassDB::bind_method(D_METHOD("has_auto_brace_completion_close_key", "close_key"), &MarkdownEdit::has_auto_brace_completion_close_key);

	ClassDB::bind_method(D_METHOD("get_auto_brace_completion_close_key", "open_key"), &MarkdownEdit::get_auto_brace_completion_close_key);


	ADD_GROUP("Auto Brace Completion", "auto_brace_completion_");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_brace_completion_enabled", PROPERTY_HINT_GROUP_ENABLE), "set_auto_brace_completion_enabled", "is_auto_brace_completion_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_brace_completion_highlight_matching"), "set_highlight_matching_braces_enabled", "is_highlight_matching_braces_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "auto_brace_completion_pairs", PROPERTY_HINT_TYPE_STRING, "String;String"), "set_auto_brace_completion_pairs", "get_auto_brace_completion_pairs");

	
}

MarkdownEdit::MarkdownEdit()
{
    return;
}