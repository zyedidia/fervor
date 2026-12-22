#include "graphics.h"

#include "audio/Source.h"
#include "data/ByteData.h"
#include "image/CompressedImageData.h"
#include "image/ImageData.h"
#include "math/MathModule.h"
#include "video/VideoStream.h"

#include <algorithm>
#include <cstring>
#include <limits>

namespace fervor
{
namespace graphics
{

using math::Transform;

// Texture.

static LoveTexture *texture(const Texture &handle)
{
	return get<LoveTexture>(handle);
}

static LoveTexture *checkMipmap(const Texture &handle, int mipmap)
{
	LoveTexture *t = texture(handle);
	if (mipmap < 0 || mipmap >= t->getMipmapCount())
		throw love::Exception("Invalid mipmap index: %d", mipmap);
	return t;
}

TextureType Texture::getTextureType() const { return convert<TextureType>(texture(*this)->getTextureType()); }
PixelFormat Texture::getFormat() const { return convert<PixelFormat>(texture(*this)->getPixelFormat()); }
std::vector<PixelFormat> Texture::getViewFormats() const { return convertAll<PixelFormat>(texture(*this)->getViewFormats()); }
MipmapMode Texture::getMipmapMode() const { return convert<MipmapMode>(texture(*this)->getMipmapsMode()); }
int Texture::getWidth(int mipmap) const { return checkMipmap(*this, mipmap)->getWidth(mipmap); }
int Texture::getHeight(int mipmap) const { return checkMipmap(*this, mipmap)->getHeight(mipmap); }
Size Texture::getDimensions(int mipmap) const { return {getWidth(mipmap), getHeight(mipmap)}; }
int Texture::getPixelWidth(int mipmap) const { return checkMipmap(*this, mipmap)->getPixelWidth(mipmap); }
int Texture::getPixelHeight(int mipmap) const { return checkMipmap(*this, mipmap)->getPixelHeight(mipmap); }
Size Texture::getPixelDimensions(int mipmap) const { return {getPixelWidth(mipmap), getPixelHeight(mipmap)}; }
int Texture::getDepth(int mipmap) const { return checkMipmap(*this, mipmap)->getDepth(mipmap); }
int Texture::getLayerCount() const { return texture(*this)->getLayerCount(); }
int Texture::getMipmapCount() const { return texture(*this)->getMipmapCount(); }
float Texture::getDPIScale() const { return texture(*this)->getDPIScale(); }
int Texture::getMSAA() const { return texture(*this)->getMSAA(); }
bool Texture::isFormatLinear() const { return texture(*this)->isFormatLinear(); }
bool Texture::isCompressed() const { return texture(*this)->isCompressed(); }
bool Texture::isCanvas() const { return texture(*this)->isRenderTarget(); }
bool Texture::isComputeWritable() const { return texture(*this)->isComputeWritable(); }
bool Texture::isReadable() const { return texture(*this)->isReadable(); }
std::string Texture::getDebugName() const { return texture(*this)->getDebugName(); }

void Texture::setFilter(FilterMode filter) { setFilter(filter, filter); }

void Texture::setFilter(FilterMode min, FilterMode mag, int anisotropy)
{
	texture(*this)->setSamplerState(graphics::setFilter(texture(*this)->getSamplerState(), min, mag, anisotropy));
}

Filter Texture::getFilter() const { return graphics::getFilter(texture(*this)->getSamplerState()); }

void Texture::setMipmapFilter(MipmapFilterMode filter, float sharpness)
{
	lg::SamplerState state = texture(*this)->getSamplerState();
	state.mipmapFilter = convert<lg::SamplerState::MipmapFilterMode>(filter);
	state.lodBias = -sharpness;
	texture(*this)->setSamplerState(state);
}

MipmapFilterMode Texture::getMipmapFilter() const { return convert<MipmapFilterMode>(texture(*this)->getSamplerState().mipmapFilter); }
float Texture::getMipmapSharpness() const { return -texture(*this)->getSamplerState().lodBias; }

void Texture::setWrap(WrapMode wrap) { setWrap(wrap, wrap, wrap); }

void Texture::setWrap(WrapMode horizontal, WrapMode vertical, std::optional<WrapMode> depth)
{
	lg::SamplerState state = texture(*this)->getSamplerState();
	state.wrapU = convert<lg::SamplerState::WrapMode>(horizontal);
	state.wrapV = convert<lg::SamplerState::WrapMode>(vertical);
	state.wrapW = convert<lg::SamplerState::WrapMode>(depth.value_or(horizontal));
	texture(*this)->setSamplerState(state);
}

Wrap Texture::getWrap() const
{
	const lg::SamplerState &state = texture(*this)->getSamplerState();
	return {convert<WrapMode>(state.wrapU), convert<WrapMode>(state.wrapV), convert<WrapMode>(state.wrapW)};
}

void Texture::setDepthSampleMode(std::optional<CompareMode> mode)
{
	lg::SamplerState state = texture(*this)->getSamplerState();
	state.depthSampleMode = {};
	if (mode)
		state.depthSampleMode.set(convert<lg::CompareMode>(*mode));
	texture(*this)->setSamplerState(state);
}

std::optional<CompareMode> Texture::getDepthSampleMode() const
{
	const lg::SamplerState &state = texture(*this)->getSamplerState();
	if (!state.depthSampleMode.hasValue)
		return {};
	return convert<CompareMode>(state.depthSampleMode.value);
}

void Texture::generateMipmaps() { texture(*this)->generateMipmaps(); }

static bool shouldReload(const Texture &texture, bool reloadMipmaps)
{
	return reloadMipmaps && texture.getMipmapMode() == MipmapMode::Auto;
}

void Texture::replacePixels(const image::ImageData &image, int layer, int mipmap, int x, int y, bool reloadMipmaps)
{
	texture(*this)->replacePixels(get<love::image::ImageData>(image), layer, mipmap, x, y, shouldReload(*this, reloadMipmaps));
}

void Texture::replacePixels(const image::CompressedImageData &image, int sourceMipmap, int layer, int mipmap, int x, int y)
{
	auto slice = get<love::image::CompressedImageData>(image)->getSlice(0, sourceMipmap);
	texture(*this)->replacePixels(slice, layer, mipmap, x, y, shouldReload(*this, true));
}

void Texture::renderTo(const std::function<void()> &function, int layer, int mipmap)
{
	RenderTargets targets = getRenderTargets();
	setCanvas(*this, layer, mipmap);
	try
	{
		function();
	}
	catch (...)
	{
		std::exception_ptr error = std::current_exception();
		setCanvas(targets);
		std::rethrow_exception(error);
	}
	setCanvas(targets);
}

// Quad.

static lg::Quad *quad(const Quad &handle)
{
	return get<lg::Quad>(handle);
}

void Quad::setViewport(float x, float y, float width, float height)
{
	quad(*this)->setViewport({x, y, width, height});
}

void Quad::setViewport(float x, float y, float width, float height, float textureWidth, float textureHeight)
{
	quad(*this)->refresh({x, y, width, height}, textureWidth, textureHeight);
}

Rect Quad::getViewport() const
{
	lg::Quad::Viewport v = quad(*this)->getViewport();
	return {(float) v.x, (float) v.y, (float) v.w, (float) v.h};
}

Vec2 Quad::getTextureDimensions() const { return {(float) quad(*this)->getTextureWidth(), (float) quad(*this)->getTextureHeight()}; }
void Quad::setLayer(int layer) { quad(*this)->setLayer(layer); }
int Quad::getLayer() const { return quad(*this)->getLayer(); }

// Font.

static LoveFont *font(const Font &handle)
{
	return get<LoveFont>(handle);
}

float Font::getWidth(const std::string &text) const { return font(*this)->getWidth(text); }
float Font::getHeight() const { return font(*this)->getHeight(); }
int Font::getAscent() const { return font(*this)->getAscent(); }
int Font::getDescent() const { return font(*this)->getDescent(); }
float Font::getBaseline() const { return font(*this)->getBaseline(); }
void Font::setLineHeight(float height) { font(*this)->setLineHeight(height); }
float Font::getLineHeight() const { return font(*this)->getLineHeight(); }
float Font::getDPIScale() const { return font(*this)->getDPIScale(); }

Font::WrapInfo Font::getWrap(const Text &text, float limit) const
{
	WrapInfo info;
	std::vector<float> widths;
	font(*this)->getWrap(toLove(text), limit, info.lines, &widths);
	for (float width : widths)
		info.width = std::max(info.width, width);
	return info;
}

bool Font::hasGlyph(uint32_t glyph) const { return font(*this)->hasGlyph(glyph); }
bool Font::hasGlyphs(const std::string &text) const { return font(*this)->hasGlyphs(text); }
float Font::getKerning(const std::string &left, const std::string &right) const { return font(*this)->getKerning(left, right); }
float Font::getKerning(uint32_t left, uint32_t right) const { return font(*this)->getKerning(left, right); }
void Font::setFallbacks(const std::vector<Font> &fallbacks) { font(*this)->setFallbacks(getAll<LoveFont>(fallbacks)); }
void Font::setFilter(FilterMode filter) { setFilter(filter, filter); }

void Font::setFilter(FilterMode min, FilterMode mag, int anisotropy)
{
	font(*this)->setSamplerState(graphics::setFilter(font(*this)->getSamplerState(), min, mag, anisotropy));
}

Filter Font::getFilter() const { return graphics::getFilter(font(*this)->getSamplerState()); }

// Buffer.

static LoveBuffer *buffer(const Buffer &handle)
{
	return get<LoveBuffer>(handle);
}

static std::vector<LoveBuffer::DataDeclaration> toLove(const std::vector<DataDeclaration> &format)
{
	std::vector<LoveBuffer::DataDeclaration> declarations;
	for (const DataDeclaration &d : format)
		declarations.emplace_back(d.name, convert<lg::DataFormat>(d.format), d.arrayLength, d.location);
	return declarations;
}

static DataDeclaration fromLove(const LoveBuffer::DataDeclaration &d)
{
	DataDeclaration declaration;
	declaration.format = convert<DataFormat>(d.format);
	declaration.location = d.bindingLocation;
	declaration.name = d.name;
	declaration.arrayLength = d.arrayLength;
	return declaration;
}

static std::vector<DataMember> fromLove(const std::vector<LoveBuffer::DataMember> &members)
{
	std::vector<DataMember> result;
	for (const auto &m : members)
	{
		DataMember member;
		static_cast<DataDeclaration &>(member) = fromLove(m.decl);
		member.offset = m.offset;
		member.size = m.size;
		result.push_back(member);
	}
	return result;
}

static LoveBuffer::Settings toLove(const BufferSettings &settings)
{
	love::uint32 usage = 0;
	auto addUsage = [&](bool enable, lg::BufferUsage flag) { usage |= enable ? 1u << flag : 0; };
	addUsage(settings.vertex, lg::BUFFERUSAGE_VERTEX);
	addUsage(settings.index, lg::BUFFERUSAGE_INDEX);
	addUsage(settings.texel, lg::BUFFERUSAGE_TEXEL);
	addUsage(settings.shaderStorage, lg::BUFFERUSAGE_SHADER_STORAGE);
	addUsage(settings.indirectArguments, lg::BUFFERUSAGE_INDIRECT_ARGUMENTS);
	LoveBuffer::Settings s(usage, convert<lg::BufferDataUsage>(settings.usage));
	s.debugName = settings.debugName;
	return s;
}

Buffer newBuffer(const std::vector<DataDeclaration> &format, size_t count, const BufferSettings &settings)
{
	if (count == 0)
		throw love::Exception("The number of elements must be greater than 0.");
	LoveBuffer::Settings s = toLove(settings);
	s.zeroInitialize = true;
	return adopt<Buffer>(createdInstance()->newBuffer(s, toLove(format), nullptr, 0, count));
}

Buffer newBuffer(const std::vector<DataDeclaration> &format, const void *elements, size_t size, const BufferSettings &settings)
{
	LoveBuffer::Settings s = toLove(settings);
	s.wholeElements = true;
	return adopt<Buffer>(createdInstance()->newBuffer(s, toLove(format), elements, size, 0));
}

static std::vector<DataDeclaration> toFormat(DataFormat format)
{
	DataDeclaration declaration;
	declaration.format = format;
	return {declaration};
}

Buffer newBuffer(DataFormat format, size_t count, const BufferSettings &settings)
{
	return newBuffer(toFormat(format), count, settings);
}

Buffer newBuffer(DataFormat format, const void *elements, size_t size, const BufferSettings &settings)
{
	return newBuffer(toFormat(format), elements, size, settings);
}

size_t Buffer::getElementCount() const { return buffer(*this)->getArrayLength(); }
size_t Buffer::getElementStride() const { return buffer(*this)->getArrayStride(); }
size_t Buffer::getSize() const { return buffer(*this)->getSize(); }
std::vector<DataMember> Buffer::getFormat() const { return fromLove(buffer(*this)->getDataMembers()); }
std::string Buffer::getDebugName() const { return buffer(*this)->getDebugName(); }

BufferSettings Buffer::getSettings() const
{
	love::uint32 usage = buffer(*this)->getUsageFlags();
	auto hasUsage = [&](lg::BufferUsage flag) { return (usage & (1u << flag)) != 0; };
	BufferSettings settings;
	settings.vertex = hasUsage(lg::BUFFERUSAGE_VERTEX);
	settings.index = hasUsage(lg::BUFFERUSAGE_INDEX);
	settings.texel = hasUsage(lg::BUFFERUSAGE_TEXEL);
	settings.shaderStorage = hasUsage(lg::BUFFERUSAGE_SHADER_STORAGE);
	settings.indirectArguments = hasUsage(lg::BUFFERUSAGE_INDIRECT_ARGUMENTS);
	settings.usage = convert<DataUsage>(buffer(*this)->getDataUsage());
	settings.debugName = getDebugName();
	return settings;
}

void Buffer::setArrayData(const void *elements, size_t count, size_t start)
{
	setBytes(elements, count * getElementStride(), start);
}

void Buffer::setArrayData(const data::Data &data, size_t start)
{
	setBytes(data.getPointer(), data.getSize(), start);
}

void Buffer::setBytes(const void *bytes, size_t size, size_t start)
{
	size_t stride = getElementStride();
	if (size % stride != 0)
		throw love::Exception("The size of the data (%zu bytes) must be a multiple of the size of an element (%zu bytes).", size, stride);
	if (start > getElementCount() || size / stride > getElementCount() - start)
		throw love::Exception("Too many array elements (the buffer has %zu).", getElementCount());
	if (size > 0)
		buffer(*this)->fill(start * stride, size, bytes);
}

void Buffer::clear() { clear(0, getSize()); }
void Buffer::clear(size_t offset, size_t size) { buffer(*this)->clear(offset, size); }

// Mesh.

static LoveMesh *mesh(const Mesh &handle)
{
	return get<LoveMesh>(handle);
}

static lg::Vertex toLove(const Vertex &vertex)
{
	// This has the same rounding as setting attributes individually.
	auto toByte = [](float c) { return (uint8_t) (std::min(std::max(c, 0.0f), 1.0f) * 255); };
	const Color &color = vertex.color;
	lg::Vertex v;
	v.x = vertex.x;
	v.y = vertex.y;
	v.s = vertex.u;
	v.t = vertex.v;
	v.color = love::Color32(toByte(color.r), toByte(color.g), toByte(color.b), toByte(color.a));
	return v;
}

static void checkDefaultFormat(LoveMesh *mesh)
{
	const auto &format = mesh->getVertexFormat();
	bool isDefault = format.size() == 3 && format[0].decl.format == lg::DATAFORMAT_FLOAT_VEC2
		&& format[1].decl.format == lg::DATAFORMAT_FLOAT_VEC2 && format[2].decl.format == lg::DATAFORMAT_UNORM8_VEC4;
	if (!isDefault)
		throw love::Exception("This function requires a mesh with the default vertex format.");
}

Mesh newMesh(const std::vector<Vertex> &vertices, PrimitiveType mode, DataUsage usage)
{
	std::vector<lg::Vertex> data;
	for (const Vertex &vertex : vertices)
		data.push_back(toLove(vertex));
	return adopt<Mesh>(createdInstance()->newMesh(LoveMesh::getDefaultVertexFormat(), data.data(), data.size() * sizeof(lg::Vertex), convert<lg::PrimitiveType>(mode), convert<lg::BufferDataUsage>(usage)));
}

Mesh newMesh(int vertexCount, PrimitiveType mode, DataUsage usage)
{
	return adopt<Mesh>(createdInstance()->newMesh(LoveMesh::getDefaultVertexFormat(), vertexCount, convert<lg::PrimitiveType>(mode), convert<lg::BufferDataUsage>(usage)));
}

Mesh newMesh(const std::vector<DataDeclaration> &format, int vertexCount, PrimitiveType mode, DataUsage usage)
{
	return adopt<Mesh>(createdInstance()->newMesh(toLove(format), vertexCount, convert<lg::PrimitiveType>(mode), convert<lg::BufferDataUsage>(usage)));
}

Mesh newMesh(const std::vector<DataDeclaration> &format, const void *vertices, size_t size, PrimitiveType mode, DataUsage usage)
{
	return adopt<Mesh>(createdInstance()->newMesh(toLove(format), vertices, size, convert<lg::PrimitiveType>(mode), convert<lg::BufferDataUsage>(usage)));
}

Mesh newMesh(const std::vector<MeshAttribute> &attributes, PrimitiveType mode)
{
	std::vector<LoveMesh::BufferAttribute> result;
	for (const MeshAttribute &a : attributes)
	{
		LoveMesh::BufferAttribute attribute;
		attribute.buffer.set(buffer(a.buffer));
		attribute.bindingLocation = a.location;
		attribute.bindingLocationInBuffer = a.locationInBuffer.value_or(a.location);
		attribute.step = convert<lg::AttributeStep>(a.step);
		attribute.startArrayIndex = a.startIndex;
		attribute.enabled = true;
		result.push_back(attribute);
	}
	return adopt<Mesh>(createdInstance()->newMesh(result, convert<lg::PrimitiveType>(mode)));
}

int Mesh::getVertexCount() const { return (int) mesh(*this)->getVertexCount(); }
std::vector<DataMember> Mesh::getVertexFormat() const { return fromLove(mesh(*this)->getVertexFormat()); }

void Mesh::setVertices(const std::vector<Vertex> &vertices, int start)
{
	checkDefaultFormat(mesh(*this));
	std::vector<lg::Vertex> data;
	for (const Vertex &vertex : vertices)
		data.push_back(toLove(vertex));
	setVertexData(data.data(), (int) data.size(), start);
}

void Mesh::setVertexData(const void *vertices, int count, int start)
{
	LoveMesh *m = mesh(*this);
	int total = getVertexCount();
	if (start < 0 || start >= total)
		throw love::Exception("Invalid vertex start index: %d", start);
	if (count < 0 || count > total - start)
		throw love::Exception("Too many vertices (expected at most %d, got %d)", total - start, count);

	size_t stride = m->getVertexStride();
	std::memcpy((char *) m->checkVertexDataOffset(start, nullptr), vertices, count * stride);
	m->setVertexDataModified(start * stride, count * stride);
	m->flush();
}

void Mesh::setVertexData(const data::Data &vertices, int start)
{
	if (!mesh(*this)->getVertexBuffer())
		throw love::Exception("Mesh must own its own vertex buffer.");
	setVertexData(vertices.getPointer(), (int) (vertices.getSize() / mesh(*this)->getVertexStride()), start);
}

void Mesh::setVertex(int index, const Vertex &vertex)
{
	LoveMesh *m = mesh(*this);
	checkDefaultFormat(m);
	size_t offset = 0;
	void *data = m->checkVertexDataOffset(index, &offset);
	lg::Vertex v = toLove(vertex);
	std::memcpy(data, &v, sizeof(v));
	m->setVertexDataModified(offset, sizeof(v));
}

Vertex Mesh::getVertex(int index) const
{
	LoveMesh *m = mesh(*this);
	checkDefaultFormat(m);
	lg::Vertex v;
	std::memcpy((void *) &v, m->checkVertexDataOffset(index, nullptr), sizeof(v));
	return Vertex(v.x, v.y, v.s, v.t, math::colorFromBytes(v.color.r, v.color.g, v.color.b, v.color.a));
}

// Converts between an attribute's components and floats. Normalized formats are
// scaled to the range [0, 1] or [-1, 1].
template <typename T>
static void convertComponents(void *data, float *values, int count, bool normalized, bool write)
{
	const float scale = normalized ? (float) std::numeric_limits<T>::max() : 1.0f;
	const float min = std::numeric_limits<T>::is_signed ? -1.0f : 0.0f;
	for (int i = 0; i < count; i++)
	{
		T *component = (T *) data + i;
		if (write)
		{
			float value = normalized ? std::min(std::max(values[i], min), 1.0f) : values[i];
			*component = (T) (value * scale);
		}
		else
			values[i] = normalized ? std::max((float) *component / scale, min) : (float) *component;
	}
}

static void convertAttribute(const LoveBuffer::DataMember &member, void *data, float *values, bool write)
{
	int count = member.info.components;
	size_t size = member.info.componentSize;
	switch (member.info.baseType)
	{
	case lg::DATA_BASETYPE_FLOAT:
		return convertComponents<float>(data, values, count, false, write);
	case lg::DATA_BASETYPE_INT:
	case lg::DATA_BASETYPE_SNORM:
	{
		bool normalized = member.info.baseType == lg::DATA_BASETYPE_SNORM;
		if (size == 1)
			return convertComponents<int8_t>(data, values, count, normalized, write);
		if (size == 2)
			return convertComponents<int16_t>(data, values, count, normalized, write);
		return convertComponents<int32_t>(data, values, count, normalized, write);
	}
	case lg::DATA_BASETYPE_UINT:
	case lg::DATA_BASETYPE_UNORM:
	case lg::DATA_BASETYPE_BOOL:
	default:
	{
		bool normalized = member.info.baseType == lg::DATA_BASETYPE_UNORM;
		if (size == 1)
			return convertComponents<uint8_t>(data, values, count, normalized, write);
		if (size == 2)
			return convertComponents<uint16_t>(data, values, count, normalized, write);
		return convertComponents<uint32_t>(data, values, count, normalized, write);
	}
	}
}

static const LoveBuffer::DataMember &getAttribute(LoveMesh *mesh, int attribute)
{
	const auto &format = mesh->getVertexFormat();
	if (attribute < 0 || attribute >= (int) format.size())
		throw love::Exception("Invalid vertex attribute index: %d", attribute);
	return format[attribute];
}

void Mesh::setVertexAttribute(int index, int attribute, const std::vector<float> &components)
{
	LoveMesh *m = mesh(*this);
	const auto &member = getAttribute(m, attribute);
	if ((int) components.size() != member.info.components)
		throw love::Exception("Expected %d components, got %zu.", member.info.components, components.size());

	size_t offset = 0;
	char *data = (char *) m->checkVertexDataOffset(index, &offset);
	std::vector<float> values = components;
	convertAttribute(member, data + member.offset, values.data(), true);
	m->setVertexDataModified(offset + member.offset, member.size);
}

std::vector<float> Mesh::getVertexAttribute(int index, int attribute) const
{
	LoveMesh *m = mesh(*this);
	const auto &member = getAttribute(m, attribute);
	char *data = (char *) m->checkVertexDataOffset(index, nullptr);
	std::vector<float> values(member.info.components);
	convertAttribute(member, data + member.offset, values.data(), false);
	return values;
}

void Mesh::setAttributeEnabled(int location, bool enable) { mesh(*this)->setAttributeEnabled(location, enable); }
bool Mesh::isAttributeEnabled(int location) const { return mesh(*this)->isAttributeEnabled(location); }

static LoveBuffer *getVertexBuffer(const Mesh &handle)
{
	LoveBuffer *buffer = mesh(handle)->getVertexBuffer();
	if (!buffer)
		throw love::Exception("Mesh does not have its own vertex buffer.");
	return buffer;
}

void Mesh::attachAttribute(int location, const Mesh &other, AttributeStep step)
{
	attachAttribute(location, other, step, location);
}

void Mesh::attachAttribute(int location, const Mesh &other, AttributeStep step, int locationInMesh, int startIndex)
{
	mesh(*this)->attachAttribute(location, graphics::getVertexBuffer(other), mesh(other), locationInMesh, startIndex, convert<lg::AttributeStep>(step));
}

void Mesh::attachAttribute(int location, const Buffer &buffer, AttributeStep step)
{
	attachAttribute(location, buffer, step, location);
}

void Mesh::attachAttribute(int location, const Buffer &source, AttributeStep step, int locationInBuffer, int startIndex)
{
	mesh(*this)->attachAttribute(location, buffer(source), nullptr, locationInBuffer, startIndex, convert<lg::AttributeStep>(step));
}

bool Mesh::detachAttribute(int location) { return mesh(*this)->detachAttribute(location); }

std::vector<MeshAttribute> Mesh::getAttachedAttributes() const
{
	std::vector<MeshAttribute> attributes;
	for (const auto &a : mesh(*this)->getAttachedAttributes())
	{
		MeshAttribute attribute;
		attribute.buffer = wrap<Buffer>(a.buffer);
		attribute.location = a.bindingLocation;
		attribute.step = convert<AttributeStep>(a.step);
		attribute.locationInBuffer = a.buffer->getDataMember(a.indexInBuffer).decl.bindingLocation;
		attribute.startIndex = a.startArrayIndex;
		attributes.push_back(attribute);
	}
	return attributes;
}

Buffer Mesh::getVertexBuffer() const { return wrap<Buffer>(mesh(*this)->getVertexBuffer()); }
void Mesh::flush() { mesh(*this)->flush(); }

void Mesh::setVertexMap(const std::vector<uint32_t> &map)
{
	if (map.empty())
		mesh(*this)->setVertexMap();
	else
		mesh(*this)->setVertexMap(std::vector<love::uint32>(map.begin(), map.end()));
}

std::vector<uint32_t> Mesh::getVertexMap() const
{
	std::vector<love::uint32> map;
	if (!mesh(*this)->getVertexMap(map))
		return {};
	return std::vector<uint32_t>(map.begin(), map.end());
}

void Mesh::setIndexBuffer(const Buffer &buffer) { mesh(*this)->setIndexBuffer(getOptional<LoveBuffer>(buffer)); }
Buffer Mesh::getIndexBuffer() const { return wrap<Buffer>(mesh(*this)->getIndexBuffer()); }

void Mesh::setTexture(const Texture &t)
{
	if (t)
		mesh(*this)->setTexture(texture(t));
	else
		mesh(*this)->setTexture();
}

Texture Mesh::getTexture() const { return wrap<Texture>(mesh(*this)->getTexture()); }
void Mesh::setDrawMode(PrimitiveType mode) { mesh(*this)->setDrawMode(convert<lg::PrimitiveType>(mode)); }
PrimitiveType Mesh::getDrawMode() const { return convert<PrimitiveType>(mesh(*this)->getDrawMode()); }
void Mesh::setDrawRange(int start, int count) { mesh(*this)->setDrawRange(start, count); }
void Mesh::setDrawRange() { mesh(*this)->setDrawRange(); }

std::optional<std::pair<int, int>> Mesh::getDrawRange() const
{
	int start = 0, count = 0;
	if (!mesh(*this)->getDrawRange(start, count))
		return {};
	return std::pair<int, int>{start, count};
}

// SpriteBatch.

static lg::SpriteBatch *batch(const SpriteBatch &handle)
{
	return get<lg::SpriteBatch>(handle);
}

static lg::SpriteBatch *checkSprite(const SpriteBatch &handle, int index)
{
	lg::SpriteBatch *b = batch(handle);
	if (index < 0 || index >= b->getCount())
		throw love::Exception("Invalid sprite index: %d", index);
	return b;
}

int SpriteBatch::add(float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { return add(Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
int SpriteBatch::add(const Transform &transform) { return batch(*this)->add(fervor::toLove(transform)); }
int SpriteBatch::add(const Quad &quad, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { return add(quad, Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
int SpriteBatch::add(const Quad &q, const Transform &transform) { return batch(*this)->add(quad(q), fervor::toLove(transform)); }
int SpriteBatch::addLayer(int layer, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { return addLayer(layer, Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
int SpriteBatch::addLayer(int layer, const Transform &transform) { return batch(*this)->addLayer(layer, fervor::toLove(transform)); }
int SpriteBatch::addLayer(int layer, const Quad &q, const Transform &transform) { return batch(*this)->addLayer(layer, quad(q), fervor::toLove(transform)); }

void SpriteBatch::set(int index, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { set(index, Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
void SpriteBatch::set(int index, const Transform &transform) { checkSprite(*this, index)->add(fervor::toLove(transform), index); }
void SpriteBatch::set(int index, const Quad &quad, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { set(index, quad, Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
void SpriteBatch::set(int index, const Quad &q, const Transform &transform) { checkSprite(*this, index)->add(quad(q), fervor::toLove(transform), index); }
void SpriteBatch::setLayer(int index, int layer, const Transform &transform) { checkSprite(*this, index)->addLayer(layer, fervor::toLove(transform), index); }
void SpriteBatch::setLayer(int index, int layer, const Quad &q, const Transform &transform) { checkSprite(*this, index)->addLayer(layer, quad(q), fervor::toLove(transform), index); }

void SpriteBatch::clear() { batch(*this)->clear(); }
void SpriteBatch::flush() { batch(*this)->flush(); }
void SpriteBatch::setTexture(const Texture &t) { batch(*this)->setTexture(texture(t)); }
Texture SpriteBatch::getTexture() const { return wrap<Texture>(batch(*this)->getTexture()); }
void SpriteBatch::setColor(const Color &color) { batch(*this)->setColor(fervor::toLove(color)); }
Color SpriteBatch::getColor() const { return fervor::fromLove(batch(*this)->getColor()); }
int SpriteBatch::getCount() const { return batch(*this)->getCount(); }
int SpriteBatch::getBufferSize() const { return batch(*this)->getBufferSize(); }
void SpriteBatch::attachAttribute(const std::string &name, const Mesh &m) { batch(*this)->attachAttribute(name, getVertexBuffer(m), mesh(m)); }
void SpriteBatch::attachAttribute(const std::string &name, const Buffer &b) { batch(*this)->attachAttribute(name, buffer(b), nullptr); }
void SpriteBatch::setDrawRange(int start, int count) { batch(*this)->setDrawRange(start, count); }
void SpriteBatch::setDrawRange() { batch(*this)->setDrawRange(); }

std::optional<std::pair<int, int>> SpriteBatch::getDrawRange() const
{
	int start = 0, count = 0;
	if (!batch(*this)->getDrawRange(start, count))
		return {};
	return std::pair<int, int>{start, count};
}

// TextBatch.

static lg::TextBatch *batch(const TextBatch &handle)
{
	return get<lg::TextBatch>(handle);
}

void TextBatch::set(const Text &text) { batch(*this)->set(toLove(text)); }
void TextBatch::setf(const Text &text, float wrapLimit, AlignMode align) { batch(*this)->set(toLove(text), wrapLimit, convert<LoveFont::AlignMode>(align)); }
int TextBatch::add(const Text &text, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { return add(text, Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
int TextBatch::add(const Text &text, const Transform &transform) { return batch(*this)->add(toLove(text), fervor::toLove(transform)); }
int TextBatch::addf(const Text &text, float wrapLimit, AlignMode align, float x, float y, float angle, float sx, float sy, float ox, float oy, float kx, float ky) { return addf(text, wrapLimit, align, Transform(x, y, angle, sx, sy, ox, oy, kx, ky)); }
int TextBatch::addf(const Text &text, float wrapLimit, AlignMode align, const Transform &transform) { return batch(*this)->addf(toLove(text), wrapLimit, convert<LoveFont::AlignMode>(align), fervor::toLove(transform)); }
void TextBatch::clear() { batch(*this)->clear(); }
void TextBatch::setFont(const Font &f) { batch(*this)->setFont(font(f)); }
Font TextBatch::getFont() const { return wrap<Font>(batch(*this)->getFont()); }
float TextBatch::getWidth(int index) const { return batch(*this)->getWidth(index); }
float TextBatch::getHeight(int index) const { return batch(*this)->getHeight(index); }

// ParticleSystem.

static lg::ParticleSystem *particles(const ParticleSystem &handle)
{
	return get<lg::ParticleSystem>(handle);
}

template <typename Getter>
static Interval getInterval(Getter getter)
{
	Interval interval;
	getter(interval.min, interval.max);
	return interval;
}

ParticleSystem ParticleSystem::clone() const { return adopt<ParticleSystem>(particles(*this)->clone()); }
void ParticleSystem::setTexture(const Texture &t) { particles(*this)->setTexture(texture(t)); }
Texture ParticleSystem::getTexture() const { return wrap<Texture>(particles(*this)->getTexture()); }

void ParticleSystem::setBufferSize(int size)
{
	if (size < 1 || (love::uint32) size > lg::ParticleSystem::MAX_PARTICLES)
		throw love::Exception("Invalid buffer size.");
	particles(*this)->setBufferSize(size);
}

int ParticleSystem::getBufferSize() const { return (int) particles(*this)->getBufferSize(); }
void ParticleSystem::setInsertMode(ParticleInsertMode mode) { particles(*this)->setInsertMode(convert<lg::ParticleSystem::InsertMode>(mode)); }
ParticleInsertMode ParticleSystem::getInsertMode() const { return convert<ParticleInsertMode>(particles(*this)->getInsertMode()); }
void ParticleSystem::setEmissionRate(float rate) { particles(*this)->setEmissionRate(rate); }
float ParticleSystem::getEmissionRate() const { return particles(*this)->getEmissionRate(); }
void ParticleSystem::setEmitterLifetime(float lifetime) { particles(*this)->setEmitterLifetime(lifetime); }
float ParticleSystem::getEmitterLifetime() const { return particles(*this)->getEmitterLifetime(); }

void ParticleSystem::setParticleLifetime(Interval lifetime)
{
	if (lifetime.min < 0 || lifetime.max < 0)
		throw love::Exception("Invalid particle lifetime (must be >= 0).");
	particles(*this)->setParticleLifetime(lifetime.min, lifetime.max);
}

Interval ParticleSystem::getParticleLifetime() const { return getInterval([&](float &a, float &b) { particles(*this)->getParticleLifetime(a, b); }); }
void ParticleSystem::setPosition(float x, float y) { particles(*this)->setPosition(x, y); }
Vec2 ParticleSystem::getPosition() const { return fervor::fromLove(particles(*this)->getPosition()); }
void ParticleSystem::moveTo(float x, float y) { particles(*this)->moveTo(x, y); }

void ParticleSystem::setEmissionArea(const EmissionArea &area)
{
	if (area.dx < 0 || area.dy < 0)
		throw love::Exception("Invalid area spread parameters (must be >= 0).");
	particles(*this)->setEmissionArea(convert<lg::ParticleSystem::AreaSpreadDistribution>(area.distribution), area.dx, area.dy, area.angle, area.directionRelativeToCenter);
}

ParticleSystem::EmissionArea ParticleSystem::getEmissionArea() const
{
	EmissionArea area;
	love::Vector2 size;
	area.distribution = convert<AreaDistribution>(particles(*this)->getEmissionArea(size, area.angle, area.directionRelativeToCenter));
	area.dx = size.x;
	area.dy = size.y;
	return area;
}

void ParticleSystem::setDirection(float direction) { particles(*this)->setDirection(direction); }
float ParticleSystem::getDirection() const { return particles(*this)->getDirection(); }
void ParticleSystem::setSpread(float spread) { particles(*this)->setSpread(spread); }
float ParticleSystem::getSpread() const { return particles(*this)->getSpread(); }
void ParticleSystem::setSpeed(Interval speed) { particles(*this)->setSpeed(speed.min, speed.max); }
Interval ParticleSystem::getSpeed() const { return getInterval([&](float &a, float &b) { particles(*this)->getSpeed(a, b); }); }
void ParticleSystem::setLinearAcceleration(Vec2 acceleration) { setLinearAcceleration(acceleration, acceleration); }
void ParticleSystem::setLinearAcceleration(Vec2 min, Vec2 max) { particles(*this)->setLinearAcceleration(min.x, min.y, max.x, max.y); }

std::pair<Vec2, Vec2> ParticleSystem::getLinearAcceleration() const
{
	love::Vector2 min, max;
	particles(*this)->getLinearAcceleration(min, max);
	return {fervor::fromLove(min), fervor::fromLove(max)};
}

void ParticleSystem::setRadialAcceleration(Interval acceleration) { particles(*this)->setRadialAcceleration(acceleration.min, acceleration.max); }
Interval ParticleSystem::getRadialAcceleration() const { return getInterval([&](float &a, float &b) { particles(*this)->getRadialAcceleration(a, b); }); }
void ParticleSystem::setTangentialAcceleration(Interval acceleration) { particles(*this)->setTangentialAcceleration(acceleration.min, acceleration.max); }
Interval ParticleSystem::getTangentialAcceleration() const { return getInterval([&](float &a, float &b) { particles(*this)->getTangentialAcceleration(a, b); }); }
void ParticleSystem::setLinearDamping(Interval damping) { particles(*this)->setLinearDamping(damping.min, damping.max); }
Interval ParticleSystem::getLinearDamping() const { return getInterval([&](float &a, float &b) { particles(*this)->getLinearDamping(a, b); }); }

void ParticleSystem::setSizes(const std::vector<float> &sizes)
{
	if (sizes.empty() || sizes.size() > 8)
		throw love::Exception("Between 1 and 8 sizes must be used.");
	particles(*this)->setSizes(sizes);
}

std::vector<float> ParticleSystem::getSizes() const { return particles(*this)->getSizes(); }

void ParticleSystem::setSizeVariation(float variation)
{
	if (variation < 0 || variation > 1)
		throw love::Exception("Size variation has to be between 0 and 1, inclusive.");
	particles(*this)->setSizeVariation(variation);
}

float ParticleSystem::getSizeVariation() const { return particles(*this)->getSizeVariation(); }
void ParticleSystem::setRotation(Interval rotation) { particles(*this)->setRotation(rotation.min, rotation.max); }
Interval ParticleSystem::getRotation() const { return getInterval([&](float &a, float &b) { particles(*this)->getRotation(a, b); }); }
void ParticleSystem::setSpin(float start, float end) { particles(*this)->setSpin(start, end); }

std::pair<float, float> ParticleSystem::getSpin() const
{
	Interval spin = getInterval([&](float &a, float &b) { particles(*this)->getSpin(a, b); });
	return {spin.min, spin.max};
}

void ParticleSystem::setSpinVariation(float variation) { particles(*this)->setSpinVariation(variation); }
float ParticleSystem::getSpinVariation() const { return particles(*this)->getSpinVariation(); }
void ParticleSystem::setOffset(float x, float y) { particles(*this)->setOffset(x, y); }
Vec2 ParticleSystem::getOffset() const { return fervor::fromLove(particles(*this)->getOffset()); }

void ParticleSystem::setColors(const std::vector<Color> &colors)
{
	if (colors.empty() || colors.size() > 8)
		throw love::Exception("Between 1 and 8 colors must be used.");
	std::vector<love::Colorf> c;
	for (const Color &color : colors)
		c.push_back(fervor::toLove(color));
	particles(*this)->setColor(c);
}

std::vector<Color> ParticleSystem::getColors() const
{
	std::vector<Color> colors;
	for (const love::Colorf &color : particles(*this)->getColor())
		colors.push_back(fervor::fromLove(color));
	return colors;
}

void ParticleSystem::setQuads(const std::vector<Quad> &quads) { particles(*this)->setQuads(getAll<lg::Quad>(quads)); }
std::vector<Quad> ParticleSystem::getQuads() const { return wrapAll<Quad>(particles(*this)->getQuads()); }
void ParticleSystem::setRelativeRotation(bool enable) { particles(*this)->setRelativeRotation(enable); }
bool ParticleSystem::hasRelativeRotation() const { return particles(*this)->hasRelativeRotation(); }
int ParticleSystem::getCount() const { return (int) particles(*this)->getCount(); }
void ParticleSystem::start() { particles(*this)->start(); }
void ParticleSystem::stop() { particles(*this)->stop(); }
void ParticleSystem::pause() { particles(*this)->pause(); }
void ParticleSystem::reset() { particles(*this)->reset(); }
void ParticleSystem::emit(int count) { particles(*this)->emit((love::uint32) std::max(count, 0)); }
bool ParticleSystem::isActive() const { return particles(*this)->isActive(); }
bool ParticleSystem::isPaused() const { return particles(*this)->isPaused(); }
bool ParticleSystem::isStopped() const { return particles(*this)->isStopped(); }
void ParticleSystem::update(double dt) { particles(*this)->update((float) dt); }

// Video.

static lg::Video *video(const Video &handle)
{
	return get<lg::Video>(handle);
}

video::VideoStream Video::getStream() const { return wrap<video::VideoStream>(video(*this)->getStream()); }

void Video::setSource(const audio::Source &source)
{
	video(*this)->setSource(getOptional<love::audio::Source>(source));
	if (source)
		getStream().setSync(source);
	else
		getStream().setSync();
}

audio::Source Video::getSource() const { return wrap<audio::Source>(video(*this)->getSource()); }
void Video::play() { getStream().play(); }
void Video::pause() { getStream().pause(); }
void Video::seek(double offset) { getStream().seek(offset); }
void Video::rewind() { getStream().rewind(); }
double Video::tell() const { return getStream().tell(); }
bool Video::isPlaying() const { return getStream().isPlaying(); }
int Video::getWidth() const { return video(*this)->getWidth(); }
int Video::getHeight() const { return video(*this)->getHeight(); }
Size Video::getDimensions() const { return {getWidth(), getHeight()}; }
int Video::getPixelWidth() const { return video(*this)->getPixelWidth(); }
int Video::getPixelHeight() const { return video(*this)->getPixelHeight(); }
void Video::setFilter(FilterMode filter) { setFilter(filter, filter); }

void Video::setFilter(FilterMode min, FilterMode mag, int anisotropy)
{
	video(*this)->setSamplerState(graphics::setFilter(video(*this)->getSamplerState(), min, mag, anisotropy));
}

Filter Video::getFilter() const { return graphics::getFilter(video(*this)->getSamplerState()); }

// Shader.

static LoveShader *shader(const Shader &handle)
{
	return get<LoveShader>(handle);
}

static const LoveShader::UniformInfo *getUniform(const Shader &handle, const std::string &name)
{
	const LoveShader::UniformInfo *info = shader(handle)->getUniformInfo(name);
	if (!info || !info->active)
		throw love::Exception("Shader uniform '%s' does not exist.\nA common error is to define but not use the variable.", name.c_str());
	return info;
}

static int getElementComponents(const LoveShader::UniformInfo *info)
{
	return info->baseType == LoveShader::UNIFORM_MATRIX ? info->matrix.columns * info->matrix.rows : info->components;
}

// Checks the number of values and returns the number of array elements to set.
static int getElementCount(const LoveShader::UniformInfo *info, const std::string &name, size_t values)
{
	size_t components = getElementComponents(info);
	if (values == 0 || values % components != 0)
		throw love::Exception("Shader uniform '%s' needs a multiple of %zu values, got %zu.", name.c_str(), components, values);
	return (int) std::min(values / components, (size_t) info->count);
}

template <typename T>
static void sendValues(const Shader &handle, const std::string &name, const T *values, size_t count)
{
	const LoveShader::UniformInfo *info = getUniform(handle, name);
	int elements = getElementCount(info, name, count);
	size_t total = (size_t) elements * getElementComponents(info);
	switch (info->baseType)
	{
	case LoveShader::UNIFORM_FLOAT:
	case LoveShader::UNIFORM_MATRIX:
		std::transform(values, values + total, info->floats, [](T value) { return (float) value; });
		break;
	case LoveShader::UNIFORM_INT:
		std::transform(values, values + total, info->ints, [](T value) { return (int) value; });
		break;
	case LoveShader::UNIFORM_UINT:
		std::transform(values, values + total, info->uints, [](T value) { return (unsigned int) value; });
		break;
	case LoveShader::UNIFORM_BOOL:
		std::transform(values, values + total, info->ints, [](T value) { return value != 0 ? 1 : 0; });
		break;
	default:
		throw love::Exception("Shader uniform '%s' does not contain numbers.", name.c_str());
	}
	shader(handle)->updateUniform(info, elements);
}

std::string Shader::getWarnings() const { return shader(*this)->getWarnings(); }
bool Shader::hasUniform(const std::string &name) const { return shader(*this)->hasUniform(name); }
bool Shader::hasStage(ShaderStage stage) const { return shader(*this)->hasStage(convert<lg::ShaderStageType>(stage)); }
std::string Shader::getDebugName() const { return shader(*this)->getDebugName(); }

void Shader::sendNumbers(const std::string &name, const float *values, size_t count) { sendValues(*this, name, values, count); }
void Shader::sendNumbers(const std::string &name, const int *values, size_t count) { sendValues(*this, name, values, count); }
void Shader::sendNumbers(const std::string &name, const unsigned int *values, size_t count) { sendValues(*this, name, values, count); }

void Shader::send(const std::string &name, const Transform &matrix)
{
	send(name, std::vector<Transform>{matrix});
}

void Shader::send(const std::string &name, const std::vector<Transform> &matrices)
{
	std::vector<float> elements;
	for (const Transform &matrix : matrices)
		elements.insert(elements.end(), matrix.getElements(), matrix.getElements() + 16);
	sendMatrix(name, elements, math::MatrixLayout::ColumnMajor);
}

void Shader::sendMatrix(const std::string &name, const std::vector<float> &elements, math::MatrixLayout layout)
{
	const LoveShader::UniformInfo *info = getUniform(*this, name);
	if (info->baseType != LoveShader::UNIFORM_MATRIX)
		throw love::Exception("Shader uniform '%s' is not a matrix.", name.c_str());

	int count = getElementCount(info, name, elements.size());
	int columns = info->matrix.columns, rows = info->matrix.rows;
	for (int i = 0; i < count * columns * rows; i++)
	{
		int element = i % (columns * rows);
		int column = element / rows, row = element % rows;
		int source = layout == math::MatrixLayout::RowMajor ? row * columns + column : element;
		info->floats[i] = elements[i - element + source];
	}
	shader(*this)->updateUniform(info, count);
}

void Shader::send(const std::string &name, const std::vector<Texture> &textures)
{
	const LoveShader::UniformInfo *info = getUniform(*this, name);
	if (info->baseType != LoveShader::UNIFORM_SAMPLER && info->baseType != LoveShader::UNIFORM_STORAGETEXTURE)
		throw love::Exception("Shader uniform '%s' is not a texture.", name.c_str());
	std::vector<LoveTexture *> t = getAll<LoveTexture>(textures);
	shader(*this)->sendTextures(info, t.data(), std::min((int) t.size(), info->count));
}

void Shader::send(const std::string &name, const std::vector<Buffer> &buffers)
{
	const LoveShader::UniformInfo *info = getUniform(*this, name);
	if (info->baseType != LoveShader::UNIFORM_TEXELBUFFER && info->baseType != LoveShader::UNIFORM_STORAGEBUFFER)
		throw love::Exception("Shader uniform '%s' is not a buffer.", name.c_str());
	std::vector<LoveBuffer *> b = getAll<LoveBuffer>(buffers);
	shader(*this)->sendBuffers(info, b.data(), std::min((int) b.size(), info->count));
}

void Shader::sendData(const std::string &name, const void *data, size_t size)
{
	const LoveShader::UniformInfo *info = getUniform(*this, name);
	switch (info->baseType)
	{
	case LoveShader::UNIFORM_SAMPLER:
	case LoveShader::UNIFORM_STORAGETEXTURE:
	case LoveShader::UNIFORM_TEXELBUFFER:
	case LoveShader::UNIFORM_STORAGEBUFFER:
		throw love::Exception("Only uniforms with values can be set from memory.");
	default:
		break;
	}

	size_t stride = info->dataSizePacked / info->count;
	if (size == 0 || size % stride != 0 || size > info->dataSizePacked)
		throw love::Exception("The size (%zu bytes) must be a multiple of %zu bytes and at most %zu bytes.", size, stride, info->dataSizePacked);
	std::memcpy(info->data, data, size);
	shader(*this)->updateUniform(info, (int) (size / stride));
}

void Shader::sendColor(const std::string &name, const std::vector<Color> &colors)
{
	const LoveShader::UniformInfo *info = getUniform(*this, name);
	if (info->baseType != LoveShader::UNIFORM_FLOAT || info->components < 3)
		throw love::Exception("Colors can only be used with vec3 or vec4 uniforms.");

	std::vector<float> values;
	auto clamp = [](float c) { return std::min(std::max(c, 0.0f), 1.0f); };
	for (const Color &color : colors)
	{
		Color c(clamp(color.r), clamp(color.g), clamp(color.b), clamp(color.a));
		if (isGammaCorrect())
			c = math::gammaToLinear(c);
		values.insert(values.end(), {c.r, c.g, c.b});
		if (info->components == 4)
			values.push_back(c.a);
	}
	sendNumbers(name, values.data(), values.size());
}

std::vector<DataDeclaration> Shader::getBufferFormat(const std::string &name) const
{
	const auto *format = shader(*this)->getBufferFormat(name);
	if (!format)
		throw love::Exception("Buffer '%s' does not exist in the Shader.", name.c_str());
	std::vector<DataDeclaration> result;
	for (const auto &declaration : *format)
		result.push_back(fromLove(declaration));
	return result;
}

ThreadgroupSize Shader::getLocalThreadgroupSize() const
{
	ThreadgroupSize size;
	if (hasStage(ShaderStage::Compute))
		shader(*this)->getLocalThreadgroupSize(&size.x, &size.y, &size.z);
	return size;
}

// GraphicsReadback.

static lg::GraphicsReadback *readback(const GraphicsReadback &handle)
{
	return get<lg::GraphicsReadback>(handle);
}

bool GraphicsReadback::isComplete() const { return readback(*this)->isComplete(); }
bool GraphicsReadback::hasError() const { return readback(*this)->hasError(); }
void GraphicsReadback::wait() { readback(*this)->wait(); }
void GraphicsReadback::update() { readback(*this)->update(); }
data::ByteData GraphicsReadback::getBufferData() const { return wrap<data::ByteData>(isComplete() ? readback(*this)->getBufferData() : nullptr); }
image::ImageData GraphicsReadback::getImageData() const { return wrap<image::ImageData>(isComplete() ? readback(*this)->getImageData() : nullptr); }

}
}
