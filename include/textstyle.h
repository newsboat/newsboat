#ifndef NEWSBOAT_TEXTSTYLE_H_
#define NEWSBOAT_TEXTSTYLE_H_

#include <string>
#include <vector>

namespace newsboat {

class TextStyle {
public:
	TextStyle(const std::string& fgcolor, const std::string& bgcolor,
		const std::vector<std::string>& attributes);

	std::string get_stfl_style_string() const;

private:
	std::string stfl_style_string;
};

} // namespace newsboat

#endif /* NEWSBOAT_TEXTSTYLE_H_ */
