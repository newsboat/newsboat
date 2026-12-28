#include "stflpp.h"

#include <cerrno>
#include <ncurses.h>

#include "exception.h"
#include "logger.h"
#include "utils.h"

namespace newsboat {

/*
 * This is a wrapper around the low-level C functions of STFL.
 * In order to make working with std::string easier, this wrapper
 * was created. This is also useful for logging all stfl-related
 * operations if necessary, and for working around bugs in STFL,
 * especially related to stuff like multithreading fuckups.
 */

Stfl::Form::Form(const std::string& text)
	: f(0)
{
	const auto wtext = utils::str2wstr(text);
	f = stfl_create(wtext.c_str());
	if (!f) {
		throw Exception(errno);
	}
}

Stfl::Form::~Form()
{
	if (f) {
		stfl_free(f);
	}
}

std::string Stfl::Form::run(int timeout)
{
	const auto event = stfl_run(f, timeout);
	if (event != nullptr) {
		return utils::wstr2str(event);
	} else {
		return "";
	}
}

void Stfl::Form::draw_form()
{
	run(-1);
}

void Stfl::Form::recalculate_widget_dimensions()
{
	run(-3);
}

std::string Stfl::Form::convert(std::wstring input)
{
	return utils::wstr2str(input);
}

std::string Stfl::Form::key_to_string(wint_t wch)
{
	switch (wch) {
	case '\r':
	case '\n':
		return "ENTER";
	case ' ':
		return "SPACE";
	case '\t':
		return "TAB";
	case 27:
		return "ESC";
	case 127:
		return "BACKSPACE";
	}
	if (wch < 32) {
		return keyname(wch);
	} else {
		std::wstring key{static_cast<wchar_t>(wch)};
		return convert(key);
	}
}

std::string Stfl::Form::function_key_to_string(wint_t wch)
{
	if (wch >= KEY_F(0) && wch <= KEY_F(63)) {
		return strprintf::fmt("F%u", wch - KEY_F0);
	}
	const std::string name = keyname(wch);
	if (name.substr(0, 4) == "KEY_") {
		// Drop "KEY_" prefix from name
		return name.substr(4);
	} else {
		return name;
	}
}

Event Stfl::Form::wait_for_event(int timeout)
{
	wtimeout(stdscr, timeout == 0 ? -1 : timeout);

	wint_t wch{};
	const auto rc = wget_wch(stdscr, &wch);
	LOG(Level::DEBUG, "wait_for_event: wget_wch: rc: %d, wch: %u", rc, wch);
	Event event;
	if (rc == ERR) {
		event = {"TIMEOUT", std::nullopt};
	} else if (rc == KEY_CODE_YES) {
		event = {function_key_to_string(wch), std::nullopt};
	} else {
		std::optional<std::string> printableCharacter{};
		if (iswprint(wch)) {
			std::wstring key{static_cast<wchar_t>(wch)};
			printableCharacter = convert(key);
		}
		event = {key_to_string(wch), printableCharacter};
	}
	LOG(Level::DEBUG, "wait_for_event: event: %s (printable character: %s)", event.name,
		event.printableCharacter.has_value() ? "yes" : "no");
	return event;
}


std::string Stfl::Form::get(const std::string& name)
{
	const auto wname = utils::str2wstr(name);
	const auto text = stfl_get(f, wname.c_str());
	if (text) {
		return utils::wstr2str(text);
	}
	return "";
}

void Stfl::Form::set(const std::string& name, const std::string& value)
{
	const auto wname = utils::str2wstr(name);
	const auto wvalue = utils::str2wstr(value);
	stfl_set(f, wname.c_str(), wvalue.c_str());
}

std::string Stfl::Form::get_focus()
{
	const auto focus = stfl_get_focus(f);
	if (focus) {
		return utils::wstr2str(focus);
	}
	return "";
}

void Stfl::Form::set_focus(const std::string& name)
{
	const auto wname = utils::str2wstr(name);
	stfl_set_focus(f, wname.c_str());
	LOG(Level::DEBUG, "Stfl::Form::set_focus: %s", name);
}

void Stfl::Form::modify(const std::string& name,
	const std::string& mode,
	const std::string& text)
{
	const auto wname = utils::str2wstr(name);
	const auto wmode = utils::str2wstr(mode);
	const auto wtext = utils::str2wstr(text);
	stfl_modify(f, wname.c_str(), wmode.c_str(), wtext.c_str());
}

void Stfl::reset()
{
	stfl_reset();
}

std::string Stfl::quote(const std::string& text)
{
	const auto wtext = utils::str2wstr(text);
	const auto quoted = stfl_quote(wtext.c_str());
	if (quoted) {
		return utils::wstr2str(quoted);
	}
	return "";
}

std::string Stfl::Form::dump(const std::string& name, const std::string& prefix,
	int focus)
{
	const auto wname = utils::str2wstr(name);
	const auto wprefix = utils::str2wstr(prefix);
	const auto text = stfl_dump(f, wname.c_str(), wprefix.c_str(), focus);
	if (text) {
		return utils::wstr2str(text);
	}
	return "";
}

} // namespace newsboat
