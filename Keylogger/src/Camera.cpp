#include "Camera.h"
#include <opencv2/opencv.hpp>
#include <sstream>
#include <vector>

namespace Camera {
    std::string ListDevices() {
        std::stringstream ss;
        ss << "--- Camaras Detectadas ---\n";
        for (int i = 0; i < 3; i++) {
            cv::VideoCapture tempCap(i);
            if (tempCap.isOpened()) {
                ss << "ID: " << i << " [Disponible]\n";
                tempCap.release();
            }
        }
        return ss.str();
    }

    void StartStream(int index, SOCKET clientSocket) {
        cv::VideoCapture cap(index);
        if (!cap.isOpened()) {
            closesocket(clientSocket); // Importante cerrar si falla la apertura
            return;
        }

        cap.set(cv::CAP_PROP_FRAME_WIDTH, 640);
        cap.set(cv::CAP_PROP_FRAME_HEIGHT, 480);

        cv::Mat frame;
        std::vector<uchar> buf;
        std::vector<int> params = { cv::IMWRITE_JPEG_QUALITY, 40 };

        while (true) {
            cap >> frame;
            if (frame.empty()) break;

            if (!cv::imencode(".jpg", frame, buf, params)) continue;

            // Enviar tamaño en Big Endian (Network Order) para que Go lo lea bien
            uint32_t frameSize = htonl(static_cast<uint32_t>(buf.size()));

            if (send(clientSocket, reinterpret_cast<const char*>(&frameSize), 4, 0) <= 0) break;
            if (send(clientSocket, reinterpret_cast<const char*>(buf.data()), static_cast<int>(buf.size()), 0) <= 0) break;

            Sleep(33); // Aproximadamente 30 FPS
        }

        cap.release();
        closesocket(clientSocket);
    }
}