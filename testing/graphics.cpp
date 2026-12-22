#include "test.h"

using namespace fervor::graphics;

static const float PI = 3.14159265358979f;
static const Color RED(1, 0, 0), GREEN(0, 1, 0), BLUE(0, 0, 1), YELLOW(1, 1, 0), WHITE(1, 1, 1), BLACK(0, 0, 0);

// Draws to a new canvas that starts out black.
static Texture drawTo(int width, int height, const std::function<void()> &function)
{
	Texture canvas = newCanvas(width, height);
	setCanvas(canvas);
	clear(0, 0, 0);
	setColor(WHITE);
	function();
	setColor(WHITE);
	origin();
	setCanvas();
	return canvas;
}

static const char *VERTEX_CODE = R"(
	vec4 position(mat4 transform_projection, vec4 vertex_position) {
		return transform_projection * vertex_position;
	}
)";

// Shapes.

TEST(graphics, arc)
{
	auto radians = [](float degrees) { return degrees * PI / 180; };
	checkImage(drawTo(32, 32, [&]()
	{
		arc(DrawMode::Line, 16, 16, 16, radians(0), radians(360), 10);
		arc(DrawMode::Fill, 16, 16, 16, radians(270), radians(45), 10);
		setColor(RED);
		arc(DrawMode::Line, 16, 16, 16, radians(0), radians(90), 10);
		setColor(YELLOW);
		arc(DrawMode::Line, 16, 16, 16, radians(180), radians(135), 10);
	}), "arc-1");
	checkImage(drawTo(32, 32, [&]()
	{
		arc(DrawMode::Line, ArcMode::Open, 16, 16, 16, radians(0), radians(315), 10);
		setColor(RED);
		arc(DrawMode::Fill, ArcMode::Open, 16, 16, 16, radians(0), radians(180), 10);
		setColor(YELLOW);
		arc(DrawMode::Fill, ArcMode::Open, 16, 16, 16, radians(180), radians(270), 10);
	}), "arc-2");
	checkImage(drawTo(32, 32, [&]()
	{
		arc(DrawMode::Line, ArcMode::Closed, 16, 16, 16, radians(0), radians(315), 10);
		setColor(RED);
		arc(DrawMode::Fill, ArcMode::Closed, 16, 16, 16, radians(0), radians(180), 10);
		setColor(YELLOW);
		arc(DrawMode::Line, ArcMode::Closed, 16, 16, 16, radians(180), radians(90), 10);
	}), "arc-3");
}

TEST(graphics, circle)
{
	checkImage(drawTo(32, 32, []()
	{
		circle(DrawMode::Fill, 16, 16, 16);
		setColor(RED);
		circle(DrawMode::Line, 16, 16, 16);
		setColor(YELLOW);
		circle(DrawMode::Fill, 16, 16, 8);
		setColor(GREEN);
		circle(DrawMode::Fill, 16, 16, 4);
	}), "circle-1");
}

TEST(graphics, ellipse)
{
	checkImage(drawTo(32, 32, []()
	{
		setColor(RED);
		ellipse(DrawMode::Fill, 16, 16, 16, 8);
		setColor(YELLOW);
		ellipse(DrawMode::Fill, 24, 24, 10, 24);
		setColor(1, 0, 1);
		ellipse(DrawMode::Fill, 16, 0, 8, 16);
	}), "ellipse-1");
}

TEST(graphics, line)
{
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		line({{1, 1}, {16, 1}, {16, 16}, {1, 16}, {1, 1}});
		setColor(YELLOW);
		line({{0, 0}, {8, 8}, {16, 0}, {8, 8}, {16, 16}, {8, 8}, {0, 16}});
	}), "line-1");
	CHECK_THROWS(line({{1, 1}}));
}

TEST(graphics, points)
{
	checkImage(drawTo(16, 16, []()
	{
		translate(0.5f, 0.5f);
		setColor(RED);
		points({{0, 0}, {15, 0}, {15, 15}, {0, 15}, {0, 0}});
		setColor(YELLOW);
		points({{1, 1}, {7, 7}, {14, 1}, {7, 8}, {14, 14}, {8, 8}, {1, 14}, {8, 7}});
	}), "points-1");
	Texture colored = drawTo(2, 1, []() { points({{0.5f, 0.5f}, {1.5f, 0.5f}}, {RED, BLUE}); });
	CHECK_EQ(readbackTexture(colored).getPixel(1, 0), BLUE);
}

TEST(graphics, polygon)
{
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		polygon(DrawMode::Fill, {{1, 1}, {4, 5}, {8, 10}, {16, 2}, {7, 3}, {5, 16}, {16, 16}, {1, 8}});
		setColor(YELLOW);
		polygon(DrawMode::Line, {{2, 2}, {4, 5}, {3, 7}, {8, 15}, {12, 4}, {5, 10}});
	}), "polygon-1");
}

TEST(graphics, rectangle)
{
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 0, 16, 16);
		setColor(BLUE);
		rectangle(DrawMode::Fill, 6, 6, 4, 4);
	}), "rectangle-1");
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		rectangle(DrawMode::Line, 1, 1, 15, 15);
		setColor(BLUE);
		rectangle(DrawMode::Line, 1, 1, 2, 15);
		setColor(GREEN);
		rectangle(DrawMode::Line, 11, 1, 5, 15);
	}), "rectangle-2");
}

// Drawing textures and other objects.

TEST(graphics, draw)
{
	Texture logo = newTexture("resources/love.png");
	Quad quad = newQuad(0, 0, 64, 64, logo);
	Texture first = drawTo(32, 32, [&]() { draw(logo, quad, 0, 0, 0, 1, 1, 16, 16); });
	checkImage(drawTo(32, 32, [&]()
	{
		clear(1, 0, 0);
		draw(first, 0, 0, 0, 1, 1, 0, 0, 2, 2);
		draw(first, 0, 16, 0, 0.5f, 0.5f);
		draw(first, 16, 16, 0, 0.5f);
		draw(first, math::Transform().translate(16, 0).scale(0.5f));
	}), "draw-1");
}

TEST(graphics, Quad)
{
	Texture texture = newTexture("resources/love.png");
	Quad quad = newQuad(0, 0, 32, 32, texture);
	CHECK_EQ(quad.getLayer(), 0);
	quad.setLayer(1);
	CHECK_EQ(quad.getLayer(), 1);
	CHECK_EQ(quad.getTextureDimensions(), (Vec2{64, 64}));
	Texture canvas = newCanvas(64, 64);
	canvas.renderTo([&]()
	{
		draw(texture, quad, 0, 0);
		quad.setViewport(32, 32, 32, 32, 64, 64);
		CHECK_EQ(quad.getViewport().x, 32);
		draw(texture, quad, 32, 32);
	});
	checkImage(canvas, "Quad-1");
}

static std::vector<Vertex> getMeshVertices()
{
	return {{0, 0, 0, 0, RED}, {64, 0, 1, 0, GREEN}, {64, 64, 1, 1, BLUE}, {0, 64, 0, 1, YELLOW}};
}

