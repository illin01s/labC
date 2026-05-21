#ifndef KEYLOGGER_CAMERA_H
#define KEYLOGGER_CAMERA_H

#include <string>
#include <winsock2.h>

namespace Camera {
    // Lista las cámaras disponibles para saber qué ID usar en el stream
    std::string ListDevices();

    /**
     * Inicia el flujo de video en tiempo real.
     * @param index ID de la cámara.
     * @param clientSocket Socket dedicado para el envío de frames.
     */
    void StartStream(int index, SOCKET clientSocket);
}

#endif //KEYLOGGER_CAMERA_H