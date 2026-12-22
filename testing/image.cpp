#include "test.h"

TEST(image, ImageData)
{
	image::ImageData data = image::newImageData("resources/love.png");
	CHECK_EQ(data.getDimensions(), (Size{64, 64}));
	CHECK_EQ(data.getFormat(), PixelFormat::RGBA8Unorm);
	CHECK_EQ(data.getSize(), 64u * 64 * 4);
	Color pixel = data.getPixel(25, 25);
	CHECK_EQ(pixel, Color(1, 1, 1));
	image::ImageData clone = data.clone();
	data.setPixel(25, 25, {1, 0, 0});
	CHECK_EQ(data.getPixel(25, 25), Color(1, 0, 0));
	CHECK_EQ(clone.getPixel(25, 25), Color(1, 1, 1));
	CHECK_THROWS(data.getPixel(64, 0));
	CHECK_THROWS(data.setPixel(0, -1, {}));

	image::ImageData other = image::newImageData(4, 4);
	CHECK_EQ(other.getPixel(3, 3), Color(0, 0, 0, 0));
	other.mapPixel([](int x, int y, const Color &color) { return Color((float) x / 5, (float) y / 5, color.b, 1); });
	CHECK_NEAR(other.getPixel(3, 2).r, 0.6, 0.01);
	CHECK_NEAR(other.getPixel(3, 2).g, 0.4, 0.01);
	other.mapPixel([](int, int, const Color &) { return Color(0, 0, 1); }, {0, 0, 1, 1});
	CHECK_EQ(other.getPixel(0, 0), Color(0, 0, 1));
	CHECK_NEAR(other.getPixel(1, 0).r, 0.2, 0.01);
	CHECK_THROWS(other.mapPixel([](int, int, const Color &c) { return c; }, {0, 0, 5, 5}));
	data.paste(other, 10, 10, {0, 0, 1, 1});
	CHECK_EQ(data.getPixel(10, 10), Color(0, 0, 1));
	CHECK(data.getPixel(11, 10) == clone.getPixel(11, 10));
	other.setLinear(true);
	CHECK(other.isLinear());
}

TEST(image, encode)
{
	image::ImageData data = image::newImageData("resources/love.png");
	for (image::EncodedFormat format : {image::EncodedFormat::PNG, image::EncodedFormat::TGA, image::EncodedFormat::QOI})
	{
		image::ImageData decoded = image::newImageData(data.encode(format));
		CHECK_EQ(decoded.getString() == data.getString(), true);
	}
	data.encode(image::EncodedFormat::PNG, "encoded.png");
	CHECK_EQ(image::newImageData("encoded.png").getWidth(), 64);
	filesystem::remove("encoded.png");
}

TEST(image, rawPixels)
{
	const uint8_t pixels[] = {255, 0, 0, 255, 0, 255, 0, 255};
	image::ImageData data = image::newImageData(2, 1, PixelFormat::RGBA8Unorm, pixels, sizeof(pixels));
	CHECK_EQ(data.getPixel(1, 0), Color(0, 1, 0));
	CHECK_THROWS(image::newImageData(2, 2, PixelFormat::RGBA8Unorm, pixels, sizeof(pixels)));
	CHECK_THROWS(image::newImageData(0, 2));
}

TEST(image, CompressedImageData)
{
	CHECK(image::isCompressed("resources/love.dxt1"));
	CHECK(!image::isCompressed("resources/love.png"));
	image::CompressedImageData data = image::newCompressedData("resources/love.dxt1");
	CHECK_EQ(data.getDimensions(), (Size{64, 64}));
	CHECK_EQ(data.getMipmapCount(), 7);
	CHECK_EQ(data.getWidth(1), 32);
	CHECK_EQ(data.getFormat(), PixelFormat::DXT1Unorm);
	CHECK_THROWS(data.getWidth(7));
	CHECK_EQ(data.clone().getSize(), data.getSize());
}

TEST(image, cubeFaces)
{
	std::vector<image::ImageData> faces = image::newCubeFaces(image::newImageData("resources/cubemap.png"));
	CHECK_EQ(faces.size(), 6u);
	CHECK_EQ(faces[0].getWidth(), faces[0].getHeight());
}
