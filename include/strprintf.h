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
// The wrappers pass their deduced Args explicitly so the named arguments can
// bind as lvalues here. Forward them only after snprintf has used argument.
template<typename... Args, typename T>
std::string fmt_impl(std::string_view format, const T& argument,
	Args& ... args);
}

std::pair<std::string, std::string> split_format(
	std::string_view printf_format);

std::string fmt(std::string_view format);

template<typename... Args>
std::string fmt(std::string_view format, const char* argument, Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const int32_t argument, Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const std::uint32_t argument,
	Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const int64_t argument, Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const uint64_t argument,
	Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

#if defined(__APPLE__) || defined(__OpenBSD__)
template<typename... Args>
std::string fmt(std::string_view format, const std::size_t argument,
	Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}
#endif

template<typename... Args>
std::string fmt(std::string_view format, const void* argument, Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const std::nullptr_t argument,
	Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const float argument, Args&& ... args)
{
	// Variadic functions (like snprintf) do not accept `float`, so let's
	// convert that.
	return detail::fmt_impl<Args...>(format, static_cast<double>(argument), args...);
}

template<typename... Args>
std::string fmt(std::string_view format, const double argument, Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument, args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	const std::string& argument,
	Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument.c_str(), args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	std::string_view argument,
	Args&& ... args)
{
	// The view can end before the next NUL in the underlying buffer.
	const std::string copy(argument);
	return detail::fmt_impl<Args...>(format, copy.c_str(), args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	const std::string* argument,
	Args&& ... args)
{
	return detail::fmt_impl<Args...>(format, argument->c_str(), args...);
}

template<typename... Args>
std::string fmt(std::string_view format,
	const Filepath& argument,
	Args&& ... args)
{
	const auto path = argument.display();
	return detail::fmt_impl<Args...>(format, path.c_str(), args...);
}

namespace detail {
template<typename... Args, typename T>
std::string fmt_impl(std::string_view format, const T& argument, Args& ... args)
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

	return result + fmt(remaining_format, std::forward<Args>(args)...);
}
}
};

} // namespace newsboat

#endif /* NEWSBOAT_STRPRINTF_H_ */
