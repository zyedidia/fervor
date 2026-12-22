#pragma once

#include "image.h"

namespace fervor
{
namespace font
{

enum class Hinting
{
	Normal, Light, Mono, None,
};
FERVOR_ENUM(Hinting);

struct TrueTypeSettings
{
	Hinting hinting = Hinting::Normal;
	// Defaults to the scale of the window.
	std::optional<float> dpiScale;
	bool sdf = false;
};

class FERVOR_API GlyphData : public data::Data
{
public:
	GlyphData clone() const;
	int getWidth() const;
	int getHeight() const;
	Size getDimensions() const;
	// These are 0 and empty for TrueType fonts, where a glyph does not always
	// stand for one character.
	uint32_t getGlyph() const;
	std::string getGlyphString() const;
	int getAdvance() const;
	int getBearingX() const;
	int getBearingY() const;
	IntRect getBoundingBox() const;
	PixelFormat getFormat() const;
};

class FERVOR_API Rasterizer : public Object
{
public:
	int getHeight() const;
	int getAdvance() const;
	int getAscent() const;
	int getDescent() const;
	int getLineHeight() const;
	int getGlyphCount() const;
	GlyphData getGlyphData(uint32_t glyph) const;
	GlyphData getGlyphData(const std::string &glyph) const;
	bool hasGlyph(uint32_t glyph) const;
	bool hasGlyphs(const std::string &text) const;
};

// Detects the type of the font from its contents.
FERVOR_API Rasterizer newRasterizer(const filesystem::DataSource &source);
// Uses the default font.
FERVOR_API Rasterizer newTrueTypeRasterizer(int size = 13, const TrueTypeSettings &settings = {});
FERVOR_API Rasterizer newTrueTypeRasterizer(const filesystem::DataSource &source, int size = 12, const TrueTypeSettings &settings = {});
// Without images, the ones that the font refers to are loaded.
FERVOR_API Rasterizer newBMFontRasterizer(const filesystem::DataSource &source, const std::vector<image::ImageData> &images = {}, float dpiScale = 1);
FERVOR_API Rasterizer newImageRasterizer(const image::ImageData &image, const std::string &glyphs, int extraSpacing = 0, float dpiScale = 1);

}
}
