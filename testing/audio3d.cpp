#include "test.h"

#include <algorithm>

using namespace audio3d;

static const double DT = 1 / 60.0;

static audio::Source newTone(int channels = 1)
{
	audio::Source source = audio::newSource(sound::newSoundData(44100, 44100, 16, channels));
	source.setLooping(true);
	return source;
}

static physics3d::Body newWall(const physics3d::World &world, Vec3 position, uint16_t categories = 1)
{
	physics3d::BodySettings settings;
	settings.type = physics3d::BodyType::Static;
	settings.position = position;
	settings.filter.categories = categories;
	return physics3d::newBody(world, physics3d::newBoxShape({0.2f, 10, 10}), settings);
}

static void run(Scene scene, double time)
{
	for (int i = 0; i < std::lround(time / DT); i++)
		scene.update(DT);
}

TEST(audio3d, emitters)
{
	physics3d::World world = physics3d::newWorld();
	Scene scene = newScene(world);
	Listener listener;
	listener.position = {1, 2, 3};
	listener.rotation = math::lookRotation({1, 0, 0});
	listener.velocity = {4, 5, 6};
	scene.setListener(listener);
	CHECK_EQ(audio::getPosition(), (Vec3{1, 2, 3}));
	CHECK_EQ(audio::getVelocity(), (Vec3{4, 5, 6}));
	CHECK_NEAR(audio::getOrientation().forward.x, 1, 0.001);
	CHECK_NEAR(audio::getOrientation().up.y, 1, 0.001);
	CHECK_EQ(scene.getListener().position, (Vec3{1, 2, 3}));

	audio::Source source = newTone();
	EmitterSettings settings;
	settings.position = {5, 0, 0};
	settings.velocity = {1, 0, 0};
	settings.volume = 0.5f;
	Emitter emitter = newEmitter(scene, source, settings);
	CHECK(emitter.getSource() == source);
	CHECK_EQ(source.getPosition(), (Vec3{5, 0, 0}));
	CHECK_EQ(source.getVelocity(), (Vec3{1, 0, 0}));
	CHECK_EQ(source.getVolume(), 0.5f);
	CHECK(!source.isPlaying());
	CHECK(emitter.play());
	CHECK(source.isPlaying());
	emitter.setPosition({6, 0, 0});
	emitter.setVolume(0.25f);
	scene.update(DT);
	CHECK_EQ(source.getPosition(), (Vec3{6, 0, 0}));
	CHECK_EQ(source.getVolume(), 0.25f);
	CHECK_THROWS(newEmitter(scene, source));
	emitter.destroy();
	CHECK(emitter.isDestroyed() && source.isPlaying());
	CHECK_THROWS(emitter.getPosition());

	// Emitters follow the surface of a body until it is destroyed.
	physics3d::BodySettings bodySettings;
	bodySettings.position = {0, 10, 0};
	bodySettings.angularVelocity = {0, 2, 0};
	bodySettings.angularDamping = bodySettings.gravityScale = 0;
	physics3d::Body body = physics3d::newBody(world, physics3d::newBoxShape({1, 1, 1}), bodySettings);
	settings = {};
	settings.body = body;
	settings.position = {1, 0, 0};
	emitter = newEmitter(scene, source, settings);
	CHECK_EQ(source.getPosition(), (Vec3{1, 10, 0}));
	CHECK_NEAR(source.getVelocity().z, -2, 0.001);
	world.update(0.5);
	scene.update(0.5);
	CHECK_NEAR(math::length(source.getPosition() - body.getWorldPoint({1, 0, 0})), 0, 0.001);
	Vec3 last = source.getPosition();
	CHECK_NEAR(last.z, -std::sin(1), 0.05);
	body.destroy();
	CHECK_EQ(emitter.getPosition(), last);
	scene.update(DT);
	CHECK_EQ(source.getPosition(), last);
	CHECK_EQ(source.getVelocity(), (Vec3{}));

	CHECK_THROWS(newEmitter(scene, newTone(2)));
	CHECK_THROWS(scene.update(-1));
	listener.rotation = {0, 0, 0, 0};
	CHECK_THROWS(scene.setListener(listener));
	settings = {};
	settings.position = {NAN, 0, 0};
	CHECK_THROWS(newEmitter(scene, newTone(), settings));
	scene.release();
	CHECK(emitter.isDestroyed());
}

