#include "Crypto.h"
#include "Utils.h"
#include <iostream>
#include <cstdint>
#include <ntstatus.h>
#include <winsock2.h>

#pragma comment(lib, "bcrypt.lib")

namespace Crypto {

    BCRYPT_KEY_HANDLE hSharedKey = NULL;
    BCRYPT_ALG_HANDLE hAesAlg = NULL;

    bool RecvAll(SOCKET sock, char* buffer, int size) {
        int total = 0;
        while (total < size) {
            int n = recv(sock, buffer + total, size - total, 0);
            if (n <= 0) return false;
            total += n;
        }
        return true;
    }

    bool PerformHandshake(SOCKET sock) {
        if (hSharedKey) { BCryptDestroyKey(hSharedKey); hSharedKey = NULL; }
        if (hAesAlg) { BCryptCloseAlgorithmProvider(hAesAlg, 0); hAesAlg = NULL; }

        BCRYPT_ALG_HANDLE hEcdhAlg = NULL;
        BCRYPT_KEY_HANDLE hLocalPrivKey = NULL;
        BCRYPT_KEY_HANDLE hRemotePubKey = NULL;
        BCRYPT_SECRET_HANDLE hSecret = NULL;
        DWORD pubKeySize = 0;
        uint32_t netSize = 0;
        uint32_t remoteNetSize = 0;
        DWORD remotePubKeySize = 0;
        BCryptBufferDesc bufferDesc;
        BCryptBuffer buffers[1];
        DWORD sharedSecretSize = 0;

        // 1. Open ECDH algorithm
        if (BCryptOpenAlgorithmProvider(&hEcdhAlg, BCRYPT_ECDH_P256_ALGORITHM, NULL, 0) != STATUS_SUCCESS) {
            Utils::WriteDebug("Crypto Error: Fallo BCryptOpenAlgorithmProvider");
            return false;
        }

        // 2. Generate local key pair
        if (BCryptGenerateKeyPair(hEcdhAlg, &hLocalPrivKey, 256, 0) != STATUS_SUCCESS) {
            Utils::WriteDebug("Crypto Error: Fallo BCryptGenerateKeyPair");
            BCryptCloseAlgorithmProvider(hEcdhAlg, 0);
            return false;
        }
        if (BCryptFinalizeKeyPair(hLocalPrivKey, 0) != STATUS_SUCCESS) {
            Utils::WriteDebug("Crypto Error: Fallo BCryptFinalizeKeyPair");
            goto cleanup;
        }

        // 3. Export local public key
        BCryptExportKey(hLocalPrivKey, NULL, BCRYPT_ECCPUBLIC_BLOB, NULL, 0, &pubKeySize, 0);
        {
            std::vector<BYTE> localPubKey(pubKeySize);
            if (BCryptExportKey(hLocalPrivKey, NULL, BCRYPT_ECCPUBLIC_BLOB, localPubKey.data(), pubKeySize, &pubKeySize, 0) != STATUS_SUCCESS) {
                Utils::WriteDebug("Crypto Error: Fallo exportar llave local");
                goto cleanup;
            }

            // 4. Exchange public keys
            netSize = htonl(pubKeySize);
            if (send(sock, (const char*)&netSize, 4, 0) <= 0) goto cleanup;
            if (send(sock, (const char*)localPubKey.data(), pubKeySize, 0) <= 0) goto cleanup;
            Utils::WriteDebug("Crypto: Llave local enviada (" + std::to_string(pubKeySize) + " bytes)");
        }

        // Receive remote public key size then key
        if (!RecvAll(sock, (char*)&remoteNetSize, 4)) {
            Utils::WriteDebug("Crypto Error: No se recibio tamaño de llave remota");
            goto cleanup;
        }
        remotePubKeySize = ntohl(remoteNetSize);
        {
            std::vector<BYTE> remotePubKey(remotePubKeySize);
            if (!RecvAll(sock, (char*)remotePubKey.data(), remotePubKeySize)) {
                Utils::WriteDebug("Crypto Error: No se recibio llave remota completa");
                goto cleanup;
            }
            Utils::WriteDebug("Crypto: Llave remota recibida (" + std::to_string(remotePubKeySize) + " bytes)");

            // 5. Import remote public key
            if (BCryptImportKeyPair(hEcdhAlg, NULL, BCRYPT_ECCPUBLIC_BLOB, &hRemotePubKey, remotePubKey.data(), remotePubKeySize, 0) != STATUS_SUCCESS) {
                Utils::WriteDebug("Crypto Error: Fallo importar llave remota (ECK1 Magic mismatch?)");
                goto cleanup;
            }
        }

        // 6. Create secret agreement
        if (BCryptSecretAgreement(hLocalPrivKey, hRemotePubKey, &hSecret, 0) != STATUS_SUCCESS) {
            Utils::WriteDebug("Crypto Error: Fallo BCryptSecretAgreement");
            goto cleanup;
        }

        // 7. Derive AES key (SHA256 of the secret)
        buffers[0].BufferType = KDF_HASH_ALGORITHM;
        buffers[0].cbBuffer = (DWORD)((wcslen(BCRYPT_SHA256_ALGORITHM) + 1) * sizeof(WCHAR));
        buffers[0].pvBuffer = (PVOID)BCRYPT_SHA256_ALGORITHM;
        bufferDesc.cBuffers = 1;
        bufferDesc.pBuffers = buffers;
        bufferDesc.ulVersion = BCRYPTBUFFER_VERSION;

        BCryptDeriveKey(hSecret, BCRYPT_KDF_HASH, &bufferDesc, NULL, 0, &sharedSecretSize, 0);
        {
            std::vector<BYTE> sharedSecret(sharedSecretSize);
            if (BCryptDeriveKey(hSecret, BCRYPT_KDF_HASH, &bufferDesc, sharedSecret.data(), sharedSecretSize, &sharedSecretSize, 0) != STATUS_SUCCESS) {
                Utils::WriteDebug("Crypto Error: Fallo derivar llave AES");
                goto cleanup;
            }

            // 8. Prepare AES-GCM
            if (BCryptOpenAlgorithmProvider(&hAesAlg, BCRYPT_AES_ALGORITHM, NULL, 0) != STATUS_SUCCESS) goto cleanup;
            if (BCryptSetProperty(hAesAlg, BCRYPT_CHAINING_MODE, (PBYTE)BCRYPT_CHAIN_MODE_GCM, (DWORD)((wcslen(BCRYPT_CHAIN_MODE_GCM) + 1) * sizeof(WCHAR)), 0) != STATUS_SUCCESS) {
                Utils::WriteDebug("Crypto Error: Fallo configurar AES-GCM");
                goto cleanup;
            }
            
            if (BCryptGenerateSymmetricKey(hAesAlg, &hSharedKey, NULL, 0, sharedSecret.data(), (DWORD)sharedSecret.size(), 0) != STATUS_SUCCESS) {
                Utils::WriteDebug("Crypto Error: Fallo generar llave simetrica");
                goto cleanup;
            }
        }

        BCryptDestroySecret(hSecret);
        BCryptDestroyKey(hRemotePubKey);
        BCryptDestroyKey(hLocalPrivKey);
        BCryptCloseAlgorithmProvider(hEcdhAlg, 0);
        Utils::WriteDebug("Crypto: Handshake COMPLETO y exitoso.");
        return true;

    cleanup:
        if (hSecret) BCryptDestroySecret(hSecret);
        if (hRemotePubKey) BCryptDestroyKey(hRemotePubKey);
        if (hLocalPrivKey) BCryptDestroyKey(hLocalPrivKey);
        if (hEcdhAlg) BCryptCloseAlgorithmProvider(hEcdhAlg, 0);
        return false;
    }

