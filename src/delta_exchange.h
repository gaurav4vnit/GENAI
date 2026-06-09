#pragma once

#include <optional>
#include <string>
#include <vector>

#include "http_client.h"
#include "json_utils.h"

struct DeltaPosition {
    std::string product_symbol;
    double size = 0.0;
    double entry_price = 0.0;
};

struct DeltaOrderResult {
    bool success = false;
    std::string error_message;
    std::string order_id;
    std::string state;
};

struct DeltaBracketOrderResult {
    bool success = false;
    std::string error_message;
    std::string order_id;
    std::string state;
    std::string stop_loss_order_id;
    std::string take_profit_order_id;
};

class DeltaExchangeClient {
public:
    DeltaExchangeClient(std::string api_key, std::string api_secret, std::string base_url = "https://api.india.delta.exchange");

    std::optional<double> getTicker(const std::string& symbol) const;
    std::optional<int> getProductId(const std::string& symbol) const;
    std::optional<DeltaPosition> getOpenPosition(const std::string& symbol) const;
    std::vector<double> getHistoryCloses(const std::string& symbol, const std::string& resolution, std::int64_t start, std::int64_t end) const;
    DeltaOrderResult placeMarketOrder(const std::string& symbol, const std::string& side, int size) const;
    DeltaBracketOrderResult placeBracketOrder(const std::string& symbol, const std::string& side, int size,
                                                double sl_pct, double tp_pct, const std::string& trigger_method = "last_traded_price") const;

private:
    const std::string api_key_;
    const std::string api_secret_;
    std::string base_url_;
    mutable HttpClient client_;

    std::string urlEncode(const std::string& value) const;
    std::string makeSignature(const std::string& method, const std::string& path, const std::string& query_string, const std::string& body, const std::string& timestamp) const;
    std::vector<std::string> buildHeaders(const std::string& method, const std::string& path, const std::string& query_string, const std::string& body) const;
    std::string makeUrl(const std::string& path, const std::string& query) const;
};
