#ifndef SCREEN_H
#define SCREEN_H

#include <string>
#include <winsock2.h>

namespace Screen {
    bool Capture(const std::string& filePath);
    // Nueva función para el flujo continuo
    void StartStream(SOCKET videoSocket);
}

#endif