// Browsers only play sounds between frames, and tests run in a single one.
#ifndef __EMSCRIPTEN__
TEST(audio3d, playOnce)
{
	Scene scene = newScene();
	audio::Source click = audio::newSource("resources/clickmono.ogg", audio::SourceType::Static);
	audio::Source tone = newTone();
	tone.setLooping(false);
	Emitter first = scene.play(click), second = scene.play(tone);
	CHECK(first && second && click.isPlaying());
	CHECK_THROWS(scene.play(click));
	// A sound that is paused is not done.
	double end = timer::getTime() + 5;
	while (tone.tell() == 0 && timer::getTime() < end)
		timer::sleep(0.005);
	tone.pause();
	while (!first.isDestroyed() && timer::getTime() < end)
	{
		scene.update(DT);
		timer::sleep(0.005);
	}
	CHECK(first.isDestroyed());
	CHECK(!second.isDestroyed());
	CHECK(scene.play(click));
}
#endif

TEST(audio3d, occlusion)
{
	physics3d::World world = physics3d::newWorld();
	Scene scene = newScene(world);
	audio::Source source = newTone();
	EmitterSettings settings;
	settings.position = {10, 0, 0};
	// Returns the volume that arrives after adding a body.
	auto getTransmission = [&]()
	{
		Emitter emitter = newEmitter(scene, source, settings);
		float volume = emitter.getTransmission();
		emitter.destroy();
		return volume;
	};
	CHECK_EQ(getTransmission(), 1);
	physics3d::Body wall = newWall(world, {5, 0, 0});
	CHECK_NEAR(getTransmission(), 0.5, 0.001);
	physics3d::Body other = newWall(world, {6, 0, 0}, 2);
	CHECK_NEAR(getTransmission(), 0.25, 0.001);
	scene.setOcclusion(Occlusion{0.1f, 0.2f, 2});
	CHECK_NEAR(getTransmission(), 0.1, 0.001);
	scene.setOcclusion({});
	CHECK_EQ(getTransmission(), 1);
	scene.setOcclusion(Occlusion());
	other.destroy();
	settings.occlusion = false;
	CHECK_EQ(getTransmission(), 1);
	settings.occlusion = true;

	// Bodies that move, characters, and those at either end do not count.
	physics3d::newBody(world, physics3d::newBoxShape({1, 1, 1}), physics3d::BodyType::Dynamic, {3, 0, 0});
	physics3d::CharacterSettings person;
	person.position = {7, -1, 0};
	physics3d::newCharacter(world, person);
	newWall(world, {0, 0, 0});
	newWall(world, {10, 0, 0});
	CHECK_NEAR(getTransmission(), 0.5, 0.001);
	settings.position = {4.89f, 0, 0};
	CHECK_EQ(getTransmission(), 1);
	settings.position = {4.95f, 0, 0};
	CHECK_EQ(getTransmission(), 1);
	settings.position = {10, 0, 0};

	// Large sounds can be blocked in part.
	wall.destroy();
	physics3d::Body half = physics3d::newBody(world, physics3d::newBoxShape({0.2f, 10, 10}), physics3d::BodyType::Static, {9, 0, 5.05f});
	settings.radius = 1;
	CHECK_NEAR(getTransmission(), 0.9, 0.001);
	half.destroy();
	settings.radius = 0;

	// Walls that appear while a sound is playing change it smoothly.
	Emitter emitter = newEmitter(scene, source, settings);
	emitter.play();
	wall = newWall(world, {5, 0, 0});
	scene.update(DT);
	CHECK(emitter.getTransmission() > 0.85f && emitter.getTransmission() < 1);
	run(scene, 1);
	CHECK_NEAR(emitter.getTransmission(), 0.5, 0.001);
	if (audio::isEffectsSupported())
	{
		CHECK_EQ(source.getVolume(), 1);
		CHECK_NEAR(source.getFilter()->volume, 0.5, 0.002);
		CHECK_NEAR(source.getFilter()->highGain, 0.2, 0.002);
	}
	else
		CHECK_NEAR(source.getVolume(), 0.5, 0.002);
	world.destroy();
	run(scene, 1);
	CHECK_EQ(emitter.getTransmission(), 1);
	CHECK_THROWS(scene.setOcclusion(Occlusion{2, 1}));
}

