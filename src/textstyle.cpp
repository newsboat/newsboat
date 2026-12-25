#include "textstyle.h"

#include "confighandlerexception.h"

#include "libnewsboat-ffi/src/textstyle.rs.h"

namespace newsboat {

TextStyle::TextStyle(const std::string& fgcolor, const std::string& bgcolor,
	const std::vector<std::string>& attributes)
{
	std::vector<rust::Str> rust_attributes;
	for (const auto& attribute : attributes) {
		rust_attributes.push_back(attribute);
	}

	rust::String output;
	if (!textstyle::bridged::stfl_style_string_from(fgcolor, bgcolor,
			rust::Slice<const rust::Str>(rust_attributes), output)) {
		throw ConfigHandlerException(std::string(output));
	}
	stfl_style_string = std::string(output);
}

std::string TextStyle::get_stfl_style_string() const
{
	return stfl_style_string;
}

} // namespace newsboat
