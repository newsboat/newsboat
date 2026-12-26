#ifndef NEWSBOAT_STRPRINTF_H_
#define NEWSBOAT_STRPRINTF_H_

#include <cstdint>
#include <string>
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
	// The view can end before the next NUL in the underlying buffer.
	const std::string copy(argument);
	return detail::fmt_impl(format, copy.c_str(), args...);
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
