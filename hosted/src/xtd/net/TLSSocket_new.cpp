#include "../include/TLSSocket.h"
#include <openssl/x509.h>
#include <openssl/x509v3.h>

namespace Network {
namespace TLS {

    Socket::Socket() {
        initSSL();
    }

    Socket::~Socket() {
        cleanupSSL();
    }

    Socket::Socket(Socket&& other) noexcept
        : m_socket(std::move(other.m_socket)) {
        m_ctx = std::exchange(other.m_ctx, nullptr);
        m_ssl = std::exchange(other.m_ssl, nullptr);
        m_isServer = std::exchange(other.m_isServer, false);
    }

    Socket& Socket::operator=(Socket&& other) noexcept {
        if (this != &other) {
            cleanupSSL();
            m_socket = std::move(other.m_socket);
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

    void Socket::loadCertificate(const char* certFile, const char* keyFile) {
        if (SSL_CTX_use_certificate_file(m_ctx, certFile, SSL_FILETYPE_PEM) <= 0) {
            throw std::runtime_error("Failed to load certificate file");
        }
        if (SSL_CTX_use_PrivateKey_file(m_ctx, keyFile, SSL_FILETYPE_PEM) <= 0) {
            throw std::runtime_error("Failed to load private key file");
        }
        if (!SSL_CTX_check_private_key(m_ctx)) {
            throw std::runtime_error("Private key does not match certificate");
        }
    }

    void Socket::setVerifyMode(int mode) {
        SSL_CTX_set_verify(m_ctx, mode, nullptr);
    }

    void Socket::loadCAFile(const char* caFile) {
        if (!SSL_CTX_load_verify_locations(m_ctx, caFile, nullptr)) {
            throw std::runtime_error("Failed to load CA file");
        }
    }

    void Socket::connect(const char* ip, uint16_t port) {
        m_socket.connect(ip, port);
        
        m_ssl = SSL_new(m_ctx);
        if (!m_ssl) {
            throw std::runtime_error("Failed to create SSL structure");
        }
        
        SSL_set_fd(m_ssl, static_cast<int>(m_socket.getHandle()));
        performHandshake();
    }

    Socket Socket::accept() {
        Network::Socket baseSocket = m_socket.accept();
        
        Socket tlsSocket;
        tlsSocket.m_socket = std::move(baseSocket);
        tlsSocket.m_ctx = m_ctx;
        tlsSocket.m_isServer = true;
        
        tlsSocket.m_ssl = SSL_new(m_ctx);
        if (!tlsSocket.m_ssl) {
            throw std::runtime_error("Failed to create SSL structure");
        }
        
        SSL_set_fd(tlsSocket.m_ssl, static_cast<int>(tlsSocket.m_socket.getHandle()));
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
        m_socket.close();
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