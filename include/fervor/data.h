#pragma once

#include "core.h"

#include <functional>
#include <type_traits>

namespace fervor
{
namespace data
{

enum class EncodeFormat
{
	Base64, Hex,
};
FERVOR_ENUM(EncodeFormat);

enum class CompressedFormat
{
	LZ4, Zlib, Gzip, Deflate,
};
FERVOR_ENUM(CompressedFormat);

enum class HashFunction
{
	MD5, SHA1, SHA224, SHA256, SHA384, SHA512,
};
FERVOR_ENUM(HashFunction);

// A block of memory. This is the base of every object that holds raw data.
class FERVOR_API Data : public Object
{
public:
	void *getPointer() const;
	size_t getSize() const;

	// Returns a copy of the contents.
	std::string getString() const;
	std::string getString(size_t offset, size_t size) const;

	// Calls a function while the data's mutex is held.
	void performAtomic(const std::function<void()> &function) const;

	template <typename T>
	T get(size_t offset) const
	{
		static_assert(std::is_trivially_copyable_v<T>);
		T value;
		readBytes(offset, &value, sizeof(T));
		return value;
	}

private:
	void readBytes(size_t offset, void *bytes, size_t size) const;
};

class FERVOR_API ByteData : public Data
{
public:
	ByteData clone() const;
	void setString(const std::string &string, size_t offset = 0);

	template <typename T>
	void set(size_t offset, const T &value)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		writeBytes(offset, &value, sizeof(T));
	}

private:
	void writeBytes(size_t offset, const void *bytes, size_t size);
};

// A view of a section of another Data object.
class FERVOR_API DataView : public Data
{
};

class FERVOR_API CompressedData : public Data
{
public:
	CompressedData clone() const;
	CompressedFormat getFormat() const;
	size_t getDecompressedSize() const;
};

FERVOR_API ByteData newByteData(size_t size);
FERVOR_API ByteData newByteData(const std::string &contents);
FERVOR_API ByteData newByteData(const void *bytes, size_t size);
FERVOR_API ByteData newByteData(const Data &data, size_t offset = 0);
FERVOR_API ByteData newByteData(const Data &data, size_t offset, size_t size);
FERVOR_API DataView newDataView(const Data &data, size_t offset = 0);
FERVOR_API DataView newDataView(const Data &data, size_t offset, size_t size);

// A level of -1 chooses the format's default compression level.
FERVOR_API CompressedData compress(CompressedFormat format, const Data &data, int level = -1);
FERVOR_API CompressedData compress(CompressedFormat format, const std::string &data, int level = -1);
FERVOR_API ByteData decompress(const CompressedData &data);
FERVOR_API ByteData decompress(CompressedFormat format, const Data &data);
FERVOR_API ByteData decompress(CompressedFormat format, const std::string &data);

// A line length of 0 disables line breaks.
FERVOR_API std::string encode(EncodeFormat format, const Data &data, size_t lineLength = 0);
FERVOR_API std::string encode(EncodeFormat format, const std::string &data, size_t lineLength = 0);
FERVOR_API std::string decode(EncodeFormat format, const std::string &data);

// Returns the raw digest.
FERVOR_API std::string hash(HashFunction function, const Data &data);
FERVOR_API std::string hash(HashFunction function, const std::string &data);

}
}
