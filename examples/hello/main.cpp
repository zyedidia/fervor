#include <fervor/fervor.h>

using namespace fervor;
using keyboard::Key;

// A heart that moves with the arrow keys and leaves particles behind.
class Hello : public Game
{
	void conf(Config &config) override
	{
		config.window.title = "Hello";
		config.window.settings.resizable = true;
	}

	void load(const std::vector<std::string> &) override
	{
		graphics::setBackgroundColor(0.1f, 0.1f, 0.15f);
		heart = graphics::newTexture("heart.png");
		position = {graphics::getWidth() / 2.0f, graphics::getHeight() / 2.0f};

		particles = graphics::newParticleSystem(heart, 200);
		particles.setParticleLifetime({0.5f, 1});
		particles.setEmissionRate(60);
		particles.setSpread(6.28f);
		particles.setSpeed({20, 80});
		particles.setSizes({0.5f, 0});
		particles.setColors({{1, 1, 1, 0.6f}, {1, 1, 1, 0}});
	}

	void update(double dt) override
	{
		Vec2 direction;
		if (keyboard::isDown(Key::Left, Key::A))
			direction.x -= 1;
		if (keyboard::isDown(Key::Right, Key::D))
			direction.x += 1;
		if (keyboard::isDown(Key::Up, Key::W))
			direction.y -= 1;
		if (keyboard::isDown(Key::Down, Key::S))
			direction.y += 1;
		position += direction * (float) (300 * dt);

		particles.moveTo(position.x, position.y);
		particles.update(dt);
	}

	void draw() override
	{
		graphics::draw(particles);
		graphics::draw(heart, position.x, position.y, 0, 1, 1, heart.getWidth() / 2.0f, heart.getHeight() / 2.0f);
		graphics::print("Move with the arrow keys", 10, 10);
		graphics::print({{"FPS: ", Color()}, {std::to_string(timer::getFPS()), {0.5f, 1, 0.5f}}}, 10, 30);
	}

	void mousePressed(float x, float y, mouse::Button, bool, int) override
	{
		position = {x, y};
	}

	void keyPressed(Key key, keyboard::Scancode, bool) override
	{
		if (key == Key::Escape)
			event::quit();
	}

	graphics::Texture heart;
	graphics::ParticleSystem particles;
	Vec2 position;
};

FERVOR_MAIN(Hello)
