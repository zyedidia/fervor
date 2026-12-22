#pragma once

#include "font.h"
#include "math.h"
#include "video.h"

#include <initializer_list>
#include <map>
#include <type_traits>

namespace fervor
{
namespace graphics
{

enum class Renderer
{
	None, OpenGL, Metal, Vulkan,
};
FERVOR_ENUM(Renderer);

enum class DrawMode
{
	Line, Fill,
};
FERVOR_ENUM(DrawMode);

enum class ArcMode
{
	Open, Closed, Pie,
};
FERVOR_ENUM(ArcMode);

enum class LineStyle
{
	Rough, Smooth,
};
FERVOR_ENUM(LineStyle);

enum class LineJoin
{
	None, Miter, Bevel,
};
FERVOR_ENUM(LineJoin);

enum class StackType
{
	All, Transform,
};
FERVOR_ENUM(StackType);

enum class AlignMode
{
	Left, Center, Right, Justify,
};
FERVOR_ENUM(AlignMode);

enum class BlendMode
{
	Alpha, Add, Subtract, Multiply, Lighten, Darken, Screen, Replace, None, Custom,
};
FERVOR_ENUM(BlendMode);

enum class BlendAlphaMode
{
	AlphaMultiply, Premultiplied,
};
FERVOR_ENUM(BlendAlphaMode);

enum class BlendFactor
{
	Zero, One, SrcColor, OneMinusSrcColor, SrcAlpha, OneMinusSrcAlpha,
	DstColor, OneMinusDstColor, DstAlpha, OneMinusDstAlpha, SrcAlphaSaturated,
};
FERVOR_ENUM(BlendFactor);

enum class BlendOperation
{
	Add, Subtract, ReverseSubtract, Min, Max,
};
FERVOR_ENUM(BlendOperation);

enum class StencilMode
{
	Off, Draw, Test, Custom,
};
FERVOR_ENUM(StencilMode);

enum class StencilAction
{
	Keep, Zero, Replace, Increment, Decrement, IncrementWrap, DecrementWrap, Invert,
};
FERVOR_ENUM(StencilAction);

enum class CompareMode
{
	Less, LessEqual, Equal, GreaterEqual, Greater, NotEqual, Always, Never,
};
FERVOR_ENUM(CompareMode);

enum class CullMode
{
	None, Back, Front,
};
FERVOR_ENUM(CullMode);

enum class Winding
{
	Clockwise, CounterClockwise,
};
FERVOR_ENUM(Winding);

enum class FilterMode
{
	Linear, Nearest,
};
FERVOR_ENUM(FilterMode);

enum class MipmapFilterMode
{
	None, Linear, Nearest,
};
FERVOR_ENUM(MipmapFilterMode);

enum class WrapMode
{
	Clamp, ClampZero, ClampOne, Repeat, MirroredRepeat,
};
FERVOR_ENUM(WrapMode);

enum class TextureType
{
	Texture2D, Volume, Array, Cube,
};
FERVOR_ENUM(TextureType);

enum class MipmapMode
{
	None, Manual, Auto,
};
FERVOR_ENUM(MipmapMode);

enum class PrimitiveType
{
	Triangles, TriangleStrip, TriangleFan, Points,
};
FERVOR_ENUM(PrimitiveType);

enum class AttributeStep
{
	PerVertex, PerInstance,
};
FERVOR_ENUM(AttributeStep);

enum class DataUsage
{
	Stream, Dynamic, Static, Readback,
};
FERVOR_ENUM(DataUsage);

enum class IndexDataType
{
	Uint16, Uint32,
};
FERVOR_ENUM(IndexDataType);

enum class DataFormat
{
	Float, FloatVec2, FloatVec3, FloatVec4,
	FloatMat2x2, FloatMat2x3, FloatMat2x4,
	FloatMat3x2, FloatMat3x3, FloatMat3x4,
	FloatMat4x2, FloatMat4x3, FloatMat4x4,
	Int32, Int32Vec2, Int32Vec3, Int32Vec4,
	Uint32, Uint32Vec2, Uint32Vec3, Uint32Vec4,
	Snorm8Vec4, Unorm8Vec4, Int8Vec4, Uint8Vec4,
	Snorm16Vec2, Snorm16Vec4, Unorm16Vec2, Unorm16Vec4,
	Int16Vec2, Int16Vec4, Uint16, Uint16Vec2, Uint16Vec4,
	Bool, BoolVec2, BoolVec3, BoolVec4,
};
FERVOR_ENUM(DataFormat);

enum class ShaderStage
{
	Vertex, Pixel, Compute,
};
FERVOR_ENUM(ShaderStage);

enum class ParticleInsertMode
{
	Top, Bottom, Random,
};
FERVOR_ENUM(ParticleInsertMode);

enum class AreaDistribution
{
	None, Uniform, Normal, Ellipse, BorderEllipse, BorderRectangle,
};
FERVOR_ENUM(AreaDistribution);

enum class Feature
{
	MultiCanvasFormats, ClampZero, ClampOne, Lighten, FullNpot, PixelShaderHighp,
	ShaderDerivatives, GLSL3, GLSL4, Instancing, TexelBuffer, CopyTextureToBuffer,
	IndirectDraw, VertexWrite, PixelWrite, ShaderLayer,
};
FERVOR_ENUM(Feature);

enum class SystemLimit
{
	PointSize, TextureSize, VolumeTextureSize, CubeTextureSize, TextureLayers,
	TexelBufferSize, ShaderStorageBufferSize, ThreadgroupsX, ThreadgroupsY, ThreadgroupsZ,
	RenderTargets, TextureMSAA, Anisotropy,
};
FERVOR_ENUM(SystemLimit);

struct BlendState
{
	bool enable = false;
	BlendOperation operationRGB = BlendOperation::Add;
	BlendOperation operationA = BlendOperation::Add;
	BlendFactor srcFactorRGB = BlendFactor::One;
	BlendFactor srcFactorA = BlendFactor::One;
	BlendFactor dstFactorRGB = BlendFactor::Zero;
	BlendFactor dstFactorA = BlendFactor::Zero;
};

struct StencilState
{
	StencilAction action = StencilAction::Keep;
	CompareMode compare = CompareMode::Always;
	int value = 0;
	uint32_t readMask = 0xFFFFFFFF;
	uint32_t writeMask = 0xFFFFFFFF;
};

struct ColorMask
{
	bool r = true, g = true, b = true, a = true;
};

struct Filter
{
	FilterMode min = FilterMode::Linear;
	FilterMode mag = FilterMode::Linear;
	int anisotropy = 1;
};

struct Wrap
{
	WrapMode horizontal = WrapMode::Clamp;
	WrapMode vertical = WrapMode::Clamp;
	WrapMode depth = WrapMode::Clamp;
};

struct ColoredString
{
	std::string string;
	Color color;
};

// Text for drawing functions, either a plain string or a list of colored ones.
class Text
{
public:
	Text(const char *string) : strings{{string, Color()}} {}
	Text(const std::string &string) : strings{{string, Color()}} {}
	Text(std::vector<ColoredString> strings) : strings(std::move(strings)) {}
	Text(std::initializer_list<ColoredString> strings) : strings(strings) {}

