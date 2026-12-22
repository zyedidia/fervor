#include "test.h"

#include <atomic>
#include <memory>

TEST(system, info)
{
	std::string os = system::getOS();
	CHECK(os == "Linux" || os == "Windows" || os == "OS X" || os == "Web");
	CHECK(system::getProcessorCount() > 0);
	CHECK(system::getMemorySize() > 0);
	system::getPowerInfo();
	system::getPreferredLocales();
	system::setClipboardText("helloworld");
	CHECK_EQ(system::getClipboardText(), "helloworld");
}

TEST(timer, time)
{
	double start = timer::getTime();
	timer::step();
	timer::sleep(0.1);
	// Sleeping can take longer when the system is busy.
	CHECK(timer::getTime() - start >= 0.095);
	CHECK(timer::step() >= 0.095);
	CHECK_EQ(timer::getDelta() > 0, true);
	CHECK(timer::getFPS() >= 0);
}

TEST(thread, Channel)
{
	thread::Channel channel = thread::newChannel();
	CHECK(!channel.pop());
	uint64_t id = channel.push(17);
	channel.push("text");
	channel.push(Vec2{1, 2});
	CHECK_EQ(channel.getCount(), 3);
	CHECK(!channel.hasRead(id));
	CHECK_EQ(std::any_cast<int>(*channel.peek()), 17);
	CHECK_EQ(*channel.pop<int>(), 17);
	CHECK(channel.hasRead(id));
	CHECK_EQ(channel.demand<std::string>(), "text");
	channel.clear();
	CHECK_EQ(channel.getCount(), 0);
	CHECK(!channel.demand(0.01));
	CHECK(!channel.supply(1, 0.01));
	channel.clear();
	channel.performAtomic([&]() { channel.push(1); });
	CHECK_EQ(channel.getCount(), 1);
	CHECK(thread::getChannel("name") == thread::getChannel("name"));
	CHECK(thread::getChannel("name") != thread::getChannel("other"));
}

TEST(thread, Thread)
{
	if (!thread::isSupported())
		SKIP("threads are not supported");
	thread::Channel input = thread::newChannel(), output = thread::newChannel();
	thread::Thread worker = thread::newThread([=]() mutable
	{
		while (int value = input.demand<int>())
			output.push(value * 2);
	}, "worker");
	CHECK(!worker.isRunning());
	CHECK(worker.start());
	CHECK(!worker.start());
	for (int i = 1; i <= 10; i++)
		input.push(i);
	input.push(0);
	worker.wait();
	CHECK(!worker.isRunning());
	int sum = 0;
	while (std::optional<int> value = output.pop<int>())
		sum += *value;
	CHECK_EQ(sum, 110);
	CHECK_EQ(worker.getError(), "");

	thread::Thread self;
	self = thread::newThread([&]() { self.wait(); });
	self.start();
	while (self.isRunning())
		timer::sleep(0.001);
	CHECK_EQ(self.getError(), "A thread cannot wait for itself.");
	event::clear();

	// Destroying a value can use the channel that contained it.
	output.push(std::shared_ptr<void>(nullptr, [=](void *) mutable { output.pop(); output.clear(); }));
	output.push(1);
	output.clear();
	CHECK_EQ(output.getCount(), 0);

	// A callback can release the channel that calls it.
	input.performAtomic([&]() { input.release(); });
	CHECK(!input);
}

TEST(thread, errors)
{
	if (!thread::isSupported())
		SKIP("threads are not supported");
	event::clear();
	thread::Thread thread = thread::newThread([]() { throw std::runtime_error("oops"); });
	thread.start();
	thread.wait();
	CHECK_EQ(thread.getError(), "oops");
	bool found = false;
	while (std::optional<event::Event> e = event::poll())
	{
		if (auto error = std::get_if<event::ThreadError>(&*e))
		{
			found = error->error == "oops" && error->thread == thread;
		}
	}
	CHECK(found);
}

TEST(event, queue)
{
	event::clear();
	CHECK(!event::poll());
	event::push(event::Custom{"add", 5});
	event::push(event::KeyPressed{keyboard::Key::A, keyboard::Scancode::A, false});
	std::optional<event::Event> first = event::poll();
	CHECK(first && std::holds_alternative<event::Custom>(*first));
	CHECK_EQ(std::get<event::Custom>(*first).name, "add");
	CHECK_EQ(std::any_cast<int>(std::get<event::Custom>(*first).value), 5);
	std::optional<event::Event> second = event::poll();
	CHECK_EQ(std::get<event::KeyPressed>(*second).key, keyboard::Key::A);
	event::push(event::Focus{true});
	event::clear();
	CHECK(!event::poll());
	event::quit(3);
	CHECK_EQ(std::get<event::Quit>(*event::poll()).exitCode, 3);
	event::pump();
}

