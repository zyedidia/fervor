#include "internal.h"

#include "fervor/video.h"

#include "audio/Source.h"
#include "filesystem/File.h"
#include "video/Video.h"

namespace fervor
{
namespace video
{

using LoveStream = love::video::VideoStream;

static LoveStream *stream(const VideoStream &stream)
{
	return get<LoveStream>(stream);
}

std::string VideoStream::getFilename() const { return stream(*this)->getFilename(); }
void VideoStream::play() { stream(*this)->play(); }
void VideoStream::pause() { stream(*this)->pause(); }
void VideoStream::seek(double offset) { stream(*this)->seek(offset); }
void VideoStream::rewind() { stream(*this)->seek(0); }
double VideoStream::tell() const { return stream(*this)->tell(); }
bool VideoStream::isPlaying() const { return stream(*this)->isPlaying(); }

void VideoStream::setSync()
{
	love::StrongRef<LoveStream::DeltaSync> sync(new LoveStream::DeltaSync(), love::Acquire::NORETAIN);
	sync->copyState(stream(*this)->getSync());
	stream(*this)->setSync(sync);
}

void VideoStream::setSync(const audio::Source &source)
{
	love::StrongRef<LoveStream::SourceSync> sync(new LoveStream::SourceSync(get<love::audio::Source>(source)), love::Acquire::NORETAIN);
	stream(*this)->setSync(sync);
}

void VideoStream::setSync(const VideoStream &other)
{
	stream(*this)->setSync(stream(other)->getSync());
}

VideoStream newVideoStream(const std::string &filename)
{
	return newVideoStream(filesystem::openFile(filename, filesystem::FileMode::Read));
}

VideoStream newVideoStream(const filesystem::File &file)
{
	auto module = getModule<love::video::Video>(love::Module::M_VIDEO, "video");
	return adopt<VideoStream>(module->newVideoStream(getReadable(file)));
}

}
}
