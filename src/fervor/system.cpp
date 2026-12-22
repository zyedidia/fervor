#include "internal.h"

#include "fervor/system.h"
#include "fervor/timer.h"

#include "system/System.h"
#include "timer/Timer.h"

#include <algorithm>

namespace fervor
{

namespace system
{

static love::system::System *instance()
{
	return getModule<love::system::System>(love::Module::M_SYSTEM, "system");
}

std::string getOS() { return love::system::System::getOS(); }
int getProcessorCount() { return instance()->getProcessorCount(); }
int getMemorySize() { return instance()->getMemorySize(); }
void setClipboardText(const std::string &text) { instance()->setClipboardText(text); }
std::string getClipboardText() { return instance()->getClipboardText(); }

PowerInfo getPowerInfo()
{
	int seconds = -1, percent = -1;
	PowerInfo info;
	info.state = convert<PowerState>(instance()->getPowerInfo(seconds, percent));
	if (percent >= 0)
		info.percent = percent;
	if (seconds >= 0)
		info.seconds = seconds;
	return info;
}

bool openURL(const std::string &url) { return instance()->openURL(url); }
void vibrate(double seconds) { instance()->vibrate(seconds); }
bool hasBackgroundMusic() { return instance()->hasBackgroundMusic(); }
std::vector<std::string> getPreferredLocales() { return instance()->getPreferredLocales(); }

}

namespace timer
{

static love::timer::Timer *instance()
{
	return getModule<love::timer::Timer>(love::Module::M_TIMER, "timer");
}

double step() { return instance()->step(); }
double getDelta() { return instance()->getDelta(); }
double getAverageDelta() { return instance()->getAverageDelta(); }
int getFPS() { return instance()->getFPS(); }
double getTime() { return love::timer::Timer::getTime(); }
void sleep(double seconds)
{
	double end = getTime() + seconds;
	while (seconds > thread::INTERRUPT_INTERVAL && thread::isInterruptible())
	{
		instance()->sleep(thread::INTERRUPT_INTERVAL);
		thread::checkInterrupted();
		seconds = end - getTime();
	}
	if (seconds > 0)
		instance()->sleep(seconds);
	thread::checkInterrupted();
}

static double tickRate = 0;
// The time that has passed since the last tick.
static double tickTime = 0;

void setTickRate(double rate)
{
	if (!(rate >= 0))
		throw love::Exception("The tick rate cannot be negative.");
	tickRate = rate;
	tickTime = 0;
}

double getTickRate() { return tickRate; }
double getTickFraction() { return tickRate > 0 ? std::min(std::max(tickTime * tickRate, 0.0), 1.0) : 1; }

void addTickTime(double time)
{
	// The game slows down if it cannot keep up.
	tickTime = std::min(tickTime + time, 0.25 + 1 / tickRate);
}

bool startTick()
{
	// The tolerance prevents waiting again for a tiny remaining time.
	if (tickRate <= 0 || tickTime < 1 / tickRate - 0.00001)
		return false;
	tickTime -= 1 / tickRate;
	return true;
}

double getTimeUntilTick() { return tickRate > 0 ? 1 / tickRate - tickTime : 0; }

}

}
