#include "test.h"

TEST(sound, SoundData)
{
	sound::SoundData data = sound::newSoundData("resources/click.ogg");
	CHECK_EQ(data.getBitDepth(), 16);
	CHECK_EQ(data.getChannelCount(), 2);
	CHECK_EQ(data.getSampleRate(), 44100);
	CHECK_NEAR(data.getDuration(), 0.066, 0.001);
	CHECK_EQ(data.getSampleCount(), 2927);
	CHECK_EQ(data.getSize(), 2927u * 4);
	CHECK_EQ(data.clone().getString() == data.getString(), true);

	sound::SoundData blank = sound::newSoundData(8, 44100, 16, 2);
	blank.setSample(3, 0, 1);
	blank.setSample(3, 1, -1);
	CHECK_NEAR(blank.getSample(3, 0), 1, 0.001);
	CHECK_NEAR(blank.getSample(3, 1), -1, 0.001);
	CHECK_NEAR(blank.getSample(6), 1, 0.001);
	CHECK_NEAR(blank.getSample(7), -1, 0.001);
	CHECK_THROWS(blank.getSample(3, 2));
	CHECK_THROWS(blank.getSample(3, -1));
	CHECK_THROWS(blank.getSample(16));

	sound::SoundData slice = blank.slice(3, 2);
	CHECK_EQ(slice.getSampleCount(), 2);
	CHECK_NEAR(slice.getSample(0, 1), -1, 0.001);
	sound::SoundData copy = sound::newSoundData(8, 44100, 16, 2);
	copy.copyFrom(blank, 3, 1, 5);
	CHECK_NEAR(copy.getSample(5, 0), 1, 0.001);
}

TEST(sound, Decoder)
{
	for (sound::StreamType type : {sound::StreamType::File, sound::StreamType::Memory})
	{
		sound::Decoder decoder = sound::newDecoder("resources/click.ogg", 1024, type);
		CHECK_EQ(decoder.getBitDepth(), 16);
		CHECK_EQ(decoder.getChannelCount(), 2);
		CHECK_NEAR(decoder.getDuration(), 0.066, 0.001);
		int samples = 0;
		while (sound::SoundData chunk = decoder.decode())
			samples += chunk.getSampleCount();
		CHECK_EQ(samples, 2927);
		decoder.seek(0);
		CHECK(decoder.decode());
		CHECK_THROWS(decoder.seek(-1));
	}
	CHECK_THROWS(sound::newDecoder("resources/love.png"));
	filesystem::File file = filesystem::openFile("resources/click.ogg", filesystem::FileMode::Read);
	CHECK_NEAR(sound::newDecoder(file).getDuration(), 0.066, 0.001);
	file.close();
	CHECK_NEAR(sound::newDecoder(file).getDuration(), 0.066, 0.001);
}