	const std::vector<ColoredString> &getStrings() const { return strings; }

private:
	std::vector<ColoredString> strings;
};

class Shader;

// Anything that graphics::draw accepts.
class FERVOR_API Drawable : public Object
{
};

struct TextureSettings
{
	PixelFormat format = PixelFormat::Normal;
	MipmapMode mipmaps = MipmapMode::None;
	// A value of 0 creates a full set of mipmaps.
	int mipmapCount = 0;
	bool linear = false;
	// Defaults to the scale in the filename for images, such as 2 for
	// "image@2x.png", and to the scale of the screen for canvases.
	std::optional<float> dpiScale;
	int msaa = 1;
	bool canvas = false;
	bool computeWrite = false;
	std::vector<PixelFormat> viewFormats;
	std::optional<bool> readable;
	std::string debugName;
};

struct TextureViewSettings
{
	std::optional<PixelFormat> format;
	std::optional<TextureType> type;
	std::optional<int> mipmapStart;
	std::optional<int> mipmapCount;
	std::optional<int> layerStart;
	std::optional<int> layerCount;
	std::string debugName;
};

// Sizes are in units that are scaled by the DPI scale, except for the functions
// that mention pixels. A layer is an array layer, a cube face or a depth slice.
class FERVOR_API Texture : public Drawable
{
public:
	TextureType getTextureType() const;
	PixelFormat getFormat() const;
	std::vector<PixelFormat> getViewFormats() const;
	MipmapMode getMipmapMode() const;

	int getWidth(int mipmap = 0) const;
	int getHeight(int mipmap = 0) const;
	Size getDimensions(int mipmap = 0) const;
	int getPixelWidth(int mipmap = 0) const;
	int getPixelHeight(int mipmap = 0) const;
	Size getPixelDimensions(int mipmap = 0) const;
	int getDepth(int mipmap = 0) const;
	int getLayerCount() const;
	int getMipmapCount() const;
	float getDPIScale() const;
	int getMSAA() const;

	bool isFormatLinear() const;
	bool isCompressed() const;
	bool isCanvas() const;
	bool isComputeWritable() const;
	bool isReadable() const;
	std::string getDebugName() const;

	void setFilter(FilterMode filter);
	void setFilter(FilterMode min, FilterMode mag, int anisotropy = 1);
	Filter getFilter() const;
	void setMipmapFilter(MipmapFilterMode filter, float sharpness = 0);
	MipmapFilterMode getMipmapFilter() const;
	float getMipmapSharpness() const;
	void setWrap(WrapMode wrap);
	// The default for the depth is the horizontal mode.
	void setWrap(WrapMode horizontal, WrapMode vertical, std::optional<WrapMode> depth = {});
	Wrap getWrap() const;
	void setDepthSampleMode(std::optional<CompareMode> mode);
	std::optional<CompareMode> getDepthSampleMode() const;

	void generateMipmaps();
	void replacePixels(const image::ImageData &image, int layer = 0, int mipmap = 0, int x = 0, int y = 0, bool reloadMipmaps = true);
	void replacePixels(const image::CompressedImageData &image, int sourceMipmap = 0, int layer = 0, int mipmap = 0, int x = 0, int y = 0);

	// Draws to this texture inside of a function and restores the previous
	// canvas afterwards.
	void renderTo(const std::function<void()> &function, int layer = 0, int mipmap = 0);
};

class FERVOR_API Quad : public Object
{
public:
	void setViewport(float x, float y, float width, float height);
	void setViewport(float x, float y, float width, float height, float textureWidth, float textureHeight);
	Rect getViewport() const;
	Vec2 getTextureDimensions() const;
	void setLayer(int layer);
	int getLayer() const;
};

class FERVOR_API Font : public Object
{
public:
	float getWidth(const std::string &text) const;
	float getHeight() const;
	int getAscent() const;
	int getDescent() const;
	float getBaseline() const;
	void setLineHeight(float height);
	float getLineHeight() const;
	float getDPIScale() const;

