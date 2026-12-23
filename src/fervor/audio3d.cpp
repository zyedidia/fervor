#include "internal.h"

#include "fervor/audio3d.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <map>

namespace fervor
{
namespace audio3d
{

namespace
{

// The time in seconds in which sounds adapt to walls, so that they do not change
// suddenly.
constexpr double SMOOTH_TIME = 0.1;
// Rays end this far in front of a sound, which can be on the surface of a body.
constexpr float SURFACE_DISTANCE = 0.05f;
// The number of zones that are heard at once, when the listener is between them.
constexpr size_t MAX_ACTIVE_ZONES = 2;
constexpr float MIN_CHANGE = 0.001f;

void checkVector(Vec3 v, const char *name)
{
	if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
		throw love::Exception("The %s has to be finite.", name);
}

Quat checkRotation(const Quat &q)
{
	float length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
	if (!std::isfinite(length) || length < 1e-6f)
		throw love::Exception("The rotation is not valid.");
	return {q.x / length, q.y / length, q.z / length, q.w / length};
}

void checkRange(float value, float max, const char *name)
{
	if (!(value >= 0 && value <= max))
		throw love::Exception("The %s is not valid.", name);
}

class SceneObject;
class EmitterObject;
class ReverbZoneObject;

// The part of the sound that arrives.
struct Gain
{
	float volume = 1;
	float highGain = 1;

	bool isClose(Gain g) const { return std::abs(volume - g.volume) < MIN_CHANGE && std::abs(highGain - g.highGain) < MIN_CHANGE; }
	audio::Filter toFilter() const { return {audio::FilterType::Lowpass, volume, 1, highGain}; }
};

class EmitterObject : public love::Object
{
public:
	static love::Type type;

	EmitterObject(SceneObject *scene, const audio::Source &source, const EmitterSettings &settings, bool isOnce)
		: scene(scene)
		, source(source)
		, settings(settings)
		, isOnce(isOnce)
	{
	}

	Vec3 getPosition() const { return settings.body ? settings.body.getWorldPoint(settings.position) : settings.position; }
	// Keeps the last position if the body was destroyed.
	void checkBody();
	// Applies the state of the scene. The first time it does not change smoothly.
	void update(double dt, bool isFirst);
	void updateReverb();

	// This is null after the emitter was destroyed.
	SceneObject *scene;
	audio::Source source;
	EmitterSettings settings;
	// Whether the emitter is destroyed when the source is done.
	const bool isOnce;
	Vec3 position;
	Gain gain;
	std::optional<Gain> filter;
	std::map<ReverbZoneObject *, Gain> sends;
};

class ReverbZoneObject : public love::Object
{
public:
	static love::Type type;

	ReverbZoneObject(SceneObject *scene, const ReverbZoneSettings &settings);

	// Returns the amount at a position without other zones.
	float getAmount(Vec3 position) const;
	void setEffect(const audio::Effect &effect);

	// This is null after the zone was destroyed.
	SceneObject *scene;
	ReverbZoneSettings settings;
	const std::string name;
	float amount = 0;
	// The audio module only has the effect while it is needed.
	bool isActive = false;
	double silentTime = 0;
};

class SceneObject : public love::Object
{
public:
	static love::Type type;

	SceneObject(const physics3d::World &world) : world(world) {}
	~SceneObject();

	void update(double dt);
	void setListener(const Listener &listener);
	EmitterObject *addEmitter(const audio::Source &source, const EmitterSettings &settings, bool isOnce);
	void remove(EmitterObject *emitter);
	void remove(ReverbZoneObject *zone);
	void deactivate(ReverbZoneObject *zone);
	void updateZones(double dt);
	Gain getGain(const EmitterObject *emitter) const;

