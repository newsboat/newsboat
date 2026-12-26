#include "minifluxapi.h"

#include "3rd-party/catch.hpp"
#include "configcontainer.h"
#include "test_helpers/httptestserver.h"

using namespace newsboat;

TEST_CASE("Miniflux marks entries as read with a JSON request", "[MinifluxApi]")
{
	auto& server = test_helpers::HttpTestServer::get_instance();
	ConfigContainer config;
	config.set_configvalue("miniflux-url", "http://" + server.get_address());
	std::vector<std::pair<std::string, std::string>> headers = {
		{"Content-Type", "application/json"},
	};
	SECTION("Token authentication") {
		config.set_configvalue("miniflux-token", "test-token");
		headers.emplace_back("X-Auth-Token", "test-token");
	}
	SECTION("Basic authentication") {
		config.set_configvalue("miniflux-login", "user");
		config.set_configvalue("miniflux-password", "pass");
	}

	const std::string feed = R"({"entries":[{
		"id":1,"title":"Test","url":null,"author":null,"content":null,
		"enclosures":[],"published_at":"2026-12-01T01:02:03Z","status":"unread"
	}]})";
	auto me = server.add_endpoint("/v1/me", {}, 200, {}, {});
	auto entries = server.add_endpoint("/v1/feeds/1/entries", {}, 200, {},
	{feed.begin(), feed.end()});
	auto update = server.add_endpoint("/v1/entries", headers, 204, {}, {}, "PUT");

	MinifluxApi api(config);
	REQUIRE(api.authenticate());
	REQUIRE(api.mark_all_read("1"));
	REQUIRE(server.num_hits(update) == 1);
}