	struct WrapInfo
	{
		std::vector<std::string> lines;
		float width = 0;
	};
	WrapInfo getWrap(const Text &text, float limit) const;

	bool hasGlyph(uint32_t glyph) const;
	bool hasGlyphs(const std::string &text) const;
	float getKerning(const std::string &left, const std::string &right) const;
	float getKerning(uint32_t left, uint32_t right) const;
	void setFallbacks(const std::vector<Font> &fallbacks);

	void setFilter(FilterMode filter);
	void setFilter(FilterMode min, FilterMode mag, int anisotropy = 1);
	Filter getFilter() const;
};

struct DataDeclaration
{
	DataFormat format = DataFormat::Float;
	// The location of the vertex input, only needed for vertex data.
	int location = -1;
	std::string name;
	int arrayLength = 0;
};

struct DataMember : DataDeclaration
{
	size_t offset = 0;
	size_t size = 0;
};

struct BufferSettings
{
	bool vertex = false;
	bool index = false;
	bool texel = false;
	bool shaderStorage = false;
	bool indirectArguments = false;
	DataUsage usage = DataUsage::Dynamic;
	std::string debugName;
};

// An array of elements in video memory.
class FERVOR_API Buffer : public Object
{
public:
	size_t getElementCount() const;
	size_t getElementStride() const;
	size_t getSize() const;
	std::vector<DataMember> getFormat() const;
	// Returns which usages the buffer was created with.
	BufferSettings getSettings() const;
	std::string getDebugName() const;

	// Writes elements whose memory layout matches the buffer's format.
	void setArrayData(const void *elements, size_t count, size_t start = 0);
	void setArrayData(const data::Data &data, size_t start = 0);
	template <typename T>
	void setArrayData(const std::vector<T> &elements, size_t start = 0)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		setBytes(elements.data(), elements.size() * sizeof(T), start);
	}

	void clear();
	void clear(size_t offset, size_t size);

private:
	void setBytes(const void *bytes, size_t size, size_t start);
};

// The vertex type of meshes that do not have a custom format.
struct Vertex
{
	float x = 0, y = 0;
	float u = 0, v = 0;
	Color color;

	Vertex() = default;
	Vertex(float x, float y, float u = 0, float v = 0, const Color &color = Color()) : x(x), y(y), u(u), v(v), color(color) {}
};

struct MeshAttribute
{
	Buffer buffer;
	int location = 0;
	AttributeStep step = AttributeStep::PerVertex;
	// Defaults to the same location.
	std::optional<int> locationInBuffer;
	int startIndex = 0;
};

class FERVOR_API Mesh : public Drawable
{
public:
	int getVertexCount() const;
	std::vector<DataMember> getVertexFormat() const;

	void setVertices(const std::vector<Vertex> &vertices, int start = 0);
	void setVertex(int index, const Vertex &vertex);
	Vertex getVertex(int index) const;

	// Copies vertices whose memory layout matches the mesh's format.
	void setVertexData(const void *vertices, int count, int start = 0);
	void setVertexData(const data::Data &vertices, int start = 0);

	// Attribute indices refer to the order in the vertex format.
	void setVertexAttribute(int index, int attribute, const std::vector<float> &components);
	std::vector<float> getVertexAttribute(int index, int attribute) const;

	void setAttributeEnabled(int location, bool enable);
	bool isAttributeEnabled(int location) const;
	void attachAttribute(int location, const Mesh &mesh, AttributeStep step = AttributeStep::PerVertex);
	void attachAttribute(int location, const Mesh &mesh, AttributeStep step, int locationInMesh, int startIndex = 0);
	void attachAttribute(int location, const Buffer &buffer, AttributeStep step = AttributeStep::PerVertex);
	void attachAttribute(int location, const Buffer &buffer, AttributeStep step, int locationInBuffer, int startIndex = 0);
	bool detachAttribute(int location);
	std::vector<MeshAttribute> getAttachedAttributes() const;

	Buffer getVertexBuffer() const;
	void flush();

	// The vertex map contains the indices of the vertices to draw. Setting an
	// empty one removes it.
	void setVertexMap(const std::vector<uint32_t> &map);
	std::vector<uint32_t> getVertexMap() const;
	void setIndexBuffer(const Buffer &buffer);
	Buffer getIndexBuffer() const;

