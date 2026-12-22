#include "internal.h"

#include "fervor/sound.h"

#include "data/DataStream.h"
#include "filesystem/File.h"
#include "sound/Sound.h"
#include "sound/SoundData.h"

namespace fervor
{
namespace sound
{

using LoveDecoder = love::sound::Decoder;
using LoveSound = love::sound::SoundData;

static love::sound::Sound *instance()
{
	return getModule<love::sound::Sound>(love::Module::M_SOUND, "sound");
}

static LoveDecoder *decoder(const Decoder &decoder)
{
	return get<LoveDecoder>(decoder);
}

static LoveSound *sound(const SoundData &data)
{
	return get<LoveSound>(data);
}

// Channel indices start at 1 in LOVE.
static int toLoveChannel(int channel)
{
	return channel + 1;
}

SoundData SoundData::clone() const { return adopt<SoundData>(sound(*this)->clone()); }
int SoundData::getChannelCount() const { return sound(*this)->getChannelCount(); }
int SoundData::getBitDepth() const { return sound(*this)->getBitDepth(); }
int SoundData::getSampleRate() const { return sound(*this)->getSampleRate(); }
int SoundData::getSampleCount() const { return sound(*this)->getSampleCount(); }
double SoundData::getDuration() const { return sound(*this)->getDuration(); }
float SoundData::getSample(int index) const { return sound(*this)->getSample(index); }
float SoundData::getSample(int index, int channel) const { return sound(*this)->getSample(index, toLoveChannel(channel)); }
void SoundData::setSample(int index, float sample) { sound(*this)->setSample(index, sample); }
void SoundData::setSample(int index, int channel, float sample) { sound(*this)->setSample(index, toLoveChannel(channel), sample); }

void SoundData::copyFrom(const SoundData &source, int sourceStart, int count, int start)
{
	sound(*this)->copyFrom(sound(source), sourceStart, count, start);
}

SoundData SoundData::slice(int start, int length) const
{
	return adopt<SoundData>(sound(*this)->slice(start, length));
}

Decoder Decoder::clone() const { return adopt<Decoder>(decoder(*this)->clone()); }
int Decoder::getChannelCount() const { return decoder(*this)->getChannelCount(); }
int Decoder::getBitDepth() const { return decoder(*this)->getBitDepth(); }
int Decoder::getSampleRate() const { return decoder(*this)->getSampleRate(); }
double Decoder::getDuration() { return decoder(*this)->getDuration(); }

SoundData Decoder::decode()
{
	LoveDecoder *d = decoder(*this);
	int decoded = d->decode();
	if (decoded <= 0)
		return {};
	int samples = decoded / (d->getBitDepth() / 8 * d->getChannelCount());
	return adopt<SoundData>(instance()->newSoundData(d->getBuffer(), samples, d->getSampleRate(), d->getBitDepth(), d->getChannelCount()));
}

void Decoder::seek(double offset)
{
	if (offset < 0)
		throw love::Exception("Can't seek to a negative position.");
	if (offset == 0)
		decoder(*this)->rewind();
	else
		decoder(*this)->seek(offset);
}

Decoder newDecoder(const std::string &filename, int bufferSize, StreamType stream)
{
	if (stream == StreamType::Memory)
		return newDecoder(filesystem::readData(filename), bufferSize);

	return newDecoder(filesystem::openFile(filename, filesystem::FileMode::Read), bufferSize);
}

Decoder newDecoder(const filesystem::File &file, int bufferSize)
{
	return adopt<Decoder>(instance()->newDecoder(getReadable(file), bufferSize));
}

Decoder newDecoder(const data::Data &data, int bufferSize)
{
	love::StrongRef<love::Stream> stream(new love::data::DataStream(get<love::Data>(data)), love::Acquire::NORETAIN);
	return adopt<Decoder>(instance()->newDecoder(stream, bufferSize));
}

SoundData newSoundData(int sampleCount, int sampleRate, int bitDepth, int channels)
{
	return adopt<SoundData>(instance()->newSoundData(sampleCount, sampleRate, bitDepth, channels));
}

SoundData newSoundData(const Decoder &source)
{
	return adopt<SoundData>(instance()->newSoundData(decoder(source)));
}

SoundData newSoundData(const filesystem::DataSource &source)
{
	love::Data *data = get<love::Data>(source.getData());
	if (LoveSound *sound = dynamic_cast<LoveSound *>(data))
		return wrap<SoundData>(sound);
	return newSoundData(newDecoder(source.getData()));
}

}
}
