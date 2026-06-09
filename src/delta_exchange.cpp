#include "delta_exchange.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <sstream>

DeltaExchangeClient::DeltaExchangeClient(std::string api_key, std::string api_secret, std::string base_url)
    : api_key_(std::move(api_key)), api_secret_(std::move(api_secret)), base_url_(std::move(base_url)) {
    if (base_url_.back() == '/') {
        base_url_.pop_back();
    }
}

std::string DeltaExchangeClient::urlEncode(const std::string& value) const {
    std::ostringstream encoded;
    encoded.fill('0');
    encoded << std::hex;

    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded << c;
        } else if (c == ' ') {
            encoded << "%20";
        } else {
            encoded << '%' << std::uppercase << std::setw(2) << static_cast<int>(c) << std::nouppercase;
        }
    }
    return encoded.str();
}

std::string DeltaExchangeClient::makeSignature(const std::string& method, const std::string& path, const std::string& query_string, const std::string& body, const std::string& timestamp) const {
    std::string payload = method + timestamp + path + query_string + body;
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;
    HMAC(EVP_sha256(), api_secret_.data(), static_cast<int>(api_secret_.size()), reinterpret_cast<const unsigned char*>(payload.data()), static_cast<int>(payload.size()), digest, &digest_len);

    std::ostringstream hex_digest;
    hex_digest << std::hex << std::setfill('0');
    for (unsigned int i = 0; i < digest_len; ++i) {
        hex_digest << std::setw(2) << static_cast<int>(digest[i]);
    }
    return hex_digest.str();
}

std::vector<std::string> DeltaExchangeClient::buildHeaders(const std::string& method, const std::string& path, const std::string& query_string, const std::string& body) const {
    auto now = std::chrono::system_clock::now();
    auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
    std::string timestamp = std::to_string(seconds);
    std::string signature = makeSignature(method, path, query_string, body, timestamp);

    std::vector<std::string> headers;
    headers.push_back("Content-Type: application/json");
    headers.push_back("Accept: application/json");
    headers.push_back("User-Agent: delta-cpp-bot/1.0");
    headers.push_back("api-key: " + api_key_);
    headers.push_back("timestamp: " + timestamp);
    headers.push_back("signature: " + signature);
    return headers;
}

std::string DeltaExchangeClient::makeUrl(const std::string& path, const std::string& query) const {
    std::string url = base_url_ + path;
    if (!query.empty()) {
        url += query;
    }
    return url;
}

std::optional<double> DeltaExchangeClient::getTicker(const std::string& symbol) const {
    std::string encoded_symbol = urlEncode(symbol);
    std::string path = "/v2/tickers/" + encoded_symbol;
    std::vector<std::string> headers = buildHeaders("GET", path, "", "");
    std::string url = makeUrl(path, "");
    std::string payload = client_.get(url, headers);
    auto json = json::JsonValue::parse(payload);
    if (json.is_object() && json.get_bool("success").value_or(false)) {
        auto result = json["result"];
        auto close_value = result.get_number("close");
        if (close_value.has_value()) {
            return *close_value;
        }
        auto close_string = result.get_string("close");
        if (close_string.has_value()) {
            try {
                return std::stod(*close_string);
            } catch (...) {
                return std::nullopt;
            }
        }
    }
    return std::nullopt;
}

std::optional<int> DeltaExchangeClient::getProductId(const std::string& symbol) const {
    std::string encoded_symbol = urlEncode(symbol);
    std::string path = "/v2/products/" + encoded_symbol;
    std::vector<std::string> headers = buildHeaders("GET", path, "", "");
    std::string url = makeUrl(path, "");
    std::string payload = client_.get(url, headers);
    auto json = json::JsonValue::parse(payload);
    if (json.is_object() && json.get_bool("success").value_or(false)) {
        auto result = json["result"];
        auto product_id = result.get_number("id");
        if (product_id.has_value()) {
            return static_cast<int>(*product_id);
        }
    }
    return std::nullopt;
}

std::optional<DeltaPosition> DeltaExchangeClient::getOpenPosition(const std::string& symbol) const {
    auto product_id = getProductId(symbol);
    if (!product_id.has_value()) {
        return std::nullopt;
    }
    std::string path = "/v2/positions";
    std::string query = "?product_id=" + std::to_string(*product_id);
    std::vector<std::string> headers = buildHeaders("GET", path, query, "");
    std::string url = makeUrl(path, query);
    std::string payload = client_.get(url, headers);
    auto json = json::JsonValue::parse(payload);
    if (!(json.is_object() && json.get_bool("success").value_or(false))) {
        return std::nullopt;
    }
    auto result = json["result"];
    if (!result.is_object()) {
        return std::nullopt;
    }
    DeltaPosition position;
    position.product_symbol = symbol;
    position.size = result.get_number("size").value_or(0.0);
    position.entry_price = result.get_number("entry_price").value_or(0.0);
    return position;
}

