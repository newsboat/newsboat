#include "feedretriever.h"

#include "3rd-party/catch.hpp"
#include "cache.h"
#include "configcontainer.h"
#include "curlhandle.h"
#include "rss/exception.h"
#include "rssfeed.h"
#include "rssignores.h"
#include "strprintf.h"
#include "test_helpers/httptestserver.h"
#include "test_helpers/misc.h"
#include "test_helpers/tempfile.h"
#include "utils.h"

#include <cstdint>
#include <fstream>
#include <vector>

using namespace newsboat;

TEST_CASE("Feed retriever retrieves feed successfully", "[FeedRetriever]")
{
	auto feed_xml = test_helpers::read_binary_file("data/atom10_1.xml"_path);

	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
		{"content-type", "text/xml"},
	}, feed_xml);

	const auto address = testServer.get_address();
	const auto url = strprintf::fmt("http://%s/feed", address);

	const auto feed = feedRetriever.retrieve(url);
	REQUIRE(testServer.num_hits(mockRegistration) == 1);
	REQUIRE(feed.items.size() == 3);
}

TEST_CASE("Feed retriever adds header with etag info if available", "[FeedRetriever]")
{
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	const auto address = testServer.get_address();
	const auto url = strprintf::fmt("http://%s/feed", address);

	RssFeed feed_with_etag(rsscache.get(), url);
	rsscache->externalize_rssfeed(feed_with_etag, false);
	rsscache->update_lastmodified(url, {}, "some-random-etag");

	auto mockRegistration = testServer.add_endpoint("/feed", {
		{"If-None-Match", "some-random-etag"},
	}, 304, {
	}, {});

	REQUIRE_THROWS_AS(feedRetriever.retrieve(url), rsspp::NotModifiedException);
	REQUIRE(testServer.num_hits(mockRegistration) == 1);
}

TEST_CASE("Feed retriever takes over changed etag, even on http 304 Not Modified",
	"[FeedRetriever]")
{
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	const auto address = testServer.get_address();
	const auto url = strprintf::fmt("http://%s/feed", address);


	GIVEN("a feed with stored etag") {
		RssFeed feed_with_etag(rsscache.get(), url);
		rsscache->externalize_rssfeed(feed_with_etag, false);
		rsscache->update_lastmodified(url, {}, "some-random-etag");

		WHEN("a request comes back with a different etag") {
			auto mockRegistration = testServer.add_endpoint("/feed", {
				{"If-None-Match", "some-random-etag"},
			}, 304, {
				{"ETag", "some-updated-etag"},
			}, {});

			REQUIRE_THROWS_AS(feedRetriever.retrieve(url), rsspp::NotModifiedException);

			THEN("the etag is stored") {
				time_t t{};
				std::string etag;
				rsscache->fetch_lastmodified(url, t, etag);
				REQUIRE(etag == "some-updated-etag");
			}
		}
	}
}

TEST_CASE("Feed retriever retries download if no data is received",
	"[FeedRetriever]")
{
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	const auto address = testServer.get_address();
	const auto url = strprintf::fmt("http://%s/feed", address);

	auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
		{"content-type", "text/xml"},
	}, {});

	cfg.set_configvalue("download-retries", "3");

	feedRetriever.retrieve(url);
	REQUIRE(testServer.num_hits(mockRegistration) == 3);
}

TEST_CASE("Feed retriever does not retry download on HTTP 304 (Not Modified), 429 (Too Many Requests)",
	"[FeedRetriever]")
{
	auto http_status = GENERATE(as<std::uint16_t> {}, 304, 429);
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	const auto address = testServer.get_address();
	const auto url = strprintf::fmt("http://%s/feed", address);

	RssFeed feed_with_etag(rsscache.get(), url);
	rsscache->externalize_rssfeed(feed_with_etag, false);
	rsscache->update_lastmodified(url, {}, "some-random-etag");

	auto mockRegistration = testServer.add_endpoint("/feed", {
		{"If-None-Match", "some-random-etag"},
	}, http_status, {
		{"content-type", "text/xml"},
	}, {});

	cfg.set_configvalue("download-retries", "5");

	if (http_status == 304) {
		REQUIRE_THROWS_AS(feedRetriever.retrieve(url), rsspp::NotModifiedException);
	} else if (http_status == 429) {
		REQUIRE_THROWS_AS(feedRetriever.retrieve(url), rsspp::Exception);
	}
	REQUIRE(testServer.num_hits(mockRegistration) == 1);
}

