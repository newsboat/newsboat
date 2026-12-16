#include "ocnewsapi.h"

#include <optional>

#include "3rd-party/catch.hpp"
#include "configcontainer.h"
#include "test_helpers/httptestserver.h"

using namespace newsboat;

class RecordingOcNewsApi : public OcNewsApi {
public:
	using OcNewsApi::OcNewsApi;

	bool mark_articles_read(const std::vector<std::string>& guids) override
	{
		marked_guids = guids;
		return true;
	}

	std::optional<std::vector<std::string>> marked_guids;
};

TEST_CASE("OcNews marks the Starred feed read by article GUID", "[OcNewsApi]")
{
	auto& server = test_helpers::HttpTestServer::get_instance();
	const std::string base = "/index.php/apps/news/api/v1-2/";
	const auto add_endpoint = [&](const std::string& path, const std::string& body) {
		return server.add_endpoint(base + path, {}, 200, {}, {body.begin(), body.end()});
	};
	auto feeds = add_endpoint("feeds", R"({"feeds":[]})");
	auto folders = add_endpoint("folders", R"({"folders":[]})");

	ConfigContainer cfg;
	cfg.set_configvalue("ocnews-url", "http://" + server.get_address());
	RecordingOcNewsApi api(cfg);
	const auto urls = api.get_subscribed_urls();
	REQUIRE(urls.size() == 1);
	REQUIRE(urls.front().first == "Starred");

	SECTION("Starred items from different feeds are marked read together") {
		auto items = add_endpoint("items", R"({"items":[
			{"id":42,"feedId":3,"guid":"first","unread":true,"pubDate":1},
			{"id":57,"feedId":8,"guid":"second","unread":true,"pubDate":2}
		]})");
		REQUIRE(api.mark_all_read("Starred"));
		REQUIRE(api.marked_guids == std::vector<std::string> {"42:3/first", "57:8/second"});
	}

	SECTION("An empty Starred feed needs no update") {
		auto items = add_endpoint("items", R"({"items":[]})");
		REQUIRE(api.mark_all_read("Starred"));
		REQUIRE_FALSE(api.marked_guids.has_value());
	}

	SECTION("Failure to fetch Starred items is reported") {
		auto items = server.add_endpoint(base + "items", {}, 500, {}, {});
		REQUIRE_FALSE(api.mark_all_read("Starred"));
		REQUIRE_FALSE(api.marked_guids.has_value());
	}
}
