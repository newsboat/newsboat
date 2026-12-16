#ifndef NEWSBOAT_STRPRINTF_H_
#define NEWSBOAT_STRPRINTF_H_

#include <climits>
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "filepath.h"

namespace newsboat {

namespace strprintf {
namespace detail {
template<typename T, typename... Args>
std::string fmt_impl(std::string_view format, const T& argument,
	const Args& ... args);
}

std::pair<std::string, std::string> split_format(
	std::string_view printf_format);

std::string fmt(std::string_view format);

template<typename... Args>
std::string fmt(std::string_view format, const char* argument, const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const int32_t argument, const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const std::uint32_t argument,
	const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const int64_t argument, const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const uint64_t argument,
	const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

#if defined(__APPLE__) || defined(__OpenBSD__)
template<typename... Args>
std::string fmt(std::string_view format, const std::size_t argument,
	const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}
#endif

template<typename... Args>
std::string fmt(std::string_view format, const void* argument, const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const std::nullptr_t argument,
	const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const float argument, const Args& ... args)
{
	// Variadic functions (like snprintf) do not accept `float`, so let's
	// convert that.
	return detail::fmt_impl(format, static_cast<double>(argument), args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const double argument, const Args& ... args)
{
	return detail::fmt_impl(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	const std::string& argument,
	const Args& ... args)
{
	return detail::fmt_impl(format, argument.c_str(), args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
        std::string_view argument,
        const Args& ... args)
{
        auto parts = split_format(format);
        auto& local_format = parts.first;

        for (std::size_t pos = 0; pos < local_format.size(); ++pos) {
                if (local_format[pos] != '%') {
                        continue;
                }
                if (pos + 1 < local_format.size()
                        && local_format[pos + 1] == '%') {
                        ++pos;
                        continue;
                }

                std::size_t specifier = pos + 1;
                while (specifier < local_format.size()
                        && std::string_view("-+ #0'").find(local_format[specifier])
                        != std::string_view::npos) {
                        ++specifier;
                }
                while (specifier < local_format.size()
                        && local_format[specifier] >= '0'
                        && local_format[specifier] <= '9') {
                        ++specifier;
                }

                bool has_precision = false;
                std::size_t precision_start = 0;
                std::size_t precision_end = 0;
                if (specifier < local_format.size()
                        && local_format[specifier] == '.') {
                        has_precision = true;
                        precision_start = ++specifier;
                        while (specifier < local_format.size()
                                && local_format[specifier] >= '0'
                                && local_format[specifier] <= '9') {
                                ++specifier;
                        }
                        precision_end = specifier;
                        if (specifier < local_format.size()
                                && local_format[specifier] == '*') {
                                break;
                        }
                }

                if (specifier < local_format.size()
                        && std::string_view("hljztL").find(local_format[specifier])
                        != std::string_view::npos) {
                        break;
                }
                if (specifier >= local_format.size()
                        || local_format[specifier] != 's') {
                        break;
                }

                const auto limit = std::min(
                        argument.size(), static_cast<std::size_t>(INT_MAX));
                std::size_t precision = limit;

                if (has_precision) {
                        precision = 0;
                        for (std::size_t i = precision_start; i < precision_end; ++i) {
                                const auto digit =
                                        static_cast<std::size_t>(local_format[i] - '0');
                                if (precision > (INT_MAX - digit) / 10) {
                                        precision = INT_MAX;
                                        break;
                                }
                                precision = precision * 10 + digit;
                        }
                        precision = std::min(precision, limit);
                }

                const auto precision_text = std::to_string(precision);
                if (has_precision) {
                        local_format.replace(precision_start,
                                precision_end - precision_start, precision_text);
                } else {
                        local_format.insert(specifier, "." + precision_text);
                }
                break;
        }

        const char* data = argument.empty() ? "" : argument.data();
        return detail::fmt_impl(local_format + parts.second, data, args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	const std::string* argument,
	const Args& ... args)
{
	return detail::fmt_impl(format, argument->c_str(), args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	const Filepath& argument,
	const Args& ... args)
{
	const auto path = argument.display();
	return detail::fmt_impl(format, path.c_str(), args...);
}

namespace detail {
template<typename T, typename... Args>
std::string fmt_impl(std::string_view format, const T& argument, const Args& ... args)
{
	std::string local_format, remaining_format;
	std::tie(local_format, remaining_format) = split_format(format);

	char buffer[1024];
	std::string result;
	unsigned int len = 1 +
		snprintf(buffer,
			sizeof(buffer),
			local_format.c_str(),
			argument);
	// snprintf returns the length of the formatted string. If it's
	// longer than the buffer size, we have to enlarge the buffer in
	// order to get the whole result.
	//
	// `<=` is correct since we've added 1 to `len`, above. We have to
	// do it because `buffer` has to fit not only the string but the
	// terminating null byte as well.
	if (len <= sizeof(buffer)) {
		result = buffer;
	} else {
		std::vector<char> buf(len);
		snprintf(buf.data(), len, local_format.c_str(), argument);
		result = buf.data();
	}

	return result + fmt(remaining_format, args...);
}
}
};

} // namespace newsboat

#endif /* NEWSBOAT_STRPRINTF_H_ */
