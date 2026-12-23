#include <fervor/fervor.h>

#include <algorithm>
#include <cmath>

using namespace fervor;
using physics3d::BodyType;

static const char *const SHADER = R"(
varying vec3 normal;

#ifdef VERTEX
layout(location = 3) attribute vec3 VertexNormal;
uniform mat4 model;

vec4 position(mat4 transformProjection, vec4 vertex)
{
	normal = mat3(model) * VertexNormal;
	return transformProjection * vertex;
}
#endif

#ifdef PIXEL
vec4 effect(vec4 color, Image image, vec2 uv, vec2 screen)
{
	float light = 0.6 + 0.4 * dot(normalize(normal), normalize(vec3(0.4, 1.0, 0.6)));
	return vec4(color.rgb * light, color.a);
}
#endif
)";

struct MeshVertex
{
	Vec3 position;
	Vec3 normal;
};

static graphics::Mesh newMesh(const physics3d::Shape &shape)
{
	std::vector<Vec3> points = shape.getTriangles();
	std::vector<MeshVertex> vertices;
	for (size_t i = 0; i < points.size(); i += 3)
	{
		Vec3 normal = math::normalize(math::cross(points[i + 1] - points[i], points[i + 2] - points[i]));
		for (size_t j = i; j < i + 3; j++)
			vertices.push_back({points[j], normal});
	}
	return graphics::newMesh({{graphics::DataFormat::FloatVec3, 0, "VertexPosition"}, {graphics::DataFormat::FloatVec3, 3, "VertexNormal"}},
		vertices.data(), vertices.size() * sizeof(MeshVertex), graphics::PrimitiveType::Triangles);
}

static math::Transform getPerspective(float fieldOfView, float aspect, float near, float far)
{
	float f = 1 / std::tan(fieldOfView / 2);
	const float elements[] = {
		f / aspect, 0, 0, 0,
		0, f, 0, 0,
		0, 0, (far + near) / (near - far), 2 * far * near / (near - far),
		0, 0, -1, 0,
	};
	return math::Transform::fromMatrix(elements);
}

// Creates a noise that fades out, like an object that hits another one.
static audio::Source newImpactSound()
{
	const int rate = 44100;
	sound::SoundData data = sound::newSoundData(rate / 4, rate, 16, 1);
	float last = 0;
	for (int i = 0; i < data.getSampleCount(); i++)
	{
		last += ((float) math::random() * 2 - 1 - last) * 0.15f;
		data.setSample(i, last * std::exp(-i / (rate * 0.03f)));
	}
	return audio::newSource(data);
}

static audio::Source newMelody()
{
	const int rate = 44100;
	const float notes[] = {262, 330, 392, 523, 392, 330};
	sound::SoundData data = sound::newSoundData(rate * 3 / 2, rate, 16, 1);
	for (int i = 0; i < data.getSampleCount(); i++)
	{
		int note = i / (rate / 4);
		float time = (i % (rate / 4)) / (float) rate;
		data.setSample(i, 0.3f * std::sin(notes[note] * 6.2831853f * time) * std::exp(-time * 8));
	}
	audio::Source source = audio::newSource(data);
	source.setLooping(true);
	return source;
}

// Walk with WASD and jump with space. Clicking throws a crate. The hall at the end
// has an echo, and a radio plays behind the wall.
class Room : public Game
{
	void conf(Config &config) override
	{
		config.window.title = "Room";
		config.window.settings.depth = true;
		config.tickRate = 60;
	}

	void load(const std::vector<std::string> &) override
	{
		shader = graphics::newShader(SHADER);
		mouse::setRelativeMode(true);
		impact = newImpactSound();
		world = physics3d::newWorld();
		scene = audio3d::newScene(world);

		addWall({0, -0.5f, 0}, {20, 1, 40}, {0.45f, 0.5f, 0.45f});
		addWall({0, 2, 0}, {10, 4, 0.5f}, {0.7f, 0.5f, 0.4f});
		for (float side : {-1.0f, 1.0f})
		{
			addWall({side * 10, 2, 0}, {0.5f, 4, 40}, {0.6f, 0.6f, 0.65f});
			addWall({0, 2, side * 20}, {20, 4, 0.5f}, {0.6f, 0.6f, 0.65f});
		}
		for (int i = 0; i < 4; i++)
			addWall({-8, i * 0.3f, 8.0f - i}, {3, 0.3f, 1}, {0.5f, 0.45f, 0.6f});
		for (int i = 0; i < 15; i++)
			addCrate({2 + (i % 3) * 1.05f, 0.5f + i / 3, 6}, {});

		physics3d::BodySettings settings;
		settings.position = {0, 0.3f, -4};
		physics3d::Body radio = physics3d::newBody(world, physics3d::newBoxShape({0.8f, 0.6f, 0.4f}, 300), settings);
		addMesh(radio, {0.9f, 0.8f, 0.2f});
		audio3d::EmitterSettings emitter;
		emitter.body = radio;
		emitter.radius = 0.3f;
		audio3d::newEmitter(scene, newMelody(), emitter).play();

		audio3d::ReverbZoneSettings zone;
		zone.position = {0, 2, -10};
		zone.size = {20, 4, 20};
		zone.fade = 2;
		zone.effect = audio3d::getReverb(audio3d::ReverbPreset::ConcertHall);
		audio3d::newReverbZone(scene, zone);

		physics3d::CharacterSettings character;
		character.position = {0, 0, 14};
		player = physics3d::newCharacter(world, character);

		physics3d::WorldCallbacks callbacks;
		callbacks.beginContact = [this](const physics3d::Contact &contact)
		{
			if (contact.speed < 0.5f)
				return;
			audio3d::EmitterSettings settings;
			settings.position = contact.position;
			settings.volume = std::min(contact.speed / 5, 1.0f);
			scene.play(impact.clone(), settings);
		};
		world.setCallbacks(callbacks);
	}

