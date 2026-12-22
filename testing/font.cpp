#include "test.h"

TEST(font, Rasterizer)
{
	font::Rasterizer rasterizer = font::newTrueTypeRasterizer("resources/font.ttf");
	CHECK_EQ(rasterizer.getAdvance(), 9);
	CHECK_EQ(rasterizer.getAscent(), 9);
	CHECK_EQ(rasterizer.getDescent(), -3);
	CHECK_EQ(rasterizer.getGlyphCount(), 77);
	CHECK_EQ(rasterizer.getHeight(), 12);
	CHECK_EQ(rasterizer.getLineHeight(), 15);
	CHECK(rasterizer.hasGlyphs("LOVE"));
	CHECK(rasterizer.hasGlyph('L'));
	CHECK(font::newTrueTypeRasterizer(12).hasGlyphs("love"));
	CHECK_EQ(font::newRasterizer("resources/font.ttf").getHeight(), 12);
}

TEST(font, GlyphData)
{
	font::GlyphData glyph = font::newTrueTypeRasterizer("resources/font.ttf").getGlyphData("a");
	CHECK_EQ(glyph.getSize(), 128u);
	CHECK_EQ(glyph.getAdvance(), 9);
	CHECK_EQ(glyph.getDimensions(), (Size{8, 8}));
	CHECK_EQ(glyph.getBoundingBox().y, -3);
	CHECK_EQ(glyph.getBoundingBox().height, 14);
	CHECK_EQ(glyph.getBearingY(), 11);
	CHECK_EQ(glyph.getFormat(), PixelFormat::LA8Unorm);
	CHECK_EQ(glyph.clone().getSize(), glyph.getSize());
}

TEST(font, imageFonts)
{
	font::Rasterizer rasterizer = font::newImageRasterizer(image::newImageData("resources/font-letters-ab.png"), "AB");
	CHECK(rasterizer.hasGlyphs("AB"));
	CHECK(!rasterizer.hasGlyphs("C"));
	font::GlyphData glyph = rasterizer.getGlyphData("A");
	CHECK_EQ(glyph.getGlyphString(), "A");
	CHECK_EQ(glyph.getGlyph(), (uint32_t) 'A');
}