TEST(graphics, drawInstanced)
{
	Mesh mesh = newMesh(getMeshVertices());
	checkImage(drawTo(64, 64, [&]() { drawInstanced(mesh, 1000); }), "drawInstanced-1", {1});
}

TEST(graphics, drawLayer)
{
	Texture texture = newArrayTexture({"resources/love.png", "resources/loveinv.png", "resources/love.png", "resources/loveinv.png"});
	CHECK_EQ(texture.getLayerCount(), 4);
	checkImage(drawTo(64, 64, [&]()
	{
		drawLayer(texture, 0);
		drawLayer(texture, 1, 32, 0, 0, 0.5f);
		drawLayer(texture, 3, 0, 32, 0, 0.5f);
		drawLayer(texture, 2, 32, 32, 0, 2, 2, 16, 16);
	}), "drawLayer-1");
	CHECK_THROWS(drawLayer(texture, 4));
}

TEST(graphics, Mesh)
{
	Texture texture = newTexture("resources/love.png");
	Mesh mesh = newMesh(getMeshVertices());
	CHECK_EQ(mesh.getDrawMode(), PrimitiveType::TriangleFan);
	mesh.setDrawMode(PrimitiveType::Triangles);
	CHECK_EQ(mesh.getDrawMode(), PrimitiveType::Triangles);
	CHECK(!mesh.getDrawRange());
	mesh.setDrawRange(0, 10);
	CHECK_EQ(mesh.getDrawRange()->first, 0);
	CHECK_EQ(mesh.getDrawRange()->second, 10);
	mesh.setDrawRange();
	CHECK(!mesh.getTexture());
	mesh.setTexture(texture);
	CHECK(mesh.getTexture() == texture);
	mesh.setTexture({});
	CHECK(!mesh.getTexture());
	CHECK_EQ(mesh.getVertexCount(), 4);
	std::vector<DataMember> format = mesh.getVertexFormat();
	CHECK_EQ(format.size(), 3u);
	CHECK_EQ(format[1].format, DataFormat::FloatVec2);
	CHECK_EQ(format[2].name, "VertexColor");
	CHECK(mesh.isAttributeEnabled(2));
	mesh.setAttributeEnabled(2, false);
	CHECK(!mesh.isAttributeEnabled(2));
	CHECK_THROWS(mesh.isAttributeEnabled(9));

	CHECK_EQ(mesh.getVertex(0).color, RED);
	mesh.setVertex(1, {64, 0, 1, 0, {0, 1, 1}});
	Vertex vertex = mesh.getVertex(1);
	CHECK_EQ(vertex.x, 64);
	CHECK_EQ(vertex.u, 1);
	CHECK_EQ(vertex.color, Color(0, 1, 1));
	CHECK_EQ(mesh.getVertexAttribute(2, 2)[2], 1);
	mesh.setVertexAttribute(3, 2, {1, 0, 1, 1});
	CHECK_EQ(mesh.getVertex(3).color, Color(1, 0, 1));
	mesh.setVertices(getMeshVertices());
	CHECK_EQ(mesh.getVertex(3).color, YELLOW);
	CHECK_THROWS(mesh.getVertex(4));
	CHECK_THROWS(mesh.setVertices(getMeshVertices(), 1));

	CHECK(mesh.getVertexMap().empty());
	mesh.setVertexMap({3, 0, 1, 2});
	CHECK_EQ(mesh.getVertexMap()[2], 1u);
	mesh.setVertexMap({});
	CHECK(mesh.getVertexMap().empty());

	struct CustomVertex
	{
		float x, y, value;
	};
	const std::vector<CustomVertex> custom = {{0, 0, 5}, {1, 1, 6}, {2, 2, 7}};
	Mesh other = newMesh({{DataFormat::FloatVec2, 0}, {DataFormat::Float, 3}}, custom.data(), custom.size() * sizeof(CustomVertex));
	CHECK_EQ(other.getVertexCount(), 3);
	CHECK_EQ(other.getVertexAttribute(2, 1)[0], 7);
	CHECK_THROWS(other.getVertex(0));
	mesh.attachAttribute(3, other);
	CHECK(mesh.isAttributeEnabled(3));
	CHECK(mesh.detachAttribute(3));
	CHECK_THROWS(mesh.isAttributeEnabled(3));
}

TEST(graphics, meshFromBuffer)
{
	const std::vector<Vec2> positions = {{0, 0}, {8, 0}, {8, 8}, {0, 8}};
	BufferSettings settings;
	settings.vertex = true;
	Buffer buffer = newBuffer({{DataFormat::FloatVec2, 0}}, positions, settings);
	MeshAttribute attribute;
	attribute.buffer = buffer;
	Mesh mesh = newMesh(std::vector<MeshAttribute>{attribute});
	CHECK(mesh.getAttachedAttributes()[0].buffer == buffer);
	settings = {};
	settings.index = true;
	mesh.setIndexBuffer(newBuffer(DataFormat::Uint16, std::vector<uint16_t>{0, 1, 2, 0, 2, 3}, settings));
	mesh.setDrawMode(PrimitiveType::Triangles);
	image::ImageData image = readbackTexture(drawTo(16, 16, [&]() { setColor(RED); draw(mesh); }));
	CHECK_EQ(image.getPixel(1, 7), RED);
	CHECK_EQ(image.getPixel(7, 1), RED);
	CHECK_EQ(image.getPixel(9, 9), BLACK);
}

// Checks the value that a shader gets for a vertex attribute. The components that
// a format does not have are 0, or 1 for the last one.
template <typename T>
static void checkVertexFormat(DataFormat format, const char *type, const std::vector<T> &values, float scale = 1)
{
	Shader shader = newShader(std::string("#pragma language glsl3\n#define VALUE ") + type + R"(
		#ifdef GL_ES
		precision highp float;
		#endif
		uniform vec4 expected;
		varying float correct;
		#ifdef VERTEX
		layout(location = 0) in vec4 VertexPosition;
		layout(location = 3) in VALUE value;
		void vertexmain() {
			correct = distance(vec4(value), expected) < 0.0001 ? 1.0 : 0.0;
			love_Position = TransformProjectionMatrix * VertexPosition;
		}
		#endif
		#ifdef PIXEL
		out vec4 color;
		void pixelmain() {
			color = vec4(1.0 - correct, correct, 0.0, 1.0);
		}
		#endif
	)");
	Vec4 expected = {0, 0, 0, 1};
	for (size_t i = 0; i < values.size(); i++)
		(&expected.x)[i] = (float) values[i] / scale;
	shader.send("expected", expected);

	std::vector<uint8_t> vertices;
	for (Vec2 position : {Vec2{0, 0}, Vec2{1, 0}, Vec2{1, 1}, Vec2{0, 1}})
	{
		auto add = [&](const void *data, size_t size) { vertices.insert(vertices.end(), (const uint8_t *) data, (const uint8_t *) data + size); };
		add(&position, sizeof(position));
		add(values.data(), values.size() * sizeof(T));
		// Some systems need the size of vertices to be a multiple of 4 bytes.
		if (format == DataFormat::Uint16)
			add(values.data(), sizeof(T));
	}
	std::vector<DataDeclaration> declarations = {{DataFormat::FloatVec2, 0}, {format, 3}};
	if (format == DataFormat::Uint16)
		declarations.push_back({format, 4});
	Mesh mesh = newMesh(declarations, vertices.data(), vertices.size());
	Color color = readbackTexture(drawTo(1, 1, [&]() { setShader(shader); draw(mesh); setShader(); })).getPixel(0, 0);
	check(color == GREEN, std::string("the vertex format ") + toString(format), __FILE__, __LINE__);
}

