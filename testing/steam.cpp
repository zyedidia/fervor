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
	CHECK_THROWS(steam::getAchievements());
	CHECK_THROWS(steam::isOverlayActive());
	CHECK(!sessions::isSupported());
	CHECK(!sessions::poll());
	CHECK_THROWS(sessions::create());
	CHECK_THROWS(sessions::list());
	CHECK_THROWS(sessions::getFriends());
}

TEST(steam, invitationArguments)
{
	CHECK(!sessions::findInvitation({}));
	CHECK(!sessions::findInvitation({"game", "+connect_lobby"}));
	CHECK_EQ(sessions::findInvitation({"game", "+connect_lobby", "123"}).value(), "123");
}
