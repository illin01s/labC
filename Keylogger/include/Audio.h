#ifndef AUDIO_H
#define AUDIO_H

#include <string>

namespace Audio {
    bool Record(int durationSeconds, const std::string& outputPath);
}

#endif