TEST(graphics, vertexFormats)
{
	checkVertexFormat<float>(DataFormat::Float, "vec4", {0.25f});
	checkVertexFormat<float>(DataFormat::FloatVec2, "vec4", {0.25f, -2});
	checkVertexFormat<float>(DataFormat::FloatVec3, "vec4", {0.25f, -2, 3});
	checkVertexFormat<float>(DataFormat::FloatVec4, "vec4", {0.25f, -2, 3, 0.5f});

	checkVertexFormat<int32_t>(DataFormat::Int32, "ivec4", {-70000});
	checkVertexFormat<int32_t>(DataFormat::Int32Vec2, "ivec4", {-70000, 2});
	checkVertexFormat<int32_t>(DataFormat::Int32Vec3, "ivec4", {-70000, 2, 3});
	checkVertexFormat<int32_t>(DataFormat::Int32Vec4, "ivec4", {-70000, 2, 3, -4});
	checkVertexFormat<uint32_t>(DataFormat::Uint32, "uvec4", {70000});
	checkVertexFormat<uint32_t>(DataFormat::Uint32Vec2, "uvec4", {70000, 2});
	checkVertexFormat<uint32_t>(DataFormat::Uint32Vec3, "uvec4", {70000, 2, 3});
	checkVertexFormat<uint32_t>(DataFormat::Uint32Vec4, "uvec4", {70000, 2, 3, 4});

	checkVertexFormat<int8_t>(DataFormat::Snorm8Vec4, "vec4", {127, -127, 10, -100}, 127);
	checkVertexFormat<uint8_t>(DataFormat::Unorm8Vec4, "vec4", {255, 0, 10, 200}, 255);
	checkVertexFormat<int8_t>(DataFormat::Int8Vec4, "ivec4", {127, -127, 10, -100});
	checkVertexFormat<uint8_t>(DataFormat::Uint8Vec4, "uvec4", {255, 0, 10, 200});

	checkVertexFormat<int16_t>(DataFormat::Snorm16Vec2, "vec4", {32767, -1000}, 32767);
	checkVertexFormat<int16_t>(DataFormat::Snorm16Vec4, "vec4", {0, -32767, 1000, 32767}, 32767);
	checkVertexFormat<uint16_t>(DataFormat::Unorm16Vec2, "vec4", {65535, 1000}, 65535);
	checkVertexFormat<uint16_t>(DataFormat::Unorm16Vec4, "vec4", {0, 65535, 1000, 40000}, 65535);
	checkVertexFormat<int16_t>(DataFormat::Int16Vec2, "ivec4", {-30000, 1000});
	checkVertexFormat<int16_t>(DataFormat::Int16Vec4, "ivec4", {-30000, 1000, 3, -4});
	checkVertexFormat<uint16_t>(DataFormat::Uint16, "uvec4", {60000});
	checkVertexFormat<uint16_t>(DataFormat::Uint16Vec2, "uvec4", {60000, 1000});
	checkVertexFormat<uint16_t>(DataFormat::Uint16Vec4, "uvec4", {60000, 1000, 3, 4});
}

TEST(graphics, SpriteBatch)
{
	Texture texture1 = newTexture("resources/cubemap.png");
	Texture texture2 = newTexture("resources/love.png");
	Quad quad1 = newQuad(32, 12, 1, 1, texture2);
	Quad quad2 = newQuad(32, 32, 1, 1, texture2);
	SpriteBatch batch = newSpriteBatch(texture1, 5000);
	CHECK_EQ(batch.getCount(), 0);
	CHECK_EQ(batch.getBufferSize(), 5000);
	CHECK(batch.getTexture() == texture1);
	batch.setTexture(texture2);
	CHECK(batch.getTexture() == texture2);
	CHECK_EQ(batch.getColor(), WHITE);

	for (int i = 0; i < 4096; i++)
	{
		if (i % 64 == 0)
			batch.setColor(i / 64 % 2 == 0 ? WHITE : RED);
		CHECK_EQ(batch.add(quad1, (float) (i % 64), (float) (i / 64)), i);
	}
	CHECK_EQ(batch.getCount(), 4096);
	checkImage(drawTo(64, 64, [&]() { draw(batch); }), "SpriteBatch-1");

	batch.setColor(WHITE);
	for (int i = 0; i < 2048; i++)
		batch.set(i, quad2, (float) (i % 64), (float) (i / 64) + 1);
	checkImage(drawTo(64, 64, [&]() { draw(batch); }), "SpriteBatch-2");
	batch.setDrawRange(1024, 2048);
	CHECK_EQ(batch.getDrawRange()->first, 1024);
	checkImage(drawTo(64, 64, [&]() { draw(batch); }), "SpriteBatch-3");
	CHECK_THROWS(batch.set(5000, quad2));
	batch.clear();
	checkImage(drawTo(64, 64, [&]() { draw(batch); }), "SpriteBatch-4");

	Texture layers = newArrayTexture({"resources/love.png", "resources/loveinv.png"});
	SpriteBatch layerBatch = newSpriteBatch(layers, 4096);
	Quad quad3 = newQuad(32, 52, 1, 1, layers);
	auto getTransform = [](int i) { return math::Transform(0, (float) (i + 1), (float) ((i + 1) / 64), 1, 1); };
	for (int i = 0; i < 4096; i++)
		layerBatch.addLayer(0, quad3, getTransform(i));
	for (int i = 0; i < 2048; i++)
		layerBatch.setLayer(i, 1, math::Transform((float) (i + 1), (float) ((i + 1) / 64)));
	checkImage(drawTo(64, 64, [&]() { draw(layerBatch); }), "SpriteBatch-5");
}