	physics3d::World world;
	Listener listener;
	std::optional<Occlusion> occlusion = Occlusion();
	std::vector<love::StrongRef<EmitterObject>> emitters;
	std::vector<love::StrongRef<ReverbZoneObject>> zones;

private:
	Gain castRay(Vec3 to, const physics3d::QueryFilter &filter) const;
};

love::Type EmitterObject::type("Emitter", &love::Object::type);
love::Type ReverbZoneObject::type("ReverbZone", &love::Object::type);
love::Type SceneObject::type("Scene", &love::Object::type);

template <typename T>
T *getExisting(const Object &handle, const char *name)
{
	T *object = get<T>(handle);
	if (!object->scene)
		throw love::Exception("Attempt to use a destroyed %s.", name);
	return object;
}

EmitterObject *getEmitter(const Emitter &handle) { return getExisting<EmitterObject>(handle, "emitter"); }
ReverbZoneObject *getZone(const ReverbZone &handle) { return getExisting<ReverbZoneObject>(handle, "reverb zone"); }
SceneObject *getScene(const Scene &handle) { return get<SceneObject>(handle); }

template <typename T>
void erase(std::vector<love::StrongRef<T>> &objects, T *object)
{
	objects.erase(std::remove_if(objects.begin(), objects.end(), [=](const auto &o) { return o.get() == object; }), objects.end());
}

// Sources that are paused are not at the start, unless they did not begin yet.
bool isDone(const audio::Source &source)
{
	return !source.isPlaying() && source.tell(audio::TimeUnit::Samples) == 0;
}

void EmitterObject::checkBody()
{
	if (!settings.body || !settings.body.isDestroyed())
		return;
	settings.position = position;
	settings.velocity = {};
	settings.body.release();
}

void EmitterObject::update(double dt, bool isFirst)
{
	checkBody();
	position = getPosition();
	Vec3 velocity = settings.velocity;
	if (settings.body)
		velocity += settings.body.getVelocityAt(position);
	source.setPosition(position);
	source.setVelocity(velocity);

	Gain target = scene->getGain(this);
	float t = isFirst ? 1 : (float) (1 - std::exp(-dt / SMOOTH_TIME));
	gain.volume += (target.volume - gain.volume) * t;
	gain.highGain += (target.highGain - gain.highGain) * t;
	if (gain.isClose(target))
		gain = target;

	if (!audio::isEffectsSupported())
		source.setVolume(settings.volume * gain.volume);
	else
	{
		source.setVolume(settings.volume);
		if (!filter || !filter->isClose(gain))
		{
			source.setFilter(gain.toFilter());
			filter = gain;
		}
	}
	updateReverb();
}

void EmitterObject::updateReverb()
{
	for (ReverbZoneObject *zone : scene->zones)
	{
		if (!zone->isActive)
			continue;
		Gain send = {gain.volume * zone->amount, gain.highGain};
		auto it = sends.find(zone);
		if (!settings.reverb || zone->amount == 0)
		{
			if (it != sends.end())
			{
				source.unsetEffect(zone->name);
				sends.erase(it);
			}
		}
		else if ((it == sends.end() || !it->second.isClose(send)) && source.setEffect(zone->name, send.toFilter()))
			sends[zone] = send;
	}
}

std::string newZoneName()
{
	static std::atomic<int> count{0};
	return "reverb zone " + std::to_string(++count);
}

ReverbZoneObject::ReverbZoneObject(SceneObject *scene, const ReverbZoneSettings &settings)
	: scene(scene)
	, settings(settings)
	, name(newZoneName())
{
	checkVector(settings.position, "position");
	this->settings.rotation = checkRotation(settings.rotation);
	for (float size : {settings.size.x, settings.size.y, settings.size.z})
	{
		if (!(size > 0 && std::isfinite(size)))
			throw love::Exception("The size of a reverb zone has to be positive.");
	}
	checkRange(settings.fade, std::numeric_limits<float>::max(), "fade distance");
}

float ReverbZoneObject::getAmount(Vec3 position) const
{
	Vec3 local = settings.rotation.inverse() * (position - settings.position);
	Vec3 outside = {std::max(std::abs(local.x) - settings.size.x / 2, 0.0f), std::max(std::abs(local.y) - settings.size.y / 2, 0.0f),
		std::max(std::abs(local.z) - settings.size.z / 2, 0.0f)};
	float distance = math::length(outside);
	if (distance == 0)
		return 1;
	return distance < settings.fade ? 1 - distance / settings.fade : 0;
}

void ReverbZoneObject::setEffect(const audio::Effect &effect)
{
	settings.effect = effect;
	if (isActive)
		audio::setEffect(name, effect);
}

SceneObject::~SceneObject()
{
	// The handles are already empty if the engine shuts down.
	while (!emitters.empty())
		remove(emitters.back().get());
	while (!zones.empty())
		remove(zones.back().get());
}

void SceneObject::setListener(const Listener &l)
{
	checkVector(l.position, "position");
	checkVector(l.velocity, "velocity");
	Quat rotation = checkRotation(l.rotation);
	listener = l;
	audio::setPosition(l.position);
	audio::setOrientation({rotation * Vec3{0, 0, -1}, rotation * Vec3{0, 1, 0}});
	audio::setVelocity(l.velocity);
}

EmitterObject *SceneObject::addEmitter(const audio::Source &source, const EmitterSettings &settings, bool isOnce)
{
	if (source.getChannelCount() > 1)
		throw love::Exception("Only sources with a single channel can have a position.");
	checkVector(settings.position, "position");
	checkVector(settings.velocity, "velocity");
	checkRange(settings.volume, std::numeric_limits<float>::max(), "volume");
	checkRange(settings.radius, std::numeric_limits<float>::max(), "radius");
	for (const auto &emitter : emitters)
	{
		if (emitter->source != source)
			continue;
		if (!emitter->isOnce || !isDone(source))
			throw love::Exception("The source already has an emitter. Use a clone of it instead.");
		remove(emitter.get());
		break;
	}
	love::StrongRef<EmitterObject> emitter(new EmitterObject(this, source, settings, isOnce), love::Acquire::NORETAIN);
	emitter->update(0, true);
	emitters.push_back(emitter);
	return emitter;
}

void SceneObject::remove(EmitterObject *e)
{
	love::StrongRef<EmitterObject> emitter(e);
	for (const auto &[zone, send] : emitter->sends)
	{
		if (emitter->source)
			emitter->source.unsetEffect(zone->name);
	}
	emitter->sends.clear();
	emitter->scene = nullptr;
	erase(emitters, e);
}

void SceneObject::deactivate(ReverbZoneObject *zone)
{
	if (!zone->isActive)
		return;
	for (const auto &emitter : emitters)
	{
		if (emitter->sends.erase(zone) > 0 && emitter->source)
			emitter->source.unsetEffect(zone->name);
	}
	audio::unsetEffect(zone->name);
	zone->isActive = false;
	zone->silentTime = 0;
}

void SceneObject::remove(ReverbZoneObject *z)
{
	love::StrongRef<ReverbZoneObject> zone(z);
	deactivate(z);
	zone->scene = nullptr;
	erase(zones, z);
}

// Returns the time after which a reverb cannot be heard anymore.
double getDecayTime(const audio::Effect &effect)
{
	auto it = effect.parameters.find(audio::EffectParameter::ReverbDecayTime);
	return 1 + (it != effect.parameters.end() ? it->second.value : 1.5);
}

void SceneObject::updateZones(double dt)
{
	auto getVolume = [](const ReverbZoneObject *zone) { return zone->settings.size.x * zone->settings.size.y * zone->settings.size.z; };
	std::vector<ReverbZoneObject *> sorted(zones.begin(), zones.end());
	std::stable_sort(sorted.begin(), sorted.end(), [&](auto a, auto b) { return getVolume(a) < getVolume(b); });
	// Small zones cover the larger ones around them.
	float remaining = 1;
	for (ReverbZoneObject *zone : sorted)
	{
		zone->amount = remaining * zone->getAmount(listener.position);
		remaining -= zone->amount;
	}
	std::stable_sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->amount > b->amount; });
	for (size_t i = 0; i < sorted.size(); i++)
	{
		ReverbZoneObject *zone = sorted[i];
		if (i >= MAX_ACTIVE_ZONES)
			zone->amount = 0;
		if (zone->amount > 0)
		{
			zone->silentTime = 0;
			if (!zone->isActive)
				zone->isActive = audio::isEffectsSupported() && audio::setEffect(zone->name, zone->settings.effect);
		}
		else if (zone->isActive)
		{
			zone->silentTime += dt;
			if (zone->silentTime > getDecayTime(zone->settings.effect))
				deactivate(zone);
		}
	}
}

Gain SceneObject::castRay(Vec3 to, const physics3d::QueryFilter &filter) const
{
	Vec3 from = listener.position;
	float distance = math::length(to - from);
	if (distance <= SURFACE_DISTANCE)
		return {};
	to = from + (to - from) * (1 - SURFACE_DISTANCE / distance);
	std::vector<physics3d::Body> walls;
	for (const physics3d::RayCastHit &hit : world.rayCastAll(from, to, filter))
	{
		// Bodies around the listener do not block sounds.
		if (hit.fraction == 0 || hit.body.getType() == physics3d::BodyType::Dynamic || hit.body.getCharacter())
			continue;
		if (std::find(walls.begin(), walls.end(), hit.body) == walls.end())
			walls.push_back(hit.body);
	}
	if (walls.empty())
		return {};
	// This is also true for bodies around the sound.
	for (const physics3d::RayCastHit &hit : world.rayCastAll(to, from, filter))
	{
		if (hit.fraction == 0)
			walls.erase(std::remove(walls.begin(), walls.end(), hit.body), walls.end());
	}
	return {std::pow(occlusion->volume, (float) walls.size()), std::pow(occlusion->highGain, (float) walls.size())};
}

Gain SceneObject::getGain(const EmitterObject *emitter) const
{
	if (!emitter->settings.occlusion || !occlusion || !world || world.isDestroyed())
		return {};
	physics3d::QueryFilter filter;
	filter.categories = occlusion->categories;
	if (emitter->settings.body)
		filter.ignored.push_back(emitter->settings.body);

	std::vector<Vec3> points = {emitter->position};
	if (emitter->settings.radius > 0)
	{
		// The points are around the sound when seen from the listener.
		Quat rotation = math::lookRotation(emitter->position - listener.position);
		for (Vec3 direction : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, -1, 0}})
			points.push_back(emitter->position + rotation * direction * emitter->settings.radius);
	}
	Gain sum = {0, 0};
	for (Vec3 point : points)
	{
		Gain gain = castRay(point, filter);
		sum.volume += gain.volume;
		sum.highGain += gain.highGain;
	}
	return {sum.volume / points.size(), sum.highGain / points.size()};
}

