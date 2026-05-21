#ifndef CRYPTO_H
#define CRYPTO_H

#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
#include <vector>
#include <string>

namespace Crypto {
    // --- GESTIÓN DE LLAVES Y HANDSHAKE ---
    bool PerformHandshake(SOCKET sock);
    
    // --- CIFRADO / DESCIFRADO (AES-256-GCM) ---
    bool SendEncrypted(SOCKET sock, const std::string& data);
    std::string RecvEncrypted(SOCKET sock);
}

#endif
