#include "graphics.h"

#include "fervor/window.h"

#include "filesystem/FileData.h"
#include "font/Rasterizer.h"
#include "image/CompressedImageData.h"
#include "image/Image.h"
#include "image/ImageData.h"
#include "video/VideoStream.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <memory>
#include <utility>

namespace fervor
{
namespace graphics
{

using LoveCompressed = love::image::CompressedImageData;
using LoveImage = love::image::ImageData;
using math::Transform;

LoveGraphics *instance()
{
	return getModule<LoveGraphics>(love::Module::M_GRAPHICS, "graphics");
}

LoveGraphics *createdInstance()
{
	LoveGraphics *gfx = instance();
	if (!gfx->isCreated())
		throw love::Exception("Graphics cannot be used without a window.");
	return gfx;
}

std::vector<love::font::ColoredString> toLove(const Text &text)
{
	std::vector<love::font::ColoredString> strings;
	for (const ColoredString &string : text.getStrings())
		strings.push_back({string.string, fervor::toLove(string.color)});
	return strings;
}

lg::SamplerState setFilter(lg::SamplerState state, FilterMode min, FilterMode mag, int anisotropy)
{
	state.minFilter = convert<lg::SamplerState::FilterMode>(min);
	state.magFilter = convert<lg::SamplerState::FilterMode>(mag);
	state.maxAnisotropy = (love::uint8) std::min(std::max(anisotropy, 1), (int) LOVE_UINT8_MAX);
	return state;
}

Filter getFilter(const lg::SamplerState &state)
{
	return {convert<FilterMode>(state.minFilter), convert<FilterMode>(state.magFilter), state.maxAnisotropy};
}

// Textures.

static LoveTexture::Settings toLove(const TextureSettings &settings, TextureType type)
{
	LoveTexture::Settings s;
	s.type = convert<lg::TextureType>(type);
	s.format = convert<love::PixelFormat>(settings.format);
	s.mipmaps = convert<LoveTexture::MipmapsMode>(settings.mipmaps);
	s.mipmapCount = settings.mipmapCount;
	s.linear = settings.linear;
	s.dpiScale = settings.dpiScale.value_or(1.0f);
	s.msaa = settings.msaa;
	s.renderTarget = settings.canvas;
	s.computeWrite = settings.computeWrite;
	s.viewFormats = convertAll<love::PixelFormat>(settings.viewFormats);
	if (settings.readable)
		s.readable.set(*settings.readable);
	s.debugName = settings.debugName;
	return s;
}

static Texture newTexture(const LoveTexture::Settings &settings, const LoveTexture::Slices *slices = nullptr)
{
	return adopt<Texture>(createdInstance()->newTexture(settings, slices));
}

static Texture newEmptyTexture(TextureType type, int width, int height, int layers, const TextureSettings &settings)
{
	LoveTexture::Settings s = toLove(settings, type);
	s.width = width;
	s.height = height;
	s.layers = layers;
	return newTexture(s);
}

struct Image
{
	love::StrongRef<LoveImage> image;
	love::StrongRef<LoveCompressed> compressed;

	Image(const filesystem::DataSource &source)
	{
		love::Data *data = get<love::Data>(source.getData());
		auto module = getModule<love::image::Image>(love::Module::M_IMAGE, "image");
		if (auto imageData = dynamic_cast<LoveImage *>(data))
			image.set(imageData);
		else if (auto compressedData = dynamic_cast<LoveCompressed *>(data))
			compressed.set(compressedData);
		else if (module->isCompressed(data))
			compressed.set(module->newCompressedData(data), love::Acquire::NORETAIN);
		else
			image.set(module->newImageData(data), love::Acquire::NORETAIN);
	}

