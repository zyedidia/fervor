#pragma once

#include "filesystem.h"

namespace fervor
{
namespace image
{

enum class EncodedFormat
{
	TGA, PNG, EXR, QOI,
};
FERVOR_ENUM(EncodedFormat);

// Pixels in main memory. Pixel coordinates start at the top left.
class FERVOR_API ImageData : public data::Data
{
public:
	ImageData clone() const;
	PixelFormat getFormat() const;

	int getWidth() const;
	int getHeight() const;
	Size getDimensions() const;

	Color getPixel(int x, int y) const;
	void setPixel(int x, int y, const Color &color);

	// Replaces each pixel with the result of a function. The second form only
	// affects a section of the image.
	using PixelFunction = std::function<Color(int x, int y, const Color &color)>;
	void mapPixel(const PixelFunction &function);
	void mapPixel(const PixelFunction &function, const IntRect &rect);

	void paste(const ImageData &source, int x, int y);
	void paste(const ImageData &source, int x, int y, const IntRect &sourceRect);

	filesystem::FileData encode(EncodedFormat format) const;
	// Also writes the encoded image to a file in the save directory.
	filesystem::FileData encode(EncodedFormat format, const std::string &filename) const;

	void setLinear(bool linear);
	bool isLinear() const;
};

// Image data that stays compressed in video memory.
class FERVOR_API CompressedImageData : public data::Data
{
public:
	CompressedImageData clone() const;
	PixelFormat getFormat() const;
	int getWidth(int mipmap = 0) const;
	int getHeight(int mipmap = 0) const;
	Size getDimensions(int mipmap = 0) const;
	int getMipmapCount() const;
	void setLinear(bool linear);
	bool isLinear() const;
};

FERVOR_API ImageData newImageData(int width, int height, PixelFormat format = PixelFormat::RGBA8Unorm);
// The size of the pixels must match the size of the image.
FERVOR_API ImageData newImageData(int width, int height, PixelFormat format, const void *pixels, size_t size);
FERVOR_API ImageData newImageData(const filesystem::DataSource &source);
FERVOR_API CompressedImageData newCompressedData(const filesystem::DataSource &source);
FERVOR_API bool isCompressed(const filesystem::DataSource &source);

// Splits an image with a cubemap layout into its six faces.
FERVOR_API std::vector<ImageData> newCubeFaces(const ImageData &image);

}
}
