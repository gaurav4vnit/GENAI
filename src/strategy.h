#pragma once

#include <string>
#include <vector>

enum class TradeSignalType {
    Hold,
    Buy,
    Sell,
};

struct TradeSignal {
    TradeSignalType type = TradeSignalType::Hold;
    double quantity = 0;
};

class Strategy {
public:
    virtual ~Strategy() = default;
    virtual TradeSignal evaluate(const std::vector<double>& closes, int index) = 0;
    virtual std::string name() const = 0;
};