	love::image::ImageDataBase *getBase() const
	{
		return image ? (love::image::ImageDataBase *) image.get() : compressed->getSlice(0, 0);
	}
};

// Reads the scale from names such as "image@2x.png".
static float parseDPIScale(const filesystem::DataSource &source)
{
	auto file = dynamic_cast<love::filesystem::FileData *>(get<love::Data>(source.getData()));
	if (!file)
		return 1.0f;
	const std::string &name = file->getName();
	size_t at = name.rfind('@');
	if (at == std::string::npos || at + 2 >= name.size() || (name.back() != 'x' && name.back() != 'X'))
		return 1.0f;
	long scale = std::strtol(name.c_str() + at + 1, nullptr, 10);
	return scale > 0 ? (float) scale : 1.0f;
}

static LoveTexture::Settings toLove(const TextureSettings &settings, TextureType type, const filesystem::DataSource &source)
{
	LoveTexture::Settings s = toLove(settings, type);
	if (!settings.dpiScale)
		s.dpiScale = parseDPIScale(source);
	return s;
}

static void checkNotEmpty(const std::vector<filesystem::DataSource> &sources)
{
	if (sources.empty())
		throw love::Exception("Need at least one image to create a texture.");
}

Texture newTexture(const filesystem::DataSource &source, const TextureSettings &settings)
{
	LoveTexture::Settings s = toLove(settings, TextureType::Texture2D, source);
	LoveTexture::Slices slices(lg::TEXTURE_2D);
	Image image(source);
	if (image.image)
		slices.set(0, 0, image.image);
	else
		slices.add(image.compressed, 0, 0, false, s.mipmaps != LoveTexture::MIPMAPS_NONE);
	return newTexture(s, &slices);
}

Texture newTexture(const std::vector<filesystem::DataSource> &mipmaps, const TextureSettings &settings)
{
	checkNotEmpty(mipmaps);
	LoveTexture::Slices slices(lg::TEXTURE_2D);
	for (size_t i = 0; i < mipmaps.size(); i++)
		slices.set(0, (int) i, Image(mipmaps[i]).getBase());
	LoveTexture::Settings s = toLove(settings, TextureType::Texture2D, mipmaps[0]);
	if (mipmaps.size() > 1 && s.mipmaps == LoveTexture::MIPMAPS_NONE)
		s.mipmaps = LoveTexture::MIPMAPS_MANUAL;
	return newTexture(s, &slices);
}

Texture newTexture(int width, int height, const TextureSettings &settings)
{
	return newEmptyTexture(TextureType::Texture2D, width, height, 1, settings);
}

Texture newCubeTexture(const filesystem::DataSource &source, const TextureSettings &settings)
{
	LoveTexture::Settings s = toLove(settings, TextureType::Cube, source);
	LoveTexture::Slices slices(lg::TEXTURE_CUBE);
	Image image(source);
	if (image.image)
	{
		auto faces = getModule<love::image::Image>(love::Module::M_IMAGE, "image")->newCubeFaces(image.image);
		for (size_t i = 0; i < faces.size(); i++)
			slices.set((int) i, 0, faces[i]);
	}
	else
		slices.add(image.compressed, 0, 0, true, s.mipmaps != LoveTexture::MIPMAPS_NONE);
	return newTexture(s, &slices);
}

// Creates a texture where each image is a layer.
static Texture newLayeredTexture(TextureType type, const std::vector<filesystem::DataSource> &layers, const TextureSettings &settings)
{
	checkNotEmpty(layers);
	LoveTexture::Settings s = toLove(settings, type, layers[0]);
	LoveTexture::Slices slices(s.type);
	for (size_t i = 0; i < layers.size(); i++)
	{
		Image image(layers[i]);
		if (image.image)
			slices.set((int) i, 0, image.image);
		else
			slices.add(image.compressed, (int) i, 0, false, s.mipmaps != LoveTexture::MIPMAPS_NONE);
	}
	return newTexture(s, &slices);
}

Texture newCubeTexture(const std::vector<filesystem::DataSource> &faces, const TextureSettings &settings)
{
	if (faces.size() != 6)
		throw love::Exception("Cubemap images must have 6 faces.");
	return newLayeredTexture(TextureType::Cube, faces, settings);
}

Texture newCubeTexture(int size, const TextureSettings &settings)
{
	return newEmptyTexture(TextureType::Cube, size, size, 1, settings);
}

Texture newArrayTexture(const std::vector<filesystem::DataSource> &layers, const TextureSettings &settings)
{
	return newLayeredTexture(TextureType::Array, layers, settings);
}

Texture newArrayTexture(int width, int height, int layers, const TextureSettings &settings)
{
	return newEmptyTexture(TextureType::Array, width, height, layers, settings);
}

Texture newVolumeTexture(const filesystem::DataSource &source, const TextureSettings &settings)
{
	LoveTexture::Settings s = toLove(settings, TextureType::Volume, source);
	LoveTexture::Slices slices(lg::TEXTURE_VOLUME);
	Image image(source);
	if (image.image)
	{
		auto layers = getModule<love::image::Image>(love::Module::M_IMAGE, "image")->newVolumeLayers(image.image);
		for (size_t i = 0; i < layers.size(); i++)
			slices.set((int) i, 0, layers[i]);
	}
	else
		slices.add(image.compressed, 0, 0, true, s.mipmaps != LoveTexture::MIPMAPS_NONE);
	return newTexture(s, &slices);
}

Texture newVolumeTexture(const std::vector<filesystem::DataSource> &layers, const TextureSettings &settings)
{
	return newLayeredTexture(TextureType::Volume, layers, settings);
}

Texture newVolumeTexture(int width, int height, int depth, const TextureSettings &settings)
{
	return newEmptyTexture(TextureType::Volume, width, height, depth, settings);
}

Texture newTextureView(const Texture &texture, const TextureViewSettings &settings)
{
	LoveTexture::ViewSettings s;
	if (settings.format)
		s.format.set(convert<love::PixelFormat>(*settings.format));
	if (settings.type)
		s.type.set(convert<lg::TextureType>(*settings.type));
	if (settings.mipmapStart)
		s.mipmapStart.set(*settings.mipmapStart);
	if (settings.mipmapCount)
		s.mipmapCount.set(*settings.mipmapCount);
	if (settings.layerStart)
		s.layerStart.set(*settings.layerStart);
	if (settings.layerCount)
		s.layerCount.set(*settings.layerCount);
	s.debugName = settings.debugName;
	return adopt<Texture>(createdInstance()->newTextureView(get<LoveTexture>(texture), s));
}

static TextureSettings toCanvas(const TextureSettings &settings)
{
	TextureSettings s = settings;
	s.canvas = true;
	if (!s.dpiScale)
		s.dpiScale = (float) createdInstance()->getScreenDPIScale();
	return s;
}

Texture newCanvas() { return newCanvas(getWidth(), getHeight()); }
Texture newCanvas(int width, int height, const TextureSettings &settings) { return newTexture(width, height, toCanvas(settings)); }
Texture newArrayCanvas(int width, int height, int layers, const TextureSettings &settings) { return newArrayTexture(width, height, layers, toCanvas(settings)); }
Texture newCubeCanvas(int size, const TextureSettings &settings) { return newCubeTexture(size, toCanvas(settings)); }
Texture newVolumeCanvas(int width, int height, int depth, const TextureSettings &settings) { return newVolumeTexture(width, height, depth, toCanvas(settings)); }

// Other objects.

Quad newQuad(float x, float y, float width, float height, float textureWidth, float textureHeight)
{
	return adopt<Quad>(createdInstance()->newQuad({x, y, width, height}, textureWidth, textureHeight));
}

Quad newQuad(float x, float y, float width, float height, const Texture &texture)
{
	return newQuad(x, y, width, height, (float) texture.getWidth(), (float) texture.getHeight());
}

Font newFont(int size, const font::TrueTypeSettings &settings) { return newFont(font::newTrueTypeRasterizer(size, settings)); }
Font newFont(const filesystem::DataSource &source, int size, const font::TrueTypeSettings &settings) { return newFont(font::newTrueTypeRasterizer(source, size, settings)); }
Font newFont(const filesystem::DataSource &source) { return newFont(font::newRasterizer(source)); }

Font newFont(const font::Rasterizer &rasterizer)
{
	return adopt<Font>(createdInstance()->newFont(get<love::font::Rasterizer>(rasterizer)));
}

Font newImageFont(const filesystem::DataSource &image, const std::string &glyphs, int extraSpacing)
{
	return newFont(font::newImageRasterizer(image::newImageData(image), glyphs, extraSpacing));
}

SpriteBatch newSpriteBatch(const Texture &texture, int maxSprites, DataUsage usage)
{
	return adopt<SpriteBatch>(createdInstance()->newSpriteBatch(get<LoveTexture>(texture), maxSprites, convert<lg::BufferDataUsage>(usage)));
}

TextBatch newTextBatch(const Font &font)
{
	return adopt<TextBatch>(createdInstance()->newTextBatch(get<LoveFont>(font)));
}

TextBatch newTextBatch(const Font &font, const Text &text)
{
	return adopt<TextBatch>(createdInstance()->newTextBatch(get<LoveFont>(font), toLove(text)));
}

ParticleSystem newParticleSystem(const Texture &texture, int bufferSize)
{
	if (bufferSize < 1 || (love::uint32) bufferSize > lg::ParticleSystem::MAX_PARTICLES)
		throw love::Exception("Invalid ParticleSystem size.");
	return adopt<ParticleSystem>(createdInstance()->newParticleSystem(get<LoveTexture>(texture), bufferSize));
}

Video newVideo(const std::string &filename, std::optional<bool> audio, float dpiScale)
{
	Video video = newVideo(video::newVideoStream(filename), dpiScale);
	if (audio.value_or(true))
	{
		try
		{
			audio::Source source = audio::newSource(filename, audio::SourceType::Stream);
			video.setSource(source);
			return video;
		}
		catch (const Exception &)
		{
			if (audio)
				throw;
		}
	}
	video.getStream().setSync();
	return video;
}

Video newVideo(const video::VideoStream &stream, float dpiScale)
{
	return adopt<Video>(createdInstance()->newVideo(get<love::video::VideoStream>(stream), dpiScale));
}

// Shaders.

static std::string getShaderSource(const std::string &source)
{
	if (source.find('\n') == std::string::npos)
	{
		if (filesystem::getInfo(source))
			return filesystem::read(source);

		// Short strings with an extension are most likely meant to be filenames.
		size_t dot = source.find('.');
		if (source.size() < 64 && dot != std::string::npos && source.find_first_of("; ", dot) == std::string::npos)
			throw love::Exception("Could not open file %s. Does not exist.", source.c_str());
	}
	return source;
}

static LoveShader::CompileOptions toLove(const ShaderOptions &options)
{
	LoveShader::CompileOptions o;
	o.defines = options.defines;
	o.debugName = options.debugName;
	o.features[LoveShader::FEATURE_WRITE] = options.write;
	return o;
}

static std::vector<std::string> getStages(const std::string &code, const std::string &vertexCode)
{
	std::vector<std::string> stages = {getShaderSource(code)};
	if (!vertexCode.empty())
		stages.push_back(getShaderSource(vertexCode));
	return stages;
}

Shader newShader(const std::string &code, const ShaderOptions &options)
{
	return newShader(code, "", options);
}

Shader newShader(const std::string &pixelCode, const std::string &vertexCode, const ShaderOptions &options)
{
	return adopt<Shader>(createdInstance()->newShader(getStages(pixelCode, vertexCode), toLove(options)));
}

Shader newComputeShader(const std::string &code, const ShaderOptions &options)
{
	return adopt<Shader>(createdInstance()->newComputeShader(getShaderSource(code), toLove(options)));
}

std::optional<std::string> validateShader(bool gles, const std::string &code, const std::string &vertexCode, const ShaderOptions &options)
{
	std::string error;
	try
	{
		if (createdInstance()->validateShader(gles, getStages(code, vertexCode), toLove(options), error))
			return {};
	}
	catch (const Exception &e)
	{
		error = e.what();
	}
	return error;
}

// Drawing.

void draw(const Drawable &drawable, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	draw(drawable, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void draw(const Drawable &drawable, const Transform &transform)
{
	createdInstance()->draw(get<lg::Drawable>(drawable), fervor::toLove(transform));
}

void draw(const Texture &texture, const Quad &quad, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	draw(texture, quad, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void draw(const Texture &texture, const Quad &quad, const Transform &transform)
{
	createdInstance()->draw(get<LoveTexture>(texture), get<lg::Quad>(quad), fervor::toLove(transform));
}

void drawLayer(const Texture &texture, int layer, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	drawLayer(texture, layer, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void drawLayer(const Texture &texture, int layer, const Transform &transform)
{
	createdInstance()->drawLayer(get<LoveTexture>(texture), layer, fervor::toLove(transform));
}

void drawLayer(const Texture &texture, int layer, const Quad &quad, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	drawLayer(texture, layer, quad, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void drawLayer(const Texture &texture, int layer, const Quad &quad, const Transform &transform)
{
	createdInstance()->drawLayer(get<LoveTexture>(texture), layer, get<lg::Quad>(quad), fervor::toLove(transform));
}

void drawInstanced(const Mesh &mesh, int instances, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	drawInstanced(mesh, instances, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void drawInstanced(const Mesh &mesh, int instances, const Transform &transform)
{
	createdInstance()->drawInstanced(get<LoveMesh>(mesh), fervor::toLove(transform), instances);
}

void drawIndirect(const Mesh &mesh, const Buffer &arguments, int index, const Transform &transform)
{
	createdInstance()->drawIndirect(get<LoveMesh>(mesh), fervor::toLove(transform), get<LoveBuffer>(arguments), index);
}

void drawFromShader(PrimitiveType type, int vertexCount, int instances, const Texture &texture)
{
	createdInstance()->drawFromShader(convert<lg::PrimitiveType>(type), vertexCount, instances, getOptional<LoveTexture>(texture));
}

void drawFromShader(const Buffer &indexBuffer, int indexCount, int instances, int startIndex, const Texture &texture)
{
	createdInstance()->drawFromShader(get<LoveBuffer>(indexBuffer), indexCount, instances, startIndex, getOptional<LoveTexture>(texture));
}

void drawFromShaderIndirect(PrimitiveType type, const Buffer &arguments, int index, const Texture &texture)
{
	createdInstance()->drawFromShaderIndirect(convert<lg::PrimitiveType>(type), get<LoveBuffer>(arguments), index, getOptional<LoveTexture>(texture));
}

void drawFromShaderIndirect(const Buffer &indexBuffer, const Buffer &arguments, int index, const Texture &texture)
{
	createdInstance()->drawFromShaderIndirect(get<LoveBuffer>(indexBuffer), get<LoveBuffer>(arguments), index, getOptional<LoveTexture>(texture));
}

void print(const Text &text, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	print(text, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void print(const Text &text, const Transform &transform)
{
	createdInstance()->print(toLove(text), fervor::toLove(transform));
}

void print(const Text &text, const Font &font, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	print(text, font, Transform(x, y, angle, sx, sy, ox, oy, kx, ky));
}

void print(const Text &text, const Font &font, const Transform &transform)
{
	createdInstance()->print(toLove(text), get<LoveFont>(font), fervor::toLove(transform));
}

void printf(const Text &text, float x, float y, float limit, AlignMode align, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	printf(text, Transform(x, y, angle, sx, sy, ox, oy, kx, ky), limit, align);
}

void printf(const Text &text, const Transform &transform, float limit, AlignMode align)
{
	createdInstance()->printf(toLove(text), limit, convert<LoveFont::AlignMode>(align), fervor::toLove(transform));
}

void printf(const Text &text, const Font &font, float x, float y, float limit, AlignMode align, float angle, float sx, float sy, float ox, float oy, float kx, float ky)
{
	printf(text, font, Transform(x, y, angle, sx, sy, ox, oy, kx, ky), limit, align);
}

void printf(const Text &text, const Font &font, const Transform &transform, float limit, AlignMode align)
{
	createdInstance()->printf(toLove(text), get<LoveFont>(font), limit, convert<LoveFont::AlignMode>(align), fervor::toLove(transform));
}

void point(float x, float y)
{
	love::Vector2 position(x, y);
	createdInstance()->points(&position, nullptr, 1);
}

void points(const std::vector<Vec2> &points)
{
	createdInstance()->points(fervor::toLove(points).data(), nullptr, points.size());
}

void points(const std::vector<Vec2> &points, const std::vector<Color> &colors)
{
	if (points.size() != colors.size())
		throw love::Exception("The number of points and colors must be the same.");
	std::vector<love::Colorf> c;
	for (const Color &color : colors)
		c.push_back(fervor::toLove(color));
	createdInstance()->points(fervor::toLove(points).data(), c.data(), points.size());
}

void line(float x1, float y1, float x2, float y2)
{
	love::Vector2 vertices[2] = {{x1, y1}, {x2, y2}};
	createdInstance()->polyline(vertices, 2);
}

void line(const std::vector<Vec2> &points)
{
	if (points.size() < 2)
		throw love::Exception("Need at least two vertices to draw a line.");
	createdInstance()->polyline(fervor::toLove(points).data(), points.size());
}

void polygon(DrawMode mode, const std::vector<Vec2> &points)
{
	if (points.size() < 3)
		throw love::Exception("Need at least three vertices to draw a polygon.");
	std::vector<love::Vector2> vertices = fervor::toLove(points);
	vertices.push_back(vertices[0]);
	createdInstance()->polygon(convert<LoveGraphics::DrawMode>(mode), vertices.data(), vertices.size());
}

void rectangle(DrawMode mode, float x, float y, float width, float height)
{
	createdInstance()->rectangle(convert<LoveGraphics::DrawMode>(mode), x, y, width, height);
}

void rectangle(DrawMode mode, float x, float y, float width, float height, float rx, float ry, int segments)
{
	auto m = convert<LoveGraphics::DrawMode>(mode);
	if (segments > 0)
		createdInstance()->rectangle(m, x, y, width, height, rx, ry, segments);
	else
		createdInstance()->rectangle(m, x, y, width, height, rx, ry);
}

void circle(DrawMode mode, float x, float y, float radius, int segments)
{
	ellipse(mode, x, y, radius, radius, segments);
}

void ellipse(DrawMode mode, float x, float y, float rx, float ry, int segments)
{
	auto m = convert<LoveGraphics::DrawMode>(mode);
	if (segments > 0)
		createdInstance()->ellipse(m, x, y, rx, ry, segments);
	else
		createdInstance()->ellipse(m, x, y, rx, ry);
}

void arc(DrawMode mode, float x, float y, float radius, float angle1, float angle2, int segments)
{
	arc(mode, ArcMode::Pie, x, y, radius, angle1, angle2, segments);
}

void arc(DrawMode mode, ArcMode arcMode, float x, float y, float radius, float angle1, float angle2, int segments)
{
	auto m = convert<LoveGraphics::DrawMode>(mode);
	auto a = convert<LoveGraphics::ArcMode>(arcMode);
	if (segments > 0)
		createdInstance()->arc(m, a, x, y, radius, angle1, angle2, segments);
	else
		createdInstance()->arc(m, a, x, y, radius, angle1, angle2);
}

static lg::OptionalColorD toLove(const std::optional<Color> &color)
{
	lg::OptionalColorD c;
	if (color)
		c.set(love::ColorD(color->r, color->g, color->b, color->a));
	return c;
}

template <typename L, typename T>
static L toOptional(const std::optional<T> &value)
{
	L result;
	if (value)
		result.set(*value);
	return result;
}

void clear(float r, float g, float b, float a, std::optional<int> stencil, std::optional<double> depth)
{
	clear(Color(r, g, b, a), stencil, depth);
}

void clear(const std::optional<Color> &color, std::optional<int> stencil, std::optional<double> depth)
{
	createdInstance()->clear(toLove(color), toOptional<love::OptionalInt>(stencil), toOptional<love::OptionalDouble>(depth));
}

void clear(const std::vector<std::optional<Color>> &colors, std::optional<int> stencil, std::optional<double> depth)
{
	std::vector<lg::OptionalColorD> c;
	for (const auto &color : colors)
		c.push_back(toLove(color));
	createdInstance()->clear(c, toOptional<love::OptionalInt>(stencil), toOptional<love::OptionalDouble>(depth));
}

void discard(bool color, bool depthStencil)
{
	size_t count = std::max<size_t>(1, instance()->getRenderTargets().colors.size());
	discard(std::vector<bool>(count, color), depthStencil);
}

void discard(const std::vector<bool> &colors, bool depthStencil) { createdInstance()->discard(colors, depthStencil); }

// An exception that was thrown by a screenshot callback during present.
static std::exception_ptr screenshotError;

void present()
{
	createdInstance()->present(nullptr);
	if (screenshotError)
		std::rethrow_exception(std::exchange(screenshotError, nullptr));
}

void flushBatch() { createdInstance()->flushBatchedDraws(); }

using ScreenshotCallback = std::function<void(const image::ImageData &)>;

static void onScreenshot(const LoveGraphics::ScreenshotInfo *info, LoveImage *image, void *)
{
	if (!info)
		return;
	std::unique_ptr<ScreenshotCallback> callback((ScreenshotCallback *) info->data);
	if (!image)
		return;
	try
	{
		(*callback)(wrap<image::ImageData>(image));
	}
	catch (...)
	{
		screenshotError = std::current_exception();
	}
}

void captureScreenshot(const ScreenshotCallback &callback)
{
	auto data = std::make_unique<ScreenshotCallback>(callback);
	LoveGraphics::ScreenshotInfo info;
	info.callback = onScreenshot;
	info.data = data.get();
	createdInstance()->captureScreenshot(info);
	data.release();
}

void captureScreenshot(const std::string &filename)
{
	std::string extension = filename.substr(filename.rfind('.') + 1);
	std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return (char) std::tolower(c); });
	image::EncodedFormat format;
	if (!fromString(extension, format))
		throw love::Exception("Invalid encoded image format: %s", extension.c_str());
	captureScreenshot([=](const image::ImageData &image)
	{
		try
		{
			image.encode(format, filename);
		}
		catch (const Exception &e)
		{
			std::fprintf(stderr, "Screenshot encoding or saving failed: %s\n", e.what());
		}
	});
}

void dispatchThreadgroups(const Shader &shader, int x, int y, int z)
{
	createdInstance()->dispatchThreadgroups(get<LoveShader>(shader), x, y, z);
}

void dispatchIndirect(const Shader &shader, const Buffer &arguments, int index)
{
	createdInstance()->dispatchIndirect(get<LoveShader>(shader), get<LoveBuffer>(arguments), index);
}

// Copies and readbacks.

static love::Rect toRect(const Texture &texture, int mipmap, const std::optional<IntRect> &rect)
{
	if (rect)
		return {rect->x, rect->y, rect->width, rect->height};
	Size size = texture.getPixelDimensions(mipmap);
	return {0, 0, size.width, size.height};
}

static size_t getSizeAfter(const Buffer &buffer, size_t offset)
{
	if (offset > buffer.getSize())
		throw love::Exception("The offset must not be larger than the size of the buffer.");
	return buffer.getSize() - offset;
}

void copyBuffer(const Buffer &source, const Buffer &destination, size_t sourceOffset, size_t destinationOffset)
{
	copyBuffer(source, destination, sourceOffset, destinationOffset, std::min(getSizeAfter(source, sourceOffset), getSizeAfter(destination, destinationOffset)));
}

void copyBuffer(const Buffer &source, const Buffer &destination, size_t sourceOffset, size_t destinationOffset, size_t size)
{
	createdInstance()->copyBuffer(get<LoveBuffer>(source), get<LoveBuffer>(destination), sourceOffset, destinationOffset, size);
}

void copyBufferToTexture(const Buffer &source, const Texture &destination, size_t sourceOffset, int sourceWidth, int layer, int mipmap, std::optional<IntRect> rect)
{
	createdInstance()->copyBufferToTexture(get<LoveBuffer>(source), get<LoveTexture>(destination), sourceOffset, sourceWidth, layer, mipmap, toRect(destination, mipmap, rect));
}

void copyTextureToBuffer(const Texture &source, const Buffer &destination, int layer, int mipmap, std::optional<IntRect> rect, size_t destinationOffset, int destinationWidth)
{
	createdInstance()->copyTextureToBuffer(get<LoveTexture>(source), get<LoveBuffer>(destination), layer, mipmap, toRect(source, mipmap, rect), destinationOffset, destinationWidth);
}

data::ByteData readbackBuffer(const Buffer &buffer)
{
	return readbackBuffer(buffer, 0, buffer.getSize());
}

data::ByteData readbackBuffer(const Buffer &buffer, size_t offset, size_t size)
{
	return adopt<data::ByteData>(createdInstance()->readbackBuffer(get<LoveBuffer>(buffer), offset, size, nullptr, 0));
}

GraphicsReadback readbackBufferAsync(const Buffer &buffer)
{
	return readbackBufferAsync(buffer, 0, buffer.getSize());
}

GraphicsReadback readbackBufferAsync(const Buffer &buffer, size_t offset, size_t size)
{
	return adopt<GraphicsReadback>(createdInstance()->readbackBufferAsync(get<LoveBuffer>(buffer), offset, size, nullptr, 0));
}

image::ImageData readbackTexture(const Texture &texture, int layer, int mipmap, std::optional<IntRect> rect)
{
	return adopt<image::ImageData>(createdInstance()->readbackTexture(get<LoveTexture>(texture), layer, mipmap, toRect(texture, mipmap, rect), nullptr, 0, 0));
}

GraphicsReadback readbackTextureAsync(const Texture &texture, int layer, int mipmap, std::optional<IntRect> rect)
{
	return adopt<GraphicsReadback>(createdInstance()->readbackTextureAsync(get<LoveTexture>(texture), layer, mipmap, toRect(texture, mipmap, rect), nullptr, 0, 0));
}

// State.

void reset() { createdInstance()->reset(); }
void setColor(float r, float g, float b, float a) { instance()->setColor(love::Colorf(r, g, b, a)); }
void setColor(const Color &color) { instance()->setColor(fervor::toLove(color)); }
Color getColor() { return fromLove(instance()->getColor()); }
void setBackgroundColor(float r, float g, float b, float a) { setBackgroundColor(Color(r, g, b, a)); }
void setBackgroundColor(const Color &color) { instance()->setBackgroundColor(fervor::toLove(color)); }
Color getBackgroundColor() { return fromLove(instance()->getBackgroundColor()); }
void setFont(const Font &font) { instance()->setFont(get<LoveFont>(font)); }
Font getFont() { return wrap<Font>(createdInstance()->getFont()); }

void setShader(const Shader &shader)
{
	if (shader)
		createdInstance()->setShader(get<LoveShader>(shader));
	else
		createdInstance()->setShader();
}

Shader getShader() { return wrap<Shader>(instance()->getShader()); }
void setCanvas() { createdInstance()->setRenderTarget(); }

void setCanvas(const Texture &canvas, int layer, int mipmap)
{
	if (canvas)
		createdInstance()->setRenderTarget(LoveGraphics::RenderTarget(get<LoveTexture>(canvas), layer, mipmap), 0);
	else
		setCanvas();
}

static LoveGraphics::RenderTarget toLove(const RenderTarget &target)
{
	return LoveGraphics::RenderTarget(get<LoveTexture>(target.texture), target.layer, target.mipmap);
}

void setCanvas(const RenderTargets &targets)
{
	LoveGraphics::RenderTargets t;
	for (const RenderTarget &color : targets.colors)
		t.colors.push_back(toLove(color));
	if (targets.depthStencil.texture)
		t.depthStencil = toLove(targets.depthStencil);
	if (targets.depth)
		t.temporaryRTFlags |= LoveGraphics::TEMPORARY_RT_DEPTH;
	if (targets.stencil)
		t.temporaryRTFlags |= LoveGraphics::TEMPORARY_RT_STENCIL;
	t.shaderLayer = targets.shaderLayer;

	if (t.getFirstTarget().texture)
		createdInstance()->setRenderTargets(t);
	else
		setCanvas();
}

RenderTargets getRenderTargets()
{
	LoveGraphics::RenderTargets t = instance()->getRenderTargets();
	auto convertTarget = [](const LoveGraphics::RenderTarget &target)
	{
		return RenderTarget(wrap<Texture>(target.texture), target.slice, target.mipmap);
	};

	RenderTargets targets;
	for (const auto &color : t.colors)
		targets.colors.push_back(convertTarget(color));
	targets.depthStencil = convertTarget(t.depthStencil);
	targets.depth = (t.temporaryRTFlags & LoveGraphics::TEMPORARY_RT_DEPTH) != 0;
	targets.stencil = (t.temporaryRTFlags & LoveGraphics::TEMPORARY_RT_STENCIL) != 0;
	targets.shaderLayer = t.shaderLayer;
	return targets;
}

Texture getCanvas()
{
	RenderTargets targets = getRenderTargets();
	return targets.colors.empty() ? Texture() : targets.colors[0].texture;
}

static love::FRect toScissor(float x, float y, float width, float height)
{
	if (width < 0 || height < 0)
		throw love::Exception("Can't set scissor with negative width and/or height.");
	return {x, y, width, height};
}

void setScissor() { createdInstance()->setScissor(); }
void setScissor(float x, float y, float width, float height) { createdInstance()->setScissor(toScissor(x, y, width, height)); }
void intersectScissor(float x, float y, float width, float height) { createdInstance()->intersectScissor(toScissor(x, y, width, height)); }

std::optional<Rect> getScissor()
{
	love::FRect rect;
	if (!instance()->getScissor(rect))
		return {};
	return Rect{rect.x, rect.y, rect.w, rect.h};
}

void setStencilMode(StencilMode mode, int value)
{
	if (mode == StencilMode::Off)
		createdInstance()->setStencilMode();
	else
		createdInstance()->setStencilMode(convert<lg::StencilMode>(mode), value);
}

std::pair<StencilMode, int> getStencilMode()
{
	int value = 0;
	auto mode = convert<StencilMode>(instance()->getStencilMode(value));
	return {mode, value};
}

void setStencilState(const StencilState &state)
{
	lg::StencilState s;
	s.action = convert<lg::StencilAction>(state.action);
	s.compare = convert<lg::CompareMode>(state.compare);
	s.value = state.value;
	s.readMask = state.readMask;
	s.writeMask = state.writeMask;
	createdInstance()->setStencilState(s);
}

StencilState getStencilState()
{
	const lg::StencilState &s = instance()->getStencilState();
	return {convert<StencilAction>(s.action), convert<CompareMode>(s.compare), s.value, s.readMask, s.writeMask};
}

void setDepthMode(CompareMode compare, bool write) { createdInstance()->setDepthMode(convert<lg::CompareMode>(compare), write); }

std::pair<CompareMode, bool> getDepthMode()
{
	lg::CompareMode compare = lg::COMPARE_ALWAYS;
	bool write = false;
	instance()->getDepthMode(compare, write);
	return {convert<CompareMode>(compare), write};
}

void setMeshCullMode(CullMode mode) { createdInstance()->setMeshCullMode(convert<lg::CullMode>(mode)); }
CullMode getMeshCullMode() { return convert<CullMode>(instance()->getMeshCullMode()); }
void setFrontFaceWinding(Winding winding) { createdInstance()->setFrontFaceWinding(convert<lg::Winding>(winding)); }
Winding getFrontFaceWinding() { return convert<Winding>(instance()->getFrontFaceWinding()); }

void setColorMask(const ColorMask &mask)
{
	lg::ColorChannelMask m;
	m.r = mask.r;
	m.g = mask.g;
	m.b = mask.b;
	m.a = mask.a;
	createdInstance()->setColorMask(m);
}

ColorMask getColorMask()
{
	lg::ColorChannelMask mask = instance()->getColorMask();
	return {mask.r, mask.g, mask.b, mask.a};
}

void setBlendMode(BlendMode mode, BlendAlphaMode alphaMode)
{
	createdInstance()->setBlendMode(convert<lg::BlendMode>(mode), convert<lg::BlendAlpha>(alphaMode));
}

std::pair<BlendMode, BlendAlphaMode> getBlendMode()
{
	lg::BlendAlpha alphaMode = lg::BLENDALPHA_MULTIPLY;
	auto mode = convert<BlendMode>(instance()->getBlendMode(alphaMode));
	return {mode, convert<BlendAlphaMode>(alphaMode)};
}

void setBlendState(const BlendState &state)
{
	lg::BlendState s;
	s.enable = state.enable;
	s.operationRGB = convert<lg::BlendOperation>(state.operationRGB);
	s.operationA = convert<lg::BlendOperation>(state.operationA);
	s.srcFactorRGB = convert<lg::BlendFactor>(state.srcFactorRGB);
	s.srcFactorA = convert<lg::BlendFactor>(state.srcFactorA);
	s.dstFactorRGB = convert<lg::BlendFactor>(state.dstFactorRGB);
	s.dstFactorA = convert<lg::BlendFactor>(state.dstFactorA);
	createdInstance()->setBlendState(s);
}

BlendState getBlendState()
{
	const lg::BlendState &s = instance()->getBlendState();
	BlendState state;
	state.enable = s.enable;
	state.operationRGB = convert<BlendOperation>(s.operationRGB);
	state.operationA = convert<BlendOperation>(s.operationA);
	state.srcFactorRGB = convert<BlendFactor>(s.srcFactorRGB);
	state.srcFactorA = convert<BlendFactor>(s.srcFactorA);
	state.dstFactorRGB = convert<BlendFactor>(s.dstFactorRGB);
	state.dstFactorA = convert<BlendFactor>(s.dstFactorA);
	return state;
}

void setDefaultFilter(FilterMode filter) { setDefaultFilter(filter, filter); }

void setDefaultFilter(FilterMode min, FilterMode mag, int anisotropy)
{
	instance()->setDefaultSamplerState(setFilter(instance()->getDefaultSamplerState(), min, mag, anisotropy));
}

Filter getDefaultFilter() { return getFilter(instance()->getDefaultSamplerState()); }

void setDefaultMipmapFilter(MipmapFilterMode filter, float sharpness)
{
	lg::SamplerState state = instance()->getDefaultSamplerState();
	state.mipmapFilter = convert<lg::SamplerState::MipmapFilterMode>(filter);
	state.lodBias = -sharpness;
	instance()->setDefaultSamplerState(state);
}

MipmapFilterMode getDefaultMipmapFilter() { return convert<MipmapFilterMode>(instance()->getDefaultSamplerState().mipmapFilter); }
void setLineWidth(float width) { instance()->setLineWidth(width); }
float getLineWidth() { return instance()->getLineWidth(); }
void setLineStyle(LineStyle style) { instance()->setLineStyle(convert<LoveGraphics::LineStyle>(style)); }
LineStyle getLineStyle() { return convert<LineStyle>(instance()->getLineStyle()); }
void setLineJoin(LineJoin join) { instance()->setLineJoin(convert<LoveGraphics::LineJoin>(join)); }
LineJoin getLineJoin() { return convert<LineJoin>(instance()->getLineJoin()); }
void setPointSize(float size) { instance()->setPointSize(size); }
float getPointSize() { return instance()->getPointSize(); }
void setWireframe(bool enable) { createdInstance()->setWireframe(enable); }
bool isWireframe() { return instance()->isWireframe(); }

// Coordinate system.

void push(StackType type) { instance()->push(convert<LoveGraphics::StackType>(type)); }
void pop() { createdInstance()->pop(); }
int getStackDepth() { return (int) instance()->getStackDepth(); }
void origin() { instance()->origin(); }
void translate(float x, float y) { instance()->translate(x, y); }
void rotate(float angle) { instance()->rotate(angle); }
void scale(float sx, float sy) { instance()->scale(sx, std::isnan(sy) ? sx : sy); }
void shear(float kx, float ky) { instance()->shear(kx, ky); }
void applyTransform(const Transform &transform) { instance()->applyTransform(fervor::toLove(transform)); }
void replaceTransform(const Transform &transform) { instance()->replaceTransform(fervor::toLove(transform)); }
Vec2 transformPoint(Vec2 point) { return fromLove(instance()->transformPoint(fervor::toLove(point))); }
Vec2 inverseTransformPoint(Vec2 point) { return fromLove(instance()->inverseTransformPoint(fervor::toLove(point))); }
void setProjection(const Transform &projection) { instance()->setProjection(fervor::toLove(projection)); }
void resetProjection() { instance()->resetProjection(); }

// Information.

bool isCreated() { return instance()->isCreated(); }
bool isActive() { return instance()->isActive(); }
bool isGammaCorrect() { return lg::isGammaCorrect(); }
bool isLowPowerPreferred() { return lg::isLowPowerPreferred(); }
int getWidth() { return instance()->getWidth(); }
int getHeight() { return instance()->getHeight(); }
Size getDimensions() { return {getWidth(), getHeight()}; }
int getPixelWidth() { return instance()->getPixelWidth(); }
int getPixelHeight() { return instance()->getPixelHeight(); }
Size getPixelDimensions() { return {getPixelWidth(), getPixelHeight()}; }
double getDPIScale() { return instance()->getScreenDPIScale(); }

bool isSupported(Feature feature) { return instance()->getCapabilities().features[(int) feature]; }
bool isTextureTypeSupported(TextureType type) { return instance()->getCapabilities().textureTypes[(int) type]; }

bool isTextureFormatSupported(PixelFormat format, const FormatUsage &usage)
{
	auto f = convert<love::PixelFormat>(format);
	love::uint32 flags = lg::PIXELFORMATUSAGEFLAGS_NONE;
	if (usage.canvas)
		flags |= lg::PIXELFORMATUSAGEFLAGS_RENDERTARGET;
	if (usage.readable.value_or(!love::isPixelFormatDepthStencil(f)))
		flags |= lg::PIXELFORMATUSAGEFLAGS_SAMPLE;
	if (usage.computeWrite)
		flags |= lg::PIXELFORMATUSAGEFLAGS_COMPUTEWRITE;
	if (usage.shaderAtomics)
		flags |= lg::PIXELFORMATUSAGEFLAGS_SHADERATOMICS;
	return createdInstance()->isPixelFormatSupported(f, flags);
}

double getSystemLimit(SystemLimit limit) { return instance()->getCapabilities().limits[(int) limit]; }

RendererInfo getRendererInfo()
{
	LoveGraphics::RendererInfo info = createdInstance()->getRendererInfo();
	return {info.name, info.version, info.vendor, info.device};
}

Stats getStats()
{
	LoveGraphics::Stats s = instance()->getStats();
	return {s.drawCalls, s.drawCallsBatched, s.renderTargetSwitches, s.shaderSwitches, s.textures, s.fonts, s.buffers, s.textureMemory, s.bufferMemory};
}

}
}