TEST(graphics, ParticleSystem)
{
	Texture pixel = newTexture("resources/pixel.png");
	ParticleSystem particles = newParticleSystem(pixel, 1000);
	particles.start();
	particles.update(1);
	CHECK(particles.isActive());
	particles.pause();
	CHECK(particles.isPaused());
	particles.stop();
	CHECK(particles.isStopped());
	particles.start();
	particles.reset();
	CHECK_EQ(particles.getParticleLifetime().max, 0);
	particles.setParticleLifetime({1, 2});
	particles.emit(10);
	particles.update(1);
	CHECK_EQ(particles.getCount(), 10);
	particles.reset();
	CHECK_EQ(particles.getCount(), 0);
	particles.setColors({WHITE, RED});
	CHECK_EQ(particles.getColors()[1], RED);
	CHECK_THROWS(particles.setColors({}));
	particles.setEmissionArea({AreaDistribution::Uniform, 100, 50});
	CHECK_EQ(particles.getEmissionArea().distribution, AreaDistribution::Uniform);
	CHECK_EQ(particles.getEmissionArea().dy, 50);
	CHECK_EQ(particles.getEmitterLifetime(), -1);
	particles.setInsertMode(ParticleInsertMode::Random);
	CHECK_EQ(particles.getInsertMode(), ParticleInsertMode::Random);
	particles.setLinearAcceleration({1, 2}, {3, 4});
	CHECK_EQ(particles.getLinearAcceleration().second, (Vec2{3, 4}));
	CHECK_EQ(particles.getOffset(), (Vec2{0.5f, 0.5f}));
	particles.setQuads({newQuad(0, 0, 1, 1, pixel)});
	CHECK_EQ(particles.getQuads().size(), 1u);
	particles.setSizes({1, 2, 3});
	CHECK_EQ(particles.getSizes().size(), 3u);
	particles.setSpin(1, 2);
	CHECK_EQ(particles.getSpin().second, 2);
	particles.setSpeed(5);
	CHECK_EQ(particles.getSpeed().min, 5);
	CHECK(particles.getTexture() == pixel);

	ParticleSystem left = newParticleSystem(pixel, 5000);
	left.setEmissionArea({AreaDistribution::Uniform, 2, 64});
	left.setColors({RED});
	left.setEmitterLifetime(100);
	left.setEmissionRate(5000);
	ParticleSystem right = left.clone();
	right.setPosition(64, 0);
	right.setColors({GREEN});
	right.setDirection(PI);
	left.start();
	right.start();
	left.update(1);
	right.update(1);
	checkImage(drawTo(64, 64, [&]() { draw(left); draw(right); }), "ParticleSystem-1", {0, 1});
}

TEST(graphics, Video)
{
	Video video = newVideo("resources/sample.ogv");
	CHECK_EQ(video.getDimensions(), (Size{496, 502}));
	CHECK_EQ(video.getFilter().min, FilterMode::Nearest);
	CHECK(!video.isPlaying());
	CHECK(video.getSource());
	video.play();
	CHECK(video.isPlaying());
	video.pause();
	video.seek(0.2);
	CHECK_NEAR(video.tell(), 0.2, 0.001);
	video.rewind();
	CHECK_EQ(video.tell(), 0);
	checkImage(drawTo(500, 500, [&]() { clear(1, 0, 0); draw(video); }), "Video-1", {1});
	CHECK(!newVideo("resources/sample.ogv", false).getSource());
}

// Text.

static Font getTestFont()
{
	font::TrueTypeSettings settings;
	settings.hinting = font::Hinting::Normal;
	return newFont("resources/font.ttf", 8, settings);
}

TEST(graphics, Font)
{
	Font font = getTestFont();
	CHECK_EQ(font.getAscent(), 6);
	CHECK_EQ(font.getDescent(), -2);
	CHECK_EQ(font.getBaseline(), 6);
	CHECK_EQ(font.getHeight(), 8);
	font.setLineHeight(2);
	CHECK_EQ(font.getLineHeight(), 2);
	font.setLineHeight(1);
	font.setFilter(FilterMode::Linear);
	CHECK_EQ(font.getFilter().mag, FilterMode::Linear);
	font.setFilter(FilterMode::Nearest);
	CHECK_EQ(font.getKerning("a", "b"), 0);
	CHECK_EQ(font.getWidth("test"), 24);
	CHECK(font.hasGlyphs("test"));
	Font::WrapInfo wrap = font.getWrap("LÖVE is an *awesome* framework you can use to make 2D games in Lua.", 50);
	CHECK_EQ(wrap.width, 48);
	CHECK_EQ(wrap.lines.size(), 8u);
	CHECK_EQ(wrap.lines[0], "LÖVE is an ");

	auto drawText = [](const std::function<void()> &function)
	{
		Texture canvas = newCanvas(16, 16);
		canvas.renderTo(function);
		return canvas;
	};
	checkImage(drawText([&]() { setFont(font); print("Aa", 0, 5); }), "Font-1");
	Font ab = newImageFont("resources/font-letters-ab.png", "AB");
	ab.setFallbacks({newImageFont("resources/font-letters-cd.png", "CD")});
	checkImage(drawText([&]() { setFont(ab); print("AB", 0, 0); print("CD", 0, 9); }), "Font-2");
}

TEST(graphics, print)
{
	Font font = getTestFont();
	setFont(font);
	CHECK(getFont() == font);
	checkImage(drawTo(16, 16, []() { setColor(RED); print("love", 0, 3); }), "setFont-1");
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		print("love", 0, 3);
		setColor(GREEN);
		print("ooo", 0, 3, 0, 2);
		setColor(BLUE);
		print("hello", 0, 3, PI / 2, 1, 1, 0, 8);
	}), "print-1");
	checkImage(drawTo(32, 32, []()
	{
		setColor(RED);
		graphics::printf("love", 0, 0, 8, AlignMode::Left);
		setColor(GREEN);
		graphics::printf("love", 0, 5, 16, AlignMode::Right);
		setColor(BLUE);
		graphics::printf("love", 0, 7, 32, AlignMode::Center);
	}), "printf-1");
	image::ImageData colored = readbackTexture(drawTo(32, 16, [&]() { print({{"lll", RED}, {"lll", BLUE}}, font); }));
	bool red = false, blue = false;
	colored.mapPixel([&](int, int, const Color &c) { red = red || c == RED; blue = blue || c == BLUE; return c; });
	CHECK(red && blue);
}

TEST(graphics, TextBatch)
{
	Font font = getTestFont();
	TextBatch plain = newTextBatch(font, "test");
	CHECK(plain.getFont() == font);
	CHECK_EQ(plain.getWidth(), 24);
	CHECK_EQ(plain.getHeight(), 8);
	CHECK_EQ(plain.add("more text", 100), 1);
	CHECK_EQ(plain.getWidth(), 49);
	CHECK_EQ(plain.getWidth(0), 24);
	plain.clear();
	CHECK_EQ(plain.getWidth(), 0);

	TextBatch colored = newTextBatch(font, {{"test", RED}});
	colored.setf("LÖVE is an *awesome* framework you can use to make 2D games in Lua", 60, AlignMode::Right);
	colored.addf({{"overlap", YELLOW}}, 1000, AlignMode::Left);
	colored.setFont(getTestFont());
	Texture canvas = newCanvas(64, 64);
	canvas.renderTo([&]() { draw(colored, 0, 10); });
	checkImage(canvas, "Text-1");
}

// Textures and buffers.

