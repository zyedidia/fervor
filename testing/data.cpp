#include "test.h"

using data::CompressedFormat;
using data::EncodeFormat;
using data::HashFunction;

TEST(data, ByteData)
{
	data::ByteData d = data::newByteData("helloworld");
	CHECK_EQ(d.getSize(), 10u);
	data::ByteData clone = d.clone();
	d.setString("love!", 5);
	CHECK_EQ(d.getString(), "hellolove!");
	CHECK_EQ(clone.getString(), "helloworld");
	CHECK_EQ(d.getString(5, 4), "love");
	CHECK_THROWS(d.getString(5, 6));
	CHECK_THROWS(d.setString("too long", 5));

	data::ByteData numbers = data::newByteData(16);
	numbers.set<int32_t>(4, -7);
	numbers.set(8, 1.5f);
	CHECK_EQ(numbers.get<int32_t>(4), -7);
	CHECK_EQ(numbers.get<float>(8), 1.5f);
	CHECK_EQ(numbers.get<uint8_t>(0), 0);
	CHECK_THROWS(numbers.get<int64_t>(9));
	CHECK_THROWS(numbers.get<int8_t>(~size_t(0)));
	bool called = false;
	numbers.performAtomic([&]() { called = true; });
	CHECK(called);
}

TEST(data, DataView)
{
	data::ByteData d = data::newByteData("helloworld");
	data::DataView view = data::newDataView(d, 5);
	CHECK_EQ(view.getString(), "world");
	d.setString("W", 5);
	CHECK_EQ(view.getString(), "World");
	CHECK_EQ(data::newDataView(d, 0, 5).getString(), "hello");
	CHECK_EQ(data::newByteData(d, 8).getString(), "ld");
	CHECK_THROWS(data::newDataView(d, 11));
}

TEST(data, compress)
{
	for (CompressedFormat format : {CompressedFormat::LZ4, CompressedFormat::Zlib, CompressedFormat::Gzip, CompressedFormat::Deflate})
	{
		for (int level : {-1, 0, 9})
		{
			data::CompressedData compressed = data::compress(format, "helloworld", level);
			CHECK_EQ(compressed.getFormat(), format);
			CHECK_EQ(compressed.getDecompressedSize(), 10u);
			CHECK_EQ(data::decompress(compressed).getString(), "helloworld");
			CHECK_EQ(data::decompress(format, compressed.getString()).getString(), "helloworld");
		}
	}
	CHECK_EQ(data::compress(CompressedFormat::Zlib, "helloworld").getSize(), 18u);
	CHECK_THROWS(data::decompress(CompressedFormat::Zlib, "not compressed"));
}

TEST(data, encode)
{
	CHECK_EQ(data::encode(EncodeFormat::Base64, "helloworld"), "aGVsbG93b3JsZA==");
	CHECK_EQ(data::decode(EncodeFormat::Base64, "aGVsbG93b3JsZA=="), "helloworld");
	CHECK_EQ(data::encode(EncodeFormat::Hex, data::newByteData("love")), "6c6f7665");
	CHECK_EQ(data::decode(EncodeFormat::Hex, "6c6f7665"), "love");
}

TEST(data, hash)
{
	auto hash = [](HashFunction function) { return data::encode(EncodeFormat::Hex, data::hash(function, "helloworld")); };
	CHECK_EQ(hash(HashFunction::MD5), "fc5e038d38a57032085441e7fe7010b0");
	CHECK_EQ(hash(HashFunction::SHA1), "6adfb183a4a2c94a2f92dab5ade762a47889a5a1");
	CHECK_EQ(hash(HashFunction::SHA224), "b033d770602994efa135c5248af300d81567ad5b59cec4bccbf15bcc");
	CHECK_EQ(hash(HashFunction::SHA256), "936a185caaa266bb9cbe981e9e05cb78cd732b0b3280eb944412bb6f8f8f07af");
	CHECK_EQ(hash(HashFunction::SHA384), "97982a5b1414b9078103a1c008c4e3526c27b41cdbcf80790560a40f2a9bf2ed4427ab1428789915ed4b3dc07c454bd9");
	CHECK_EQ(hash(HashFunction::SHA512), "1594244d52f2d8c12b142bb61f47bc2eaf503d6d9ca8480cae9fcf112f66e4967dc5e8fa98285e36db8af1b8ffa8b84cb15e0fbcf836c3deb803c13f37659a60");
}