    bool SendEncrypted(SOCKET sock, const std::string& data) {
        if (!hSharedKey) return false;

        BYTE nonce[12];
        BCryptGenRandom(NULL, nonce, 12, BCRYPT_USE_SYSTEM_PREFERRED_RNG);

        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
        BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
        BYTE tag[16];
        authInfo.pbNonce = nonce;
        authInfo.cbNonce = 12;
        authInfo.pbTag = tag;
        authInfo.cbTag = 16;

        DWORD ciphertextLen = 0;
        BCryptEncrypt(hSharedKey, (PBYTE)data.c_str(), (DWORD)data.length(), &authInfo, NULL, 0, NULL, 0, &ciphertextLen, 0);
        std::vector<BYTE> ciphertext(ciphertextLen);
        if (BCryptEncrypt(hSharedKey, (PBYTE)data.c_str(), (DWORD)data.length(), &authInfo, NULL, 0, ciphertext.data(), ciphertextLen, &ciphertextLen, 0) != STATUS_SUCCESS) return false;

        uint32_t totalLen = 12 + 16 + ciphertextLen;
        uint32_t netTotalLen = htonl(totalLen);
        if (send(sock, (const char*)&netTotalLen, 4, 0) <= 0) return false;
        if (send(sock, (const char*)nonce, 12, 0) <= 0) return false;
        if (send(sock, (const char*)tag, 16, 0) <= 0) return false;
        if (send(sock, (const char*)ciphertext.data(), (int)ciphertext.size(), 0) <= 0) return false;

        return true;
    }

    std::string RecvEncrypted(SOCKET sock) {
        if (!hSharedKey) return "";

        uint32_t netTotalLen;
        if (!RecvAll(sock, (char*)&netTotalLen, 4)) return "";
        uint32_t totalLen = ntohl(netTotalLen);
        if (totalLen < 28) return "";

        BYTE nonce[12];
        BYTE tag[16];
        if (!RecvAll(sock, (char*)nonce, 12)) return "";
        if (!RecvAll(sock, (char*)tag, 16)) return "";

        DWORD ciphertextLen = totalLen - 28;
        std::vector<BYTE> ciphertext(ciphertextLen);
        if (!RecvAll(sock, (char*)ciphertext.data(), ciphertextLen)) return "";

        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
        BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
        authInfo.pbNonce = nonce;
        authInfo.cbNonce = 12;
        authInfo.pbTag = tag;
        authInfo.cbTag = 16;

        DWORD plaintextLen = 0;
        BCryptDecrypt(hSharedKey, ciphertext.data(), ciphertextLen, &authInfo, NULL, 0, NULL, 0, &plaintextLen, 0);
        std::vector<BYTE> plaintext(plaintextLen);
        if (BCryptDecrypt(hSharedKey, ciphertext.data(), ciphertextLen, &authInfo, NULL, 0, plaintext.data(), plaintextLen, &plaintextLen, 0) != STATUS_SUCCESS) return "";

        return std::string((char*)plaintext.data(), plaintextLen);
    }
}
