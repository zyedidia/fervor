#include "internal.h"

#include "fervor/data.h"

#include "data/ByteData.h"
#include "data/CompressedData.h"
#include "data/DataModule.h"
#include "data/DataView.h"
#include "thread/threads.h"

#include <cstring>
#include <memory>

namespace fervor
{
namespace data
{

static love::Data *data(const Data &data)
{
	return get<love::Data>(data);
}

static void checkRange(const Data &data, size_t offset, size_t size)
{
	size_t total = data.getSize();
	if (offset > total || size > total - offset)
		throw love::Exception("The given offset and size don't fit within the Data's size.");
}

void *Data::getPointer() const
{
	return data(*this)->getData();
}

size_t Data::getSize() const
{
	return data(*this)->getSize();
}

std::string Data::getString() const
{
	return fervor::toString(data(*this));
}

std::string Data::getString(size_t offset, size_t size) const
{
	checkRange(*this, offset, size);
	return std::string((const char *) getPointer() + offset, size);
}

void Data::performAtomic(const std::function<void()> &function) const
{
	love::StrongRef<love::Data> d(data(*this));
	love::thread::Lock lock(d->getMutex());
	function();
}

void Data::readBytes(size_t offset, void *bytes, size_t size) const
{
	checkRange(*this, offset, size);
	std::memcpy(bytes, (const char *) getPointer() + offset, size);
}

ByteData ByteData::clone() const
{
	return adopt<ByteData>(data(*this)->clone());
}

void ByteData::setString(const std::string &string, size_t offset)
{
	writeBytes(offset, string.data(), string.size());
}

void ByteData::writeBytes(size_t offset, const void *bytes, size_t size)
{
	checkRange(*this, offset, size);
	std::memcpy((char *) getPointer() + offset, bytes, size);
}

CompressedData CompressedData::clone() const
{
	return adopt<CompressedData>(data(*this)->clone());
}

CompressedFormat CompressedData::getFormat() const
{
	return convert<CompressedFormat>(fervor::get<love::data::CompressedData>(*this)->getFormat());
}

size_t CompressedData::getDecompressedSize() const
{
	return fervor::get<love::data::CompressedData>(*this)->getDecompressedSize();
}

ByteData newByteData(size_t size)
{
	return adopt<ByteData>(new love::data::ByteData(size));
}

ByteData newByteData(const std::string &contents)
{
	return newByteData(contents.data(), contents.size());
}

ByteData newByteData(const void *bytes, size_t size)
{
	return adopt<ByteData>(new love::data::ByteData(bytes, size));
}

ByteData newByteData(const Data &data, size_t offset)
{
	checkRange(data, offset, 0);
	return newByteData(data, offset, data.getSize() - offset);
}

ByteData newByteData(const Data &data, size_t offset, size_t size)
{
	checkRange(data, offset, size);
	return newByteData((const char *) data.getPointer() + offset, size);
}

DataView newDataView(const Data &data, size_t offset)
{
	checkRange(data, offset, 0);
	return newDataView(data, offset, data.getSize() - offset);
}

DataView newDataView(const Data &data, size_t offset, size_t size)
{
	return adopt<DataView>(new love::data::DataView(get<love::Data>(data), offset, size));
}

static CompressedData compress(CompressedFormat format, const void *bytes, size_t size, int level)
{
	auto f = convert<love::data::Compressor::Format>(format);
	return adopt<CompressedData>(love::data::compress(f, (const char *) bytes, size, level));
}

CompressedData compress(CompressedFormat format, const Data &data, int level)
{
	return compress(format, data.getPointer(), data.getSize(), level);
}

CompressedData compress(CompressedFormat format, const std::string &data, int level)
{
	return compress(format, data.data(), data.size(), level);
}

static ByteData decompress(CompressedFormat format, const void *bytes, size_t size)
{
	size_t rawSize = 0;
	char *raw = love::data::decompress(convert<love::data::Compressor::Format>(format), (const char *) bytes, size, rawSize);
	return adopt<ByteData>(new love::data::ByteData(raw, rawSize, true));
}

ByteData decompress(const CompressedData &data)
{
	size_t rawSize = data.getDecompressedSize();
	char *raw = love::data::decompress(get<love::data::CompressedData>(data), rawSize);
	return adopt<ByteData>(new love::data::ByteData(raw, rawSize, true));
}

ByteData decompress(CompressedFormat format, const Data &data)
{
	return decompress(format, data.getPointer(), data.getSize());
}

ByteData decompress(CompressedFormat format, const std::string &data)
{
	return decompress(format, data.data(), data.size());
}

static std::string encode(EncodeFormat format, const void *bytes, size_t size, size_t lineLength)
{
	size_t length = 0;
	std::unique_ptr<char[]> encoded(love::data::encode(convert<love::data::EncodeFormat>(format), (const char *) bytes, size, length, lineLength));
	return encoded ? std::string(encoded.get(), length) : std::string();
}

std::string encode(EncodeFormat format, const Data &data, size_t lineLength)
{
	return encode(format, data.getPointer(), data.getSize(), lineLength);
}

std::string encode(EncodeFormat format, const std::string &data, size_t lineLength)
{
	return encode(format, data.data(), data.size(), lineLength);
}

std::string decode(EncodeFormat format, const std::string &data)
{
	size_t length = 0;
	std::unique_ptr<char[]> decoded(love::data::decode(convert<love::data::EncodeFormat>(format), data.data(), data.size(), length));
	return decoded ? std::string(decoded.get(), length) : std::string();
}

static std::string hash(HashFunction function, const void *bytes, size_t size)
{
	return love::data::hash(convert<love::data::HashFunction::Function>(function), (const char *) bytes, size);
}

std::string hash(HashFunction function, const Data &data)
{
	return hash(function, data.getPointer(), data.getSize());
}

std::string hash(HashFunction function, const std::string &data)
{
	return hash(function, data.data(), data.size());
}

}
}
