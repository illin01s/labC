package main

import (
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdh"
	"crypto/rand"
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"io"
	"net"
)

type SecureConn struct {
	net.Conn
	sharedKey []byte
}

func PerformHandshake(conn net.Conn) (*SecureConn, error) {
	// 1. Generate local ECDH key pair (P256)
	localPriv, err := ecdh.P256().GenerateKey(rand.Reader)
	if err != nil {
		return nil, err
	}
	localPub := localPriv.PublicKey().Bytes()

	// 2. Exchange public keys
	// Receive remote public key size then key
	var remotePubKeySize uint32
	if err := binary.Read(conn, binary.BigEndian, &remotePubKeySize); err != nil {
		return nil, err
	}
	remotePubKeyRaw := make([]byte, remotePubKeySize)
	if _, err := io.ReadFull(conn, remotePubKeyRaw); err != nil {
		return nil, err
	}
	fmt.Printf("[*] Handshake: Recibido tamaño de PubKey remota: %d\n", remotePubKeySize)

	// Send local public key size then key
	// IMPORTANT: Windows BCRYPT_ECCPUBLIC_BLOB has a specific header. 
	// Go's ecdh.PublicKey().Bytes() is raw uncompressed point.
	// We need to convert Go's raw bytes to Windows Blob or vice-versa.
	// Windows P256 Public Blob: 'ECS1' (4 bytes) | Length (4 bytes) | X (32 bytes) | Y (32 bytes)
	
	// Convert Remote Windows Blob to Go Public Key
	if remotePubKeySize < 72 {
		return nil, fmt.Errorf("invalid remote pubkey size")
	}
	// remotePubKeyRaw[8:40] is X, remotePubKeyRaw[40:72] is Y
	// Go expects: 0x04 | X | Y
	goRemotePubKeyRaw := append([]byte{0x04}, remotePubKeyRaw[8:72]...)
	remotePub, err := ecdh.P256().NewPublicKey(goRemotePubKeyRaw)
	if err != nil {
		return nil, err
	}

	// Convert Local Go Public Key to Windows Blob
	// localPub is 0x04 | X | Y (65 bytes)
	winLocalPub := make([]byte, 72)
	copy(winLocalPub[0:4], "ECK1") // ECK1 is for ECDH, ECS1 is for ECDSA
	binary.LittleEndian.PutUint32(winLocalPub[4:8], 32)
	copy(winLocalPub[8:40], localPub[1:33])
	copy(winLocalPub[40:72], localPub[33:65])

	winPubSize := uint32(len(winLocalPub))
	if err := binary.Write(conn, binary.BigEndian, winPubSize); err != nil {
		return nil, err
	}
	if _, err := conn.Write(winLocalPub); err != nil {
		return nil, err
	}

	// 3. Derive shared secret
	secret, err := localPriv.ECDH(remotePub)
	if err != nil {
		return nil, err
	}

	// 4. Hash secret with SHA256 (matching C++ KDF_HASH)
	h := sha256.New()
	h.Write(secret)
	sharedKey := h.Sum(nil)

	return &SecureConn{Conn: conn, sharedKey: sharedKey}, nil
}

func (s *SecureConn) WriteEncrypted(data []byte) error {
	block, err := aes.NewCipher(s.sharedKey)
	if err != nil {
		return err
	}

	aesgcm, err := cipher.NewGCM(block)
	if err != nil {
		return err
	}

	nonce := make([]byte, 12)
	if _, err := io.ReadFull(rand.Reader, nonce); err != nil {
		return err
	}

	// Sealed data is ciphertext + tag (16 bytes)
	sealed := aesgcm.Seal(nil, nonce, data, nil)
	
	// Packet: [TotalLen(4)][Nonce(12)][Tag(16)][Ciphertext(N)]
	// Go's Seal appends tag to ciphertext. C++ expect Nonce then Tag then Ciphertext.
	// sealed = [ciphertext][tag]
	ciphertext := sealed[:len(sealed)-16]
	tag := sealed[len(sealed)-16:]

	totalLen := uint32(12 + 16 + len(ciphertext))
	if err := binary.Write(s.Conn, binary.BigEndian, totalLen); err != nil {
		return err
	}
	if _, err := s.Conn.Write(nonce); err != nil {
		return err
	}
	if _, err := s.Conn.Write(tag); err != nil {
		return err
	}
	if _, err := s.Conn.Write(ciphertext); err != nil {
		return err
	}

	return nil
}

func (s *SecureConn) ReadEncrypted() ([]byte, error) {
	var totalLen uint32
	if err := binary.Read(s.Conn, binary.BigEndian, &totalLen); err != nil {
		return nil, err
	}

	if totalLen < 28 {
		return nil, fmt.Errorf("packet too short")
	}

	nonce := make([]byte, 12)
	if _, err := io.ReadFull(s.Conn, nonce); err != nil {
		return nil, err
	}

	tag := make([]byte, 16)
	if _, err := io.ReadFull(s.Conn, tag); err != nil {
		return nil, err
	}

	ciphertext := make([]byte, totalLen-28)
	if _, err := io.ReadFull(s.Conn, ciphertext); err != nil {
		return nil, err
	}

	block, err := aes.NewCipher(s.sharedKey)
	if err != nil {
		return nil, err
	}

	aesgcm, err := cipher.NewGCM(block)
	if err != nil {
		return nil, err
	}

	// Go expects [ciphertext][tag] for Open
	combined := append(ciphertext, tag...)
	plaintext, err := aesgcm.Open(nil, nonce, combined, nil)
	if err != nil {
		return nil, err
	}

	return plaintext, nil
}
