#pragma once

#include "audio.h"

namespace fervor
{
namespace video
{

// Decodes the frames of a video file.
class FERVOR_API VideoStream : public Object
{
public:
	std::string getFilename() const;
	void play();
	void pause();
	void seek(double offset);
	void rewind();
	double tell() const;
	bool isPlaying() const;

	// Chooses what determines the current time of the video. The first version
	// uses its own clock.
	void setSync();
	void setSync(const audio::Source &source);
	void setSync(const VideoStream &stream);
};

FERVOR_API VideoStream newVideoStream(const std::string &filename);
FERVOR_API VideoStream newVideoStream(const filesystem::File &file);

}
}