TEST_CASE("Feed retriever throws on HTTP error status codes", "[FeedRetriever]")
{
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	const auto address = testServer.get_address();
	const auto url = strprintf::fmt("http://%s/feed", address);

	SECTION("Client errors: HTTP status code 4xx") {
		auto mockRegistration = testServer.add_endpoint("/feed", {}, 404, {}, {});

		REQUIRE_THROWS_AS(feedRetriever.retrieve(url), rsspp::Exception);
		REQUIRE(testServer.num_hits(mockRegistration) == 1);
	}

	SECTION("Server errors: HTTP status code 5xx") {
		auto mockRegistration = testServer.add_endpoint("/feed", {}, 500, {}, {});

		REQUIRE_THROWS_AS(feedRetriever.retrieve(url), rsspp::Exception);
		REQUIRE(testServer.num_hits(mockRegistration) == 1);
	}
}

TEST_CASE("Feed retriever remembers cookie between requests if cookie-cache is set",
	"[FeedRetriever]")
{
	auto feed_xml = test_helpers::read_binary_file("data/atom10_1.xml"_path);

	ConfigContainer cfg;

	GIVEN("a configured cookie-cache and a test HTTP server") {
		test_helpers::TempFile cookie_cache_file;
		cfg.set_configvalue("cookie-cache", cookie_cache_file.get_path().to_locale_string());
		auto rsscache = Cache::in_memory(cfg);

		auto& testServer = test_helpers::HttpTestServer::get_instance();
		const auto address = testServer.get_address();
		const auto url = strprintf::fmt("http://%s/feed", address);

		WHEN("a HTTP request comes back with a Set-Cookie header") {
			// Make sure mockRegistration is removed before registering a potentially conflicting next mock endpoint
			{
				auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
					{"content-type", "text/xml"},
					{"Set-Cookie", "abc=def"},
				}, feed_xml);

				CurlHandle easyHandle;
				FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);
				const auto feed = feedRetriever.retrieve(url);
				REQUIRE(testServer.num_hits(mockRegistration) == 1);
			}

			THEN("the next HTTP request includes the previously received cookie") {
				auto mockRegistration = testServer.add_endpoint("/feed", {
					{"Cookie", "abc=def"},
				}, 200, {
					{"content-type", "text/xml"},
				}, feed_xml);

				// Make sure to use a different handle because otherwise Curl keeps cookies alive in memory
				CurlHandle easyHandle;
				FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);
				const auto feed = feedRetriever.retrieve(url);
				REQUIRE(testServer.num_hits(mockRegistration) == 1);
			}
		}
	}
}

// Placeholders:
// %s: encoding
// %s: feed title
constexpr auto atom_feed_iso_8859_1 =
	R"(<?xml version="1.0" encoding="iso-8859-1"?>)"
	R"(<feed xmlns="http://www.w3.org/2005/Atom" xml:lang="en">)"
	R"(<id>tag:example.com</id>)"
	R"(<title type="text">%s</title>)"
	R"(<updated>2008-12-30T18:26:15Z</updated>)"
	R"(<entry>)"
	R"(<id>tag:example.com,2008-12-30:/atom_testing</id>)"
	R"(<title>regular title</title>)"
	R"(<updated>2008-12-30T20:04:15Z</updated>)"
	R"(</entry>)"
	R"(</feed>)";

TEST_CASE("Feed retriever with exec: feed", "[FeedRetriever]")
{
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	SECTION("Supports reading feed data with cat") {
		const std::string exec_url = "exec:cat data/atom10_1.xml";
		const auto feed = feedRetriever.retrieve(exec_url);
		REQUIRE(feed.items.size() == 3);
	}

	SECTION("Throws on empty feed data") {
		const std::string exec_url = "exec:cat /dev/null";
		REQUIRE_THROWS_AS(feedRetriever.retrieve(exec_url), rsspp::Exception);
	}

	SECTION("Keeps non-utf8 data as-is to allow conversion to utf-8 via libxml") {
		constexpr auto title_utf8 = u8"Prøve"; // Danish for "test"
		const auto title_iso_8859_1 = utils::convert_text(title_utf8, "iso-8859-1", "utf-8");
		auto feed_xml_iso8859_1 = strprintf::fmt(atom_feed_iso_8859_1, title_iso_8859_1);

		test_helpers::TempFile feed_file;
		std::ofstream file(feed_file.get_path().to_locale_string());
		file << feed_xml_iso8859_1;
		file.close();

		const std::string exec_url = strprintf::fmt("exec:cat %s",
				feed_file.get_path().to_locale_string());
		const auto feed = feedRetriever.retrieve(exec_url);
		REQUIRE(feed.items.size() == 1);
		REQUIRE(feed.title == title_utf8);
	}
}

