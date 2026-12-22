#include "test.h"

TEST(core, handles)
{
	data::ByteData a = data::newByteData("abc");
	data::ByteData b = a;
	CHECK(a == b);
	CHECK(a);
	b.setString("x");
	CHECK_EQ(a.getString(), "xbc");
	b.release();
	CHECK(!b);
	CHECK(a != b);
	CHECK_THROWS(b.getSize());
	data::ByteData c = std::move(a);
	CHECK(!a);
	CHECK_EQ(c.getSize(), 3u);
	c = c;
	CHECK_EQ(c.getSize(), 3u);
}

TEST(core, enums)
{
	CHECK_EQ(std::string(toString(PixelFormat::RGBA8Unorm)), "rgba8");
	CHECK_EQ(std::string(toString(graphics::BlendMode::Multiply)), "multiply");
	CHECK_EQ(std::string(toString(graphics::PrimitiveType::TriangleStrip)), "strip");
	CHECK_EQ(std::string(toString(keyboard::Key::LeftShift)), "lshift");
	CHECK_EQ(std::string(toString(keyboard::Key::Digit3)), "3");
	CHECK_EQ(std::string(toString(keyboard::Scancode::KpEnter)), "kpenter");
	CHECK_EQ(std::string(toString(joystick::GamepadButton::DpadUp)), "dpup");
	CHECK_EQ(std::string(toString(joystick::Hat::LeftDown)), "ld");
	CHECK_EQ(std::string(toString(physics::JointType::Weld)), "weld");
	CHECK_EQ(std::string(toString(audio::EffectType::RingModulator)), "ringmodulator");

	keyboard::Key key = keyboard::Key::Unknown;
	CHECK(fromString("escape", key));
	CHECK_EQ(key, keyboard::Key::Escape);
	CHECK(!fromString("not a key", key));
	CHECK(!fromString("", key));
	CHECK_EQ(key, keyboard::Key::Escape);
}

TEST(core, version)
{
	CHECK_EQ(getLoveVersion().major, 12);
	CHECK(getVersion().major + getVersion().minor > 0);
}

TEST(core, exceptions)
{
	try
	{
		filesystem::read("missing.txt");
		CHECK(false);
	}
	catch (const std::exception &e)
	{
		CHECK(std::string(e.what()).find("missing.txt") != std::string::npos);
	}
}