std::vector<double> DeltaExchangeClient::getHistoryCloses(const std::string& symbol, const std::string& resolution, std::int64_t start, std::int64_t end) const {
    std::string path = "/v2/history/candles";
    std::string query = "?resolution=" + urlEncode(resolution) + "&symbol=" + urlEncode(symbol) + "&start=" + std::to_string(start) + "&end=" + std::to_string(end);
    std::vector<std::string> headers = buildHeaders("GET", path, query, "");
    std::string url = makeUrl(path, query);
    std::string payload = client_.get(url, headers);
    auto json = json::JsonValue::parse(payload);
    std::vector<double> closes;
    if (!(json.is_object() && json.get_bool("success").value_or(false))) {
        return closes;
    }
    auto result = json["result"];
    if (!result.is_array()) {
        return closes;
    }
    for (const auto& item : result.as_array()) {
        if (!item.is_object()) {
            continue;
        }
        auto close_value = item.get_number("close");
        if (close_value.has_value()) {
            closes.push_back(*close_value);
            continue;
        }
        auto close_string = item.get_string("close");
        if (close_string.has_value()) {
            try {
                closes.push_back(std::stod(*close_string));
            } catch (...) {
            }
        }
    }
    return closes;
}

DeltaOrderResult DeltaExchangeClient::placeMarketOrder(const std::string& symbol, const std::string& side, int size) const {
    std::string path = "/v2/orders";
    std::ostringstream body_stream;
    body_stream << "{"
                << "\"product_symbol\":\"" << urlEncode(symbol) << "\"," 
                << "\"side\":\"" << side << "\"," 
                << "\"size\":" << size << ","
                << "\"order_type\":\"market_order\"," 
                << "\"time_in_force\":\"gtc\""
                << "}";
    std::string body = body_stream.str();
    std::vector<std::string> headers = buildHeaders("POST", path, "", body);
    std::string url = makeUrl(path, "");
    std::string payload = client_.post(url, headers, body);
    auto json = json::JsonValue::parse(payload);
    DeltaOrderResult result;
    result.success = json.get_bool("success").value_or(false);
    if (!result.success) {
        if (json["error"].is_object()) {
            result.error_message = json["error"].get_string("code").value_or("unknown_error");
        } else {
            result.error_message = "order failed";
        }
        return result;
    }
    auto response = json["result"];
    if (response.is_object()) {
        result.order_id = response.get_string("id").value_or("");
        result.state = response.get_string("state").value_or("");
    }
    return result;
}

DeltaBracketOrderResult DeltaExchangeClient::placeBracketOrder(const std::string& symbol, const std::string& side, int size,
                                                                 double sl_pct, double tp_pct, const std::string& trigger_method) const {
    auto product_id_opt = getProductId(symbol);
    if (!product_id_opt.has_value()) {
        DeltaBracketOrderResult result;
        result.error_message = "failed to resolve product_id for symbol";
        return result;
    }
    int product_id = *product_id_opt;

    auto ticker_opt = getTicker(symbol);
    if (!ticker_opt.has_value()) {
        DeltaBracketOrderResult result;
        result.error_message = "failed to fetch ticker for entry price";
        return result;
    }
    double entry_price = *ticker_opt;

    double sl_price = 0.0;
    double tp_price = 0.0;
    if (side == "buy") {
        sl_price = entry_price * (1.0 - sl_pct / 100.0);
        tp_price = entry_price * (1.0 + tp_pct / 100.0);
    } else {
        sl_price = entry_price * (1.0 + sl_pct / 100.0);
        tp_price = entry_price * (1.0 - tp_pct / 100.0);
    }

    std::ostringstream body_stream;
    body_stream << "{"
                << "\"product_id\":" << product_id << ","
                << "\"side\":\"" << side << "\","
                << "\"size\":" << size << ","
                << "\"order_type\":\"market_order\","
                << "\"time_in_force\":\"gtc\","
                << "\"bracket_stop_trigger_method\":\"" << trigger_method << "\","
                << "\"stop_loss_order\":{"
                << "\"order_type\":\"market_order\","
                << "\"stop_price\":\"" << std::fixed << std::setprecision(8) << sl_price << "\""
                << "},"
                << "\"take_profit_order\":{"
                << "\"order_type\":\"market_order\","
                << "\"stop_price\":\"" << std::fixed << std::setprecision(8) << tp_price << "\""
                << "}"
                << "}";

    std::string body = body_stream.str();
    std::string path = "/v2/orders/bracket";
    std::vector<std::string> headers = buildHeaders("POST", path, "", body);
    std::string url = makeUrl(path, "");
    std::string payload = client_.post(url, headers, body);

    auto json = json::JsonValue::parse(payload);
    DeltaBracketOrderResult result;
    result.success = json.get_bool("success").value_or(false);
    if (!result.success) {
        if (json["error"].is_object()) {
            result.error_message = json["error"].get_string("code").value_or("unknown_error");
        } else {
            result.error_message = "bracket order failed";
        }
        return result;
    }

    auto response = json["result"];
    if (response.is_object()) {
        result.order_id = response.get_string("id").value_or("");
        result.state = response.get_string("state").value_or("");
        auto sl_order = response["stop_loss_order"];
        auto tp_order = response["take_profit_order"];
        if (sl_order.is_object()) {
            result.stop_loss_order_id = sl_order.get_string("id").value_or("");
        }
        if (tp_order.is_object()) {
            result.take_profit_order_id = tp_order.get_string("id").value_or("");
        }
    }
    return result;
}
