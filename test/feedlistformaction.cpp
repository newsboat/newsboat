#include "feedlistformaction.h"

#include "3rd-party/catch.hpp"
#include "cache.h"
#include "cliargsparser.h"
#include "configpaths.h"
#include "controller.h"
#include "feedlist.h"
#include "rssfeed.h"
#include "rssitem.h"

using namespace newsboat;

TEST_CASE("Failed feeds can remain visible when read feeds are hidden",
	"[FeedListFormAction]")
{
	CliArgsParser cliargs(0, nullptr);
	auto paths = ConfigPaths::init_configpaths(cliargs);
	Controller c(paths.value());
	newsboat::View v(c);
	c.set_view(&v);
	auto& cfg = c.get_config();
	FilterContainer filters;
	RegexManager rxman;
	FeedListFormAction list(v, feedlist_str, filters, cfg, rxman);

	auto cache = Cache::in_memory(cfg);
	auto read = std::make_shared<RssFeed>(cache.get(), "https://example.org/read");
	auto failed = std::make_shared<RssFeed>(cache.get(), "https://example.org/failed");
	auto unread = std::make_shared<RssFeed>(cache.get(), "https://example.org/unread");
	auto item = std::make_shared<RssItem>(cache.get());
	item->set_unread(true);
	unread->add_item(item);
	failed->set_status(DlStatus::DL_ERROR);
	std::vector<std::shared_ptr<RssFeed>> feeds{read, failed, unread};

	list.update_visible_feeds(feeds);
	REQUIRE(list.get_feed() == read);

	cfg.set_configvalue("show-read-feeds", "no");
	list.update_visible_feeds(feeds);
	REQUIRE(list.get_feed() == unread);

	cfg.set_configvalue("show-failed-feeds", "yes");
	list.update_visible_feeds(feeds);
	REQUIRE(list.get_feed() == failed);

	SECTION("A successful retry hides the read feed again") {
		failed->set_status(DlStatus::SUCCESS);
	}

	SECTION("The active tag still applies to failed feeds") {
		unread->set_tags({"work"});
		list.handle_cmdline("tag work");
	}

	SECTION("Hidden feeds stay hidden even on failure") {
		failed->set_tags({"!hidden"});
	}

	list.update_visible_feeds(feeds);
	REQUIRE(list.get_feed() == unread);
}