TEST(input, keyboard)
{
	CHECK(!keyboard::isDown(keyboard::Key::A));
	CHECK(!keyboard::isDown(keyboard::Key::A, keyboard::Key::B));
	CHECK(!keyboard::isScancodeDown(keyboard::Scancode::Space));
	CHECK_EQ(keyboard::getKeyFromScancode(keyboard::Scancode::Space), keyboard::Key::Space);
	CHECK_EQ(keyboard::getScancodeFromKey(keyboard::Key::Space), keyboard::Scancode::Space);
	keyboard::setKeyRepeat(true);
	CHECK(keyboard::hasKeyRepeat());
	keyboard::setKeyRepeat(false);
	keyboard::setTextInput(false);
	CHECK(!keyboard::hasTextInput());
	keyboard::isModifierActive(keyboard::ModifierKey::CapsLock);
}

TEST(input, mouse)
{
	CHECK(!mouse::isDown(mouse::Button::Left, mouse::Button::Right));
	mouse::setVisible(false);
	CHECK(!mouse::isVisible());
	mouse::setVisible(true);
	CHECK(!mouse::isGrabbed());
	CHECK(!mouse::getRelativeMode());
	mouse::getPosition();
	mouse::getGlobalPosition();
	if (!mouse::isCursorSupported())
		SKIP("cursors are not supported");
	mouse::Cursor cursor = mouse::newCursor("resources/love.png", 3, 4);
	mouse::setCursor(cursor);
	CHECK(mouse::getCursor() == cursor);
	CHECK(!cursor.getSystemType());
	mouse::setCursor();
	CHECK(!mouse::getCursor());
	CHECK_EQ(*mouse::getSystemCursor(mouse::SystemCursor::Hand).getSystemType(), mouse::SystemCursor::Hand);
}

TEST(input, other)
{
	CHECK_EQ((int) joystick::getJoysticks().size(), joystick::getJoystickCount());
	joystick::loadGamepadMappings("resources/mappings.txt");
	// The mappings in the file are only for desktop platforms.
	if (system::getOS() != "Web")
		CHECK(!joystick::saveGamepadMappings().empty());
	CHECK(touch::getTouches().empty());
	CHECK(!sensor::isEnabled(sensor::SensorType::Gyroscope));
}

TEST(video, replaceSync)
{
	// The sync is replaced while a thread uses it.
	video::VideoStream stream = video::newVideoStream("resources/sample.ogv");
	stream.play();
	for (int i = 0; i < 2000; i++)
		stream.setSync();
	CHECK(stream.isPlaying());
}

TEST(video, VideoStream)
{
	video::VideoStream stream = video::newVideoStream("resources/sample.ogv");
	CHECK(!stream.isPlaying());
	CHECK(stream.getFilename().find("sample.ogv") != std::string::npos);
	stream.seek(0.3);
	CHECK_NEAR(stream.tell(), 0.3, 0.01);
	stream.play();
	CHECK(stream.isPlaying());
	stream.pause();
	stream.rewind();
	CHECK_NEAR(stream.tell(), 0, 0.001);
	stream.setSync();
	video::VideoStream other = video::newVideoStream("resources/sample.ogv");
	other.setSync(stream);
	other.play();
	CHECK(stream.isPlaying());
}

TEST(window, state)
{
	CHECK(window::isOpen());
	CHECK(window::getDisplayCount() > 0);
	CHECK(!window::getDisplayName(0).empty());
	CHECK_THROWS(window::getDisplayName(100));
	std::string error;
	try
	{
		window::getDisplayName(100);
	}
	catch (const Exception &e)
	{
		error = e.what();
	}
	CHECK_EQ(error, "Invalid display index: 100");
	window::setTitle("love.window.setTitle test");
	CHECK_EQ(window::getTitle(), "love.window.setTitle test");
	CHECK(window::getDesktopDimensions().width > 0);
	CHECK_EQ(window::toPixels(50), 50 * window::getDPIScale());
	CHECK_EQ(window::fromPixels(window::toPixels(3)), 3);
	image::ImageData icon = image::newImageData("resources/love.png");
	CHECK(!window::getIcon());
	CHECK(window::setIcon(icon));
	CHECK(window::getIcon() == icon);
	CHECK(window::getSafeArea().width > 0);
	CHECK(window::getHandle() != nullptr);
	window::getSystemTheme();
	window::getPosition();
	window::getFullscreenModes();
	window::getDisplayOrientation();
}

TEST(window, setMode)
{
	window::WindowSettings settings;
	settings.resizable = false;
	settings.msaa = 2;
	settings.minWidth = 200;
	settings.useDPIScale = false;
	CHECK(window::setMode(512, 300, settings));
	window::Mode mode = window::getMode();
	CHECK_EQ(mode.width, 512);
	CHECK_EQ(mode.height, 300);
	CHECK(!mode.settings.resizable);
	CHECK_EQ(mode.settings.minWidth, 200);
	CHECK_EQ(mode.settings.display, 0);
	CHECK_EQ(graphics::getDimensions(), (Size{512, 300}));
	settings.resizable = true;
	settings.msaa = 0;
	settings.depth = true;
	settings.minWidth = 1;
	CHECK(window::setMode(360, 240, settings));
	CHECK_EQ(graphics::getWidth(), 360);

	std::string error;
	graphics::newCanvas(16, 16).renderTo([&]()
	{
		try
		{
			window::setMode(360, 240, settings);
		}
		catch (const Exception &e)
		{
			error = e.what();
		}
	});
	CHECK_EQ(error, "fervor::window::setMode cannot be called while a render target is active in fervor::graphics.");
}
