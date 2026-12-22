#pragma once

#include "sound.h"

#include <map>

namespace fervor
{
namespace audio
{

enum class SourceType
{
	Static, Stream, Queue,
};
FERVOR_ENUM(SourceType);

enum class TimeUnit
{
	Seconds, Samples,
};
FERVOR_ENUM(TimeUnit);

enum class DistanceModel
{
	None, Inverse, InverseClamped, Linear, LinearClamped, Exponent, ExponentClamped,
};
FERVOR_ENUM(DistanceModel);

enum class FilterType
{
	Lowpass = 1, Highpass, Bandpass,
};
FERVOR_ENUM(FilterType);

enum class EffectType
{
	Reverb = 1, Chorus, Distortion, Echo, Flanger, RingModulator, Compressor, Equalizer,
};
FERVOR_ENUM(EffectType);

enum class Waveform
{
	Sine, Triangle, Sawtooth, Square,
};
FERVOR_ENUM(Waveform);

// Every parameter belongs to the effect in its name, except for the volume.
enum class EffectParameter
{
	Volume = 1,
	ReverbGain, ReverbHighGain, ReverbDensity, ReverbDiffusion, ReverbDecayTime,
	ReverbDecayHighRatio, ReverbEarlyGain, ReverbEarlyDelay, ReverbLateGain, ReverbLateDelay,
	ReverbRoomRolloff, ReverbAirAbsorption, ReverbHighLimit,
	ChorusWaveform, ChorusPhase, ChorusRate, ChorusDepth, ChorusFeedback, ChorusDelay,
	DistortionGain, DistortionEdge, DistortionLowCut, DistortionCenter, DistortionBandwidth,
	EchoDelay, EchoTapDelay, EchoDamping, EchoFeedback, EchoSpread,
	FlangerWaveform, FlangerPhase, FlangerRate, FlangerDepth, FlangerFeedback, FlangerDelay,
	ModulatorWaveform, ModulatorFrequency, ModulatorHighCut,
	CompressorEnable,
	EqualizerLowGain, EqualizerLowCut, EqualizerLowMidGain, EqualizerLowMidFrequency,
	EqualizerLowMidBandwidth, EqualizerHighMidGain, EqualizerHighMidFrequency,
	EqualizerHighMidBandwidth, EqualizerHighGain, EqualizerHighCut,
};

struct Filter
{
	FilterType type = FilterType::Lowpass;
	float volume = 1;
	float lowGain = 1;
	float highGain = 1;
};

struct EffectValue
{
	float value = 0;

	EffectValue() = default;
	EffectValue(float value) : value(value) {}
	EffectValue(double value) : value((float) value) {}
	EffectValue(int value) : value((float) value) {}
	EffectValue(bool value) : value(value) {}
	EffectValue(Waveform waveform) : value((float) waveform) {}
};

struct Effect
{
	EffectType type = EffectType::Reverb;
	std::map<EffectParameter, EffectValue> parameters;
};

struct Cone
{
	float innerAngle = 0;
	float outerAngle = 0;
	float outerVolume = 0;
	float outerHighGain = 1;
};

struct Orientation
{
	Vec3 forward;
	Vec3 up;
};

// Something that can play audio.
class FERVOR_API Source : public Object
{
public:
	Source clone() const;
	SourceType getType() const;
	int getChannelCount() const;

	bool play();
	void stop();
	void pause();
	bool isPlaying() const;
	void seek(double offset, TimeUnit unit = TimeUnit::Seconds);
	double tell(TimeUnit unit = TimeUnit::Seconds) const;
	double getDuration(TimeUnit unit = TimeUnit::Seconds) const;

	void setPitch(float pitch);
	float getPitch() const;
	void setVolume(float volume);
	float getVolume() const;
	void setVolumeLimits(float min, float max);
	Interval getVolumeLimits() const;
	void setLooping(bool enable);
	bool isLooping() const;