void SceneObject::update(double dt)
{
	if (!(dt >= 0 && std::isfinite(dt)))
		throw love::Exception("The time has to be a finite number that is not negative.");
	updateZones(dt);
	std::vector<love::StrongRef<EmitterObject>> current = emitters;
	for (const auto &emitter : current)
	{
		if (emitter->isOnce && isDone(emitter->source))
			remove(emitter.get());
		else
			emitter->update(dt, !emitter->source.isPlaying());
	}
}

struct ReverbValues
{
	float density, diffusion, gain, highGain, decayTime, decayHighRatio, earlyGain, earlyDelay, lateGain, lateDelay, airAbsorption, roomRolloff;
	bool highLimit;
};

// These are the presets of the EFX extension of OpenAL.
const ReverbValues REVERB_PRESETS[] = {
	{1, 1, 0.3162f, 0.8913f, 1.49f, 0.83f, 0.05f, 0.007f, 1.2589f, 0.011f, 0.9943f, 0, true},
	{0.1715f, 1, 0.3162f, 0.001f, 0.17f, 0.1f, 0.25f, 0.001f, 1.2691f, 0.002f, 0.9943f, 0, true},
	{0.4287f, 1, 0.3162f, 0.5929f, 0.4f, 0.83f, 0.1503f, 0.002f, 1.0629f, 0.003f, 0.9943f, 0, true},
	{0.1715f, 1, 0.3162f, 0.2512f, 1.49f, 0.54f, 0.6531f, 0.007f, 3.2734f, 0.011f, 0.9943f, 0, true},
	{0.9766f, 1, 0.3162f, 0.001f, 0.5f, 0.1f, 0.2051f, 0.003f, 0.2805f, 0.004f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 0.7079f, 2.31f, 0.64f, 0.4411f, 0.012f, 1.1003f, 0.017f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 0.5781f, 4.32f, 0.59f, 0.4032f, 0.02f, 0.717f, 0.03f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 0.5623f, 3.92f, 0.7f, 0.2427f, 0.02f, 0.9977f, 0.029f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 1, 2.91f, 1.3f, 0.5f, 0.015f, 0.7063f, 0.022f, 0.9943f, 0, false},
	{1, 1, 0.3162f, 0.4477f, 7.24f, 0.33f, 0.2612f, 0.02f, 1.0186f, 0.03f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 0.3162f, 10.05f, 0.23f, 0.5f, 0.02f, 1.256f, 0.03f, 0.9943f, 0, true},
	{0.4287f, 1, 0.3162f, 0.01f, 0.3f, 0.1f, 0.1215f, 0.002f, 0.1531f, 0.03f, 0.9943f, 0, true},
	{0.3645f, 1, 0.3162f, 0.7079f, 1.49f, 0.59f, 0.2458f, 0.007f, 1.6615f, 0.011f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 0.7612f, 2.7f, 0.79f, 0.2472f, 0.013f, 1.5758f, 0.02f, 0.9943f, 0, true},
	{1, 0.3f, 0.3162f, 0.7328f, 1.49f, 0.86f, 0.25f, 0.007f, 0.9954f, 0.011f, 0.9943f, 0, true},
	{1, 0.3f, 0.3162f, 0.0224f, 1.49f, 0.54f, 0.0525f, 0.162f, 0.7682f, 0.088f, 0.9943f, 0, true},
	{1, 0.5f, 0.3162f, 0.3981f, 1.49f, 0.67f, 0.073f, 0.007f, 0.1427f, 0.011f, 0.9943f, 0, true},
	{1, 0.27f, 0.3162f, 0.0562f, 1.49f, 0.21f, 0.0407f, 0.3f, 0.1919f, 0.1f, 0.9943f, 0, false},
	{1, 1, 0.3162f, 0.3162f, 1.49f, 0.83f, 0, 0.061f, 1.7783f, 0.025f, 0.9943f, 0, true},
	{1, 0.21f, 0.3162f, 0.1f, 1.49f, 0.5f, 0.0585f, 0.179f, 0.1089f, 0.1f, 0.9943f, 0, true},
	{1, 1, 0.3162f, 1, 1.65f, 1.5f, 0.2082f, 0.008f, 0.2652f, 0.012f, 0.9943f, 0, false},
	{0.3071f, 0.8f, 0.3162f, 0.3162f, 2.81f, 0.14f, 1.6387f, 0.014f, 3.2471f, 0.021f, 0.9943f, 0, true},
	{0.3645f, 1, 0.3162f, 0.01f, 1.49f, 0.1f, 0.5963f, 0.007f, 7.0795f, 0.011f, 0.9943f, 0, true},
};

