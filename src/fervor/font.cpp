#include "internal.h"

#include "fervor/font.h"

#include "filesystem/FileData.h"
#include "font/Font.h"
#include "image/ImageData.h"

namespace fervor
{
namespace font
{

using LoveGlyph = love::font::GlyphData;
using LoveRasterizer = love::font::Rasterizer;
using LoveTrueType = love::font::TrueTypeRasterizer;

static love::font::Font *instance()
{
	return getModule<love::font::Font>(love::Module::M_FONT, "font");
}

static LoveGlyph *glyph(const GlyphData &glyph)
{
	return get<LoveGlyph>(glyph);
}

static LoveRasterizer *rasterizer(const Rasterizer &rasterizer)
{
	return get<LoveRasterizer>(rasterizer);
}

static LoveTrueType::Settings toLove(const TrueTypeSettings &settings)
{
	LoveTrueType::Settings s;
	s.hinting = convert<LoveTrueType::Hinting>(settings.hinting);
	if (settings.dpiScale)
		s.dpiScale.set(*settings.dpiScale);
	s.sdf = settings.sdf;
	return s;
}

// Some rasterizers need the name of the file along with its contents.
static filesystem::FileData toFileData(const filesystem::DataSource &source)
{
	love::Data *data = get<love::Data>(source.getData());
	if (auto file = dynamic_cast<love::filesystem::FileData *>(data))
		return wrap<filesystem::FileData>(file);
	return filesystem::newFileData(source.getData(), "");
}

GlyphData GlyphData::clone() const { return adopt<GlyphData>(glyph(*this)->clone()); }
int GlyphData::getWidth() const { return glyph(*this)->getWidth(); }
int GlyphData::getHeight() const { return glyph(*this)->getHeight(); }
Size GlyphData::getDimensions() const { return {getWidth(), getHeight()}; }
uint32_t GlyphData::getGlyph() const { return glyph(*this)->getGlyph(); }
std::string GlyphData::getGlyphString() const { return glyph(*this)->getGlyphString(); }
int GlyphData::getAdvance() const { return glyph(*this)->getAdvance(); }
int GlyphData::getBearingX() const { return glyph(*this)->getBearingX(); }
int GlyphData::getBearingY() const { return glyph(*this)->getBearingY(); }
PixelFormat GlyphData::getFormat() const { return convert<PixelFormat>(glyph(*this)->getFormat()); }

IntRect GlyphData::getBoundingBox() const
{
	LoveGlyph *g = glyph(*this);
	return {g->getMinX(), g->getMinY(), g->getMaxX() - g->getMinX(), g->getMaxY() - g->getMinY()};
}

int Rasterizer::getHeight() const { return rasterizer(*this)->getHeight(); }
int Rasterizer::getAdvance() const { return rasterizer(*this)->getAdvance(); }
int Rasterizer::getAscent() const { return rasterizer(*this)->getAscent(); }
int Rasterizer::getDescent() const { return rasterizer(*this)->getDescent(); }
int Rasterizer::getLineHeight() const { return rasterizer(*this)->getLineHeight(); }
int Rasterizer::getGlyphCount() const { return rasterizer(*this)->getGlyphCount(); }
GlyphData Rasterizer::getGlyphData(uint32_t glyph) const { return adopt<GlyphData>(rasterizer(*this)->getGlyphData(glyph)); }
GlyphData Rasterizer::getGlyphData(const std::string &glyph) const { return adopt<GlyphData>(rasterizer(*this)->getGlyphData(glyph)); }
bool Rasterizer::hasGlyph(uint32_t glyph) const { return rasterizer(*this)->hasGlyph(glyph); }
bool Rasterizer::hasGlyphs(const std::string &text) const { return rasterizer(*this)->hasGlyphs(text); }

Rasterizer newRasterizer(const filesystem::DataSource &source)
{
	return adopt<Rasterizer>(instance()->newRasterizer(get<love::filesystem::FileData>(toFileData(source))));
}

Rasterizer newTrueTypeRasterizer(int size, const TrueTypeSettings &settings)
{
	return adopt<Rasterizer>(instance()->newTrueTypeRasterizer(size, toLove(settings)));
}

Rasterizer newTrueTypeRasterizer(const filesystem::DataSource &source, int size, const TrueTypeSettings &settings)
{
	return adopt<Rasterizer>(instance()->newTrueTypeRasterizer(get<love::Data>(source.getData()), size, toLove(settings)));
}

Rasterizer newBMFontRasterizer(const filesystem::DataSource &source, const std::vector<image::ImageData> &images, float dpiScale)
{
	filesystem::FileData data = toFileData(source);
	return adopt<Rasterizer>(instance()->newBMFontRasterizer(get<love::filesystem::FileData>(data), getAll<love::image::ImageData>(images), dpiScale));
}

Rasterizer newImageRasterizer(const image::ImageData &image, const std::string &glyphs, int extraSpacing, float dpiScale)
{
	return adopt<Rasterizer>(instance()->newImageRasterizer(get<love::image::ImageData>(image), glyphs, extraSpacing, dpiScale));
}

}
}