	// Positional audio only works for sources with a single channel.
	void setPosition(Vec3 position);
	Vec3 getPosition() const;
	void setVelocity(Vec3 velocity);
	Vec3 getVelocity() const;
	void setDirection(Vec3 direction);
	Vec3 getDirection() const;
	void setCone(const Cone &cone);
	Cone getCone() const;
	void setRelative(bool enable);
	bool isRelative() const;
	void setAttenuationDistances(float reference, float max);
	std::pair<float, float> getAttenuationDistances() const;
	void setRolloff(float rolloff);
	float getRolloff() const;
	void setAirAbsorption(float factor);
	float getAirAbsorption() const;

	// These return false if effects are not supported.
	bool setFilter(const std::optional<Filter> &filter);
	std::optional<Filter> getFilter() const;
	// Sends the source's audio through a scene effect.
	bool setEffect(const std::string &name, const std::optional<Filter> &filter = {});
	bool unsetEffect(const std::string &name);
	bool hasEffect(const std::string &name) const;
	std::optional<Filter> getEffectFilter(const std::string &name) const;
	std::vector<std::string> getActiveEffects() const;

	// These are for sources created with newQueueableSource. The queue function
	// returns false when all buffers are in use.
	bool queue(const sound::SoundData &data);
	bool queue(const void *samples, size_t size, int sampleRate, int bitDepth, int channels);
	int getFreeBufferCount() const;
};

class FERVOR_API RecordingDevice : public Object
{
public:
	bool start(int sampleCount = 8192, int sampleRate = 8000, int bitDepth = 16, int channels = 1);
	// Returns the remaining audio, or an empty handle if there is none.
	sound::SoundData stop();
	sound::SoundData getData();
	std::string getName() const;
	int getSampleCount() const;
	int getSampleRate() const;
	int getBitDepth() const;
	int getChannelCount() const;
	bool isRecording() const;
};

// Static sources are decoded at once, and streamed ones while they play.
FERVOR_API Source newSource(const std::string &filename, SourceType type, sound::StreamType stream = sound::StreamType::File);
FERVOR_API Source newSource(const data::Data &file, SourceType type);
FERVOR_API Source newSource(const filesystem::File &file, SourceType type);
FERVOR_API Source newSource(const sound::SoundData &data);
FERVOR_API Source newSource(const sound::Decoder &decoder);
FERVOR_API Source newQueueableSource(int sampleRate, int bitDepth, int channels, int bufferCount = 0);

FERVOR_API bool play(const std::vector<Source> &sources);
FERVOR_API void stop();
FERVOR_API void stop(const std::vector<Source> &sources);
// Returns the sources that were playing.
FERVOR_API std::vector<Source> pause();
FERVOR_API void pause(const std::vector<Source> &sources);
FERVOR_API int getActiveSourceCount();

FERVOR_API void setVolume(float volume);
FERVOR_API float getVolume();
FERVOR_API void setPosition(Vec3 position);
FERVOR_API Vec3 getPosition();
FERVOR_API void setOrientation(const Orientation &orientation);
FERVOR_API Orientation getOrientation();
FERVOR_API void setVelocity(Vec3 velocity);
FERVOR_API Vec3 getVelocity();
FERVOR_API void setDopplerScale(float scale);
FERVOR_API float getDopplerScale();
FERVOR_API void setDistanceModel(DistanceModel model);
FERVOR_API DistanceModel getDistanceModel();

FERVOR_API bool isEffectsSupported();
FERVOR_API bool setEffect(const std::string &name, const Effect &effect);
FERVOR_API bool unsetEffect(const std::string &name);
FERVOR_API std::optional<Effect> getEffect(const std::string &name);
FERVOR_API std::vector<std::string> getActiveEffects();
FERVOR_API int getMaxSceneEffects();
FERVOR_API int getMaxSourceEffects();

FERVOR_API bool setOutputSpatialization(bool enable, const std::string &filter = "");
FERVOR_API bool getOutputSpatialization();
FERVOR_API std::vector<std::string> getOutputSpatializationFilters();
FERVOR_API bool setMixWithSystem(bool mix);

FERVOR_API std::string getPlaybackDevice();
FERVOR_API std::vector<std::string> getPlaybackDevices();
// An empty name selects the default device.
FERVOR_API void setPlaybackDevice(const std::string &name = "");
FERVOR_API std::vector<RecordingDevice> getRecordingDevices();

}
}
