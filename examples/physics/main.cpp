#include <fervor/fervor.h>

using namespace fervor;
using physics::BodyType;

// Clicking drops boxes and balls, which change color when they collide.
class Physics : public Game
{
	void conf(Config &config) override
	{
		config.window.title = "Physics";
	}

	void load(const std::vector<std::string> &) override
	{
		physics::setMeter(64);
		world = physics::newWorld(0, 9.81f * 64);
		physics::newEdgeBody(world, BodyType::Static, {0, 0}, {0, 600});
		physics::newEdgeBody(world, BodyType::Static, {800, 0}, {800, 600});
		physics::newEdgeBody(world, BodyType::Static, {0, 580}, {800, 580});

		physics::WorldCallbacks callbacks;
		callbacks.beginContact = [](const physics::Shape &a, const physics::Shape &b, physics::Contact &)
		{
			for (physics::Body body : {a.getBody(), b.getBody()})
			{
				if (body.getType() == BodyType::Dynamic)
					body.setUserData(Color((float) math::random(), (float) math::random(), 1));
			}
		};
		world.setCallbacks(callbacks);

		for (int i = 0; i < 20; i++)
			drop((float) math::random(100, 700), (float) math::random(50, 300));
	}

	void drop(float x, float y)
	{
		physics::Body body;
		if (math::random(2) == 0)
			body = physics::newCircleBody(world, BodyType::Dynamic, x, y, (float) math::random(10, 30));
		else
			body = physics::newRectangleBody(world, BodyType::Dynamic, x, y, (float) math::random(20, 60), (float) math::random(20, 60));
		body.getShape().setRestitution(0.4f);
		body.setUserData(Color());
	}

	void update(double dt) override
	{
		world.update(std::min(dt, 1 / 30.0));
	}

	void draw() override
	{
		for (const physics::Body &body : world.getBodies())
		{
			if (body.getType() != BodyType::Dynamic)
				continue;
			graphics::setColor(std::any_cast<Color>(body.getUserData()));
			physics::Shape shape = body.getShape();
			if (auto circle = shape.as<physics::CircleShape>())
				graphics::circle(graphics::DrawMode::Line, body.getX(), body.getY(), circle.getRadius());
			else if (auto polygon = shape.as<physics::PolygonShape>())
				graphics::polygon(graphics::DrawMode::Line, body.getWorldPoints(polygon.getPoints()));
		}
		graphics::setColor(1, 1, 1);
		graphics::line(0, 580, 800, 580);
		graphics::print("Click to drop something", 10, 10);
	}

	void mousePressed(float x, float y, mouse::Button, bool, int) override
	{
		drop(x, y);
	}

	physics::World world;
};

FERVOR_MAIN(Physics)