const char *const PRESET_NAMES[] = {
	"generic", "paddedcell", "room", "bathroom", "livingroom", "stoneroom", "auditorium", "concerthall", "cave", "arena",
	"hangar", "carpetedhallway", "hallway", "stonecorridor", "alley", "forest", "city", "mountains", "quarry", "plain",
	"parkinglot", "sewerpipe", "underwater",
};

static_assert(std::size(REVERB_PRESETS) == (size_t) ReverbPreset::Underwater + 1);
static_assert(std::size(PRESET_NAMES) == (size_t) ReverbPreset::Underwater + 1);

}

const char *toString(ReverbPreset value) { return getName(PRESET_NAMES, value); }
bool fromString(const std::string &name, ReverbPreset &value) { return findName(PRESET_NAMES, name, value); }

audio::Effect getReverb(ReverbPreset preset)
{
	using P = audio::EffectParameter;
	if ((size_t) preset >= std::size(REVERB_PRESETS))
		throw love::Exception("Unknown reverb preset.");
	const ReverbValues &v = REVERB_PRESETS[(size_t) preset];
	return {audio::EffectType::Reverb, {
		{P::ReverbDensity, v.density}, {P::ReverbDiffusion, v.diffusion}, {P::ReverbGain, v.gain}, {P::ReverbHighGain, v.highGain},
		{P::ReverbDecayTime, v.decayTime}, {P::ReverbDecayHighRatio, v.decayHighRatio}, {P::ReverbEarlyGain, v.earlyGain},
		{P::ReverbEarlyDelay, v.earlyDelay}, {P::ReverbLateGain, v.lateGain}, {P::ReverbLateDelay, v.lateDelay},
		{P::ReverbAirAbsorption, v.airAbsorption}, {P::ReverbRoomRolloff, v.roomRolloff}, {P::ReverbHighLimit, v.highLimit},
	}};
}