	void addMesh(physics3d::Body body, const Color &color)
	{
		body.setUserData(color);
		meshes.push_back({body, newMesh(body.getShape())});
	}

	void addWall(Vec3 position, Vec3 size, const Color &color)
	{
		addMesh(physics3d::newBody(world, physics3d::newBoxShape(size), BodyType::Static, position), color);
	}

	void addCrate(Vec3 position, Vec3 velocity)
	{
		physics3d::BodySettings settings;
		settings.position = position;
		settings.linearVelocity = velocity;
		settings.friction = 0.5f;
		physics3d::Body crate = physics3d::newBody(world, physics3d::newBoxShape({1, 1, 1}, 40), settings);
		addMesh(crate, Color(0.8f, 0.4f + (float) math::random() * 0.3f, 0.3f));
	}

	Quat getRotation() const { return math::rotation({0, 1, 0}, yaw) * math::rotation({1, 0, 0}, pitch); }
	Vec3 getEyes() const { return player.getPosition() + Vec3{0, 1.6f, 0}; }

	void update(double dt) override
	{
		using keyboard::Key;
		auto axis = [](Key negative, Key positive) { return (float) keyboard::isDown(positive) - (float) keyboard::isDown(negative); };
		Vec3 direction = math::normalize({axis(Key::A, Key::D), 0, axis(Key::W, Key::S)});
		Vec3 velocity = math::rotation({0, 1, 0}, yaw) * direction * 5;
		velocity.y = player.getVelocity().y - 9.81f * (float) dt;
		if (player.isOnGround())
		{
			velocity += player.getGroundVelocity() - Vec3{0, player.getGroundVelocity().y, 0};
			if (keyboard::isDown(Key::Space))
				velocity.y = 4;
		}
		player.move(velocity, dt);
		world.update(dt);

		audio3d::Listener listener;
		listener.position = getEyes();
		listener.rotation = getRotation();
		scene.setListener(listener);
		scene.update(dt);
	}

	void draw() override
	{
		graphics::clear(0.5f, 0.6f, 0.75f);
		graphics::push(graphics::StackType::All);
		graphics::setProjection(getPerspective(1.2f, graphics::getWidth() / (float) graphics::getHeight(), 0.05f, 100));
		graphics::setDepthMode(graphics::CompareMode::LessEqual, true);
		graphics::setMeshCullMode(graphics::CullMode::Back);
		graphics::setFrontFaceWinding(graphics::Winding::CounterClockwise);
		graphics::setShader(shader);
		graphics::replaceTransform(math::Transform(getEyes(), getRotation()).inverse());
		for (const auto &[body, mesh] : meshes)
		{
			math::Transform transform = body.getTransform();
			shader.send("model", transform);
			graphics::setColor(std::any_cast<Color>(body.getUserData()));
			graphics::draw(mesh, transform);
		}
		graphics::pop();
		graphics::print("WASD to walk, space to jump, click to throw a crate", 10, 10);
	}

	void mouseMoved(float, float, float dx, float dy, bool) override
	{
		yaw -= dx * 0.003f;
		pitch = std::clamp(pitch - dy * 0.003f, -1.5f, 1.5f);
	}

	void mousePressed(float, float, mouse::Button, bool, int) override
	{
		Vec3 forward = getRotation() * Vec3{0, 0, -1};
		addCrate(getEyes() + forward * 1.5f, forward * 12);
	}

	void keyPressed(keyboard::Key key, keyboard::Scancode, bool) override
	{
		if (key == keyboard::Key::Escape)
			event::quit();
	}

	physics3d::World world;
	physics3d::Character player;
	audio3d::Scene scene;
	audio::Source impact;
	graphics::Shader shader;
	std::vector<std::pair<physics3d::Body, graphics::Mesh>> meshes;
	float yaw = 0;
	float pitch = -0.1f;
};

FERVOR_MAIN(Room)
