#include "internal.h"

#include "filesystem/File.h"
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"

namespace fervor
{
namespace filesystem
{

using LoveFile = love::filesystem::File;
using LoveFilesystem = love::filesystem::Filesystem;

static LoveFilesystem *instance()
{
	return getModule<LoveFilesystem>(love::Module::M_FILESYSTEM, "filesystem");
}

static LoveFile *file(const File &file)
{
	return get<LoveFile>(file);
}

FileData FileData::clone() const
{
	return adopt<FileData>(fervor::get<love::Data>(*this)->clone());
}

std::string FileData::getFilename() const
{
	return fervor::get<love::filesystem::FileData>(*this)->getFilename();
}

std::string FileData::getExtension() const
{
	return fervor::get<love::filesystem::FileData>(*this)->getExtension();
}

void File::open(FileMode mode)
{
	if (!file(*this)->open(convert<LoveFile::Mode>(mode)))
		throw love::Exception("Could not open file %s.", getFilename().c_str());
}

bool File::close()
{
	return file(*this)->close();
}

bool File::isOpen() const
{
	return file(*this)->isOpen();
}

FileMode File::getMode() const
{
	return convert<FileMode>(file(*this)->getMode());
}

int64_t File::getSize()
{
	int64_t size = file(*this)->getSize();
	if (size < 0)
		throw love::Exception("Could not determine file size.");
	return size;
}

std::string File::getFilename() const
{
	return file(*this)->getFilename();
}

std::string File::getExtension() const
{
	return file(*this)->getExtension();
}

std::string File::read()
{
	return readData().getString();
}

std::string File::read(int64_t size)
{
	return readData(size).getString();
}

FileData File::readData()
{
	return adopt<FileData>(file(*this)->read());
}

FileData File::readData(int64_t size)
{
	return adopt<FileData>(file(*this)->read(size));
}

std::optional<std::string> File::readLine()
{
	LoveFile *f = file(*this);
	if (f->getMode() != LoveFile::MODE_READ)
		throw love::Exception("File is not opened for reading.");

	int64_t start = f->tell();
	std::string line;
	char buffer[1024];
	while (true)
	{
		int64_t count = f->read(buffer, sizeof(buffer));
		if (count < 0)
			throw love::Exception("Could not read from file.");
		if (count == 0)
			break;

		size_t searched = line.size();
		line.append(buffer, (size_t) count);
		size_t end = line.find('\n', searched);
		if (end != std::string::npos)
		{
			f->seek(start + (int64_t) end + 1);
			line.resize(end);
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			return line;
		}
	}

	if (line.empty())
		return {};
	if (line.back() == '\r')
		line.pop_back();
	return line;
}

void File::write(const std::string &contents)
{
	write(contents.data(), contents.size());
}

void File::write(const data::Data &contents)
{
	write(contents.getPointer(), contents.getSize());
}

void File::write(const void *bytes, size_t size)
{
	if (!file(*this)->write(bytes, (int64_t) size))
		throw love::Exception("Could not write to file %s.", getFilename().c_str());
}

void File::flush()
{
	if (!file(*this)->flush())
		throw love::Exception("Could not flush file %s.", getFilename().c_str());
}

bool File::isEOF()
{
	return file(*this)->isEOF();
}

int64_t File::tell()
{
	return file(*this)->tell();
}

void File::seek(int64_t position)
{
	if (position < 0 || !file(*this)->seek(position))
		throw love::Exception("Could not seek in file %s.", getFilename().c_str());
}

void File::setBuffer(BufferMode mode, int64_t size)
{
	if (!file(*this)->setBuffer(convert<LoveFile::BufferMode>(mode), size))
		throw love::Exception("Could not set the buffer of file %s.", getFilename().c_str());
}

BufferMode File::getBufferMode() const
{
	love::int64 size = 0;
	return convert<BufferMode>(file(*this)->getBuffer(size));
}

int64_t File::getBufferSize() const
{
	love::int64 size = 0;
	file(*this)->getBuffer(size);
	return size;
}

DataSource::DataSource(const char *filename)
	: data(filesystem::readData(filename))
{
}

DataSource::DataSource(const std::string &filename)
	: data(filesystem::readData(filename))
{
}

DataSource::DataSource(File file)
	: data(file.readData())
{
}

void setIdentity(const std::string &identity, bool append)
{
	if (!instance()->setIdentity(identity.c_str(), append))
		throw love::Exception("Could not set the save directory.");
}

std::string getIdentity()
{
	return instance()->getIdentity();
}

std::string getSource()
{
	return instance()->getSource();
}

std::string getSourceBaseDirectory()
{
	return instance()->getSourceBaseDirectory();
}

bool mount(const std::string &archive, const std::string &mountPoint, bool append)
{
	return instance()->mount(archive.c_str(), mountPoint.c_str(), append);
}

bool mount(const data::Data &archive, const std::string &name, const std::string &mountPoint, bool append)
{
	return instance()->mount(get<love::Data>(archive), name.c_str(), mountPoint.c_str(), append);
}

bool mountFullPath(const std::string &path, const std::string &mountPoint, MountPermissions permissions, bool append)
{
	return instance()->mountFullPath(path.c_str(), mountPoint.c_str(), convert<LoveFilesystem::MountPermissions>(permissions), append);
}

bool mountCommonPath(CommonPath path, const std::string &mountPoint, MountPermissions permissions, bool append)
{
	return instance()->mountCommonPath(convert<LoveFilesystem::CommonPath>(path), mountPoint.c_str(), convert<LoveFilesystem::MountPermissions>(permissions), append);
}

bool unmount(const std::string &archive)
{
	return instance()->unmount(archive.c_str());
}

bool unmount(const data::Data &archive)
{
	return instance()->unmount(get<love::Data>(archive));
}

bool unmountFullPath(const std::string &path)
{
	return instance()->unmountFullPath(path.c_str());
}

bool unmountCommonPath(CommonPath path)
{
	return instance()->unmount(convert<LoveFilesystem::CommonPath>(path));
}

File openFile(const std::string &filename, FileMode mode)
{
	return adopt<File>(instance()->openFile(filename.c_str(), convert<LoveFile::Mode>(mode)));
}

File openNativeFile(const std::string &path, FileMode mode)
{
	return adopt<File>(instance()->openNativeFile(path.c_str(), convert<LoveFile::Mode>(mode)));
}

FileData newFileData(const std::string &contents, const std::string &filename)
{
	return adopt<FileData>(instance()->newFileData(contents.data(), contents.size(), filename.c_str()));
}

FileData newFileData(const data::Data &contents, const std::string &filename)
{
	return adopt<FileData>(instance()->newFileData(contents.getPointer(), contents.getSize(), filename.c_str()));
}

std::string read(const std::string &filename)
{
	return readData(filename).getString();
}

std::string read(const std::string &filename, int64_t size)
{
	return adopt<FileData>(instance()->read(filename.c_str(), size)).getString();
}

FileData readData(const std::string &filename)
{
	return adopt<FileData>(instance()->read(filename.c_str()));
}

void write(const std::string &filename, const std::string &contents)
{
	instance()->write(filename.c_str(), contents.data(), (int64_t) contents.size());
}

void write(const std::string &filename, const data::Data &contents)
{
	instance()->write(filename.c_str(), contents.getPointer(), (int64_t) contents.getSize());
}

void append(const std::string &filename, const std::string &contents)
{
	instance()->append(filename.c_str(), contents.data(), (int64_t) contents.size());
}

void append(const std::string &filename, const data::Data &contents)
{
	instance()->append(filename.c_str(), contents.getPointer(), (int64_t) contents.getSize());
}

std::vector<std::string> readLines(const std::string &filename)
{
	File file = openFile(filename, FileMode::Read);
	std::vector<std::string> lines;
	while (std::optional<std::string> line = file.readLine())
		lines.push_back(std::move(*line));
	return lines;
}

bool exists(const std::string &path)
{
	return instance()->exists(path.c_str());
}

std::optional<FileInfo> getInfo(const std::string &path)
{
	LoveFilesystem::Info info = {};
	if (!instance()->getInfo(path.c_str(), info))
		return {};
	return FileInfo{convert<FileType>(info.type), info.readonly, info.size, info.modtime};
}

std::vector<std::string> getDirectoryItems(const std::string &directory)
{
	std::vector<std::string> items;
	instance()->getDirectoryItems(directory.c_str(), items);
	return items;
}

bool createDirectory(const std::string &directory)
{
	return instance()->createDirectory(directory.c_str());
}

bool remove(const std::string &path)
{
	return instance()->remove(path.c_str());
}

std::string getFullCommonPath(CommonPath path)
{
	return instance()->getFullCommonPath(convert<LoveFilesystem::CommonPath>(path));
}

std::string getWorkingDirectory() { return instance()->getWorkingDirectory(); }
std::string getUserDirectory() { return instance()->getUserDirectory(); }
std::string getAppdataDirectory() { return instance()->getAppdataDirectory(); }
std::string getSaveDirectory() { return instance()->getSaveDirectory(); }
std::string getRealDirectory(const std::string &path) { return instance()->getRealDirectory(path.c_str()); }
std::string canonicalizeRealPath(const std::string &path) { return instance()->canonicalizeRealPath(path); }
std::string getExecutablePath() { return instance()->getExecutablePath(); }
void setSymlinksEnabled(bool enable) { instance()->setSymlinksEnabled(enable); }
bool areSymlinksEnabled() { return instance()->areSymlinksEnabled(); }

}

love::filesystem::File *getReadable(const filesystem::File &file)
{
	auto f = get<love::filesystem::File>(file);
	if (!f->isOpen())
		filesystem::File(file).open(filesystem::FileMode::Read);
	return f;
}
}