void Emitter::destroy()
{
	EmitterObject *emitter = getEmitter(*this);
	emitter->scene->remove(emitter);
}

bool Emitter::isDestroyed() const { return !get<EmitterObject>(*this)->scene; }
audio::Source Emitter::getSource() const { return getEmitter(*this)->source; }

bool Emitter::play()
{
	EmitterObject *emitter = getEmitter(*this);
	emitter->update(0, true);
	return emitter->source.play();
}

void Emitter::setPosition(Vec3 position)
{
	checkVector(position, "position");
	EmitterObject *emitter = getEmitter(*this);
	emitter->checkBody();
	emitter->settings.position = position;
}

Vec3 Emitter::getPosition() const
{
	EmitterObject *emitter = getEmitter(*this);
	emitter->checkBody();
	return emitter->getPosition();
}

void Emitter::setVelocity(Vec3 velocity)
{
	checkVector(velocity, "velocity");
	getEmitter(*this)->settings.velocity = velocity;
}

void Emitter::setVolume(float volume)
{
	checkRange(volume, std::numeric_limits<float>::max(), "volume");
	getEmitter(*this)->settings.volume = volume;
}

float Emitter::getVolume() const { return getEmitter(*this)->settings.volume; }
float Emitter::getTransmission() const { return getEmitter(*this)->gain.volume; }