TEST(graphics, Texture)
{
	TextureSettings settings;
	settings.mipmaps = MipmapMode::Manual;
	Texture texture = newTexture("resources/love.png", settings);
	CHECK(!texture.isCanvas());
	CHECK(!texture.isComputeWritable());
	CHECK(!texture.isCompressed());
	CHECK(!texture.isFormatLinear());
	CHECK(texture.isReadable());
	CHECK_EQ(texture.getDPIScale(), 1);
	CHECK_EQ(texture.getTextureType(), TextureType::Texture2D);
	CHECK_EQ(texture.getDepth(), 1);
	CHECK_EQ(texture.getMSAA(), 1);
	CHECK_EQ(texture.getDimensions(), (Size{64, 64}));
	CHECK_EQ(texture.getDimensions(1), (Size{32, 32}));
	CHECK_THROWS(texture.getWidth(10));
	CHECK_EQ(texture.getMipmapCount(), 7);
	CHECK(!texture.getDepthSampleMode());
	texture.setFilter(FilterMode::Linear, FilterMode::Linear, 2);
	CHECK_EQ(texture.getFilter().min, FilterMode::Linear);
	texture.setFilter(FilterMode::Nearest);
	texture.setWrap(WrapMode::Repeat);
	CHECK_EQ(texture.getWrap().vertical, WrapMode::Repeat);
	CHECK_EQ(texture.getMipmapFilter(), MipmapFilterMode::Linear);
	texture.setMipmapFilter(MipmapFilterMode::Nearest);
	CHECK_EQ(texture.getMipmapFilter(), MipmapFilterMode::Nearest);

	texture.replacePixels(image::newImageData("resources/loveinv.png"));
	Texture canvas = newCanvas(64, 64);
	canvas.renderTo([&]() { draw(texture); });
	checkImage(canvas, "Image-1");
	CHECK_THROWS(newTexture("missing.png"));
	CHECK_THROWS(draw(Texture()));

	if (isTextureFormatSupported(PixelFormat::DXT1Unorm))
		CHECK(newTexture("resources/love.dxt1").isCompressed());
}

TEST(graphics, textureTypes)
{
	Texture cube = newCubeTexture("resources/cubemap.png");
	CHECK_EQ(cube.getTextureType(), TextureType::Cube);
	Texture volume = newVolumeTexture({"resources/love.png", "resources/love2.png", "resources/love3.png"});
	CHECK_EQ(volume.getDepth(), 3);
	CHECK_THROWS(newCubeTexture(std::vector<filesystem::DataSource>{"resources/love.png"}));
	CHECK_THROWS(newArrayTexture(std::vector<filesystem::DataSource>{}));
	CHECK_EQ(newArrayCanvas(8, 8, 3).getLayerCount(), 3);
	Texture mipmaps = newTexture({image::newImageData(4, 4), image::newImageData(2, 2), image::newImageData(1, 1)});
	CHECK_EQ(mipmaps.getMipmapCount(), 3);

	Texture layers = newArrayCanvas(4, 4, 2);
	layers.renderTo([]() { clear(0, 1, 0); }, 1);
	layers.renderTo([]() { clear(1, 0, 0); }, 0);
	CHECK_EQ(readbackTexture(layers, 1).getPixel(0, 0), GREEN);
	CHECK_EQ(readbackTexture(layers, 0).getPixel(0, 0), RED);
}

TEST(graphics, Canvas)
{
	TextureSettings settings;
	settings.mipmaps = MipmapMode::Auto;
	settings.debugName = "testcanvas";
	Texture canvas = newCanvas(100, 100, settings);
	CHECK(canvas.isCanvas());
	CHECK_EQ(canvas.getMipmapMode(), MipmapMode::Auto);
	CHECK_EQ(canvas.getDebugName(), "testcanvas");
	canvas.renderTo([]() { setColor(RED); rectangle(DrawMode::Fill, 0, 0, 200, 200); setColor(WHITE); });
	checkImage(canvas, "Canvas-1");
	checkImage(canvas, "Canvas-2");

	Texture white = newTexture(image::newImageData(1, 1));
	auto drawWith = [&](const char *code)
	{
		push(StackType::All);
		setCanvas(canvas);
		setShader(newShader(code));
		draw(white, 0, 0, 0, 100);
		pop();
	};
	drawWith(R"(
		vec4 effect(vec4 c, Image tex, vec2 tc, vec2 pc) {
			return tc.y > 0.5 ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 1.0, 0.0, 1.0);
		}
	)");
	checkImage(canvas, "Canvas-3");
	drawWith(R"(
		vec4 effect(vec4 c, Image tex, vec2 tc, vec2 pc) {
			highp vec2 value = pc / love_ScreenSize.xy;
			highp vec2 quantized = (floor(255.0 * value + 0.5) + 0.1) / 255.0;
			return vec4(quantized, 0.0, 1.0);
		}
	)");
	checkImage(canvas, "Canvas-4");

	settings = {};
	settings.format = PixelFormat::Depth16Unorm;
	settings.readable = true;
	Texture depth = newCanvas(100, 100, settings);
	depth.setDepthSampleMode(CompareMode::Equal);
	CHECK(depth.getDepthSampleMode() == CompareMode::Equal);
}

TEST(graphics, setCanvas)
{
	CHECK(!getCanvas());
	Texture canvas1 = newCanvas(16, 16);
	TextureSettings settings;
	settings.mipmaps = MipmapMode::Auto;
	Texture canvas2 = newCanvas(16, 16, settings);
	setCanvas(canvas1);
	CHECK(getCanvas() == canvas1);
	clear(1, 0, 0);
	setCanvas(canvas2);
	CHECK(getCanvas() == canvas2);
	clear(0, 0, 0);
	draw(canvas1);
	setCanvas();
	CHECK(!getCanvas());
	checkImage(canvas2, "setCanvas-1");
	checkImage(readbackTexture(canvas2, 0, 1), "setCanvas-2");

	RenderTargets targets;
	targets.colors = {canvas1, newCanvas(16, 16)};
	targets.depth = true;
	setCanvas(targets);
	CHECK_EQ(getRenderTargets().colors.size(), 2u);
	CHECK(getRenderTargets().depth);
	clear({Color(1, 0, 0), Color(0, 0, 1)});
	setCanvas();
	CHECK_EQ(readbackTexture(targets.colors[1].texture).getPixel(0, 0), BLUE);
}

