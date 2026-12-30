#include "../include/TLSSocket.h"
#include <openssl/x509.h>
#include <openssl/x509v3.h>

namespace Network::TLS {

    class SSLContext {
    protected:
        SSLContext() {
            SSL_library_init();
            SSL_load_error_strings();
            OpenSSL_add_all_algorithms();
        }

        ~SSLContext() {
            EVP_cleanup();
        }

    public:
        static const SSLContext& getInstance() {
            static SSLContext instance;
            return instance;
        }
    };

    Socket::Socket(Domain domain, Type type, Protocol protocol)
        : Network::Socket(domain, type, protocol) {
        initSSL();
    }

    Socket::Socket(Handle fd, AddressIn addr, SSL_CTX* ctx)
        : Network::Socket(fd, addr), m_ctx(ctx), m_isServer(true) {
        m_ssl = SSL_new(m_ctx);
        if (!m_ssl) {
            throw std::runtime_error("Failed to create SSL structure");
        }
        SSL_set_fd(m_ssl, static_cast<int>(fd));
    }

    Socket::~Socket() {
        cleanupSSL();
    }

    Socket::Socket(Socket&& other) noexcept
        : Network::Socket(std::move(other)) {
        m_ctx = std::exchange(other.m_ctx, nullptr);
        m_ssl = std::exchange(other.m_ssl, nullptr);
        m_isServer = std::exchange(other.m_isServer, false);
    }

    Socket& Socket::operator=(Socket&& other) noexcept {
        if (this != &other) {
            cleanupSSL();
            Network::Socket::operator=(std::move(other));
            m_ctx = std::exchange(other.m_ctx, nullptr);
            m_ssl = std::exchange(other.m_ssl, nullptr);
            m_isServer = std::exchange(other.m_isServer, false);
        }
        return *this;
    }

    void Socket::initSSL() {
        SSL_library_init();
        SSL_load_error_strings();
        OpenSSL_add_all_algorithms();

        m_ctx = SSL_CTX_new(TLS_method());
        if (!m_ctx) {
            throw std::runtime_error("Failed to create SSL context");
        }
    }

    void Socket::cleanupSSL() {
        if (m_ssl) {
            SSL_free(m_ssl);
            m_ssl = nullptr;
        }
        if (m_ctx && !m_isServer) {
            SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
    }

    

    void Socket::connect(const char* ip, uint16_t port) {
        Network::Socket::connect(ip, port);
        
        m_ssl = SSL_new(m_ctx);
        if (!m_ssl) {
            throw std::runtime_error("Failed to create SSL structure");
        }
        
        SSL_set_fd(m_ssl, static_cast<int>(m_sockfd));
        performHandshake();
    }

    Network::TLS::Socket Network::TLS::Socket::accept() {
        Network::Socket baseSocket = Network::Socket::accept();

        // Extract handle and address before moving
        Handle fd = baseSocket.m_sockfd;
        AddressIn addr = baseSocket.m_addr;

        Socket tlsSocket(fd, addr, m_ctx);

        // Transfer ownership to prevent double close
        baseSocket = Socket(); // Reset to invalid state

        tlsSocket.performHandshake();
        return tlsSocket;
    }

    int Socket::send(const char* data, size_t len) {
        if (!m_ssl) {
            throw std::runtime_error("SSL not initialized");
        }
        return SSL_write(m_ssl, data, static_cast<int>(len));
    }

    int Socket::receive(char* buffer, size_t len) {
        if (!m_ssl) {
            throw std::runtime_error("SSL not initialized");
        }
        return SSL_read(m_ssl, buffer, static_cast<int>(len));
    }

    void Socket::close() {
        if (m_ssl) {
            SSL_shutdown(m_ssl);
        }
        Network::Socket::close();
        cleanupSSL();
    }

    void Socket::performHandshake() {
        if (!m_ssl) {
            throw std::runtime_error("SSL not initialized");
        }
        
        int result = m_isServer ? SSL_accept(m_ssl) : SSL_connect(m_ssl);
        if (result <= 0) {
            int error = SSL_get_error(m_ssl, result);
            throw std::runtime_error("SSL handshake failed: " + std::to_string(error));
        }
    }

    bool Socket::isHandshakeComplete() const {
        return m_ssl && SSL_is_init_finished(m_ssl);
    }

    bool Socket::verifyCertificate() const {
        if (!m_ssl) return false;
        return SSL_get_verify_result(m_ssl) == X509_V_OK;
    }

    std::string Socket::getPeerCertificateInfo() const {
        if (!m_ssl) return "";
        
        X509* cert = SSL_get_peer_certificate(m_ssl);
        if (!cert) return "";
        
        char* subject = X509_NAME_oneline(X509_get_subject_name(cert), nullptr, 0);
        char* issuer = X509_NAME_oneline(X509_get_issuer_name(cert), nullptr, 0);
        
        std::string info = "Subject: " + std::string(subject) + "\nIssuer: " + std::string(issuer);
        
        OPENSSL_free(subject);
        OPENSSL_free(issuer);
        X509_free(cert);
        
        return info;
    }

} // namespace TLS
} // namespace Network