// ============================================================================
// File: src/support/http_transport.hpp
// Purpose: Real POSIX socket + OpenSSL HTTP/1.1 and HTTPS transport
// ============================================================================
#pragma once

#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/ssl.h>

#include <string>
#include <string_view>

namespace zephyr::net::detail {

struct RawResponse {
    unsigned int status = 0U;
    std::string body;
};

struct ParsedUrl {
    bool secure = false;
    std::string host;
    std::string port;
    std::string path;
};

[[nodiscard]] inline ParsedUrl parse_url(std::string_view url) {
    ParsedUrl out;
    if (url.starts_with("https://")) {
        out.secure = true;
        out.port = "443";
        url.remove_prefix(8U);
    } else if (url.starts_with("http://")) {
        out.secure = false;
        out.port = "80";
        url.remove_prefix(7U);
    } else {
        return out;
    }

    const auto slash = url.find('/');
    const std::string_view authority = slash == std::string_view::npos ? url : url.substr(0U, slash);
    out.path = slash == std::string_view::npos ? "/" : std::string{url.substr(slash)};

    const auto colon = authority.rfind(':');
    if (colon != std::string_view::npos) {
        out.host = std::string{authority.substr(0U, colon)};
        out.port = std::string{authority.substr(colon + 1U)};
    } else {
        out.host = std::string{authority};
    }
    return out;
}

[[nodiscard]] inline RawResponse parse_http_response(const std::string& raw) {
    RawResponse res;
    const auto header_end = raw.find("\r\n\r\n");
    const std::string_view header =
        header_end == std::string::npos ? std::string_view{raw} : std::string_view{raw}.substr(0U, header_end);
    if (header_end != std::string::npos) {
        res.body = raw.substr(header_end + 4U);
    }
    const auto first_space = header.find(' ');
    if (first_space != std::string_view::npos && first_space + 4U <= header.size()) {
        unsigned int code = 0U;
        for (size_t i = first_space + 1U; i < header.size(); ++i) {
            const char ch = header[i];
            if (ch < '0' || ch > '9') {
                break;
            }
            code = code * 10U + static_cast<unsigned int>(ch - '0');
        }
        res.status = code;
    }
    return res;
}

[[nodiscard]] inline RawResponse perform_request(std::string_view method, std::string_view url,
                                                 std::string_view req_body) {
    const ParsedUrl parsed = parse_url(url);
    if (parsed.host.empty()) {
        return RawResponse{400U, "invalid url"};
    }

    struct addrinfo hints {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* result = nullptr;
    if (getaddrinfo(parsed.host.c_str(), parsed.port.c_str(), &hints, &result) != 0 ||
        result == nullptr) {
        return RawResponse{0U, "dns lookup failed"};
    }

    int fd = -1;
    for (struct addrinfo* rp = result; rp != nullptr; rp = rp->ai_next) {
        fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (fd < 0) {
            continue;
        }
        if (connect(fd, rp->ai_addr, rp->ai_addrlen) == 0) {
            break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(result);
    if (fd < 0) {
        return RawResponse{0U, "connection failed"};
    }

    std::string request;
    request.reserve(256U + req_body.size());
    request += method;
    request += ' ';
    request += parsed.path;
    request += " HTTP/1.1\r\nHost: ";
    request += parsed.host;
    request += "\r\nUser-Agent: zephyr/0.1\r\nConnection: close\r\n";
    if (!req_body.empty()) {
        request += "Content-Type: text/plain\r\nContent-Length: ";
        request += std::to_string(req_body.size());
        request += "\r\n";
    }
    request += "\r\n";
    request += req_body;

    std::string raw;
    char buf[4096];

    if (parsed.secure) {
        SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
        if (ctx == nullptr) {
            close(fd);
            return RawResponse{0U, "ssl ctx failed"};
        }
        SSL* ssl = SSL_new(ctx);
        if (ssl == nullptr) {
            SSL_CTX_free(ctx);
            close(fd);
            return RawResponse{0U, "ssl init failed"};
        }
        SSL_set_tlsext_host_name(ssl, parsed.host.c_str());
        SSL_set_fd(ssl, fd);
        if (SSL_connect(ssl) != 1) {
            SSL_free(ssl);
            SSL_CTX_free(ctx);
            close(fd);
            return RawResponse{0U, "tls handshake failed"};
        }
        size_t sent = 0U;
        while (sent < request.size()) {
            const int n = SSL_write(ssl, request.data() + sent,
                                    static_cast<int>(request.size() - sent));
            if (n <= 0) {
                break;
            }
            sent += static_cast<size_t>(n);
        }
        for (;;) {
            const int n = SSL_read(ssl, buf, static_cast<int>(sizeof(buf)));
            if (n <= 0) {
                break;
            }
            raw.append(buf, static_cast<size_t>(n));
        }
        SSL_shutdown(ssl);
        SSL_free(ssl);
        SSL_CTX_free(ctx);
    } else {
        size_t sent = 0U;
        while (sent < request.size()) {
            const ssize_t n = send(fd, request.data() + sent, request.size() - sent, 0);
            if (n <= 0) {
                break;
            }
            sent += static_cast<size_t>(n);
        }
        for (;;) {
            const ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) {
                break;
            }
            raw.append(buf, static_cast<size_t>(n));
        }
    }

    close(fd);
    return parse_http_response(raw);
}

} // namespace zephyr::net::detail
