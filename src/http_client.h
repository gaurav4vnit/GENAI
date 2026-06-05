#pragma once

#include <string>
#include <vector>

class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    std::string get(const std::string& url, const std::vector<std::string>& headers = {}) const;
    std::string post(const std::string& url, const std::vector<std::string>& headers, const std::string& body) const;
    std::string del(const std::string& url, const std::vector<std::string>& headers = {}, const std::string& body = "") const;

private:
    static size_t writeCallback(void* contents, size_t size, size_t nmemb, void* userp);
    std::string performRequest(const std::string& url, const std::vector<std::string>& headers, const std::string& body, const std::string& method) const;
};
