#pragma once

#include "../../src/strategy.h"
#include <stdexcept>

class SmaCrossoverStrategy : public Strategy {
public:
    SmaCrossoverStrategy(int short_window = 10, int long_window = 30, int base_quantity = 1);

    TradeSignal evaluate(const std::vector<double>& closes, int index) override;
    std::string name() const override;

private:
    int short_window_;
    int long_window_;
    int base_quantity_;
    int position_ = 0;

    double average(const std::vector<double>& values, int begin, int end) const;
};