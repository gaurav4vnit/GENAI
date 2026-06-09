#pragma once

#include "../../src/strategy.h"
#include <stdexcept>

class OneHourBreakoutStrategy : public Strategy {
public:
    OneHourBreakoutStrategy(int lookback_minutes = 60, double sl_pct = 0.5, double tp_pct = 0.5, int base_quantity = 1);

    TradeSignal evaluate(const std::vector<double>& closes, int index) override;
    std::string name() const override;

private:
    int lookback_candles_;
    double sl_pct_;
    double tp_pct_;
    int base_quantity_;
    int position_ = 0;
    double entry_price_ = 0.0;
    double sl_level_ = 0.0;
    double tp_level_ = 0.0;
};