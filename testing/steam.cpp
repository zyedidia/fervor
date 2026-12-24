#include "test.h"

TEST(steam, notStarted)
{
	CHECK(!steam::isStarted());
	CHECK_EQ(network::canConnect("steam"), steam::isSupported());
	CHECK_EQ(network::canListen("steam"), steam::isSupported());
	CHECK_THROWS(steam::getUserId());
	CHECK_THROWS(steam::getUserName());
	CHECK_THROWS(network::connect("steam://1"));
	if (!steam::isSupported())
		CHECK_THROWS(steam::start());
}
