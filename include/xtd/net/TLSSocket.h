#pragma once
#include "Socket.h"
#include <openssl/ssl.h>
#include <openssl/err.h>

namespace Network::TLS {
    class Socket;

    class TLSConfig {
        friend class Socket;
        SSL_CTX* m_ctx = nullptr;

    protected:
        SSL* createSSL() {
            return SSL_new(m_ctx);
        }

    public:

        TLSConfig(const std::string& certFile, const std::string& keyFile) {
            m_ctx = SSL_CTX_new(TLS_server_method());
        }

        ~TLSConfig() {
            SSL_CTX_free(m_ctx);
        }

        void loadCertificate(std::string_view certFile, std::string_view keyFile) {
            if (SSL_CTX_use_certificate_file(m_ctx, certFile.data(), SSL_FILETYPE_PEM) <= 0) {
                throw std::runtime_error("Failed to load certificate file");
            }
            if (SSL_CTX_use_PrivateKey_file(m_ctx, keyFile.data(), SSL_FILETYPE_PEM) <= 0) {
                throw std::runtime_error("Failed to load private key file");
            }
            if (!SSL_CTX_check_private_key(m_ctx)) {
                throw std::runtime_error("Private key does not match certificate");
            }
        }

        void setVerifyMode(int mode) {
            SSL_CTX_set_verify(m_ctx, mode, nullptr);
        }

        void loadCAFile(const char* caFile) {
            if (!SSL_CTX_load_verify_locations(m_ctx, caFile, nullptr)) {
                throw std::runtime_error("Failed to load CA file");
            }
        }
    };

    class Socket : public Network::Socket {
        friend class Network::Socket;
    private:
        TLSConfig* m_config = nullptr;
        SSL* m_ssl = nullptr;
        bool m_isServer = false;

        void initSSL();
        void cleanupSSL();

    protected:
        // Constructor for accepted TLS sockets
        Socket(TLSConfig& config, Handle fd, AddressIn addr, SSL_CTX* ctx);

    public:
        Socket(TLSConfig& config, Domain domain = Domain::IPv4, Type type = Type::Stream, Protocol protocol = Protocol::Default);
        ~Socket();

        Socket(const Socket&) = delete;
        Socket& operator=(const Socket&) = delete;

        Socket(Socket&& other) noexcept;
        Socket& operator=(Socket&& other) noexcept;

        Socket(Network::Socket&& other) noexcept 
        : Network::Socket(std::move(other)),
          m_ssl(nullptr),
          m_isServer(false)
        {
            initSSL();
        }

        // TLS-specific methods
        void loadCertificate(const char* certFile, const char* keyFile);
        void setVerifyMode(int mode = SSL_VERIFY_PEER);
        void loadCAFile(const char* caFile);

        // Override base socket methods for TLS
        void connect(const char* ip, uint16_t port);
        Socket accept();
        int send(const char* data, size_t len);
        int receive(char* buffer, size_t len);
        void close();

        // TLS handshake
        void performHandshake();
        bool isHandshakeComplete() const;

        // Certificate verification
        bool verifyCertificate() const;
        std::string getPeerCertificateInfo() const;
    };

} // namespace Network::TLS