void ReverbZone::destroy()
{
	ReverbZoneObject *zone = getZone(*this);
	zone->scene->remove(zone);
}

bool ReverbZone::isDestroyed() const { return !get<ReverbZoneObject>(*this)->scene; }
void ReverbZone::setEffect(const audio::Effect &effect) { getZone(*this)->setEffect(effect); }
float ReverbZone::getAmount() const { return getZone(*this)->amount; }

void Scene::update(double dt) { getScene(*this)->update(dt); }
void Scene::setListener(const Listener &listener) { getScene(*this)->setListener(listener); }
Listener Scene::getListener() const { return getScene(*this)->listener; }

void Scene::setOcclusion(const std::optional<Occlusion> &occlusion)
{
	if (occlusion)
	{
		checkRange(occlusion->volume, 1, "volume");
		checkRange(occlusion->highGain, 1, "high gain");
	}
	getScene(*this)->occlusion = occlusion;
}

std::optional<Occlusion> Scene::getOcclusion() const { return getScene(*this)->occlusion; }

Emitter Scene::play(const audio::Source &source, const EmitterSettings &settings)
{
	SceneObject *scene = getScene(*this);
	Emitter emitter = wrap<Emitter>(scene->addEmitter(source, settings, true));
	if (!emitter.play())
	{
		emitter.destroy();
		return {};
	}
	return emitter;
}

std::vector<Emitter> Scene::getEmitters() const { return wrapAll<Emitter>(getScene(*this)->emitters); }
std::vector<ReverbZone> Scene::getReverbZones() const { return wrapAll<ReverbZone>(getScene(*this)->zones); }

Scene newScene(const physics3d::World &world)
{
	return adopt<Scene>(new SceneObject(world));
}

Emitter newEmitter(const Scene &scene, const audio::Source &source, const EmitterSettings &settings)
{
	return wrap<Emitter>(getScene(scene)->addEmitter(source, settings, false));
}

ReverbZone newReverbZone(const Scene &scene, const ReverbZoneSettings &settings)
{
	SceneObject *object = getScene(scene);
	love::StrongRef<ReverbZoneObject> zone(new ReverbZoneObject(object, settings), love::Acquire::NORETAIN);
	object->zones.push_back(zone);
	return wrap<ReverbZone>(zone);
}

}
}
