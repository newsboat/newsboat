#ifndef NEWSBOAT_RSSPPPARSER_H_
#define NEWSBOAT_RSSPPPARSER_H_

#include <curl/curl.h>
#include <functional>
#include <libxml/parser.h>
#include <optional>
#include <string>

#include "3rd-party/expected.hpp"

#include "filepath.h"
#include "remoteapi.h"
#include "feed.h"

namespace newsboat {

class CurlHandle;

}

namespace rsspp {

class Parser {
public:
	enum class ErrorType {
		NotModified,
	};

	struct Error {
		ErrorType type;
		std::string message;
	};

	Parser(unsigned int timeout = 30,
		const std::string& user_agent = "",
		const std::string& proxy = "",
		const std::string& proxy_auth = "",
		long int proxy_type = CURLPROXY_HTTP,
		const bool ssl_verify = true,
		const bool ssl_verify_host = true,
		const unsigned long proxy_auth_method = CURLAUTH_ANY);
	~Parser();
	// If `filter` is set, it is given the downloaded data (unless there is none),
	// and the feed is parsed from its output.
	nonstd::expected<Feed, Error> parse_url(const std::string& url,
		newsboat::CurlHandle& easyhandle,
		time_t lastmodified = 0,
		const std::string& etag = "",
		newsboat::RemoteApi* api = 0,
		const std::string& cookie_cache = "",
		const std::function<std::string(const std::string&)>& filter = nullptr);
	Feed parse_buffer(const std::string& buffer,
		const std::string& url = "", std::optional<std::string> charset = std::nullopt);
	Feed parse_file(const newsboat::Filepath& filename);
	time_t get_last_modified()
	{
		return lm;
	}
	const std::string& get_etag()
	{
		return et;
	}

	static void global_init();
	static void global_cleanup();

private:
	Feed parse_xmlnode(xmlNode* node);
	unsigned int to;
	const std::string ua;
	const std::string prx;
	const std::string prxauth;
	long int prxtype;
	const bool verify_ssl;
	const bool verify_ssl_host;
	const unsigned long prxauthmethod;
	xmlDocPtr doc;
	time_t lm;
	std::string et;
};

} // namespace rsspp

#endif /* NEWSBOAT_RSSPPPARSER_H_ */