TEST(audio3d, reverbZones)
{
	audio::Effect cave = getReverb(ReverbPreset::Cave);
	CHECK(cave.type == audio::EffectType::Reverb);
	CHECK_NEAR(cave.parameters[audio::EffectParameter::ReverbDecayTime].value, 2.91, 0.001);
	ReverbPreset preset;
	CHECK(fromString("underwater", preset) && preset == ReverbPreset::Underwater);

	Scene scene = newScene();
	audio::Source source = newTone();
	Emitter emitter = newEmitter(scene, source);
	ReverbZoneSettings settings;
	settings.effect = cave;
	settings.size = {20, 20, 20};
	settings.fade = 4;
	ReverbZone large = newReverbZone(scene, settings);
	settings.position = {5, 0, 0};
	settings.size = {2, 20, 6};
	settings.rotation = math::rotation({0, 1, 0}, 3.14159265f / 2);
	settings.fade = 1;
	ReverbZone small = newReverbZone(scene, settings);
	auto listen = [&](Vec3 position)
	{
		Listener listener;
		listener.position = position;
		scene.setListener(listener);
		scene.update(DT);
	};
	size_t effects = audio::getActiveEffects().size();
	listen({100, 0, 0});
	CHECK_EQ(large.getAmount(), 0);
	CHECK_EQ(audio::getActiveEffects().size(), effects);
	listen({0, 0, 0});
	CHECK_EQ(large.getAmount(), 1);
	CHECK_EQ(small.getAmount(), 0);
	listen({-11, 0, 0});
	CHECK_NEAR(large.getAmount(), 0.75, 0.001);
	listen({7.9f, 0, 0});
	CHECK_EQ(small.getAmount(), 1);
	CHECK_EQ(large.getAmount(), 0);
	listen({5, 0, 1.5f});
	CHECK_NEAR(small.getAmount(), 0.5, 0.001);
	CHECK_NEAR(large.getAmount(), 0.5, 0.001);

	if (audio::isEffectsSupported())
	{
		// The source is sent to both zones, and the effects end after a while.
		CHECK_EQ(audio::getActiveEffects().size(), effects + 2);
		std::vector<std::string> sends = source.getActiveEffects();
		CHECK_EQ(sends.size(), 2u);
		CHECK_NEAR(source.getEffectFilter(sends.at(0))->volume, 0.5, 0.001);
		listen({100, 0, 0});
		CHECK(source.getActiveEffects().empty());
		CHECK_EQ(audio::getActiveEffects().size(), effects + 2);
		run(scene, 5);
		CHECK_EQ(audio::getActiveEffects().size(), effects);
		listen({0, 0, 0});
		CHECK_EQ(source.getActiveEffects().size(), 1u);
	}
	large.setEffect(getReverb(ReverbPreset::Room));
	large.destroy();
	CHECK(large.isDestroyed());
	CHECK(source.getActiveEffects().empty());
	CHECK_EQ(audio::getActiveEffects().size(), effects);
	CHECK_THROWS(large.getAmount());
	settings.size = {0, 1, 1};
	CHECK_THROWS(newReverbZone(scene, settings));
	listen({5, 0, 0});
	scene.release();
	CHECK(small.isDestroyed());
	CHECK_EQ(audio::getActiveEffects().size(), effects);
}
