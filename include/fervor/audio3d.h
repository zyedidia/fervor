#pragma once

#include "audio.h"
#include "physics3d.h"

namespace fervor
{
// Places sounds in a world with walls and rooms. This builds on the audio module,
// which has functions for the distances of sources, and setOutputSpatialization
// for headphones. Sources need a single channel to have a position.
namespace audio3d
{

enum class ReverbPreset
{
	Generic, PaddedCell, Room, Bathroom, LivingRoom, StoneRoom, Auditorium, ConcertHall, Cave, Arena,
	Hangar, CarpetedHallway, Hallway, StoneCorridor, Alley, Forest, City, Mountains, Quarry, Plain,
	ParkingLot, SewerPipe, Underwater,
};
FERVOR_ENUM(ReverbPreset);

// Returns an effect that sounds like a place.
FERVOR_API audio::Effect getReverb(ReverbPreset preset);

// The position and rotation of the camera or player that hears the scene. It looks
// along the negative Z axis when it is not rotated.
struct Listener
{
	Vec3 position;
	Quat rotation;
	// Changes the pitch of sounds like when a car drives past.
	Vec3 velocity;
};

// How walls change sounds. Each static or kinematic body between a sound and the
// listener applies this once. Other bodies and characters do not block sounds.
struct Occlusion
{
	// The part of the volume that passes through, in [0, 1].
	float volume = 0.5f;
	// The part of the high frequencies of that, which makes sounds muffled.
	float highGain = 0.2f;
	// The categories of the bodies that block sounds.
	uint16_t categories = 0xFFFF;
};

struct EmitterSettings
{
	// Relative to the body if there is one.
	Vec3 position;
	// The emitter moves with this body, and stays in place when it is destroyed.
	physics3d::Body body;
	Vec3 velocity;
	float volume = 1;
	// Sounds that are larger than a point can be blocked in part.
	float radius = 0;
	bool occlusion = true;
	bool reverb = true;
};

// Controls the position, velocity, volume, filter and reverb of a source. Use the
// functions of the source for everything else.
class FERVOR_API Emitter : public Object
{
public:
	// The source keeps its state but does not follow the scene anymore.
	void destroy();
	bool isDestroyed() const;
	audio::Source getSource() const;

	// Plays the source and applies the current state of the scene right away.
	bool play();
	void setPosition(Vec3 position);
	// Returns the position in the world.
	Vec3 getPosition() const;
	void setVelocity(Vec3 velocity);
	void setVolume(float volume);
	float getVolume() const;
	// Returns the part of the volume that passes through walls.
	float getTransmission() const;
};

struct ReverbZoneSettings
{
	// The zone is a box around this position.
	Vec3 position;
	Quat rotation;
	Vec3 size = {1, 1, 1};
	// The distance outside of the box over which the reverb fades out.
	float fade = 1;
	audio::Effect effect = getReverb(ReverbPreset::Generic);
};

// An area with a reverb, which all sounds have while the listener is inside. Small
// zones replace larger ones around them. Zones have no effect if
// audio::isEffectsSupported returns false.
class FERVOR_API ReverbZone : public Object
{
public:
	void destroy();
	bool isDestroyed() const;
	void setEffect(const audio::Effect &effect);
	// Returns how much of the zone the listener hears, in [0, 1].
	float getAmount() const;
};

// Emitters and zones belong to the scene, which keeps them alive until they are
// destroyed. Using a destroyed object throws.
class FERVOR_API Scene : public Object
{
public:
	// This should be called once per frame, after updating the world.
	void update(double dt);
	void setListener(const Listener &listener);
	Listener getListener() const;
	// Without a value walls do not change sounds.
	void setOcclusion(const std::optional<Occlusion> &occlusion);
	std::optional<Occlusion> getOcclusion() const;

	// Plays a sound once. The emitter is destroyed when the source is done. Returns
	// an empty handle if too many sources are playing.
	Emitter play(const audio::Source &source, const EmitterSettings &settings = {});
	std::vector<Emitter> getEmitters() const;
	std::vector<ReverbZone> getReverbZones() const;
};

// Without a world nothing blocks sounds.
FERVOR_API Scene newScene(const physics3d::World &world = {});
// A source can only have one emitter, and belongs to one scene.
FERVOR_API Emitter newEmitter(const Scene &scene, const audio::Source &source, const EmitterSettings &settings = {});
FERVOR_API ReverbZone newReverbZone(const Scene &scene, const ReverbZoneSettings &settings);

}
}
