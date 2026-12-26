#include "itemviewformaction.h"

#include "3rd-party/catch.hpp"
#include "cache.h"
#include "configcontainer.h"
#include "configpaths.h"
#include "controller.h"
#include "feedretriever.h"
#include "rssfeed.h"
#include "rssparser.h"
#include "stfl/itemview.h"
#include "view.h"

using namespace newsboat;

TEST_CASE("ItemViewFormAction loads relevant item description into memory",
	"[ItemViewFormAction]")
{
	ConfigContainer cfg;
	auto rsscache = Cache::in_memory(cfg);
	CliArgsParser cliargs(0, nullptr);
	ConfigPaths paths(ConfigPaths::init_configpaths(cliargs).value());
	Controller c(paths);
	View v(c);
	RegexManager r;

	const std::string uri = "file://data/rss.xml";
	CurlHandle easyHandle;
	FeedRetriever feed_retriever(cfg, *rsscache, easyHandle);
	RssParser parser(uri, *rsscache, cfg, nullptr);
	auto feed_for_filling_cache = parser.parse(feed_retriever.retrieve(uri));
	rsscache->externalize_rssfeed(*feed_for_filling_cache, false);

	std::shared_ptr<ItemListFormAction> itemListFormAction;

	auto feed = rsscache->internalize_rssfeed(uri, nullptr);
	REQUIRE(feed->items().size() >= 2);

	auto item1 = feed->items().at(0);
	auto item2 = feed->items().at(1);

	GIVEN("an initalized item view form") {
		auto itemView = std::make_unique<ItemViewFormAction>(v, itemListFormAction, itemview_str,
				rsscache.get(), cfg, r);
		itemView->set_feed(feed);
		itemView->set_guid(item1->guid());
		itemView->init();

		WHEN("form not yet prepared") {
			THEN("description not loaded") {
				REQUIRE(item1->description().text.empty());
			}
		}

		WHEN("form prepared") {
			itemView->prepare();
			// prepare()'s call into STFL for determining screen size makes the terminal switch to alternate mode.
			// Switch back to make sure potential test output is shown in the regular terminal output.
			Stfl::reset();

			THEN("description loaded from cache") {
				REQUIRE_FALSE(item1->description().text.empty());
			}

			WHEN("form closed") {
				itemView.reset();

				THEN("item description unloaded") {
					REQUIRE(item1->description().text.empty());
				}
			}

			WHEN("a different item selected and form prepared") {
				itemView->set_guid(item2->guid());

				itemView->init();
				itemView->prepare();
				Stfl::reset();

				THEN("old item description unloaded") {
					REQUIRE(item1->description().text.empty());
				}

				THEN("new item description loaded") {
					REQUIRE_FALSE(item2->description().text.empty());
				}
			}
		}
	}
}
