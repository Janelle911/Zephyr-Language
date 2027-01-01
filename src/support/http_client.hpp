// ============================================================================
// File: src/support/http_client.hpp
// Purpose: wrapper around the project-local <http> and <https> shims
// ============================================================================
#pragma once

#include <http>
#include <https>

#include <string>
#include <string_view>

namespace zephyr {

/// Transport-agnostic HTTP response.
struct HttpResponse {
    unsigned int status; ///< Status code reported by the transport.
    std::string body;    ///< Response body.
};

/// Selects the plain or secure shim transport from the URL scheme.
class HttpClient {
public:
    /// Perform a GET request.
    [[nodiscard]] HttpResponse get(std::string_view url) const;

    /// Perform a POST request.
    [[nodiscard]] HttpResponse post(std::string_view url, std::string_view body) const;

private:
    /// True when the URL uses the https scheme.
    [[nodiscard]] static constexpr bool is_secure(std::string_view url) noexcept {
        return url.starts_with("https://");
    }

    net::http::Client plain_;
    net::https::Client secure_;
};

[[nodiscard]] inline HttpResponse HttpClient::get(std::string_view url) const {
    if (is_secure(url)) {
        const auto response = secure_.get(url);
        return HttpResponse{response.status, response.body};
    }
    const auto response = plain_.get(url);
    return HttpResponse{response.status, response.body};
}

[[nodiscard]] inline HttpResponse HttpClient::post(std::string_view url,
                                                   std::string_view body) const {
    if (is_secure(url)) {
        const auto response = secure_.post(url, body);
        return HttpResponse{response.status, response.body};
    }
    const auto response = plain_.post(url, body);
    return HttpResponse{response.status, response.body};
}

} // namespace zephyr
