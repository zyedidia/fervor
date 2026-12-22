#include "internal.h"

#include "fervor/audio.h"

#include "audio/Audio.h"
#include "audio/RecordingDevice.h"
#include "audio/Source.h"
#include "sound/SoundData.h"

#include <cmath>

namespace fervor
{
namespace audio
{

using LoveAudio = love::audio::Audio;
using LoveDevice = love::audio::RecordingDevice;
using LoveEffect = love::audio::Effect;
using LoveFilter = love::audio::Filter;
using LoveSource = love::audio::Source;
using FilterParameters = std::map<LoveFilter::Parameter, float>;

static LoveAudio *instance()
{
	return getModule<LoveAudio>(love::Module::M_AUDIO, "audio");
}

static LoveSource *source(const Source &source)
{
	return get<LoveSource>(source);
}

static LoveDevice *device(const RecordingDevice &device)
{
	return get<LoveDevice>(device);
}

template <typename Setter>
static void setVector(Vec3 v, Setter setter)
{
	float values[3] = {v.x, v.y, v.z};
	setter(values);
}

template <typename Getter>
static Vec3 getVector(Getter getter)
{
	float values[3] = {};
	getter(values);
	return {values[0], values[1], values[2]};
}

static FilterParameters toLove(const Filter &filter)
{
	FilterParameters parameters;
	parameters[LoveFilter::FILTER_TYPE] = (float) filter.type;
	parameters[LoveFilter::FILTER_VOLUME] = filter.volume;
	if (filter.type != FilterType::Lowpass)
		parameters[LoveFilter::FILTER_LOWGAIN] = filter.lowGain;
	if (filter.type != FilterType::Highpass)
		parameters[LoveFilter::FILTER_HIGHGAIN] = filter.highGain;
	return parameters;
}

static Filter fromLove(const FilterParameters &parameters)
{
	auto value = [&](LoveFilter::Parameter parameter)
	{
		auto it = parameters.find(parameter);
		return it != parameters.end() ? it->second : 1.0f;
	};

	Filter filter;
	filter.type = (FilterType) (int) value(LoveFilter::FILTER_TYPE);
	filter.volume = value(LoveFilter::FILTER_VOLUME);
	filter.lowGain = value(LoveFilter::FILTER_LOWGAIN);
	filter.highGain = value(LoveFilter::FILTER_HIGHGAIN);
	return filter;
}

Source Source::clone() const { return adopt<Source>(source(*this)->clone()); }
SourceType Source::getType() const { return convert<SourceType>(source(*this)->getType()); }
int Source::getChannelCount() const { return source(*this)->getChannelCount(); }
bool Source::play() { return source(*this)->play(); }
void Source::stop() { source(*this)->stop(); }
void Source::pause() { source(*this)->pause(); }
bool Source::isPlaying() const { return source(*this)->isPlaying(); }

void Source::seek(double offset, TimeUnit unit)
{
	if (offset < 0)
		throw love::Exception("Can't seek to a negative position.");
	source(*this)->seek(offset, convert<LoveSource::Unit>(unit));
}

double Source::tell(TimeUnit unit) const { return source(*this)->tell(convert<LoveSource::Unit>(unit)); }
double Source::getDuration(TimeUnit unit) const { return source(*this)->getDuration(convert<LoveSource::Unit>(unit)); }

void Source::setPitch(float pitch)
{
	if (!std::isfinite(pitch) || pitch <= 0)
		throw love::Exception("Pitch has to be a positive, finite number.");
	source(*this)->setPitch(pitch);
}

float Source::getPitch() const { return source(*this)->getPitch(); }
void Source::setVolume(float volume) { source(*this)->setVolume(volume); }
float Source::getVolume() const { return source(*this)->getVolume(); }

void Source::setVolumeLimits(float min, float max)
{
	if (min < 0 || min > 1 || max < 0)
		throw love::Exception("Invalid volume limits.");
	source(*this)->setMinVolume(min);
	source(*this)->setMaxVolume(max);
}

Interval Source::getVolumeLimits() const { return {source(*this)->getMinVolume(), source(*this)->getMaxVolume()}; }
void Source::setLooping(bool enable) { source(*this)->setLooping(enable); }
bool Source::isLooping() const { return source(*this)->isLooping(); }

void Source::setPosition(Vec3 position) { setVector(position, [&](float *v) { source(*this)->setPosition(v); }); }
Vec3 Source::getPosition() const { return getVector([&](float *v) { source(*this)->getPosition(v); }); }
void Source::setVelocity(Vec3 velocity) { setVector(velocity, [&](float *v) { source(*this)->setVelocity(v); }); }
Vec3 Source::getVelocity() const { return getVector([&](float *v) { source(*this)->getVelocity(v); }); }
void Source::setDirection(Vec3 direction) { setVector(direction, [&](float *v) { source(*this)->setDirection(v); }); }
Vec3 Source::getDirection() const { return getVector([&](float *v) { source(*this)->getDirection(v); }); }

void Source::setCone(const Cone &cone)
{
	source(*this)->setCone(cone.innerAngle, cone.outerAngle, cone.outerVolume, cone.outerHighGain);
}

Cone Source::getCone() const
{
	Cone cone;
	source(*this)->getCone(cone.innerAngle, cone.outerAngle, cone.outerVolume, cone.outerHighGain);
	return cone;
}

void Source::setRelative(bool enable) { source(*this)->setRelative(enable); }
bool Source::isRelative() const { return source(*this)->isRelative(); }

void Source::setAttenuationDistances(float reference, float max)
{
	if (reference < 0 || max < 0)
		throw love::Exception("Attenuation distances must not be negative.");
	source(*this)->setReferenceDistance(reference);
	source(*this)->setMaxDistance(max);
}

std::pair<float, float> Source::getAttenuationDistances() const
{
	return {source(*this)->getReferenceDistance(), source(*this)->getMaxDistance()};
}

void Source::setRolloff(float rolloff)
{
	if (rolloff < 0)
		throw love::Exception("The rolloff must not be negative.");
	source(*this)->setRolloffFactor(rolloff);
}

float Source::getRolloff() const { return source(*this)->getRolloffFactor(); }

void Source::setAirAbsorption(float factor)
{
	if (factor < 0)
		throw love::Exception("The air absorption factor must not be negative.");
	source(*this)->setAirAbsorptionFactor(factor);
}

float Source::getAirAbsorption() const { return source(*this)->getAirAbsorptionFactor(); }

bool Source::setFilter(const std::optional<Filter> &filter)
{
	return filter ? source(*this)->setFilter(toLove(*filter)) : source(*this)->setFilter();
}

std::optional<Filter> Source::getFilter() const
{
	FilterParameters parameters;
	if (!source(*this)->getFilter(parameters))
		return {};
	return fromLove(parameters);
}

bool Source::setEffect(const std::string &name, const std::optional<Filter> &filter)
{
	if (filter)
		return source(*this)->setEffect(name.c_str(), toLove(*filter));
	return source(*this)->setEffect(name.c_str());
}

bool Source::unsetEffect(const std::string &name)
{
	return source(*this)->unsetEffect(name.c_str());
}

bool Source::hasEffect(const std::string &name) const
{
	FilterParameters parameters;
	return source(*this)->getEffect(name.c_str(), parameters);
}

std::optional<Filter> Source::getEffectFilter(const std::string &name) const
{
	FilterParameters parameters;
	if (!source(*this)->getEffect(name.c_str(), parameters) || parameters.empty())
		return {};
	return fromLove(parameters);
}

std::vector<std::string> Source::getActiveEffects() const
{
	std::vector<std::string> names;
	source(*this)->getActiveEffects(names);
	return names;
}

bool Source::queue(const sound::SoundData &data)
{
	return queue(data.getPointer(), data.getSize(), data.getSampleRate(), data.getBitDepth(), data.getChannelCount());
}

bool Source::queue(const void *samples, size_t size, int sampleRate, int bitDepth, int channels)
{
	return source(*this)->queue(const_cast<void *>(samples), size, sampleRate, bitDepth, channels);
}

int Source::getFreeBufferCount() const { return source(*this)->getFreeBufferCount(); }

bool RecordingDevice::start(int sampleCount, int sampleRate, int bitDepth, int channels)
{
	return device(*this)->start(sampleCount, sampleRate, bitDepth, channels);
}

sound::SoundData RecordingDevice::stop()
{
	sound::SoundData data = getData();
	device(*this)->stop();
	return data;
}

sound::SoundData RecordingDevice::getData() { return adopt<sound::SoundData>(device(*this)->getData()); }
std::string RecordingDevice::getName() const { return device(*this)->getName(); }
int RecordingDevice::getSampleCount() const { return device(*this)->getSampleCount(); }
int RecordingDevice::getSampleRate() const { return device(*this)->getSampleRate(); }
int RecordingDevice::getBitDepth() const { return device(*this)->getBitDepth(); }
int RecordingDevice::getChannelCount() const { return device(*this)->getChannelCount(); }
bool RecordingDevice::isRecording() const { return device(*this)->isRecording(); }

static Source newSource(const sound::Decoder &decoder, SourceType type)
{
	if (type == SourceType::Queue)
		throw love::Exception("Queueable sources must be created with newQueueableSource.");
	return type == SourceType::Static ? newSource(sound::newSoundData(decoder)) : newSource(decoder);
}

Source newSource(const std::string &filename, SourceType type, sound::StreamType stream)
{
	return newSource(sound::newDecoder(filename, 16384, type == SourceType::Static ? sound::StreamType::Memory : stream), type);
}

Source newSource(const data::Data &file, SourceType type)
{
	return newSource(sound::newDecoder(file), type);
}

Source newSource(const filesystem::File &file, SourceType type)
{
	return newSource(sound::newDecoder(file), type);
}

Source newSource(const sound::SoundData &data)
{
	return adopt<Source>(instance()->newSource(get<love::sound::SoundData>(data)));
}

Source newSource(const sound::Decoder &decoder)
{
	return adopt<Source>(instance()->newSource(get<love::sound::Decoder>(decoder)));
}

Source newQueueableSource(int sampleRate, int bitDepth, int channels, int bufferCount)
{
	return adopt<Source>(instance()->newSource(sampleRate, bitDepth, channels, bufferCount));
}

bool play(const std::vector<Source> &sources) { return instance()->play(getAll<LoveSource>(sources)); }
void stop() { instance()->stop(); }
void stop(const std::vector<Source> &sources) { instance()->stop(getAll<LoveSource>(sources)); }
std::vector<Source> pause() { return wrapAll<Source>(instance()->pause()); }
void pause(const std::vector<Source> &sources) { instance()->pause(getAll<LoveSource>(sources)); }
int getActiveSourceCount() { return instance()->getActiveSourceCount(); }

void setVolume(float volume) { instance()->setVolume(volume); }
float getVolume() { return instance()->getVolume(); }
void setPosition(Vec3 position) { setVector(position, [](float *v) { instance()->setPosition(v); }); }
Vec3 getPosition() { return getVector([](float *v) { instance()->getPosition(v); }); }
void setVelocity(Vec3 velocity) { setVector(velocity, [](float *v) { instance()->setVelocity(v); }); }
Vec3 getVelocity() { return getVector([](float *v) { instance()->getVelocity(v); }); }

void setOrientation(const Orientation &o)
{
	float v[6] = {o.forward.x, o.forward.y, o.forward.z, o.up.x, o.up.y, o.up.z};
	instance()->setOrientation(v);
}

Orientation getOrientation()
{
	float v[6] = {};
	instance()->getOrientation(v);
	return {{v[0], v[1], v[2]}, {v[3], v[4], v[5]}};
}

void setDopplerScale(float scale) { instance()->setDopplerScale(scale); }
float getDopplerScale() { return instance()->getDopplerScale(); }
void setDistanceModel(DistanceModel model) { instance()->setDistanceModel(convert<LoveAudio::DistanceModel>(model)); }
DistanceModel getDistanceModel() { return convert<DistanceModel>(instance()->getDistanceModel()); }

bool isEffectsSupported() { return instance()->isEFXsupported(); }

bool setEffect(const std::string &name, const Effect &effect)
{
	auto type = convert<LoveEffect::Type>(effect.type);
	std::map<LoveEffect::Parameter, float> parameters;
	parameters[LoveEffect::EFFECT_TYPE] = (float) type;
	for (const auto &[parameter, value] : effect.parameters)
	{
		auto p = convert<LoveEffect::Parameter>(parameter);
		const char *key = nullptr;
		if (!LoveEffect::getConstant(p, key, type) && !LoveEffect::getConstant(p, key, LoveEffect::TYPE_BASIC))
			throw love::Exception("Invalid parameter for the '%s' effect.", toString(effect.type));
		parameters[p] = value.value;
	}
	return instance()->setEffect(name.c_str(), parameters);
}

bool unsetEffect(const std::string &name)
{
	return instance()->unsetEffect(name.c_str());
}

std::optional<Effect> getEffect(const std::string &name)
{
	std::map<LoveEffect::Parameter, float> parameters;
	if (!instance()->getEffect(name.c_str(), parameters))
		return {};

	Effect effect;
	for (const auto &[parameter, value] : parameters)
	{
		if (parameter == LoveEffect::EFFECT_TYPE)
			effect.type = (EffectType) (int) value;
		else
			effect.parameters[convert<EffectParameter>(parameter)] = value;
	}
	return effect;
}

std::vector<std::string> getActiveEffects()
{
	std::vector<std::string> names;
	instance()->getActiveEffects(names);
	return names;
}

int getMaxSceneEffects() { return instance()->getMaxSceneEffects(); }
int getMaxSourceEffects() { return instance()->getMaxSourceEffects(); }

bool setOutputSpatialization(bool enable, const std::string &filter)
{
	return instance()->setOutputSpatialization(enable, filter.empty() ? nullptr : filter.c_str());
}

bool getOutputSpatialization()
{
	const char *filter = nullptr;
	return instance()->getOutputSpatialization(filter);
}

std::vector<std::string> getOutputSpatializationFilters()
{
	std::vector<std::string> filters;
	instance()->getOutputSpatializationFilters(filters);
	return filters;
}

bool setMixWithSystem(bool mix) { return LoveAudio::setMixWithSystem(mix); }
std::string getPlaybackDevice() { return instance()->getPlaybackDevice(); }

std::vector<std::string> getPlaybackDevices()
{
	std::vector<std::string> devices;
	instance()->getPlaybackDevices(devices);
	return devices;
}

void setPlaybackDevice(const std::string &name)
{
	instance()->setPlaybackDevice(name.empty() ? nullptr : name.c_str());
}

std::vector<RecordingDevice> getRecordingDevices()
{
	return wrapAll<RecordingDevice>(instance()->getRecordingDevices());
}

}
}