TEST(graphics, layeredRendering)
{
	if (!isSupported(Feature::ShaderLayer) || !isSupported(Feature::GLSL4))
		SKIP("rendering to layers from shaders is not supported");
	Shader shader = newShader(R"(
		#pragma language glsl4
		#ifdef VERTEX
		restrict readonly buffer ColorsBuffer
		{
			vec4 Colors[];
		};
		vec4 position(mat4 viewModelTransform, vec4 vertexPosition)
		{
			VaryingColor *= Colors[gl_InstanceID];
			gl_Layer = gl_InstanceID;
			return viewModelTransform * vertexPosition;
		}
		#endif
	)");
	Mesh mesh = newMesh({{0, 0}, {32, 0}, {32, 32}, {32, 32}, {0, 32}, {0, 0}}, PrimitiveType::Triangles);
	Texture canvas = newArrayCanvas(256, 256, 4);
	BufferSettings settings;
	settings.shaderStorage = true;
	Buffer buffer = newBuffer(DataFormat::FloatVec4, 4, settings);
	shader.send("ColorsBuffer", buffer);
	buffer.setArrayData(std::vector<Vec4>{{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {1, 0, 1, 1}});
	setShader(shader);
	RenderTargets targets;
	targets.colors = {canvas};
	targets.shaderLayer = true;
	setCanvas(targets);
	clear(1, 1, 1);
	drawInstanced(mesh, 4, 10, 10);
	setShader();
	setCanvas();
	for (int i = 0; i < 4; i++)
		checkImage(readbackTexture(canvas, i), "setCanvas-" + std::to_string(i + 3));
}

TEST(graphics, Buffer)
{
	const std::vector<DataDeclaration> format = {
		{DataFormat::FloatVec2, 0, "VertexPosition"},
		{DataFormat::FloatVec2, 1, "VertexTexCoord"},
		{DataFormat::Unorm8Vec4, 2, "VertexColor"},
	};
	BufferSettings settings;
	settings.vertex = true;
	settings.debugName = "testvertexbuffer";
	Buffer buffer = newBuffer(format, 4, settings);
	CHECK_EQ(buffer.getElementCount(), 4u);
	CHECK_EQ(buffer.getElementStride(), 20u);
	CHECK_EQ(buffer.getSize(), 80u);
	CHECK(buffer.getSettings().vertex);
	CHECK(!buffer.getSettings().index);
	CHECK_EQ(buffer.getDebugName(), "testvertexbuffer");
	CHECK_EQ(buffer.getFormat().size(), 3u);
	CHECK_EQ(buffer.getFormat()[2].offset, 16u);
	CHECK_EQ(buffer.getFormat()[1].name, "VertexTexCoord");
	buffer.setArrayData(std::vector<uint8_t>(40, 1), 2);
	buffer.clear(0, 8);
	CHECK_THROWS(buffer.setArrayData(std::vector<uint8_t>(40, 1), 3));
	CHECK_THROWS(buffer.setArrayData(std::vector<uint8_t>(30, 1)));
	CHECK_THROWS(newBuffer(format, 0, settings));
}

TEST(graphics, readback)
{
	BufferSettings settings;
	settings.vertex = true;
	const std::vector<DataDeclaration> format = {{DataFormat::Uint32, 0}};
	const std::vector<uint32_t> values = {1, 2, 3, 4};
	Buffer source = newBuffer(format, values, settings);
	Buffer destination = newBuffer(format, 4, settings);
	copyBuffer(source, destination, 4, 0, 8);
	data::ByteData data = readbackBuffer(destination);
	CHECK_EQ(data.get<uint32_t>(0), 2u);
	CHECK_EQ(data.get<uint32_t>(4), 3u);
	CHECK_EQ(data.get<uint32_t>(8), 0u);
	CHECK_EQ(readbackBuffer(source, 12, 4).get<uint32_t>(0), 4u);

	Texture canvas = drawTo(8, 8, []() { clear(0, 1, 0); });
	GraphicsReadback readback = readbackTextureAsync(canvas, 0, 0, IntRect{0, 0, 2, 3});
	readback.wait();
	CHECK(readback.isComplete());
	CHECK(!readback.hasError());
	CHECK_EQ(readback.getImageData().getDimensions(), (Size{2, 3}));
	CHECK_EQ(readback.getImageData().getPixel(1, 1), GREEN);
}

TEST(graphics, captureScreenshot)
{
	image::ImageData image;
	captureScreenshot([&](const image::ImageData &data) { image = data; });
	captureScreenshot("screenshot.png");
	clear(0, 0, 1);
	present();
	CHECK(image);
	CHECK_EQ(image.getDimensions(), getPixelDimensions());
	CHECK_EQ(image.getPixel(5, 5), BLUE);
	CHECK(filesystem::remove("screenshot.png"));
	CHECK_THROWS(captureScreenshot("screenshot.unknown"));
}

// Shaders.

TEST(graphics, Shader)
{
	ShaderOptions options;
	options.debugName = "testshader";
	Shader shader1 = newShader(R"(
		uniform Image tex2;
		vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
			return Texel(tex2, texture_coords) * color;
		}
	)", VERTEX_CODE, options);
	CHECK_EQ(shader1.getWarnings(), "");
	CHECK(!shader1.hasUniform("tex1"));
	CHECK(shader1.hasUniform("tex2"));
	CHECK(shader1.hasStage(ShaderStage::Pixel));
	CHECK(!shader1.hasStage(ShaderStage::Compute));
	CHECK_EQ(shader1.getDebugName(), "testshader");
	CHECK_THROWS(shader1.send("tex1", 1));
	CHECK_THROWS(shader1.send("tex2", 1));
	CHECK_THROWS(newShader("vec4 effect(vec4 c, Image t, vec2 tc, vec2 pc) { float x = c; return c; }"));
	CHECK_THROWS(newShader("missing.glsl"));

	Shader shader3 = newShader(R"(
		uniform vec4 col;
		uniform float overwrite;
		vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
			vec4 texcol = Texel(tex, texture_coords);
			return overwrite == 1.0 ? col : texcol * color;
		}
	)", VERTEX_CODE);
	Texture canvas = newCanvas(16, 16);
	push(StackType::All);
	setCanvas(canvas);
	setColor(YELLOW);
	shader3.send("overwrite", 1);
	shader3.sendColor("col", RED);
	setShader(shader3);
	CHECK(getShader() == shader3);
	rectangle(DrawMode::Fill, 0, 0, 8, 8);
	setShader();
	shader3.send("overwrite", 0.0f);
	setShader(shader3);
	rectangle(DrawMode::Fill, 8, 8, 8, 8);
	pop();
	checkImage(canvas, "Shader-1");

	Shader shader7 = newShader(R"(
		uniform vec3 vec3s[3];
		vec4 effect(vec4 vcolor, Image tex, vec2 tc, vec2 pc) {
			return vec4(vec3s[1], 1.0);
		}
	)");
	shader7.send("vec3s", std::vector<Vec3>{{0, 0, 1}, {0, 1, 0}, {1, 0, 0}});
	CHECK_THROWS(shader7.send("vec3s", 1.0f));
	checkImage(drawTo(16, 16, [&]() { setShader(shader7); rectangle(DrawMode::Fill, 0, 0, 16, 16); setShader(); }), "Shader-2");
}

// Draws a pixel with a shader and returns its color.
static Color evaluate(const Shader &shader)
{
	return readbackTexture(drawTo(1, 1, [&]() { setShader(shader); rectangle(DrawMode::Fill, 0, 0, 1, 1); setShader(); })).getPixel(0, 0);
}

TEST(graphics, uniforms)
{
	Shader shader = newShader(R"(
		uniform mat4 matrix;
		uniform mat2 small;
		uniform bool booleans[3];
		uniform ivec2 integers;
		uniform Image textures[2];
		vec4 effect(vec4 vcolor, Image tex, vec2 tc, vec2 pc) {
			vec4 p = matrix * vec4(0.0, 0.0, 0.0, 1.0);
			vec2 s = small * vec2(1.0, 0.0);
			bool valid = p.x == 3.0 && p.y == 4.0 && s == vec2(1.0, 3.0) && !booleans[0] && booleans[2] && integers == ivec2(5, -6);
			return valid ? Texel(textures[1], tc) : vec4(1.0, 0.0, 0.0, 1.0);
		}
	)");
	Texture red = drawTo(1, 1, []() { clear(1, 0, 0); }), green = drawTo(1, 1, []() { clear(0, 1, 0); });
	shader.send("matrix", math::Transform(3, 4));
	shader.sendMatrix("small", {1, 2, 3, 4});
	shader.send("booleans", std::vector<int>{0, 0, 1});
	shader.send("integers", std::vector<int>{5, -6});
	shader.send("textures", std::vector<Texture>{red, green});
	CHECK_EQ(evaluate(shader), GREEN);
	shader.send("integers", Vec2{5, 6});
	CHECK_EQ(evaluate(shader), RED);
	shader.send("integers", {5, -6});
	CHECK_EQ(evaluate(shader), GREEN);
	const int integers[] = {5, -6};
	shader.sendData("integers", integers, sizeof(integers));
	CHECK_EQ(evaluate(shader), GREEN);
	shader.sendMatrix("small", {1, 3, 2, 4}, math::MatrixLayout::ColumnMajor);
	CHECK_EQ(evaluate(shader), GREEN);
}

