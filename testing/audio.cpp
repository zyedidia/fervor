#include "test.h"

using audio::SourceType;

TEST(audio, Source)
{
	audio::Source stereo = audio::newSource("resources/click.ogg", SourceType::Static);
	CHECK_EQ(stereo.getType(), SourceType::Static);
	CHECK_EQ(stereo.getChannelCount(), 2);
	CHECK_NEAR(stereo.getDuration(), 0.066, 0.001);
	CHECK(!stereo.isPlaying());
	stereo.setLooping(true);
	CHECK(stereo.isLooping());
	CHECK(stereo.play());
	CHECK(stereo.isPlaying());
	stereo.pause();
	CHECK(!stereo.isPlaying());
	stereo.seek(0.01);
	CHECK_NEAR(stereo.tell(), 0.01, 0.001);
	stereo.seek(100, audio::TimeUnit::Samples);
	CHECK_EQ(stereo.tell(audio::TimeUnit::Samples), 100);
	stereo.stop();
	stereo.setVolume(0.5f);
	CHECK_EQ(stereo.getVolume(), 0.5f);
	stereo.setVolumeLimits(0.1f, 5.5f);
	CHECK_NEAR(stereo.getVolumeLimits().max, 5.5, 0.001);
	stereo.setPitch(2);
	CHECK_EQ(stereo.getPitch(), 2);
	CHECK_THROWS(stereo.setPitch(0));
	CHECK_THROWS(stereo.seek(-1));
	CHECK_EQ(stereo.clone().getPitch(), 2);
	CHECK_THROWS(audio::newSource("resources/click.ogg", SourceType::Queue));
}

TEST(audio, positionalSource)
{
	audio::Source mono = audio::newSource("resources/clickmono.ogg", SourceType::Stream);
	CHECK_EQ(mono.getChannelCount(), 1);
	CHECK_EQ(mono.getDuration(audio::TimeUnit::Samples), 2927);
	CHECK_EQ(mono.getType(), SourceType::Stream);
	mono.setAirAbsorption(1);
	CHECK_EQ(mono.getAirAbsorption(), 1);
	mono.setCone({0, 1.5f, 1, 0.5f});
	CHECK_NEAR(mono.getCone().outerAngle, 1.5, 0.02);
	mono.setDirection({3, 1, -1});
	CHECK_EQ(mono.getDirection(), (Vec3{3, 1, -1}));
	mono.setRelative(true);
	CHECK(mono.isRelative());
	mono.setPosition({1, 2, 3});
	CHECK_EQ(mono.getPosition(), (Vec3{1, 2, 3}));
	mono.setVelocity({1, 3, 4});
	CHECK_EQ(mono.getVelocity(), (Vec3{1, 3, 4}));
	mono.setRolloff(1);
	CHECK_EQ(mono.getRolloff(), 1);
	mono.setAttenuationDistances(2, 10);
	CHECK_EQ(mono.getAttenuationDistances().second, 10);
}

TEST(audio, queueableSource)
{
	audio::Source source = audio::newQueueableSource(44100, 16, 1, 3);
	int free = source.getFreeBufferCount();
	CHECK(source.queue(sound::newSoundData(1024, 44100, 16, 1)));
	CHECK_EQ(source.getFreeBufferCount(), free - 1);
	CHECK_THROWS(source.queue(sound::newSoundData(1024, 22050, 16, 1)));
	source.stop();
}

TEST(audio, listener)
{
	audio::setVolume(0.5f);
	CHECK_EQ(audio::getVolume(), 0.5f);
	audio::setVolume(1);
	audio::setPosition({1, 2, 3});
	CHECK_EQ(audio::getPosition(), (Vec3{1, 2, 3}));
	audio::setVelocity({1, 2, 3});
	CHECK_EQ(audio::getVelocity(), (Vec3{1, 2, 3}));
	audio::setOrientation({{1, 2, 3}, {4, 5, 6}});
	CHECK_EQ(audio::getOrientation().up, (Vec3{4, 5, 6}));
	audio::setDopplerScale(0);
	CHECK_EQ(audio::getDopplerScale(), 0);
	audio::setDopplerScale(1);
	CHECK_EQ(audio::getDistanceModel(), audio::DistanceModel::InverseClamped);
	audio::setDistanceModel(audio::DistanceModel::Linear);
	CHECK_EQ(audio::getDistanceModel(), audio::DistanceModel::Linear);
	audio::setDistanceModel(audio::DistanceModel::InverseClamped);
}

TEST(audio, playback)
{
	audio::stop();
	CHECK(audio::pause().empty());
	audio::Source source = audio::newSource("resources/tone.ogg", SourceType::Static);
	CHECK(audio::play({source}));
	CHECK_EQ(audio::getActiveSourceCount(), 1);
	std::vector<audio::Source> paused = audio::pause();
	CHECK_EQ(paused.size(), 1u);
	CHECK(paused[0] == source);
	audio::stop();
	CHECK(!source.isPlaying());
	CHECK(!audio::getPlaybackDevice().empty());
	CHECK_THROWS(audio::setPlaybackDevice("not a device"));
	audio::getRecordingDevices();
}

TEST(audio, effects)
{
	if (!audio::isEffectsSupported())
		SKIP("effects are not supported");
	CHECK(!audio::getEffect("missing"));
	audio::Effect chorus{audio::EffectType::Chorus, {{audio::EffectParameter::Volume, 0.75f}, {audio::EffectParameter::ChorusWaveform, audio::Waveform::Triangle}}};
	CHECK(audio::setEffect("test", chorus));
	std::optional<audio::Effect> effect = audio::getEffect("test");
	CHECK(effect.has_value());
	CHECK_EQ(effect->type, audio::EffectType::Chorus);
	CHECK_EQ(effect->parameters[audio::EffectParameter::Volume].value, 0.75f);
	CHECK_EQ(effect->parameters[audio::EffectParameter::ChorusWaveform].value, 1);
	CHECK_EQ(audio::getActiveEffects().size(), 1u);
	audio::Effect invalid{audio::EffectType::Echo, {{audio::EffectParameter::ReverbGain, 1}}};
	CHECK_THROWS(audio::setEffect("invalid", invalid));

	audio::Source source = audio::newSource("resources/click.ogg", SourceType::Static);
	CHECK(source.setEffect("test", audio::Filter{audio::FilterType::Highpass, 0.3f, 0.1f}));
	CHECK(source.hasEffect("test"));
	CHECK(!source.hasEffect("missing"));
	CHECK_EQ(source.getEffectFilter("test")->type, audio::FilterType::Highpass);
	CHECK_EQ(source.getEffectFilter("test")->lowGain, 0.1f);
	CHECK(!source.getEffectFilter("missing"));
	CHECK(!source.getFilter());
	CHECK(source.setFilter(audio::Filter{audio::FilterType::Lowpass, 0.5f, 1, 0.3f}));
	CHECK_EQ(source.getFilter()->type, audio::FilterType::Lowpass);
	CHECK_EQ(source.getFilter()->highGain, 0.3f);
	CHECK(source.unsetEffect("test"));
	CHECK(audio::unsetEffect("test"));
}