	// An empty texture removes the current one.
	void setTexture(const Texture &texture);
	Texture getTexture() const;
	void setDrawMode(PrimitiveType mode);
	PrimitiveType getDrawMode() const;
	void setDrawRange(int start, int count);
	void setDrawRange();
	// The first value is the start, and the second one is the count.
	std::optional<std::pair<int, int>> getDrawRange() const;
};

class FERVOR_API SpriteBatch : public Drawable
{
public:
	// These return the index of the new sprite.
	int add(float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	int add(const math::Transform &transform);
	int add(const Quad &quad, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	int add(const Quad &quad, const math::Transform &transform);
	int addLayer(int layer, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	int addLayer(int layer, const math::Transform &transform);
	int addLayer(int layer, const Quad &quad, const math::Transform &transform);

	void set(int index, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	void set(int index, const math::Transform &transform);
	void set(int index, const Quad &quad, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	void set(int index, const Quad &quad, const math::Transform &transform);
	void setLayer(int index, int layer, const math::Transform &transform);
	void setLayer(int index, int layer, const Quad &quad, const math::Transform &transform);

	void clear();
	void flush();
	void setTexture(const Texture &texture);
	Texture getTexture() const;
	// Applies to the sprites that are added afterwards.
	void setColor(const Color &color);
	Color getColor() const;
	int getCount() const;
	int getBufferSize() const;
	void attachAttribute(const std::string &name, const Mesh &mesh);
	void attachAttribute(const std::string &name, const Buffer &buffer);
	void setDrawRange(int start, int count);
	void setDrawRange();
	std::optional<std::pair<int, int>> getDrawRange() const;
};

// Text that is laid out once and can be drawn many times.
class FERVOR_API TextBatch : public Drawable
{
public:
	void set(const Text &text);
	void setf(const Text &text, float wrapLimit, AlignMode align);
	// These return the index of the new piece of text.
	int add(const Text &text, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	int add(const Text &text, const math::Transform &transform);
	int addf(const Text &text, float wrapLimit, AlignMode align, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
	int addf(const Text &text, float wrapLimit, AlignMode align, const math::Transform &transform);
	void clear();
	void setFont(const Font &font);
	Font getFont() const;
	// An index of -1 refers to the last piece of text.
	float getWidth(int index = -1) const;
	float getHeight(int index = -1) const;
};

class FERVOR_API ParticleSystem : public Drawable
{
public:
	ParticleSystem clone() const;

	void setTexture(const Texture &texture);
	Texture getTexture() const;
	void setBufferSize(int size);
	int getBufferSize() const;
	void setInsertMode(ParticleInsertMode mode);
	ParticleInsertMode getInsertMode() const;
	void setEmissionRate(float rate);
	float getEmissionRate() const;
	// A lifetime of -1 makes the emitter run until it is stopped.
	void setEmitterLifetime(float lifetime);
	float getEmitterLifetime() const;
	void setParticleLifetime(Interval lifetime);
	Interval getParticleLifetime() const;
	void setPosition(float x, float y);
	Vec2 getPosition() const;
	// Moves the emitter while spawning particles along the way.
	void moveTo(float x, float y);

	struct EmissionArea
	{
		AreaDistribution distribution = AreaDistribution::None;
		float dx = 0, dy = 0;
		float angle = 0;
		bool directionRelativeToCenter = false;
	};
	void setEmissionArea(const EmissionArea &area);
	EmissionArea getEmissionArea() const;

	void setDirection(float direction);
	float getDirection() const;
	void setSpread(float spread);
	float getSpread() const;
	void setSpeed(Interval speed);
	Interval getSpeed() const;
	void setLinearAcceleration(Vec2 acceleration);
	void setLinearAcceleration(Vec2 min, Vec2 max);
	std::pair<Vec2, Vec2> getLinearAcceleration() const;
	void setRadialAcceleration(Interval acceleration);
	Interval getRadialAcceleration() const;
	void setTangentialAcceleration(Interval acceleration);
	Interval getTangentialAcceleration() const;
	void setLinearDamping(Interval damping);
	Interval getLinearDamping() const;
	// Particles go through at most 8 sizes and colors during their lifetime.
	void setSizes(const std::vector<float> &sizes);
	std::vector<float> getSizes() const;
	void setSizeVariation(float variation);
	float getSizeVariation() const;
	void setRotation(Interval rotation);
	Interval getRotation() const;
	// The spin goes from the start to the end value over a particle's lifetime.
	void setSpin(float start, float end);
	std::pair<float, float> getSpin() const;
	void setSpinVariation(float variation);
	float getSpinVariation() const;
	void setOffset(float x, float y);
	Vec2 getOffset() const;
	void setColors(const std::vector<Color> &colors);
	std::vector<Color> getColors() const;
	void setQuads(const std::vector<Quad> &quads);
	std::vector<Quad> getQuads() const;
	void setRelativeRotation(bool enable);
	bool hasRelativeRotation() const;

	int getCount() const;
	void start();
	void stop();
	void pause();
	void reset();
	void emit(int count);
	bool isActive() const;
	bool isPaused() const;
	bool isStopped() const;
	void update(double dt);
};

class FERVOR_API Video : public Drawable
{
public:
	video::VideoStream getStream() const;
	void setSource(const audio::Source &source);
	audio::Source getSource() const;

	void play();
	void pause();
	void seek(double offset);
	void rewind();
	double tell() const;
	bool isPlaying() const;

	int getWidth() const;
	int getHeight() const;
	Size getDimensions() const;
	int getPixelWidth() const;
	int getPixelHeight() const;
	void setFilter(FilterMode filter);
	void setFilter(FilterMode min, FilterMode mag, int anisotropy = 1);
	Filter getFilter() const;
};

struct ShaderOptions
{
	std::map<std::string, std::string> defines;
	std::string debugName;
	// Allows pixel and vertex shaders to write to buffers and textures.
	bool write = false;
};

struct ThreadgroupSize
{
	int x = 0, y = 0, z = 0;
};

class FERVOR_API Shader : public Object
{
public:
	std::string getWarnings() const;
	bool hasUniform(const std::string &name) const;
	bool hasStage(ShaderStage stage) const;
	std::string getDebugName() const;

	// Numbers are converted to the type of the uniform.
	void send(const std::string &name, float value) { sendNumbers(name, &value, 1); }
	void send(const std::string &name, double value) { send(name, (float) value); }
	void send(const std::string &name, int value) { sendNumbers(name, &value, 1); }
	void send(const std::string &name, unsigned int value) { sendNumbers(name, &value, 1); }
	void send(const std::string &name, bool value) { send(name, (int) value); }
	template <typename T, typename = std::enable_if_t<std::is_integral_v<T>>>
	void send(const std::string &name, T value)
	{
		using Number = std::conditional_t<std::is_signed_v<T>, int, unsigned int>;
		send(name, static_cast<Number>(value));
	}
	void send(const std::string &name, const char *value) = delete;
	void send(const std::string &name, Vec2 value) { sendNumbers(name, &value.x, 2); }
	void send(const std::string &name, Vec3 value) { sendNumbers(name, &value.x, 3); }
	void send(const std::string &name, Vec4 value) { sendNumbers(name, &value.x, 4); }

	// These set arrays, or vectors when the uniform has several components.
	void send(const std::string &name, std::initializer_list<float> values) { sendNumbers(name, values.begin(), values.size()); }
	void send(const std::string &name, const std::vector<float> &values) { sendNumbers(name, values.data(), values.size()); }
	void send(const std::string &name, const std::vector<int> &values) { sendNumbers(name, values.data(), values.size()); }
	void send(const std::string &name, const std::vector<unsigned int> &values) { sendNumbers(name, values.data(), values.size()); }
	void send(const std::string &name, const std::vector<Vec2> &values) { sendNumbers(name, &values.data()->x, values.size() * 2); }
	void send(const std::string &name, const std::vector<Vec3> &values) { sendNumbers(name, &values.data()->x, values.size() * 3); }
	void send(const std::string &name, const std::vector<Vec4> &values) { sendNumbers(name, &values.data()->x, values.size() * 4); }

	void send(const std::string &name, const math::Transform &matrix);
	void send(const std::string &name, const std::vector<math::Transform> &matrices);
	// Sets matrices of any size.
	void sendMatrix(const std::string &name, const std::vector<float> &elements, math::MatrixLayout layout = math::MatrixLayout::RowMajor);

	void send(const std::string &name, const Texture &texture) { send(name, std::vector<Texture>{texture}); }
	void send(const std::string &name, const std::vector<Texture> &textures);
	void send(const std::string &name, const Buffer &buffer) { send(name, std::vector<Buffer>{buffer}); }
	void send(const std::string &name, const std::vector<Buffer> &buffers);

	// Copies memory whose layout matches the uniform with tightly packed
	// components and column-major matrices.
	void sendData(const std::string &name, const void *data, size_t size);

	// Converts colors to linear space when gamma correct rendering is enabled.
	void sendColor(const std::string &name, const Color &color) { sendColor(name, std::vector<Color>{color}); }
	void sendColor(const std::string &name, const std::vector<Color> &colors);

	// Returns the format of a storage buffer.
	std::vector<DataDeclaration> getBufferFormat(const std::string &name) const;
	// All values are 0 for shaders without a compute stage.
	ThreadgroupSize getLocalThreadgroupSize() const;

private:
	void sendNumbers(const std::string &name, const float *values, size_t count);
	void sendNumbers(const std::string &name, const int *values, size_t count);
	void sendNumbers(const std::string &name, const unsigned int *values, size_t count);
};

// The result of an asynchronous transfer from video memory.
class FERVOR_API GraphicsReadback : public Object
{
public:
	bool isComplete() const;
	bool hasError() const;
	void wait();
	void update();
	// These return an empty handle until the readback is complete.
	data::ByteData getBufferData() const;
	image::ImageData getImageData() const;
};

struct RenderTarget
{
	Texture texture;
	int layer = 0;
	int mipmap = 0;

	RenderTarget() = default;
	RenderTarget(const Texture &texture, int layer = 0, int mipmap = 0) : texture(texture), layer(layer), mipmap(mipmap) {}
};

struct RenderTargets
{
	std::vector<RenderTarget> colors;
	RenderTarget depthStencil;
	// These use a temporary depth and stencil buffer.
	bool depth = false;
	bool stencil = false;
	// Lets the vertex shader choose the layer.
	bool shaderLayer = false;
};

struct RendererInfo
{
	std::string name;
	std::string version;
	std::string vendor;
	std::string device;
};

struct Stats
{
	int drawCalls = 0;
	int drawCallsBatched = 0;
	int canvasSwitches = 0;
	int shaderSwitches = 0;
	int textures = 0;
	int fonts = 0;
	int buffers = 0;
	int64_t textureMemory = 0;
	int64_t bufferMemory = 0;
};

// Creates textures from images. The version with several sources uses them as
// mipmaps, and the ones for cubes, arrays and volumes use one per layer.
FERVOR_API Texture newTexture(const filesystem::DataSource &image, const TextureSettings &settings = {});
FERVOR_API Texture newTexture(const std::vector<filesystem::DataSource> &mipmaps, const TextureSettings &settings = {});
FERVOR_API Texture newTexture(int width, int height, const TextureSettings &settings = {});
FERVOR_API Texture newCubeTexture(const filesystem::DataSource &image, const TextureSettings &settings = {});
FERVOR_API Texture newCubeTexture(const std::vector<filesystem::DataSource> &faces, const TextureSettings &settings = {});
FERVOR_API Texture newCubeTexture(int size, const TextureSettings &settings = {});
FERVOR_API Texture newArrayTexture(const std::vector<filesystem::DataSource> &layers, const TextureSettings &settings = {});
FERVOR_API Texture newArrayTexture(int width, int height, int layers, const TextureSettings &settings = {});
FERVOR_API Texture newVolumeTexture(const filesystem::DataSource &image, const TextureSettings &settings = {});
FERVOR_API Texture newVolumeTexture(const std::vector<filesystem::DataSource> &layers, const TextureSettings &settings = {});
FERVOR_API Texture newVolumeTexture(int width, int height, int depth, const TextureSettings &settings = {});
FERVOR_API Texture newTextureView(const Texture &texture, const TextureViewSettings &settings);

// Creates textures that can be drawn to. The default size is the window's.
FERVOR_API Texture newCanvas();
FERVOR_API Texture newCanvas(int width, int height, const TextureSettings &settings = {});
FERVOR_API Texture newArrayCanvas(int width, int height, int layers, const TextureSettings &settings = {});
FERVOR_API Texture newCubeCanvas(int size, const TextureSettings &settings = {});
FERVOR_API Texture newVolumeCanvas(int width, int height, int depth, const TextureSettings &settings = {});

FERVOR_API Quad newQuad(float x, float y, float width, float height, float textureWidth, float textureHeight);
FERVOR_API Quad newQuad(float x, float y, float width, float height, const Texture &texture);

FERVOR_API Font newFont(int size = 13, const font::TrueTypeSettings &settings = {});
FERVOR_API Font newFont(const filesystem::DataSource &source, int size, const font::TrueTypeSettings &settings = {});
FERVOR_API Font newFont(const filesystem::DataSource &source);
FERVOR_API Font newFont(const font::Rasterizer &rasterizer);
FERVOR_API Font newImageFont(const filesystem::DataSource &image, const std::string &glyphs, int extraSpacing = 0);

FERVOR_API SpriteBatch newSpriteBatch(const Texture &texture, int maxSprites = 1000, DataUsage usage = DataUsage::Dynamic);
FERVOR_API TextBatch newTextBatch(const Font &font);
FERVOR_API TextBatch newTextBatch(const Font &font, const Text &text);
FERVOR_API ParticleSystem newParticleSystem(const Texture &texture, int bufferSize = 1000);
// Without the setting, the video's audio track is played if there is one.
FERVOR_API Video newVideo(const std::string &filename, std::optional<bool> audio = {}, float dpiScale = 1);
FERVOR_API Video newVideo(const video::VideoStream &stream, float dpiScale = 1);

FERVOR_API Mesh newMesh(const std::vector<Vertex> &vertices, PrimitiveType mode = PrimitiveType::TriangleFan, DataUsage usage = DataUsage::Dynamic);
FERVOR_API Mesh newMesh(int vertexCount, PrimitiveType mode = PrimitiveType::TriangleFan, DataUsage usage = DataUsage::Dynamic);
FERVOR_API Mesh newMesh(const std::vector<DataDeclaration> &format, int vertexCount, PrimitiveType mode = PrimitiveType::TriangleFan, DataUsage usage = DataUsage::Dynamic);
FERVOR_API Mesh newMesh(const std::vector<DataDeclaration> &format, const void *vertices, size_t size, PrimitiveType mode = PrimitiveType::TriangleFan, DataUsage usage = DataUsage::Dynamic);
// Uses existing buffers for the vertices.
FERVOR_API Mesh newMesh(const std::vector<MeshAttribute> &attributes, PrimitiveType mode = PrimitiveType::TriangleFan);

FERVOR_API Buffer newBuffer(const std::vector<DataDeclaration> &format, size_t count, const BufferSettings &settings);
FERVOR_API Buffer newBuffer(const std::vector<DataDeclaration> &format, const void *elements, size_t size, const BufferSettings &settings);
FERVOR_API Buffer newBuffer(DataFormat format, size_t count, const BufferSettings &settings);
FERVOR_API Buffer newBuffer(DataFormat format, const void *elements, size_t size, const BufferSettings &settings);

template <typename T>
Buffer newBuffer(const std::vector<DataDeclaration> &format, const std::vector<T> &elements, const BufferSettings &settings)
{
	static_assert(std::is_trivially_copyable_v<T>);
	return newBuffer(format, (const void *) elements.data(), elements.size() * sizeof(T), settings);
}

template <typename T>
Buffer newBuffer(DataFormat format, const std::vector<T> &elements, const BufferSettings &settings)
{
	static_assert(std::is_trivially_copyable_v<T>);
	return newBuffer(format, (const void *) elements.data(), elements.size() * sizeof(T), settings);
}

// Shader code can be passed directly or as a filename. The second parameter is
// only needed when the vertex and pixel stages are separate.
FERVOR_API Shader newShader(const std::string &code, const ShaderOptions &options = {});
FERVOR_API Shader newShader(const std::string &pixelCode, const std::string &vertexCode, const ShaderOptions &options = {});
FERVOR_API Shader newComputeShader(const std::string &code, const ShaderOptions &options = {});
// Returns an error message, or nothing if the shader is valid.
FERVOR_API std::optional<std::string> validateShader(bool gles, const std::string &code, const std::string &vertexCode = "", const ShaderOptions &options = {});

// Drawing. Angles are in radians, and the offsets ox and oy are the origin of
// rotation and scaling relative to the drawable.
FERVOR_API void draw(const Drawable &drawable, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void draw(const Drawable &drawable, const math::Transform &transform);
FERVOR_API void draw(const Texture &texture, const Quad &quad, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void draw(const Texture &texture, const Quad &quad, const math::Transform &transform);
FERVOR_API void drawLayer(const Texture &texture, int layer, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void drawLayer(const Texture &texture, int layer, const math::Transform &transform);
FERVOR_API void drawLayer(const Texture &texture, int layer, const Quad &quad, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void drawLayer(const Texture &texture, int layer, const Quad &quad, const math::Transform &transform);
FERVOR_API void drawInstanced(const Mesh &mesh, int instances, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void drawInstanced(const Mesh &mesh, int instances, const math::Transform &transform);
FERVOR_API void drawIndirect(const Mesh &mesh, const Buffer &arguments, int index = 0, const math::Transform &transform = {});

// Draws without vertex data, which the vertex shader generates.
FERVOR_API void drawFromShader(PrimitiveType type, int vertexCount, int instances = 1, const Texture &texture = {});
FERVOR_API void drawFromShader(const Buffer &indexBuffer, int indexCount, int instances = 1, int startIndex = 0, const Texture &texture = {});
FERVOR_API void drawFromShaderIndirect(PrimitiveType type, const Buffer &arguments, int index = 0, const Texture &texture = {});
FERVOR_API void drawFromShaderIndirect(const Buffer &indexBuffer, const Buffer &arguments, int index = 0, const Texture &texture = {});

FERVOR_API void print(const Text &text, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void print(const Text &text, const math::Transform &transform);
FERVOR_API void print(const Text &text, const Font &font, float x = 0, float y = 0, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void print(const Text &text, const Font &font, const math::Transform &transform);
// Draws text that is wrapped and aligned. This does not format the string.
FERVOR_API void printf(const Text &text, float x, float y, float limit, AlignMode align = AlignMode::Left, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void printf(const Text &text, const math::Transform &transform, float limit, AlignMode align = AlignMode::Left);
FERVOR_API void printf(const Text &text, const Font &font, float x, float y, float limit, AlignMode align = AlignMode::Left, float angle = 0, float sx = 1, float sy = SAME_SCALE, float ox = 0, float oy = 0, float kx = 0, float ky = 0);
FERVOR_API void printf(const Text &text, const Font &font, const math::Transform &transform, float limit, AlignMode align = AlignMode::Left);

FERVOR_API void point(float x, float y);
FERVOR_API void points(const std::vector<Vec2> &points);
FERVOR_API void points(const std::vector<Vec2> &points, const std::vector<Color> &colors);
FERVOR_API void line(float x1, float y1, float x2, float y2);
FERVOR_API void line(const std::vector<Vec2> &points);
FERVOR_API void polygon(DrawMode mode, const std::vector<Vec2> &points);
// The number of segments is chosen automatically when it is 0.
FERVOR_API void rectangle(DrawMode mode, float x, float y, float width, float height);
FERVOR_API void rectangle(DrawMode mode, float x, float y, float width, float height, float rx, float ry, int segments = 0);
FERVOR_API void circle(DrawMode mode, float x, float y, float radius, int segments = 0);
FERVOR_API void ellipse(DrawMode mode, float x, float y, float rx, float ry, int segments = 0);
FERVOR_API void arc(DrawMode mode, float x, float y, float radius, float angle1, float angle2, int segments = 0);
FERVOR_API void arc(DrawMode mode, ArcMode arcMode, float x, float y, float radius, float angle1, float angle2, int segments = 0);

FERVOR_API void clear(float r, float g, float b, float a = 1, std::optional<int> stencil = 0, std::optional<double> depth = 1.0);
// Components without a value are not cleared.
FERVOR_API void clear(const std::optional<Color> &color = Color(0, 0, 0, 0), std::optional<int> stencil = 0, std::optional<double> depth = 1.0);
FERVOR_API void clear(const std::vector<std::optional<Color>> &colors, std::optional<int> stencil = 0, std::optional<double> depth = 1.0);
FERVOR_API void discard(bool color = true, bool depthStencil = true);
FERVOR_API void discard(const std::vector<bool> &colors, bool depthStencil = true);
FERVOR_API void present();
FERVOR_API void flushBatch();

// Takes a screenshot at the end of the frame, which is passed to a function or
// saved in the save directory.
FERVOR_API void captureScreenshot(const std::function<void(const image::ImageData &)> &callback);
FERVOR_API void captureScreenshot(const std::string &filename);

FERVOR_API void dispatchThreadgroups(const Shader &shader, int x, int y = 1, int z = 1);
FERVOR_API void dispatchIndirect(const Shader &shader, const Buffer &arguments, int index = 0);

FERVOR_API void copyBuffer(const Buffer &source, const Buffer &destination, size_t sourceOffset = 0, size_t destinationOffset = 0);
FERVOR_API void copyBuffer(const Buffer &source, const Buffer &destination, size_t sourceOffset, size_t destinationOffset, size_t size);
// A width of 0 means that rows are tightly packed in the buffer.
FERVOR_API void copyBufferToTexture(const Buffer &source, const Texture &destination, size_t sourceOffset = 0, int sourceWidth = 0, int layer = 0, int mipmap = 0, std::optional<IntRect> rect = {});
FERVOR_API void copyTextureToBuffer(const Texture &source, const Buffer &destination, int layer = 0, int mipmap = 0, std::optional<IntRect> rect = {}, size_t destinationOffset = 0, int destinationWidth = 0);

FERVOR_API data::ByteData readbackBuffer(const Buffer &buffer);
FERVOR_API data::ByteData readbackBuffer(const Buffer &buffer, size_t offset, size_t size);
FERVOR_API GraphicsReadback readbackBufferAsync(const Buffer &buffer);
FERVOR_API GraphicsReadback readbackBufferAsync(const Buffer &buffer, size_t offset, size_t size);
FERVOR_API image::ImageData readbackTexture(const Texture &texture, int layer = 0, int mipmap = 0, std::optional<IntRect> rect = {});
FERVOR_API GraphicsReadback readbackTextureAsync(const Texture &texture, int layer = 0, int mipmap = 0, std::optional<IntRect> rect = {});

// State.
FERVOR_API void reset();
FERVOR_API void setColor(float r, float g, float b, float a = 1);
FERVOR_API void setColor(const Color &color);
FERVOR_API Color getColor();
FERVOR_API void setBackgroundColor(float r, float g, float b, float a = 1);
FERVOR_API void setBackgroundColor(const Color &color);
FERVOR_API Color getBackgroundColor();
FERVOR_API void setFont(const Font &font);
FERVOR_API Font getFont();
// An empty handle restores the default.
FERVOR_API void setShader(const Shader &shader = {});
FERVOR_API Shader getShader();
FERVOR_API void setCanvas();
FERVOR_API void setCanvas(const Texture &canvas, int layer = 0, int mipmap = 0);
FERVOR_API void setCanvas(const RenderTargets &targets);
// Returns the first color target, or an empty handle for the window.
FERVOR_API Texture getCanvas();
FERVOR_API RenderTargets getRenderTargets();
FERVOR_API void setScissor();
FERVOR_API void setScissor(float x, float y, float width, float height);
FERVOR_API void intersectScissor(float x, float y, float width, float height);
FERVOR_API std::optional<Rect> getScissor();
FERVOR_API void setStencilMode(StencilMode mode = StencilMode::Off, int value = 1);
FERVOR_API std::pair<StencilMode, int> getStencilMode();
FERVOR_API void setStencilState(const StencilState &state = {});
FERVOR_API StencilState getStencilState();
FERVOR_API void setDepthMode(CompareMode compare = CompareMode::Always, bool write = false);
FERVOR_API std::pair<CompareMode, bool> getDepthMode();
FERVOR_API void setMeshCullMode(CullMode mode);
FERVOR_API CullMode getMeshCullMode();
FERVOR_API void setFrontFaceWinding(Winding winding);
FERVOR_API Winding getFrontFaceWinding();
FERVOR_API void setColorMask(const ColorMask &mask = {});
FERVOR_API ColorMask getColorMask();
FERVOR_API void setBlendMode(BlendMode mode, BlendAlphaMode alphaMode = BlendAlphaMode::AlphaMultiply);
FERVOR_API std::pair<BlendMode, BlendAlphaMode> getBlendMode();
FERVOR_API void setBlendState(const BlendState &state);
FERVOR_API BlendState getBlendState();
FERVOR_API void setDefaultFilter(FilterMode filter);
FERVOR_API void setDefaultFilter(FilterMode min, FilterMode mag, int anisotropy = 1);
FERVOR_API Filter getDefaultFilter();
FERVOR_API void setDefaultMipmapFilter(MipmapFilterMode filter, float sharpness = 0);
FERVOR_API MipmapFilterMode getDefaultMipmapFilter();
FERVOR_API void setLineWidth(float width);
FERVOR_API float getLineWidth();
FERVOR_API void setLineStyle(LineStyle style);
FERVOR_API LineStyle getLineStyle();
FERVOR_API void setLineJoin(LineJoin join);
FERVOR_API LineJoin getLineJoin();
FERVOR_API void setPointSize(float size);
FERVOR_API float getPointSize();
FERVOR_API void setWireframe(bool enable);
FERVOR_API bool isWireframe();

// Coordinate system.
FERVOR_API void push(StackType type = StackType::Transform);
FERVOR_API void pop();
FERVOR_API int getStackDepth();
FERVOR_API void origin();
FERVOR_API void translate(float x, float y);
FERVOR_API void rotate(float angle);
FERVOR_API void scale(float sx, float sy = SAME_SCALE);
FERVOR_API void shear(float kx, float ky);
FERVOR_API void applyTransform(const math::Transform &transform);
FERVOR_API void replaceTransform(const math::Transform &transform);
FERVOR_API Vec2 transformPoint(Vec2 point);
FERVOR_API Vec2 inverseTransformPoint(Vec2 point);
FERVOR_API void setProjection(const math::Transform &projection);
FERVOR_API void resetProjection();

// Information about the window's graphics.
FERVOR_API bool isCreated();
FERVOR_API bool isActive();
FERVOR_API bool isGammaCorrect();
FERVOR_API bool isLowPowerPreferred();
FERVOR_API int getWidth();
FERVOR_API int getHeight();
FERVOR_API Size getDimensions();
FERVOR_API int getPixelWidth();
FERVOR_API int getPixelHeight();
FERVOR_API Size getPixelDimensions();
FERVOR_API double getDPIScale();

struct FormatUsage
{
	bool canvas = false;
	bool computeWrite = false;
	bool shaderAtomics = false;
	// Defaults to true except for depth and stencil formats.
	std::optional<bool> readable;
};

FERVOR_API bool isSupported(Feature feature);
FERVOR_API bool isTextureTypeSupported(TextureType type);
FERVOR_API bool isTextureFormatSupported(PixelFormat format, const FormatUsage &usage = {});
FERVOR_API double getSystemLimit(SystemLimit limit);
FERVOR_API RendererInfo getRendererInfo();
FERVOR_API Stats getStats();

}
}