TEST(graphics, partialElements)
{
	BufferSettings settings;
	settings.vertex = true;
	const float data[] = {1, 2, 3};
	CHECK_THROWS(newBuffer({{DataFormat::FloatVec2, 0}}, data, sizeof(data), settings));
	CHECK_THROWS(newMesh({{DataFormat::FloatVec2, 0}}, data, sizeof(data)));
}

TEST(graphics, setShader)
{
	Shader shader = newShader(R"(
		vec4 effect(vec4 color, Image tex, vec2 texture_coords, vec2 screen_coords) {
			return vec4(1.0, 1.0, 0.0, 1.0);
		}
	)", VERTEX_CODE);
	checkImage(drawTo(16, 16, [&]()
	{
		setShader(shader);
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 0, 16, 16);
		setShader();
	}), "setShader-1");
	CHECK(!getShader());
}

TEST(graphics, validateShader)
{
	bool gles = getRendererInfo().name.find("OpenGL ES") != std::string::npos;
	CHECK(validateShader(gles, "nothing here", "or here").has_value());
	CHECK(!validateShader(gles, "vec4 effect(vec4 c, Image t, vec2 tc, vec2 pc) { return c; }", VERTEX_CODE));
}

TEST(graphics, computeShader)
{
	if (!isSupported(Feature::GLSL4))
		SKIP("compute shaders are not supported");
	Shader shader = newComputeShader(R"(
		layout (local_size_x = 4, local_size_y = 1, local_size_z = 1) in;
		buffer Values { int values[]; };
		void computemain() { values[gl_GlobalInvocationID.x] *= 2; }
	)");
	CHECK(shader.hasStage(ShaderStage::Compute));
	CHECK_EQ(shader.getLocalThreadgroupSize().x, 4);
	CHECK_EQ(shader.getBufferFormat("Values")[0].format, DataFormat::Int32);
	BufferSettings settings;
	settings.shaderStorage = true;
	Buffer buffer = newBuffer(DataFormat::Int32, std::vector<int32_t>{1, 2, 3, 4}, settings);
	shader.send("Values", buffer);
	dispatchThreadgroups(shader, 1);
	data::ByteData result = readbackBuffer(buffer);
	CHECK_EQ(result.get<int32_t>(0), 2);
	CHECK_EQ(result.get<int32_t>(12), 8);
}

// State.

TEST(graphics, clear)
{
	checkImage(drawTo(16, 16, []() { clear(1, 1, 0); }), "clear-1");
	Texture unchanged = drawTo(1, 1, []() { clear(1, 0, 0); clear(std::optional<Color>()); });
	CHECK_EQ(readbackTexture(unchanged).getPixel(0, 0), RED);
}

TEST(graphics, colors)
{
	CHECK_EQ(getColor(), WHITE);
	CHECK_EQ(getBackgroundColor(), BLACK);
	setBackgroundColor(1, 0.5f, 0);
	CHECK_EQ(getBackgroundColor(), Color(1, 0.5f, 0));
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		CHECK_EQ(getColor(), RED);
		rectangle(DrawMode::Fill, 0, 0, 16, 1);
		setColor(YELLOW);
		rectangle(DrawMode::Fill, 0, 1, 16, 1);
		setColor(0, 1, 0, 0.5f);
		rectangle(DrawMode::Fill, 0, 2, 16, 1);
		setColor(BLUE);
		rectangle(DrawMode::Fill, 0, 3, 16, 1);
	}), "setColor-1");
	checkImage(drawTo(16, 16, []()
	{
		setColorMask({true, true, false, true});
		CHECK(!getColorMask().b);
		rectangle(DrawMode::Fill, 0, 0, 16, 16);
		setColorMask();
		CHECK(getColorMask().b);
	}), "setColorMask-1");
}

TEST(graphics, setBlendMode)
{
	CHECK(getBlendMode() == std::pair(BlendMode::Alpha, BlendAlphaMode::AlphaMultiply));
	checkImage(drawTo(16, 16, []()
	{
		clear(0.5f, 0.5f, 0.5f);
		setBlendMode(BlendMode::Add);
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 0, 1, 1);
		setBlendMode(BlendMode::Subtract);
		setColor(1, 1, 1, 0.5f);
		rectangle(DrawMode::Fill, 15, 0, 1, 1);
		setBlendMode(BlendMode::Multiply, BlendAlphaMode::Premultiplied);
		setColor(GREEN);
		rectangle(DrawMode::Fill, 15, 15, 1, 1);
		setBlendMode(BlendMode::Replace, BlendAlphaMode::Premultiplied);
		setColor(0, 0, 1, 0.5f);
		rectangle(DrawMode::Fill, 0, 15, 1, 1);
		setBlendMode(BlendMode::Alpha);
	}), "setBlendMode-1", {1});
	BlendState state = getBlendState();
	CHECK(state.enable);
	state.operationRGB = BlendOperation::Max;
	setBlendState(state);
	CHECK_EQ(getBlendMode().first, BlendMode::Custom);
	CHECK_EQ(getBlendState().operationRGB, BlendOperation::Max);
}

TEST(graphics, scissor)
{
	CHECK(!getScissor());
	checkImage(drawTo(16, 16, []()
	{
		setScissor(0, 0, 8, 16);
		CHECK(*getScissor() == (Rect{0, 0, 8, 16}));
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 0, 16, 16);
		setScissor();
	}), "setScissor-1");
	checkImage(drawTo(16, 16, []()
	{
		setScissor(0, 0, 8, 16);
		intersectScissor(0, 0, 4, 4);
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 0, 16, 16);
		setScissor();
	}), "intersectScissor-1");
	CHECK_THROWS(setScissor(0, 0, -1, 0));
}

TEST(graphics, stencil)
{
	Texture canvas = newCanvas(16, 16);
	RenderTargets targets;
	targets.colors = {canvas};
	targets.stencil = true;
	setCanvas(targets);
	clear(0, 0, 0);
	setStencilState({StencilAction::Replace, CompareMode::Always, 1});
	CHECK_EQ(getStencilState().action, StencilAction::Replace);
	circle(DrawMode::Fill, 8, 8, 6);
	setStencilState({StencilAction::Keep, CompareMode::Greater, 0});
	setColor(RED);
	rectangle(DrawMode::Fill, 0, 0, 16, 16);
	setStencilState();
	setCanvas();
	checkImage(canvas, "setStencilState-1");
	setStencilMode(StencilMode::Test, 3);
	CHECK(getStencilMode() == std::pair(StencilMode::Test, 3));
	setStencilMode();
	CHECK_EQ(getStencilMode().first, StencilMode::Off);
}

