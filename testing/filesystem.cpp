#include "test.h"

using filesystem::FileMode;

TEST(filesystem, File)
{
	filesystem::File file = filesystem::openFile("data.txt", FileMode::Write);
	CHECK_EQ(file.getMode(), FileMode::Write);
	file.write("helloworld");
	CHECK_THROWS(file.read());
	file.close();
	CHECK(!file.isOpen());

	file.open(FileMode::Read);
	CHECK_EQ(file.getFilename(), "data.txt");
	CHECK_EQ(file.getExtension(), "txt");
	CHECK_EQ(file.getSize(), 10);
	CHECK_EQ(file.read(5), "hello");
	CHECK_EQ(file.tell(), 5);
	CHECK(!file.isEOF());
	CHECK_EQ(file.read(), "world");
	CHECK(file.isEOF());
	file.seek(1);
	CHECK_EQ(file.readData(4).getString(), "ello");
	CHECK_THROWS(file.write("hello"));
	file.close();

	file.open(FileMode::Write);
	file.setBuffer(filesystem::BufferMode::Full, 10000);
	CHECK_EQ(file.getBufferMode(), filesystem::BufferMode::Full);
	CHECK_EQ(file.getBufferSize(), 10000);
	file.write("replaced");
	file.flush();
	file.close();
	CHECK_EQ(filesystem::read("data.txt"), "replaced");
	CHECK(filesystem::remove("data.txt"));
	CHECK_THROWS(filesystem::openFile("missing", FileMode::Read));
}

TEST(filesystem, lines)
{
	std::string longLine(3000, 'x');
	filesystem::write("lines.txt", "one\r\ntwo\n\n" + longLine + "\nlast");
	std::vector<std::string> lines = filesystem::readLines("lines.txt");
	CHECK_EQ(lines.size(), 5u);
	CHECK_EQ(lines[0], "one");
	CHECK_EQ(lines[1], "two");
	CHECK_EQ(lines[2], "");
	CHECK_EQ(lines[3], longLine);
	CHECK_EQ(lines[4], "last");
	filesystem::write("lines.txt", "a\n");
	CHECK_EQ(filesystem::readLines("lines.txt").size(), 1u);
	filesystem::remove("lines.txt");
}

TEST(filesystem, readAndWrite)
{
	std::string binary("a\0b", 3);
	filesystem::write("binary", binary);
	filesystem::append("binary", data::newByteData("c"));
	CHECK_EQ(filesystem::read("binary"), binary + "c");
	CHECK_EQ(filesystem::read("binary", 1), "a");
	filesystem::FileData contents = filesystem::readData("binary");
	CHECK_EQ(contents.getFilename(), "binary");
	CHECK_EQ(contents.clone().getSize(), 4u);
	filesystem::remove("binary");
	CHECK(!filesystem::exists("binary"));
	CHECK_EQ(filesystem::newFileData("helloworld", "file.tar.gz").getExtension(), "gz");
	CHECK_EQ(filesystem::read("resources/test.txt"), "helloworld");
	CHECK_THROWS(filesystem::write("missing/directory/file", "x"));
}

TEST(filesystem, info)
{
	CHECK(filesystem::createDirectory("foo/bar"));
	filesystem::write("foo/file1.txt", "file1");
	std::optional<filesystem::FileInfo> file = filesystem::getInfo("foo/file1.txt");
	CHECK(file.has_value());
	CHECK_EQ(file->type, filesystem::FileType::File);
	CHECK_EQ(file->size, 5);
	CHECK(file->modtime > 0);
	CHECK_EQ(filesystem::getInfo("foo/bar")->type, filesystem::FileType::Directory);
	CHECK(!filesystem::getInfo("foo/missing"));
	CHECK_EQ(filesystem::getDirectoryItems("foo").size(), 2u);
	CHECK_EQ(filesystem::getRealDirectory("foo/file1.txt"), filesystem::getSaveDirectory());
	CHECK(filesystem::remove("foo/file1.txt"));
	CHECK(filesystem::remove("foo/bar"));
	CHECK(filesystem::remove("foo"));
}

TEST(filesystem, mount)
{
	filesystem::FileData archive = filesystem::readData("resources/test.zip");
	CHECK(filesystem::mount(archive, "test.zip", "mounted"));
	CHECK(!filesystem::getDirectoryItems("mounted").empty());
	CHECK(filesystem::unmount(archive));
	CHECK(!filesystem::exists("mounted"));

	filesystem::write("test.zip", archive);
	CHECK(filesystem::mount("test.zip", "mounted"));
	CHECK(filesystem::exists("mounted"));
	CHECK(filesystem::unmount("test.zip"));
	filesystem::remove("test.zip");

	filesystem::createDirectory("full");
	filesystem::write("full/a.txt", "a");
	std::string path = filesystem::getSaveDirectory() + "/full";
	CHECK(filesystem::mountFullPath(path, "other", filesystem::MountPermissions::ReadWrite));
	CHECK_EQ(filesystem::read("other/a.txt"), "a");
	filesystem::write("other/b.txt", "b");
	CHECK_EQ(filesystem::read("full/b.txt"), "b");
	CHECK(filesystem::unmountFullPath(path));
	filesystem::remove("full/a.txt");
	filesystem::remove("full/b.txt");
	filesystem::remove("full");

	CHECK(!filesystem::mountFullPath("faker", "mount"));
}

TEST(filesystem, paths)
{
	CHECK_EQ(filesystem::getIdentity(), "fervor-tests");
	CHECK(filesystem::getSaveDirectory().find("fervor-tests") != std::string::npos);
	CHECK(!filesystem::getSource().empty());
	CHECK(!filesystem::getExecutablePath().empty());
	CHECK(!filesystem::getWorkingDirectory().empty());
	CHECK(!filesystem::getUserDirectory().empty());
	CHECK_EQ(filesystem::getFullCommonPath(filesystem::CommonPath::UserHome).empty(), false);
	CHECK(filesystem::areSymlinksEnabled());
}
