#include "ocnewsapi.h"

#include "3rd-party/catch.hpp"
#include "configcontainer.h"
#include "test_helpers/httptestserver.h"

using namespace newsboat;

TEST_CASE("Nextcloud subscriptions keep their names on refresh", "[OcNewsApi]")
{
	auto& server = test_helpers::HttpTestServer::get_instance();
	ConfigContainer config;
	config.set_configvalue("ocnews-url", "http://" + server.get_address());

	const std::string feeds = R"({"feeds":[
		{"id":1,"url":"https://example.com/one","title":"News","folderId":8},
		{"id":2,"url":"https://example.com/two","title":"News","folderId":8}
	]})";
	const std::string folders = R"({"folders":[{"id":8,"name":"My feeds"}]})";
	auto registered_feeds = server.add_endpoint("/index.php/apps/news/api/v1-2/feeds",
	{}, 200, {{"Content-Type", "application/json"}}, {feeds.begin(), feeds.end()});
	auto registered_folders = server.add_endpoint("/index.php/apps/news/api/v1-2/folders",
	{}, 200, {{"Content-Type", "application/json"}}, {folders.begin(), folders.end()});

	OcNewsApi api(config);
	const std::vector<TaggedFeedUrl> expected = {
		{"Starred", {}}, {"News", {"My feeds"}}, {"News*", {"My feeds"}},
	};
	REQUIRE(api.get_subscribed_urls() == expected);
	REQUIRE(api.get_subscribed_urls() == expected);

	registered_feeds.lifetime.reset();
	const std::string invalid_feeds = R"({"feeds":[
		{"id":3,"title":"Replacement"},
		{"id":"invalid"}
	]})";
	auto registered_invalid_feeds = server.add_endpoint(
	"/index.php/apps/news/api/v1-2/feeds", {}, 200,
	{{"Content-Type", "application/json"}}, {invalid_feeds.begin(), invalid_feeds.end()});

	api.get_subscribed_urls();
	REQUIRE(server.num_hits(registered_invalid_feeds) == 1);
	const auto previous_feed = api.fetch_feed("News");
	REQUIRE(previous_feed.title == "News");
	REQUIRE(previous_feed.link == "https://example.com/one");
}