TEST(graphics, lines)
{
	const std::vector<Vec2> points = {{0, 1}, {8, 1}, {8, 8}};
	checkImage(drawTo(16, 16, [&]()
	{
		setLineWidth(2);
		setColor(RED);
		setLineJoin(LineJoin::Bevel);
		line(points);
		translate(0, 4);
		setColor(YELLOW);
		setLineJoin(LineJoin::None);
		CHECK_EQ(getLineJoin(), LineJoin::None);
		line(points);
		translate(0, 4);
		setColor(BLUE);
		setLineJoin(LineJoin::Miter);
		line(points);
	}), "setLineJoin-1");
	checkImage(drawTo(16, 16, [&]()
	{
		setLineWidth(1);
		setColor(RED);
		line(0, 1, 16, 1);
		translate(0, 4);
		setLineStyle(LineStyle::Smooth);
		line(0, 1, 16, 1);
		setLineStyle(LineStyle::Rough);
	}), "setLineStyle-1", {1});
	checkImage(drawTo(16, 16, [&]()
	{
		setColor(RED);
		setLineWidth(2);
		line(points);
		translate(0, 4);
		setColor(YELLOW);
		setLineWidth(3);
		line(points);
		translate(0, 4);
		setColor(BLUE);
		setLineWidth(4);
		CHECK_EQ(getLineWidth(), 4);
		line(points);
	}), "setLineWidth-1");
}

TEST(graphics, frontFaceWinding)
{
	CHECK_EQ(getFrontFaceWinding(), Winding::CounterClockwise);
	Shader shader = newShader(R"(
		vec4 effect(vec4 c, Image tex, vec2 tc, vec2 pc) {
			return gl_FrontFacing ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);
		}
	)");
	Texture texture = newTexture(image::newImageData(1, 1));
	checkImage(drawTo(16, 16, [&]() { setShader(shader); draw(texture, 0, 0, 0, 16); setShader(); }), "setFrontFaceWinding-1");
}

TEST(graphics, wireframe)
{
	if (getRendererInfo().name.find("OpenGL ES") != std::string::npos)
		SKIP("wireframe is not supported on OpenGL ES");
	checkImage(drawTo(16, 16, []()
	{
		setWireframe(true);
		CHECK(isWireframe());
		setColor(YELLOW);
		rectangle(DrawMode::Fill, 2, 2, 13, 13);
		setWireframe(false);
	}), "setWireframe-1", {0, 1});
}

TEST(graphics, otherState)
{
	setDepthMode(CompareMode::LessEqual, true);
	CHECK(getDepthMode() == std::pair(CompareMode::LessEqual, true));
	setDepthMode();
	CHECK(getDepthMode() == std::pair(CompareMode::Always, false));
	setMeshCullMode(CullMode::Back);
	CHECK_EQ(getMeshCullMode(), CullMode::Back);
	setPointSize(3);
	CHECK_EQ(getPointSize(), 3);
	setDefaultFilter(FilterMode::Linear, FilterMode::Nearest);
	CHECK_EQ(getDefaultFilter().min, FilterMode::Linear);
	CHECK_EQ(newCanvas(1, 1).getFilter().mag, FilterMode::Nearest);
	setDefaultMipmapFilter(MipmapFilterMode::None);
	CHECK_EQ(getDefaultMipmapFilter(), MipmapFilterMode::None);
	reset();
	CHECK_EQ(getMeshCullMode(), CullMode::None);
	CHECK_EQ(getPointSize(), 1);
}

// Coordinate system.

TEST(graphics, transforms)
{
	auto drawSquare = [](float size, const std::function<void()> &transform)
	{
		return drawTo(16, 16, [&]() { setColor(RED); transform(); rectangle(DrawMode::Fill, 0, 0, size, size); });
	};
	checkImage(drawSquare(1, []() { applyTransform(math::Transform(10, 0)); }), "applyTransform-1");
	checkImage(drawSquare(1, []() { translate(10, 10); shear(20, 20); origin(); }), "origin-1");
	checkImage(drawSquare(1, []() { push(); translate(10, 10); shear(20, 20); pop(); }), "pop-1");
	checkImage(drawTo(16, 16, []()
	{
		push();
		scale(1);
		shear(20, 20);
		push();
		translate(1, 1);
		CHECK_EQ(getStackDepth(), 2);
		pop();
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 0, 1, 1);
		pop();
	}), "push-1");
	checkImage(drawSquare(1, []() { scale(2); translate(10, 10); replaceTransform(math::Transform(10, 0)); }), "replaceTransform-1");
	checkImage(drawSquare(4, []() { translate(4, 0); rotate(PI / 2); }), "rotate-1");
	checkImage(drawSquare(4, []() { scale(4); }), "scale-1");
	checkImage(drawSquare(4, []() { shear(2, 0); }), "shear-1");
	checkImage(drawSquare(4, []() { shear(0, 2); }), "shear-2");
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		for (Vec2 offset : {Vec2{5, 0}, Vec2{0, 5}, Vec2{-5, 0}, Vec2{0, -5}})
		{
			translate(offset.x, offset.y);
			rectangle(DrawMode::Fill, 0, 0, 1, 1);
		}
	}), "translate-1");
	checkImage(drawTo(16, 16, []()
	{
		setColor(RED);
		rectangle(DrawMode::Fill, 0, 4, 1, 1);
		const float projection[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0};
		setProjection(math::Transform::fromMatrix(projection));
		setColor(GREEN);
		rectangle(DrawMode::Fill, 2, 2, 1, 1);
		resetProjection();
		setColor(BLUE);
		rectangle(DrawMode::Fill, 8, 8, 1, 1);
	}), "resetProjection-1");
	translate(1, 5);
	CHECK_EQ(transformPoint({0, 0}), (Vec2{1, 5}));
	CHECK_EQ(inverseTransformPoint({1, 5}), (Vec2{0, 0}));
	CHECK_THROWS(pop());
}

// Information.

TEST(graphics, information)
{
	CHECK(isCreated());
	CHECK(isActive());
	CHECK(!isGammaCorrect());
	window::Mode mode = window::getMode();
	CHECK_EQ(getDimensions(), (Size{mode.width, mode.height}));
	CHECK_EQ(getPixelDimensions(), getDimensions());
	CHECK_EQ(getDPIScale(), 1);
	RendererInfo info = getRendererInfo();
	CHECK(!info.name.empty() && !info.version.empty());
	CHECK(isTextureFormatSupported(PixelFormat::RGBA8Unorm, {true}));
	CHECK(isTextureTypeSupported(TextureType::Texture2D));
	CHECK(getSystemLimit(SystemLimit::TextureSize) >= 2048);
	flushBatch();
	int before = getStats().drawCalls;
	drawTo(8, 8, []() { rectangle(DrawMode::Fill, 0, 0, 8, 8); });
	flushBatch();
	CHECK_EQ(getStats().drawCalls, before + 1);
	CHECK(getStats().textures > 0);
}
