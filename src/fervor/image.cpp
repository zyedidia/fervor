#include "internal.h"

#include "fervor/image.h"

#include "filesystem/FileData.h"
#include "image/CompressedImageData.h"
#include "image/Image.h"
#include "image/ImageData.h"

#include <cstring>

namespace fervor
{
namespace image
{

using LoveImage = love::image::ImageData;
using LoveCompressed = love::image::CompressedImageData;

static love::image::Image *instance()
{
	return getModule<love::image::Image>(love::Module::M_IMAGE, "image");
}

static LoveImage *image(const ImageData &image)
{
	return get<LoveImage>(image);
}

static LoveCompressed *compressed(const CompressedImageData &image)
{
	return get<LoveCompressed>(image);
}

ImageData ImageData::clone() const { return adopt<ImageData>(image(*this)->clone()); }
PixelFormat ImageData::getFormat() const { return convert<PixelFormat>(image(*this)->getFormat()); }
int ImageData::getWidth() const { return image(*this)->getWidth(); }
int ImageData::getHeight() const { return image(*this)->getHeight(); }
Size ImageData::getDimensions() const { return {getWidth(), getHeight()}; }
void ImageData::setLinear(bool linear) { image(*this)->setLinear(linear); }
bool ImageData::isLinear() const { return image(*this)->isLinear(); }

Color ImageData::getPixel(int x, int y) const
{
	return fromLove(image(*this)->getPixel(x, y));
}

void ImageData::setPixel(int x, int y, const Color &color)
{
	image(*this)->setPixel(x, y, toLove(color));
}

void ImageData::mapPixel(const PixelFunction &function)
{
	mapPixel(function, {0, 0, getWidth(), getHeight()});
}

void ImageData::mapPixel(const PixelFunction &function, const IntRect &rect)
{
	love::StrongRef<LoveImage> i(image(*this));
	if (!i->inside(rect.x, rect.y) || !i->inside(rect.x + rect.width - 1, rect.y + rect.height - 1))
		throw love::Exception("Invalid rectangle dimensions.");

	for (int y = rect.y; y < rect.y + rect.height; y++)
	{
		for (int x = rect.x; x < rect.x + rect.width; x++)
			i->setPixel(x, y, toLove(function(x, y, fromLove(i->getPixel(x, y)))));
	}
}

void ImageData::paste(const ImageData &source, int x, int y)
{
	paste(source, x, y, {0, 0, source.getWidth(), source.getHeight()});
}

void ImageData::paste(const ImageData &source, int x, int y, const IntRect &r)
{
	image(*this)->paste(image(source), x, y, r.x, r.y, r.width, r.height);
}

static filesystem::FileData encode(const ImageData &data, EncodedFormat format, const std::string &filename, bool write)
{
	auto f = convert<love::image::FormatHandler::EncodedFormat>(format);
	return adopt<filesystem::FileData>(image(data)->encode(f, filename.c_str(), write));
}

filesystem::FileData ImageData::encode(EncodedFormat format) const
{
	return image::encode(*this, format, std::string("Image.") + toString(format), false);
}

filesystem::FileData ImageData::encode(EncodedFormat format, const std::string &filename) const
{
	return image::encode(*this, format, filename, true);
}

CompressedImageData CompressedImageData::clone() const { return adopt<CompressedImageData>(compressed(*this)->clone()); }
PixelFormat CompressedImageData::getFormat() const { return convert<PixelFormat>(compressed(*this)->getFormat()); }
int CompressedImageData::getWidth(int mipmap) const { return compressed(*this)->getWidth(mipmap); }
int CompressedImageData::getHeight(int mipmap) const { return compressed(*this)->getHeight(mipmap); }
Size CompressedImageData::getDimensions(int mipmap) const { return {getWidth(mipmap), getHeight(mipmap)}; }
int CompressedImageData::getMipmapCount() const { return compressed(*this)->getMipmapCount(); }
void CompressedImageData::setLinear(bool linear) { compressed(*this)->setLinear(linear); }
bool CompressedImageData::isLinear() const { return compressed(*this)->isLinear(); }

ImageData newImageData(int width, int height, PixelFormat format)
{
	if (width <= 0 || height <= 0)
		throw love::Exception("Invalid image size.");
	return adopt<ImageData>(instance()->newImageData(width, height, convert<love::PixelFormat>(format)));
}

ImageData newImageData(int width, int height, PixelFormat format, const void *pixels, size_t size)
{
	ImageData image = newImageData(width, height, format);
	if (image.getSize() != size)
		throw love::Exception("The size of the pixels must match the ImageData's size of %zu bytes.", image.getSize());
	std::memcpy(image.getPointer(), pixels, size);
	return image;
}

ImageData newImageData(const filesystem::DataSource &source)
{
	love::Data *data = get<love::Data>(source.getData());
	if (LoveImage *image = dynamic_cast<LoveImage *>(data))
		return wrap<ImageData>(image);
	return adopt<ImageData>(instance()->newImageData(data));
}

CompressedImageData newCompressedData(const filesystem::DataSource &source)
{
	return adopt<CompressedImageData>(instance()->newCompressedData(get<love::Data>(source.getData())));
}

bool isCompressed(const filesystem::DataSource &source)
{
	return instance()->isCompressed(get<love::Data>(source.getData()));
}

std::vector<ImageData> newCubeFaces(const ImageData &source)
{
	return wrapAll<ImageData>(instance()->newCubeFaces(image(source)));
}

}
}
