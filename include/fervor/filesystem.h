#pragma once

#include "data.h"

#include <optional>

namespace fervor
{
namespace filesystem
{

enum class FileType
{
	File, Directory, Symlink, Other,
};
FERVOR_ENUM(FileType);

enum class CommonPath
{
	AppSaveDir, AppDocuments, UserHome, UserAppdata, UserDesktop, UserDocuments,
};
FERVOR_ENUM(CommonPath);

enum class MountPermissions
{
	Read, ReadWrite,
};
FERVOR_ENUM(MountPermissions);

enum class FileMode
{
	Closed, Read, Write, Append,
};
FERVOR_ENUM(FileMode);

enum class BufferMode
{
	None, Line, Full,
};
FERVOR_ENUM(BufferMode);

struct FileInfo
{
	FileType type = FileType::Other;
	bool readonly = false;
	// These are -1 if they cannot be determined.
	int64_t size = -1;
	int64_t modtime = -1;
};

// The contents of a file along with its name.
class FERVOR_API FileData : public data::Data
{
public:
	FileData clone() const;
	std::string getFilename() const;
	std::string getExtension() const;
};

class FERVOR_API File : public Object
{
public:
	void open(FileMode mode);
	bool close();
	bool isOpen() const;
	FileMode getMode() const;

	int64_t getSize();
	std::string getFilename() const;
	std::string getExtension() const;

	// Reads the rest of the file, or up to a number of bytes.
	std::string read();
	std::string read(int64_t size);
	FileData readData();
	FileData readData(int64_t size);
	// Reads a line without its line ending. Returns nothing at the end of the file.
	std::optional<std::string> readLine();

	void write(const std::string &contents);
	void write(const data::Data &contents);
	void write(const void *bytes, size_t size);
	void flush();

	bool isEOF();
	int64_t tell();
	void seek(int64_t position);

	void setBuffer(BufferMode mode, int64_t size = 0);
	BufferMode getBufferMode() const;
	int64_t getBufferSize() const;
};

// A parameter type for functions that accept either a filename or data that is
// already in memory. Files are read immediately.
class FERVOR_API DataSource
{
public:
	DataSource(const char *filename);
	DataSource(const std::string &filename);
	DataSource(File file);
	DataSource(const data::Data &data) : data(data) {}

	const data::Data &getData() const { return data; }

private:
	data::Data data;
};

// The identity is the name of the game's save directory.
FERVOR_API void setIdentity(const std::string &identity, bool append = false);
FERVOR_API std::string getIdentity();

// Returns the directory or archive that contains the game's assets.
FERVOR_API std::string getSource();
FERVOR_API std::string getSourceBaseDirectory();

FERVOR_API bool mount(const std::string &archive, const std::string &mountPoint, bool append = false);
FERVOR_API bool mount(const data::Data &archive, const std::string &name, const std::string &mountPoint, bool append = false);
FERVOR_API bool mountFullPath(const std::string &path, const std::string &mountPoint, MountPermissions permissions = MountPermissions::Read, bool append = false);
FERVOR_API bool mountCommonPath(CommonPath path, const std::string &mountPoint, MountPermissions permissions = MountPermissions::Read, bool append = false);
FERVOR_API bool unmount(const std::string &archive);
FERVOR_API bool unmount(const data::Data &archive);
FERVOR_API bool unmountFullPath(const std::string &path);
FERVOR_API bool unmountCommonPath(CommonPath path);

FERVOR_API File openFile(const std::string &filename, FileMode mode);
// Opens a file outside of the virtual filesystem.
FERVOR_API File openNativeFile(const std::string &path, FileMode mode);
FERVOR_API FileData newFileData(const std::string &contents, const std::string &filename);
FERVOR_API FileData newFileData(const data::Data &contents, const std::string &filename);

FERVOR_API std::string read(const std::string &filename);
FERVOR_API std::string read(const std::string &filename, int64_t size);
FERVOR_API FileData readData(const std::string &filename);
FERVOR_API void write(const std::string &filename, const std::string &contents);
FERVOR_API void write(const std::string &filename, const data::Data &contents);
FERVOR_API void append(const std::string &filename, const std::string &contents);
FERVOR_API void append(const std::string &filename, const data::Data &contents);
FERVOR_API std::vector<std::string> readLines(const std::string &filename);

FERVOR_API bool exists(const std::string &path);
FERVOR_API std::optional<FileInfo> getInfo(const std::string &path);
FERVOR_API std::vector<std::string> getDirectoryItems(const std::string &directory);
FERVOR_API bool createDirectory(const std::string &directory);
FERVOR_API bool remove(const std::string &path);

FERVOR_API std::string getFullCommonPath(CommonPath path);
FERVOR_API std::string getWorkingDirectory();
FERVOR_API std::string getUserDirectory();
FERVOR_API std::string getAppdataDirectory();
FERVOR_API std::string getSaveDirectory();
FERVOR_API std::string getRealDirectory(const std::string &path);
FERVOR_API std::string canonicalizeRealPath(const std::string &path);
FERVOR_API std::string getExecutablePath();

FERVOR_API void setSymlinksEnabled(bool enable);
FERVOR_API bool areSymlinksEnabled();

}
}