TEST_CASE("Feed retriever with filter: feed", "[FeedRetriever]")
{
	auto feed_xml = test_helpers::read_binary_file("data/atom10_1.xml"_path);

	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	RssIgnores ignores;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle, &ignores);

	auto& testServer = test_helpers::HttpTestServer::get_instance();
	const auto address = testServer.get_address();
	const auto filter_url = strprintf::fmt("filter:cat:http://%s/feed", address);

	const auto stored_etag = [&](const std::string& url) {
		time_t t{};
		std::string etag;
		rsscache->fetch_lastmodified(url, t, etag);
		return etag;
	};

	SECTION("Passes downloaded data through the filter") {
		auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
			{"content-type", "text/xml"},
		}, feed_xml);

		const auto feed = feedRetriever.retrieve(
				strprintf::fmt("filter:sed 's/test atom/filtered/':http://%s/feed", address));
		REQUIRE(testServer.num_hits(mockRegistration) == 1);
		REQUIRE(feed.title == "filtered");
		REQUIRE(feed.items.size() == 3);
	}

	SECTION("Retries download if no data is received") {
		auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
			{"content-type", "text/xml"},
		}, {});
		cfg.set_configvalue("download-retries", "3");

		feedRetriever.retrieve(filter_url);
		REQUIRE(testServer.num_hits(mockRegistration) == 3);
	}

	SECTION("Throws on HTTP error status codes") {
		const auto http_status = GENERATE(as<std::uint16_t> {}, 404, 429, 500);
		auto mockRegistration = testServer.add_endpoint("/feed", {}, http_status, {}, feed_xml);
		cfg.set_configvalue("download-retries", "3");

		REQUIRE_THROWS_AS(feedRetriever.retrieve(filter_url), rsspp::Exception);
		REQUIRE(testServer.num_hits(mockRegistration) == 1);
	}

	SECTION("Stores the etag for the whole filter: URL") {
		auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
			{"ETag", "some-etag"},
		}, feed_xml);

		feedRetriever.retrieve(filter_url);
		REQUIRE(stored_etag(filter_url) == "some-etag");
		REQUIRE(stored_etag(strprintf::fmt("http://%s/feed", address)) == "");
	}

	SECTION("Does not store the etag if the filter fails, so that it runs again next time") {
		auto mockRegistration = testServer.add_endpoint("/feed", {}, 200, {
			{"ETag", "some-etag"},
		}, feed_xml);
		const auto failing_url = strprintf::fmt("filter:cat /dev/null:http://%s/feed", address);

		REQUIRE_THROWS_AS(feedRetriever.retrieve(failing_url), rsspp::Exception);
		REQUIRE(testServer.num_hits(mockRegistration) == 1);
		REQUIRE(stored_etag(failing_url) == "");
	}

	SECTION("Sends the stored etag, unless the feed is in always-download") {
		rsscache->update_lastmodified(filter_url, {}, "some-etag");
		auto mockRegistration = testServer.add_endpoint("/feed", {
			{"If-None-Match", "some-etag"},
		}, 304, {}, {});

		REQUIRE_THROWS_AS(feedRetriever.retrieve(filter_url), rsspp::NotModifiedException);
		REQUIRE(testServer.num_hits(mockRegistration) == 1);

		ignores.handle_action("always-download", {filter_url});
		REQUIRE_THROWS_AS(feedRetriever.retrieve(filter_url), rsspp::Exception);
		REQUIRE(testServer.num_hits(mockRegistration) == 1);
	}

	SECTION("Runs the filter on every retrieval of a local file") {
		test_helpers::TempFile feed_file;
		std::ofstream file(feed_file.get_path().to_locale_string(), std::ios::binary);
		file.write(reinterpret_cast<const char*>(feed_xml.data()), feed_xml.size());
		file.close();
		const auto file_url = strprintf::fmt("filter:cat:file://%s",
				feed_file.get_path().to_locale_string());

		REQUIRE(feedRetriever.retrieve(file_url).items.size() == 3);
		REQUIRE(feedRetriever.retrieve(file_url).items.size() == 3);
	}
}

TEST_CASE("Feed retriever uses proxy-auth-method", "[FeedRetriever]")
{
	auto feed_xml = test_helpers::read_binary_file("data/atom10_1.xml"_path);
	const std::string url = GENERATE("http://example.invalid/feed",
			"filter:cat:http://example.invalid/feed");

	auto& testServer = test_helpers::HttpTestServer::get_instance();

	ConfigContainer cfg;
	cfg.set_configvalue("use-proxy", "yes");
	cfg.set_configvalue("proxy", testServer.get_address());
	cfg.set_configvalue("proxy-auth", "user:password");
	cfg.set_configvalue("proxy-auth-method", "basic");
	auto rsscache = Cache::in_memory(cfg);
	CurlHandle easyHandle;
	FeedRetriever feedRetriever(cfg, *rsscache, easyHandle);

	auto mockRegistration = testServer.add_endpoint("/feed", {
		{"Proxy-Authorization", "Basic dXNlcjpwYXNzd29yZA=="},
	}, 200, {
		{"content-type", "text/xml"},
	}, feed_xml);

	REQUIRE(feedRetriever.retrieve(url).items.size() == 3);
	REQUIRE(testServer.num_hits(mockRegistration) == 1);
}
