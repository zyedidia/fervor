#pragma once

#include "filesystem.h"

namespace fervor
{
namespace sound
{

enum class StreamType
{
	Memory, File,
};
FERVOR_ENUM(StreamType);

// Decoded audio samples. Sample indices count each point in time once, and
// samples are in the range [-1, 1].
class FERVOR_API SoundData : public data::Data
{
public:
	SoundData clone() const;
	int getChannelCount() const;
	int getBitDepth() const;
	int getSampleRate() const;
	int getSampleCount() const;
	double getDuration() const;

	// Without a channel, the index refers to the interleaved samples.
	float getSample(int index) const;
	float getSample(int index, int channel) const;
	void setSample(int index, float sample);
	void setSample(int index, int channel, float sample);

	void copyFrom(const SoundData &source, int sourceStart, int count, int start = 0);
	// A length of -1 includes everything after the start.
	SoundData slice(int start, int length = -1) const;
};

// Decodes audio files piece by piece.
class FERVOR_API Decoder : public Object
{
public:
	Decoder clone() const;
	int getChannelCount() const;
	int getBitDepth() const;
	int getSampleRate() const;
	double getDuration();
	// Returns an empty handle at the end of the audio.
	SoundData decode();
	void seek(double offset);
};

FERVOR_API Decoder newDecoder(const std::string &filename, int bufferSize = 16384, StreamType stream = StreamType::File);
FERVOR_API Decoder newDecoder(const data::Data &data, int bufferSize = 16384);
// Reads from the file while decoding, and opens it if necessary.
FERVOR_API Decoder newDecoder(const filesystem::File &file, int bufferSize = 16384);
FERVOR_API SoundData newSoundData(int sampleCount, int sampleRate = 44100, int bitDepth = 16, int channels = 2);
FERVOR_API SoundData newSoundData(const Decoder &decoder);
FERVOR_API SoundData newSoundData(const filesystem::DataSource &source);

}
}
